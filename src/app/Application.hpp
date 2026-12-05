#pragma once

// =====================================================================
// Паттерны: FACADE + MEDIATOR + OBSERVER + COMMAND (invoker) + STRATEGY.
// Application — фасад, связывающий ввод (курсор), команды (добавить/удалить),
// систему частиц и рендерер. Реализует IRenderObserver для событий.
// =====================================================================

#include <memory>
#include "../core/VulkanContext.hpp"
#include "Renderer.hpp"
#include "ParticleSystem.hpp"
#include "Commands.hpp"

namespace app {

class Application : public IRenderObserver {
public:
    Application();
    ~Application();

    bool initialize();          // Builder-конфиг + контекст + рендерер
    void run();                 // главный цикл (мультипоточная симуляция внутри PS)
    void shutdown();

    // Управление количеством частиц (через CommandProcessor)
    void addParticles(int n);
    void removeParticles(int n);
    void undo();
    void redo();
    void notifyCount();

    int particleCount() const { return ps_ ? ps_->count() : 0; }

private:
    // Перевод экранных координат курсора в мировую плоскость y=0
    Vec3 projectCursorToPlane(float mx, float my, int fbW, int fbH, float timeSec);

    // IRenderObserver
    void onEvent(const std::string& event, const std::string& payload) override;

    std::unique_ptr<vkx::VulkanContext> ctx_;
    std::unique_ptr<Renderer>           renderer_;
    std::unique_ptr<ParticleSystem>     ps_;
    CommandProcessor                    commands_;

    bool running_ = false;
    float lastTime_ = 0.0f;
    float accTime_ = 0.0f;
};

} // namespace app
