#pragma once
#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>
#include <vector>

class SwapChain {
    VkDevice device_;
    VkSurfaceKHR surface_;
    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
    std::vector<VkImage> images_;
    VkFormat format_;
    VkExtent2D extent_;

public:
    SwapChain(VkDevice device, GLFWwindow* window);
    VkSwapchainKHR swapchain() const;
    const std::vector<VkImage>& images() const;
    VkFormat format() const;
    VkExtent2D extent() const;
    ~SwapChain();
};