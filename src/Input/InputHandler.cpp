#include "InputHandler.h"

InputHandler::InputHandler(GLFWwindow* w, CommandQueue& q) : window_(w), queue_(q) {
    glfwSetWindowUserPointer(w, this);
    glfwSetCursorPosCallback(w, [](GLFWwindow* w, double x, double y) {
        auto* self = static_cast<InputHandler*>(glfwGetWindowUserPointer(w));
        int W, H;
        glfwGetWindowSize(w, &W, &H);
        self->cursor_ = {float(x / W) * 4.f - 2.f, -(float(y / H) * 4.f - 2.f), 0.f};
        self->queue_.push(SetCursorCmd{self->cursor_.x, self->cursor_.y, self->cursor_.z});
    });
    glfwSetKeyCallback(w, [](GLFWwindow* w, int key, int, int action, int) {
        auto* self = static_cast<InputHandler*>(glfwGetWindowUserPointer(w));
        if (action != GLFW_PRESS) return;
        if (key == GLFW_KEY_EQUAL) self->queue_.push(AddParticlesCmd{100});
        if (key == GLFW_KEY_MINUS) self->queue_.push(RemoveParticlesCmd{100});
    });
}

void InputHandler::poll() {
    glfwPollEvents();
}

glm::vec3 InputHandler::cursor() const {
    return cursor_;
}