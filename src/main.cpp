// =====================================================================
// Точка входа. Демонстрирует FACADE (Application) поверх всей системы.
// =====================================================================

#include "app/Application.hpp"
#include "core/Logger.hpp"
#include <iostream>

int main() {
    core::Logger::instance().init("particle_vulkan.log");
    LOG_INFO("=== Vulkan Particle Sandbox starting ===");

    app::Application app;
    if (!app.initialize()) {
        LOG_ERROR("Initialization failed");
        std::cerr << "Failed to initialize application.\n";
        return 1;
    }

    std::cout << "Controls:\n"
              << "  Move mouse   - particles follow cursor\n"
              << "  +/-          - add/remove 100 particles\n"
              << "  Z / Y        - undo / redo\n"
              << "  Esc / close  - exit\n";

    app.run();
    app.shutdown();

    LOG_INFO("=== Application closed cleanly ===");
    return 0;
}
