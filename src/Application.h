#pragma once
#include "Vulkan/Renderer.h"
#include "Particles/ParticleSystemManager.h"
#include "Input/InputHandler.h"
#include "Commands/Command.h"
#include "Threading/TaskScheduler.h"
#include <GLFW/glfw3.h>
#include <atomic>
#include <thread>
#include <memory>

enum class AppState { Running, Paused, Exiting };

class Application {
    GLFWwindow* window_ = nullptr;
    CommandQueue cmdQueue_;
    TaskScheduler scheduler_{2};
    std::unique_ptr<Renderer> renderer_;
    std::unique_ptr<ParticleSystemManager> particles_;
    std::unique_ptr<InputHandler> input_;
    std::atomic<AppState> state_{AppState::Running};
    std::thread logicThread_;

public:
    int run();
    ~Application();
};