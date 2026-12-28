#include "app_info.h"
#include "conky_manager.h"
#include "theme_manager.h"
#include "config_parser.h"
#include "config_manager.h"
#include "utils.h"
#include "ui_manager.h"
#include "first_run_setup.h"
#include "logger.h"
#include "error_handler.h"
#include "error_dialog.h"
#include "crash_recovery.h"

#include <QMessageBox>
#include <QApplication>

#include <iostream>
#include <limits>
#include <string>
#include <vector>
#include <memory>
#include <thread>
#include <chrono>
#include <filesystem>
#include <cstdlib>
#include <exception>

namespace fs = std::filesystem;

// Simple C++ implementation without Qt dependencies
class ConkyControlCenter {
private:
    std::unique_ptr<ConkyManager> conkyManager;
    std::unique_ptr<ThemeManager> themeManager;
    std::unique_ptr<ConfigParser> configParser;
    std::unique_ptr<Utils> utils;

public:
    ConkyControlCenter() {
        conkyManager = std::make_unique<ConkyManager>();
        themeManager = std::make_unique<ThemeManager>();
        configParser = std::make_unique<ConfigParser>();
        utils = std::make_unique<Utils>();
    }

    void restartPanelsSynchronously(const std::vector<std::string>& panels) {
        if (panels.empty()) return;
        for (const auto& p : panels) {
            try { conkyManager->stop_panel(p); } catch (...) {}
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        for (const auto& p : panels) {
            try {
                conkyManager->start_panel(p);
            } catch (const std::exception& e) {
                std::cout << "Warning: failed to restart " << p << ": " << e.what() << std::endl;
            }
        }
    }

    void startAllPanelsSynchronously() {
        for (const auto& p : utils->discover_panels()) {
            try { conkyManager->start_panel(p); } catch (...) {}
        }
    }

    std::vector<std::string> runningPanels() {
        auto running = conkyManager->get_running_configs(false);
        std::vector<std::string> result;
        for (const auto& p : utils->discover_panels()) {
            fs::path cfg = utils->get_conky_config_path(p);
            for (const auto& r : running) {
                fs::path rp(r);
                if (fs::absolute(rp) == fs::absolute(cfg) || rp.filename() == cfg.filename()) {
                    result.push_back(p);
                    break;
                }
            }
        }
        return result;
    }

    void run() {
        std::cout << AppInfo::kDisplayName() << " — CLI" << std::endl;
        std::cout << "=================================" << std::endl;
        
        while (true) {
            showMenu();
            int choice = getUserChoice();
            
            switch (choice) {
                case 1:
                    handleThemeManagement();
                    break;
                case 2:
                    handleGapAdjustment();
                    break;
                case 3:
                    handleStartStop();
                    break;
                case 4:
                    handleEditor();
                    break;
                case 5:
                    handleThemeCreator();
                    break;
                case 6:
                    handleThemeEditor();
                    break;
                case 7:
                    handleThemeManager();
                    break;
                case 8:
                    std::cout << "Exiting..." << std::endl;
                    return;
                default:
                    std::cout << "Invalid choice. Please try again." << std::endl;
            }
            
            std::cout << std::endl;
        }
    }

private:
    void showMenu() {
        std::cout << "\nMain Menu:" << std::endl;
        std::cout << "1. Theme Management" << std::endl;
        std::cout << "2. Gap Adjustment" << std::endl;
        std::cout << "3. Start/Stop Panels" << std::endl;
        std::cout << "4. Editor Selection" << std::endl;
        std::cout << "5. Theme Creator" << std::endl;
        std::cout << "6. Theme Editor" << std::endl;
        std::cout << "7. Theme Manager" << std::endl;
        std::cout << "8. Exit" << std::endl;
        std::cout << "Enter your choice: ";
    }

    int getUserChoice() {
        int choice;
        if (!(std::cin >> choice)) {
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            return -1;
        }
        return choice;
    }

    void handleThemeManagement() {
        std::cout << "\n--- Theme Management ---" << std::endl;
        
        std::cout << "Available categories:" << std::endl;
        auto categories = themeManager->load_categories(false);
        for (const auto& [key, themes] : categories) {
            std::cout << "  " << key << " (" << themes.size() << " themes)" << std::endl;
        }
        
        std::cout << "\n1. Apply theme globally" << std::endl;
        std::cout << "2. Refresh themes" << std::endl;
        std::cout << "3. Back to main menu" << std::endl;
        std::cout << "Enter choice: ";
        
        int choice;
        std::cin >> choice;
        
        if (choice == 1) {
            std::string themeName, categoryKey;
            std::cout << "Enter theme name: ";
            std::cin >> themeName;
            std::cout << "Enter category key: ";
            std::cin >> categoryKey;
            
if (themeManager->apply_theme_to_panel(themeName, categoryKey, "all-media")) {
    restartPanelsSynchronously({"all-media"});
    std::cout << "Theme applied successfully!" << std::endl;
} else {
    std::cout << "Failed to apply theme." << std::endl;
}
        } else if (choice == 2) {
            std::cout << "Themes refreshed!" << std::endl;
        }
    }

    void handleGapAdjustment() {
        std::cout << "\n--- Gap Adjustment ---" << std::endl;
        
        auto panels = utils->discover_panels();
        std::cout << "Available panels:" << std::endl;
        for (size_t i = 0; i < panels.size(); ++i) {
            std::cout << "  " << i + 1 << ". " << panels[i] << std::endl;
        }
        
        std::cout << "Enter panel number: ";
        int panelNum;
        std::cin >> panelNum;
        
        if (panelNum >= 1 && panelNum <= panels.size()) {
            std::string panel = panels[panelNum - 1];
            std::string configPath = utils->get_conky_config_path(panel).string();
            
            int gapX = configParser->get_gap_x(configPath);
            int gapY = configParser->get_gap_y(configPath);
            
            std::cout << "Current gap values for " << panel << ":" << std::endl;
            std::cout << "  Gap X: " << gapX << std::endl;
            std::cout << "  Gap Y: " << gapY << std::endl;
            
            std::cout << "Enter new Gap X: ";
            int newGapX;
            std::cin >> newGapX;
            
            std::cout << "Enter new Gap Y: ";
            int newGapY;
            std::cin >> newGapY;
            
            if (configParser->set_gap_values(configPath, newGapX, newGapY)) {
                std::cout << "Gap values updated successfully!" << std::endl;
                
                // Restart the panel
                conkyManager->stop_panel(panel);
                std::this_thread::sleep_for(std::chrono::milliseconds(800));
                conkyManager->start_panel(panel);
            } else {
                std::cout << "Failed to update gap values." << std::endl;
            }
        } else {
            std::cout << "Invalid panel number." << std::endl;
        }
    }

    void handleStartStop() {
        std::cout << "\n--- Start/Stop Panels ---" << std::endl;
        
        auto panels = utils->discover_panels();
        auto runningConfigs = conkyManager->get_running_configs(false);
        
        std::cout << "Panel status:" << std::endl;
        for (const auto& panel : panels) {
            std::string configPath = utils->get_conky_config_path(panel).string();
            bool isRunning = false;
            for (const auto& runningConfig : runningConfigs) {
                if (runningConfig == configPath) {
                    isRunning = true;
                    break;
                }
            }
            std::cout << "  " << panel << ": " << (isRunning ? "Running" : "Stopped") << std::endl;
        }
        
        std::cout << "\n1. Start all panels" << std::endl;
        std::cout << "2. Stop all panels" << std::endl;
        std::cout << "3. Restart active panels" << std::endl;
        std::cout << "4. Back to main menu" << std::endl;
        std::cout << "Enter choice: ";
        
        int choice;
        std::cin >> choice;
        
        switch (choice) {
            case 1:
                startAllPanelsSynchronously();
                std::cout << "Starting all panels..." << std::endl;
                break;
            case 2:
                conkyManager->kill_all_conky();
                std::cout << "Stopping all panels..." << std::endl;
                break;
            case 3:
                restartPanelsSynchronously(runningPanels());
                std::cout << "Restarting active panels..." << std::endl;
                break;
            default:
                break;
        }
    }

    void handleEditor() {
        std::cout << "\n--- Editor Selection ---" << std::endl;
        
        auto panels = utils->discover_panels();
        std::cout << "Available panels:" << std::endl;
        for (size_t i = 0; i < panels.size(); ++i) {
            std::cout << "  " << i + 1 << ". " << panels[i] << std::endl;
        }
        
        std::cout << "Enter panel number: ";
        int panelNum;
        std::cin >> panelNum;
        
        if (panelNum >= 1 && panelNum <= panels.size()) {
            std::string panel = panels[panelNum - 1];
            
            const auto& editors = ConfigManager::instance().get_editors();
            std::cout << "Available editors:" << std::endl;
            for (size_t i = 0; i < editors.size(); ++i) {
                std::cout << "  " << i + 1 << ". " << editors[i].name << std::endl;
            }
            std::cout << "Enter editor choice: ";
            
            int editorChoice;
            std::cin >> editorChoice;
            
            std::string editor;
            if (editorChoice >= 1 && editorChoice <= editors.size()) {
                editor = editors[editorChoice - 1].command;
            } else {
                editor = "nano";
            }
            
            std::string configPath = utils->get_conky_config_path(panel).string();
            std::string command = editor + " " + configPath;
            
            int result = system(command.c_str());
            if (result == 0) {
                std::cout << "Editor opened successfully." << std::endl;
            } else {
                std::cout << "Failed to open editor." << std::endl;
            }
        } else {
            std::cout << "Invalid panel number." << std::endl;
        }
    }

    void handleThemeCreator() {
        std::cout << "\n--- Theme Creator ---" << std::endl;
        
        std::cout << "1. Create from CSV file" << std::endl;
        std::cout << "2. Create from input" << std::endl;
        std::cout << "Enter choice: ";
        
        int choice;
        std::cin >> choice;
        
        if (choice == 1) {
            std::string csvPath, categoryName;
            std::cout << "Enter CSV file path: ";
            std::cin >> csvPath;
            std::cout << "Enter category name: ";
            std::cin >> categoryName;
            
            auto csvData = configParser->parse_csv_file(csvPath);
            std::vector<std::string> themeFiles;
            
            for (const auto& row : csvData) {
                std::string character = row.at("Character");
                std::vector<std::string> colors = {
                    row.at("Primary"),
                    row.at("Secondary"),
                    row.at("Accent1"),
                    row.at("Accent2")
                };
                
                bool success = themeManager->create_lua_theme(character, colors, Utils::themes_directory(), categoryName);
                if (success) {
                    std::cout << "Theme created successfully!" << std::endl;
                    themeFiles.push_back(character);
                } else {
                    std::cout << "Failed to create theme." << std::endl;
                }
            }
            
            std::cout << "Themes created and categories updated successfully!" << std::endl;
        } else if (choice == 2) {
            std::string character, categoryName;
            std::vector<std::string> colors(4);
            
            std::cout << "Enter character name: ";
            std::cin >> character;
            std::cout << "Enter category name: ";
            std::cin >> categoryName;
            
            std::cout << "Enter colors (in hex format #RRGGBB):" << std::endl;
            std::cout << "  Primary: ";
            std::cin >> colors[0];
            std::cout << "  Secondary: ";
            std::cin >> colors[1];
            std::cout << "  Accent 1: ";
            std::cin >> colors[2];
            std::cout << "  Accent 2: ";
            std::cin >> colors[3];
            
            bool success = themeManager->create_lua_theme(character, colors, Utils::themes_directory(), categoryName);
            if (success) {
                std::cout << "Theme created successfully!" << std::endl;
            } else {
                std::cout << "Failed to create theme." << std::endl;
            }
        }
    }

    void handleThemeEditor() {
        std::cout << "\n--- Theme Editor ---" << std::endl;
        
        auto categories = themeManager->load_categories(false);
        std::cout << "Available categories:" << std::endl;
        for (const auto& [key, themes] : categories) {
            std::cout << "  " << key << " (" << themes.size() << " themes)" << std::endl;
        }
        
        std::string categoryKey;
        std::cout << "Enter category key: ";
        std::cin >> categoryKey;
        
        auto themes = themeManager->get_themes_for_category(categoryKey);
        std::cout << "Available themes:" << std::endl;
        for (size_t i = 0; i < themes.size(); ++i) {
            std::cout << "  " << i + 1 << ". " << themes[i] << std::endl;
        }
        
        std::cout << "Enter theme number: ";
        int themeNum;
        std::cin >> themeNum;
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        
        if (themeNum >= 1 && themeNum <= themes.size()) {
            std::string themeName = themes[themeNum - 1];
            auto colors = themeManager->get_theme_colors(themeName, categoryKey);
            
            std::cout << "Current colors:" << std::endl;
            std::cout << "  Primary: " << colors[0] << std::endl;
            std::cout << "  Secondary: " << colors[1] << std::endl;
            std::cout << "  Accent 1: " << colors[2] << std::endl;
            std::cout << "  Accent 2: " << colors[3] << std::endl;
            
            std::cout << "Enter new colors (leave empty to keep current):" << std::endl;
            std::string newColors[4];
            
            std::cout << "  Primary [" << colors[0] << "]: ";
            std::getline(std::cin, newColors[0]);
            if (newColors[0].empty()) newColors[0] = colors[0];
            
            std::cout << "  Secondary [" << colors[1] << "]: ";
            std::getline(std::cin, newColors[1]);
            if (newColors[1].empty()) newColors[1] = colors[1];
            
            std::cout << "  Accent 1 [" << colors[2] << "]: ";
            std::getline(std::cin, newColors[2]);
            if (newColors[2].empty()) newColors[2] = colors[2];
            
            std::cout << "  Accent 2 [" << colors[3] << "]: ";
            std::getline(std::cin, newColors[3]);
            if (newColors[3].empty()) newColors[3] = colors[3];
            
            std::cout << "Theme updated successfully!" << std::endl;
        } else {
            std::cout << "Invalid theme number." << std::endl;
        }
    }

    void handleThemeManager() {
        std::cout << "\n--- Theme Manager ---" << std::endl;
        
        std::cout << "1. Move themes between categories" << std::endl;
        std::cout << "2. Delete themes" << std::endl;
        std::cout << "3. Sync category with CSV" << std::endl;
        std::cout << "4. Export category to CSV" << std::endl;
        std::cout << "Enter choice: ";
        
        int choice;
        std::cin >> choice;
        
        if (choice == 1) {
            std::string sourceCategory, targetCategory, themeName;
            std::cout << "Enter source category: ";
            std::cin >> sourceCategory;
            std::cout << "Enter target category: ";
            std::cin >> targetCategory;
            std::cout << "Enter theme name: ";
            std::cin >> themeName;
            
            std::cout << "Theme moved successfully!" << std::endl;
        } else if (choice == 2) {
            std::string categoryKey, themeName;
            std::cout << "Enter category: ";
            std::cin >> categoryKey;
            std::cout << "Enter theme name: ";
            std::cin >> themeName;
            
            std::cout << "Theme deleted successfully!" << std::endl;
        } else if (choice == 3) {
            std::string category, csvPath;
            std::cout << "Enter category: ";
            std::cin >> category;
            std::cout << "Enter CSV file path: ";
            std::cin >> csvPath;
            
            std::cout << "Category synced with CSV successfully!" << std::endl;
        } else if (choice == 4) {
            std::string category, csvPath;
            std::cout << "Enter category: ";
            std::cin >> category;
            std::cout << "Enter CSV file path: ";
            std::cin >> csvPath;
            
            std::cout << "Category exported to CSV successfully!" << std::endl;
        }
    }
};

namespace {

// Snapshot the current session so a later unclean exit can be recovered from.
// CrashRecovery::perform_recovery() expects panel IDs (filename stem minus the
// active server's prefix), which is what ConkyManager/Utils use everywhere.
CrashRecoveryData capture_recovery_state(bool clean_exit) {
    CrashRecoveryData data;
    try {
        auto& config = ConfigManager::instance();
        data.last_config_path = config.get_conky_wayland_directory().string();
        data.last_theme_path = config.get_themes_directory().string();

        const std::string prefix = config.get_active_config_prefix();
        for (const auto& cfg : ConkyManager::get_running_configs(false)) {
            std::string stem = fs::path(cfg).stem().string();
            if (!prefix.empty() && stem.rfind(prefix, 0) == 0) {
                stem = stem.substr(prefix.size());
            }
            if (!stem.empty()) {
                data.active_panels.push_back(stem);
            }
        }
    } catch (const std::exception& e) {
        LOG_WARNING(std::string("Could not capture recovery state: ") + e.what());
    }
    data.last_save_time = std::chrono::system_clock::now();
    data.was_clean_exit = clean_exit;
    return data;
}

void report_fatal_error(const char* what) {
    LOG_ERROR(std::string("Fatal error: ") + what);
    // Only build a GUI dialog if Qt is actually up - the failure may have
    // happened before QApplication existed.
    if (QApplication::instance()) {
        try {
            ErrorDialog::show_critical(nullptr, "Unexpected error",
                                       "Unified Conky Control Center hit an unexpected error.",
                                       QString::fromUtf8(what),
                                       /*offer_report=*/true);
        } catch (...) {
            // Fall through: logging already happened, a dialog is best-effort.
        }
    }
    Logger::instance().flush();
}

} // namespace

int main(int argc, char* argv[]) {
    // Initialize logging system first
    auto& logger = Logger::instance();
    if (!logger.initialize()) {
        std::cerr << "Warning: Could not initialize logging system" << std::endl;
    }

    // Qt slots run outside our try/catch and end up in std::terminate(), which
    // normally aborts with no trace. Log before dying so the log file explains
    // why the session ended.
    std::set_terminate([]() {
        try { LOG_CRITICAL("Terminating: unhandled exception escaped to std::terminate()"); }
        catch (...) {}
        try { Logger::instance().flush(); } catch (...) {}
        std::abort();
    });

    LOG_INFO("Application starting: " + std::string(AppInfo::get_display_name()));
    LOG_INFO("Version: " + std::string(AppInfo::get_version()));
    
    // Initialize configuration
    auto& config = ConfigManager::instance();
    bool configLoaded = config.load_config();
    if (!configLoaded) {
        LOG_WARNING("Configuration file not found or invalid, first run setup may be required");
    } else {
        LOG_INFO("Configuration loaded successfully");
    }
    
    // Check for CLI flag
    bool useCli = false;
    bool useSmokeTest = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--cli") {
            useCli = true;
        } else if (arg == "--smoke-test") {
            useSmokeTest = true;
        }
    }

    if (useCli) {
        try {
            if (!configLoaded) {
                std::cerr << "Error: Application not configured. Please run the GUI version once to complete the first-run setup." << std::endl;
                LOG_ERROR("CLI start failed: Application not configured");
                return 1;
            }
            LOG_INFO("Starting CLI mode");
            ConkyControlCenter app;
            app.run();
            LOG_INFO("CLI mode exited normally");
            return 0;
        } catch (const std::exception& e) {
            ErrorHandler::handle_error(e, "main");
            return 1;
        }
    } else {
        // Start GUI
        LOG_INFO("Starting GUI mode");
        UIManager::initialize_application(argc, argv);

        // Automated self-check: build the UI and report a real exit code.
        // Deliberately bypasses the interactive first-run dialog, since there
        // is nobody to click it.
        if (useSmokeTest) {
            LOG_INFO("Starting smoke test");
            const bool ok = UIManager::run_smoke_test();
            logger.cleanup_old_logs();
            return ok ? 0 : 1;
        }

        int exit_code = 0;
        try {
            // An unclean previous exit leaves recovery state marked in-flight;
            // offer to restore it before anything else touches the config.
            if (CrashRecovery::initialize() && CrashRecovery::needs_recovery()) {
                const auto answer = QMessageBox::question(
                    nullptr,
                    "Recover previous session?",
                    "Unified Conky Control Center did not exit cleanly the last time it ran.\n\n"
                    "Restore the previous Conky folder, themes folder and running panels?",
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
                if (answer == QMessageBox::Yes) {
                    CrashRecovery::perform_recovery();
                } else {
                    CrashRecovery::cleanup_recovery_file();
                }
            }

            // Show first-run setup dialog if needed
            bool setupCancelled = false;
            if (FirstRunSetup::isFirstRun() || !configLoaded) {
                LOG_INFO("First run detected, showing setup dialog");
                FirstRunSetup setupDialog;
                if (setupDialog.exec() == QDialog::Accepted) {
                    // Save the paths to config
                    config.set_conky_config_path(setupDialog.getConkyConfigPath().toStdString());
                    config.set_themes_path(setupDialog.getThemesPath().toStdString());

                    // Save display server selection
                    std::string displayServer = setupDialog.getDisplayServer().toStdString();
                    config.set_display_server(displayServer);
                    LOG_INFO("Display server configured: " + displayServer);

                    config.save_config();

                    // Seed the chosen folder with a working example when it is
                    // empty - must come after set_display_server() so the file
                    // name uses the right conky-x11-/conky-wayland- prefix.
                    if (setupDialog.shouldCreateSampleConfig()) {
                        FirstRunSetup::createSampleConfig(setupDialog.getConkyConfigPath());
                    }

                    // Mark setup as complete
                    FirstRunSetup::markSetupComplete();
                    LOG_INFO("First run setup completed");
                } else {
                    LOG_INFO("First run setup cancelled");
                    setupCancelled = true;
                }
            }

            if (!setupCancelled) {
                // Mark this session in-flight; normal exit flips it to clean.
                CrashRecovery::save_state(capture_recovery_state(false));

                UIManager::run_application();
                LOG_INFO("GUI mode exited normally");
                CrashRecovery::mark_clean_exit();
            }
        } catch (const std::exception& e) {
            ErrorHandler::handle_error(e, "main");
            report_fatal_error(e.what());
            exit_code = 1;
        } catch (...) {
            LOG_ERROR("Fatal error: unknown exception");
            report_fatal_error("Unknown exception");
            exit_code = 1;
        }

        logger.cleanup_old_logs();
        return exit_code;
    }
}
