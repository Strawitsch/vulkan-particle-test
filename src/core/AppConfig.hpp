#pragma once

// =====================================================================
// Паттерны SINGLETON + BUILDER
// AppConfig — глобальная конфигурация приложения, собираемая "строителем".
// Позволяет гибко настраивать количество/поведение частиц, окно и рендер.
// =====================================================================

#include <string>
#include <vector>
#include "Singleton.hpp"

namespace core {

struct ParticleConfig {
    int    initialCount   = 500;     // стартовое число частиц
    int    maxCount       = 200000;  // верхний предел буфера
    float  baseSize       = 6.0f;    // базовый размер точки (px)
    float  attraction     = 4.0f;    // сила притяжения к курсору
    float  damping        = 0.92f;   // затухание скорости
    float  spread         = 120.0f;  // радиус "облака" вокруг курсора
    bool   additiveBlend  = true;    // аддитивное смешивание (свечение)
};

struct WindowConfig {
    int         width   = 1280;
    int         height  = 720;
    std::string title   = "Vulkan Particles — Pattern Showcase";
};

struct RenderConfig {
    bool   vsync        = false;
    float  backgroundColor[3] = {0.02f, 0.02f, 0.05f};
    int    msaaSamples  = 1;
};

class AppConfig : public Singleton<AppConfig> {
    friend class Singleton<AppConfig>;
public:
    // ---- Паттерн BUILDER: цепочка fluent-методов ----
    class Builder;
    static Builder builder();

    const ParticleConfig& particles() const { return particles_; }
    const WindowConfig&   window()   const { return window_; }
    const RenderConfig&   render()   const { return render_; }

    // Изменяемые ссылки для runtime-настройки (Command может менять конфиг)
    ParticleConfig& mutableParticles() { return particles_; }
    WindowConfig&   mutableWindow()    { return window_; }
    RenderConfig&   mutableRender()    { return render_; }

private:
    AppConfig() = default;
    ParticleConfig particles_;
    WindowConfig   window_;
    RenderConfig   render_;
};

class AppConfig::Builder {
public:
    Builder& windowSize(int w, int h) { cfg_.window_.width = w; cfg_.window_.height = h; return *this; }
    Builder& title(const std::string& t) { cfg_.window_.title = t; return *this; }
    Builder& particleCount(int n) { cfg_.particles_.initialCount = n; return *this; }
    Builder& maxParticles(int n) { cfg_.particles_.maxCount = n; return *this; }
    Builder& attraction(float a) { cfg_.particles_.attraction = a; return *this; }
    Builder& damping(float d) { cfg_.particles_.damping = d; return *this; }
    Builder& spread(float s) { cfg_.particles_.spread = s; return *this; }
    Builder& vsync(bool v) { cfg_.render_.vsync = v; return *this; }
    AppConfig& build() { return cfg_; } // возвращает ссылку на синглтон
private:
    AppConfig& cfg_ = AppConfig::instance();
};

inline AppConfig::Builder AppConfig::builder() { return Builder(); }

} // namespace core
