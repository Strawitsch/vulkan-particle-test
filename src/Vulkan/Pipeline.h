#pragma once
#include "Device.h"
#include <vulkan/vulkan.h>
#include <vector>

class PipelineBuilder {
    VkDevice device_;
    std::vector<VkPipelineShaderStageCreateInfo> stages_;
    VkPipelineLayout layout_ = VK_NULL_HANDLE;

public:
    explicit PipelineBuilder(VkDevice d);
    static std::vector<char> loadSpv(const char* path);
    VkShaderModule makeModule(const std::vector<char>& code);
    PipelineBuilder& addStage(VkShaderStageFlagBits stage, const char* spv);
    PipelineBuilder& layout(VkPipelineLayout l);
    VkPipeline buildGraphics(VkRenderPass rp);
    VkPipeline buildCompute();
};