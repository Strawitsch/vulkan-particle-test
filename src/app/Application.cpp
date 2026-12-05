#include "Application.hpp"
#include "../core/Logger.hpp"
#include "../core/AppConfig.hpp"
#include <GLFW/glfw3.h>
#include <chrono>
#include <cmath>

namespace vkx { std::unique_ptr<IWindowBackend> createGlfwBackend(); }

namespace app {

using namespace std::chrono;

Application::Application() = default;
Application::~Application() { shutdown(); }

bool Application::initialize() {
    core::Logger::instance().init();

    // BUILDER конфигурации приложения
    auto& cfg = core::AppConfig::builder()
        .windowSize(1280, 720)
        .title("Vulkan Particles — Design Patterns Showcase")
        .particleCount(500)
        .maxParticles(200000)
        .attraction(4.0f)
        .damping(0.92f)
        .spread(120.0f)
        .build();

    // STRATEGY: GLFW backend + ABSTRACT FACTORY: DefaultVkFactory
    ctx_ = std::make_unique<vkx::VulkanContext>(
        vkx::createGlfwBackend(),
        std::make_unique<vkx::DefaultVkFactory>());

    if (!ctx_->createWindow(cfg.window().width, cfg.window().height, cfg.window().title)) {
        LOG_ERROR("Failed to create window");
        return false;
    }

    try {
        ctx_->init("ParticleVulkan", {});
        int fw, fh; ctx_->getFramebufferSize(&fw, &fh);
        ctx_->beginSwapchain(fw, fh);
    } catch (const std::exception& ex) {
        LOG_ERROR(std::string("Vulkan init failed: ") + ex.what());
        return false;
    }

    ps_ = std::make_unique<ParticleSystem>(cfg.particles().maxCount);
    ps_->attraction = cfg.particles().attraction;
    ps_->damping    = cfg.particles().damping;
    ps_->spread     = cfg.particles().spread;
    ps_->baseSize   = cfg.particles().baseSize;
    ps_->setThreadCount((int)std::thread::hardware_concurrency());

    commands_.bindSystem(ps_.get());

    renderer_ = Renderer::builder()
        .clearColor(cfg.render().backgroundColor[0],
                    cfg.render().backgroundColor[1],
                    cfg.render().backgroundColor[2])
        .pointSizeScale(1.0f)
        .build(ctx_.get());
    renderer_->attachObserver(this);

    // Стартовые частицы
    commands_.submit(std::make_unique<AddParticlesCommand>(cfg.particles().initialCount, 0, 20, 0));
    LOG_INFO("Application initialized with " + std::to_string(ps_->count()) + " particles.");

    running_ = true;
    lastTime_ = (float)duration<double>(steady_clock::now().time_since_epoch()).count();
    return true;
}

Vec3 Application::projectCursorToPlane(float mx, float my, int fbW, int fbH, float timeSec) {
    // Обратный проект на плоскость y=0 с той же камерой, что и в Renderer.
    using namespace math;
    float ndcX = (2.0f * mx / (float)fbW) - 1.0f;
    float ndcY = 1.0f - (2.0f * my / (float)fbH);

    float aspect = (float)fbW / (float)std::max(1, fbH);
    Mat4 proj = Mat4::perspective(45.0f * 3.14159265f / 180.0f, aspect, 0.1f, 2000.0f);
    proj.m[5] = -proj.m[5];
    float radius = 300.0f;
    Vec3 eye{ std::sin(timeSec * 0.1f) * radius, 160.0f, std::cos(timeSec * 0.1f) * radius };
    Mat4 view = Mat4::lookAt(eye, Vec3{0,0,0}, Vec3{0,1,0});
    Mat4 vp = proj * view;

    // Численное решение пересечения луча camera->ndc с плоскостью y=0
    // Точка на луче: P(t) = eye + t*dir. dir выбираем так, чтобы после проекции попасть в (ndcX,ndcY).
    // Простое приближение: строим dir из базиса камеры.
    Vec3 forward = (Vec3{0,0,0} - eye);
    float fl = forward.length(); if (fl > 0) forward = forward * (1.0f/fl);
    Vec3 right = Mat4::cross(forward, Vec3{0,1,0});
    float rl = right.length(); if (rl > 0) right = right * (1.0f/rl);
    Vec3 up = Mat4::cross(right, forward);

    float tanF = std::tan(45.0f * 3.14159265f / 180.0f * 0.5f);
    Vec3 dir = (forward + right * (ndcX * tanF * aspect) + up * (ndcY * tanF));
    float dy = dir.y;
    if (std::fabs(dy) < 1e-5f) return Vec3{0,0,0};
    float t = (0.0f - eye.y) / dy; // пересечение с y=0
    if (t < 0) t = 0;
    return eye + dir * t;
}

void Application::run() {
    if (!running_) return;
    while (running_) {
        bool shouldClose = false;
        ctx_->pollEvents(&shouldClose);
        if (shouldClose) break;

        auto now = duration<double>(steady_clock::now().time_since_epoch()).count();
        float dt = (float)(now - lastTime_);
        lastTime_ = (float)now;
        accTime_ += dt;
        if (dt > 0.05f) dt = 0.05f;

        // Курсор -> мировая плоскость
        float mx, my; ctx_->getCursorPos(&mx, &my);
        int fw, fh; ctx_->getFramebufferSize(&fw, &fh);
        Vec3 world = projectCursorToPlane(mx, my, fw, fh, accTime_);
        ps_->setCursor(world);

        // Горячие клавиши (Command + Observer)
        if (ctx_->keyPressed(GLFW_KEY_PLUS) || ctx_->keyPressed(GLFW_KEY_KP_ADD)) {
            addParticles(100);
        }
        if (ctx_->keyPressed(GLFW_KEY_MINUS) || ctx_->keyPressed(GLFW_KEY_KP_SUBTRACT)) {
            removeParticles(100);
        }
        if (ctx_->keyPressed(GLFW_KEY_Z)) undo();
        if (ctx_->keyPressed(GLFW_KEY_Y)) redo();

        ps_->update(dt);
        renderer_->draw(*ps_, accTime_);

        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
}

void Application::addParticles(int n) {
    Vec3 c = ps_->cursor();
    commands_.submit(std::make_unique<AddParticlesCommand>(n, c.x, c.y, c.z));
    notifyCount();
}

void Application::removeParticles(int n) {
    commands_.submit(std::make_unique<RemoveParticlesCommand>(n));
    notifyCount();
}

void Application::undo() { if (commands_.undo()) notifyCount(); }
void Application::redo() { if (commands_.redo()) notifyCount(); }

void Application::notifyCount() {
    renderer_->notify("particle_count", std::to_string(ps_->count()));
    LOG_INFO("Particles: " + std::to_string(ps_->count()));
}

void Application::onEvent(const std::string& event, const std::string&) {
    if (event == "swapchain_outdated") {
        int fw, fh; ctx_->getFramebufferSize(&fw, &fh);
        renderer_->waitIdle();
        ctx_->recreateSwapchain(fw, fh);
        renderer_->createFramebuffers();
        renderer_->recordCommandBuffers();
        LOG_INFO("Swapchain recreated.");
    }
}

void Application::shutdown() {
    if (ctx_ && ctx_->device) vkDeviceWaitIdle(ctx_->device);
    renderer_.reset();
    ps_.reset();
    ctx_.reset();
    running_ = false;
}

} // namespace app
