#pragma once
#include "Device.h"
#include "SwapChain.h"
#include "Pipeline.h"
#include "../Particles/Particle.h"
#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <vector>
#include <memory>

class Renderer {
    VkDevice device_;
    VkQueue gfxQueue_;
    VkQueue cmpQueue_;
    std::unique_ptr<SwapChain> swapchain_;
    VkRenderPass renderPass_ = VK_NULL_HANDLE;
    std::vector<VkFramebuffer> framebuffers_;
    VkPipeline gfxPipe_ = VK_NULL_HANDLE;
    VkPipeline cmpPipe_ = VK_NULL_HANDLE;
    VkPipelineLayout gfxLayout_ = VK_NULL_HANDLE;
    VkPipelineLayout cmpLayout_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout dsLayout_ = VK_NULL_HANDLE;
    VkDescriptorPool dsPool_ = VK_NULL_HANDLE;
    std::vector<VkDescriptorSet> dsSets_;
    VkBuffer ssbo_ = VK_NULL_HANDLE;
    VkDeviceMemory ssboMem_ = VK_NULL_HANDLE;
    VkBuffer ubo_ = VK_NULL_HANDLE;
    VkDeviceMemory uboMem_ = VK_NULL_HANDLE;
    uint32_t capacity_ = 0;
    GLFWwindow* window_;
    VkCommandPool cmdPool_ = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> cmdBuffers_;
    VkSemaphore imageAvailable_ = VK_NULL_HANDLE;
    VkSemaphore renderFinished_ = VK_NULL_HANDLE;
    VkFence inFlight_ = VK_NULL_HANDLE;
    uint32_t currentFrame_ = 0;

public:
    Renderer(GLFWwindow* w);
    void ensureCapacity(uint32_t n);
    void updateUBO(const glm::vec3& cursor, float dt, uint32_t count);
    void uploadParticles(const std::vector<Particle*>& alive);
    void draw(uint32_t count);
    ~Renderer();

private:
    void createRenderPass();
    void createFramebuffers();
    void createDescriptors();
    void createBuffers(uint32_t capacity);
    void createPipelines();
    void createSyncObjects();
};