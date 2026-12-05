#include "placement.h"

#include <algorithm>
#include <cstdint>

// ── Monitor lookup ───────────────────────────────────────────────────────────

const MonitorRect* monitor_for_point(const std::vector<MonitorRect>& monitors,
                                     int px, int py) {
    const MonitorRect* best = nullptr;
    for (const auto& m : monitors) {
        if (px < m.x || py < m.y) continue;
        if (px >= m.x + m.w || py >= m.y + m.h) continue;
        // Smallest containing monitor wins so a point in an overlap always
        // picks the same one regardless of how the list was built.
        if (best == nullptr ||
            static_cast<std::int64_t>(m.w) * m.h <
                static_cast<std::int64_t>(best->w) * best->h) {
            best = &m;
        }
    }
    return best;
}

const MonitorRect* nearest_monitor(const std::vector<MonitorRect>& monitors,
                                   int px, int py) {
    const MonitorRect* best = nullptr;
    std::int64_t best_d = 0;
    for (const auto& m : monitors) {
        const std::int64_t dx =
            (m.x + m.w / 2) - static_cast<std::int64_t>(px);
        const std::int64_t dy =
            (m.y + m.h / 2) - static_cast<std::int64_t>(py);
        const std::int64_t d = dx * dx + dy * dy;
        if (best == nullptr || d < best_d) {
            best = &m;
            best_d = d;
        }
    }
    return best;
}

const MonitorRect* monitor_by_name(const std::vector<MonitorRect>& monitors,
                                   const std::string& name) {
    if (name.empty()) return nullptr;
    for (const auto& m : monitors) {
        if (m.name == name) return &m;
    }
    return nullptr;
}

const MonitorRect* primary_monitor(const std::vector<MonitorRect>& monitors) {
    for (const auto& m : monitors) {
        if (m.primary) return &m;
    }
    return nullptr;
}

ResolvedPoint resolve_output_point(const std::vector<MonitorRect>& monitors,
                                   int px, int py) {
    ResolvedPoint out;
    const MonitorRect* m = monitor_for_point(monitors, px, py);
    if (m == nullptr) m = nearest_monitor(monitors, px, py);
    out.monitor = m;
    if (m != nullptr) {
        const auto rel = to_relative(*m, px, py);
        out.rel_x = rel.first;
        out.rel_y = rel.second;
    }
    return out;
}

DesktopBox desktop_bounds(const std::vector<MonitorRect>& monitors) {
    DesktopBox box;
    if (monitors.empty()) return box;

    int x1 = monitors.front().x;
    int y1 = monitors.front().y;
    int x2 = monitors.front().x + monitors.front().w;
    int y2 = monitors.front().y + monitors.front().h;

    for (const auto& m : monitors) {
        x1 = std::min(x1, m.x);
        y1 = std::min(y1, m.y);
        x2 = std::max(x2, m.x + m.w);
        y2 = std::max(y2, m.y + m.h);
    }
    box.x = x1;
    box.y = y1;
    box.w = x2 - x1;
    box.h = y2 - y1;
    return box;
}

// ── Coordinate conversion ────────────────────────────────────────────────────

std::pair<int, int> to_relative(const MonitorRect& m, int x, int y) {
    return {x - m.x, y - m.y};
}

std::pair<int, int> to_desktop(const MonitorRect& m, int rel_x, int rel_y) {
    return {m.x + rel_x, m.y + rel_y};
}

// ── Import ───────────────────────────────────────────────────────────────────

PanelPlacement import_placement(int gap_x, int gap_y,
                                const std::string& conf_output,
                                bool wayland,
                                const std::vector<MonitorRect>& monitors,
                                const std::string& fallback_output) {
    PanelPlacement p;
    p.output = !conf_output.empty() ? conf_output : fallback_output;

    // X11: conky positions absolutely, so the gaps are already desktop
    // coordinates and there is nothing to lift.
    if (!wayland) {
        p.x = gap_x;
        p.y = gap_y;
        return p;
    }

    // Wayland: the gaps are margins inside whichever output the panel is
    // mounted on, so that output's origin has to be added back.
    const MonitorRect* target = monitor_by_name(monitors, p.output);

    if (target == nullptr && !monitors.empty()) {
        // The named output is not in the current layout (unplugged, renamed),
        // or none was named: resolve to a monitor that actually exists so the
        // stored record never points at a phantom. The ambient output gets
        // the next say, then primary, then the first monitor - conky's own
        // fallback chain.
        target = monitor_by_name(monitors, fallback_output);
        if (target == nullptr) target = primary_monitor(monitors);
        if (target == nullptr) target = &monitors.front();
        p.output = target->name;
    }

    if (target == nullptr) {
        // No layout to convert against - take the gaps at face value.
        p.x = gap_x;
        p.y = gap_y;
        return p;
    }

    const auto desktop = to_desktop(*target, gap_x, gap_y);
    p.x = desktop.first;
    p.y = desktop.second;
    return p;
}

PanelPlacement merge_placement(bool has_stored, const PanelPlacement& stored,
                               bool have_conf_gaps, int gap_x, int gap_y,
                               const std::string& conf_output, bool wayland,
                               const std::vector<MonitorRect>& monitors,
                               const std::string& fallback_output) {
    if (have_conf_gaps) {
        // The conf's output is what conky itself reads, so it wins; fall back
        // to the stored output only for panels whose conf predates
        // wayland_output.
        const std::string output =
            !conf_output.empty() ? conf_output : stored.output;
        PanelPlacement p =
            import_placement(gap_x, gap_y, output, wayland, monitors,
                             fallback_output);
        // launch_env is UCCC-only state with no .conf field, so keep whatever
        // the user last chose (true for a panel UCCC has never tracked).
        p.launch_env = has_stored ? stored.launch_env : true;
        return p;
    }

    // No usable gap fields in the .conf: the stored record is all we have.
    if (has_stored) return stored;

    return PanelPlacement{};
}

PanelPlacement retarget(const PanelPlacement& placement,
                        const MonitorRect* current,
                        const MonitorRect& target) {
    PanelPlacement out = placement;
    out.output = target.name;

    // Offset within the monitor it is on now - absolute coordinates are
    // meaningless against a different origin.
    int rel_x = 0;
    int rel_y = 0;
    if (current != nullptr) {
        const auto rel = to_relative(*current, placement.x, placement.y);
        rel_x = rel.first;
        rel_y = rel.second;
    }

    // Clamp so the panel is on screen whatever the two monitors' sizes.
    // Only meaningful for Wayland: X11 ignores the output and these become
    // plain desktop coordinates, where the caller's position still stands -
    // but a coordinate pair that leaves the chosen monitor is equally
    // invisible there, so clamping is right for both servers.
    rel_x = std::clamp(rel_x, 0, std::max(0, target.w - 1));
    rel_y = std::clamp(rel_y, 0, std::max(0, target.h - 1));

    const auto desktop = to_desktop(target, rel_x, rel_y);
    out.x = desktop.first;
    out.y = desktop.second;
    return out;
}
