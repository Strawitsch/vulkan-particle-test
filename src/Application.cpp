#include "Application.h"
#include "Vulkan/Device.h"
#include <chrono>

int Application::run() {
    glfwInit();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    window_ = glfwCreateWindow(1280, 720, "Vulkan Particles", nullptr, nullptr);

    renderer_ = std::make_unique<Renderer>(window_);
    particles_ = std::make_unique<ParticleSystemManager>(VulkanDevice::instance().device());
    input_ = std::make_unique<InputHandler>(window_, cmdQueue_);

    logicThread_ = std::thread([this] {
        auto prev = std::chrono::steady_clock::now();
        while (state_ != AppState::Exiting) {
            auto now = std::chrono::steady_clock::now();
            float dt = std::chrono::duration<float>(now - prev).count();
            prev = now;

            auto cmds = cmdQueue_.drain();
            particles_->apply(cmds);
            particles_->system().update(dt);

            scheduler_.enqueue([this] {
            });

            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }
    });

    while (!glfwWindowShouldClose(window_)) {
        input_->poll();
        renderer_->ensureCapacity(uint32_t(particles_->system().size()));
        renderer_->updateUBO(input_->cursor(), 0.016f, uint32_t(particles_->system().size()));
        renderer_->uploadParticles(particles_->system().alive());
        renderer_->draw(uint32_t(particles_->system().size()));
    }

    state_ = AppState::Exiting;
    if (logicThread_.joinable()) logicThread_.join();
    glfwTerminate();
    return 0;
}

Application::~Application() {
    if (window_) glfwDestroyWindow(window_);
}