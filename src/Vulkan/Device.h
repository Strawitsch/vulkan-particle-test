#pragma once
#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>

class VulkanDevice {
    VkInstance instance_ = VK_NULL_HANDLE;
    VkPhysicalDevice gpu_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;
    VkQueue gfxQueue_ = VK_NULL_HANDLE;
    VkQueue cmpQueue_ = VK_NULL_HANDLE;
    uint32_t gfxFamily_ = 0;
    uint32_t cmpFamily_ = 0;
    bool initialized_ = false;

    VulkanDevice() = default;

public:
    static VulkanDevice& instance();
    void init();
    VkDevice device() const;
    VkQueue gfxQueue() const;
    VkQueue cmpQueue() const;
    uint32_t gfxFamily() const;
    uint32_t cmpFamily() const;
    ~VulkanDevice();
};