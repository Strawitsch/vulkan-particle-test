#pragma once
#include "../Commands/Command.h"
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

class InputHandler {
    GLFWwindow* window_;
    CommandQueue& queue_;
    glm::vec3 cursor_{0};

public:
    InputHandler(GLFWwindow* w, CommandQueue& q);
    void poll();
    glm::vec3 cursor() const;
};