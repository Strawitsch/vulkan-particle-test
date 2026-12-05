#include "Pipeline.h"
#include <fstream>
#include <stdexcept>

PipelineBuilder::PipelineBuilder(VkDevice d) : device_(d) {}

std::vector<char> PipelineBuilder::loadSpv(const char* path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    std::vector<char> out(f.tellg());
    f.seekg(0);
    f.read(out.data(), out.size());
    return out;
}

VkShaderModule PipelineBuilder::makeModule(const std::vector<char>& code) {
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    ci.codeSize = code.size();
    ci.pCode = reinterpret_cast<const uint32_t*>(code.data());
    VkShaderModule m;
    vkCreateShaderModule(device_, &ci, nullptr, &m);
    return m;
}

PipelineBuilder& PipelineBuilder::addStage(VkShaderStageFlagBits stage, const char* spv) {
    auto code = loadSpv(spv);
    auto mod = makeModule(code);
    stages_.push_back({VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, stage, mod, "main", nullptr});
    return *this;
}

PipelineBuilder& PipelineBuilder::layout(VkPipelineLayout l) {
    layout_ = l;
    return *this;
}

VkPipeline PipelineBuilder::buildGraphics(VkRenderPass rp) {
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState att{};
    att.blendEnable = VK_TRUE;
    att.srcColorBlendFactor = VK_BLEND_SRC_ALPHA;
    att.dstColorBlendFactor = VK_BLEND_ONE_MINUS_SRC_ALPHA;
    att.colorWriteMask = 0xF;
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount = 1;
    cb.pAttachments = &att;
    VkDynamicState dyn[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    ds.dynamicStateCount = 2;
    ds.pDynamicStates = dyn;

    VkGraphicsPipelineCreateInfo pci{VK_STRUCTURE_TYPE_PIPELINE_CREATE_INFO};
    pci.stageCount = stages_.size();
    pci.pStages = stages_.data();
    pci.pVertexInputState = &vi;
    pci.pInputAssemblyState = &ia;
    pci.pViewportState = &vp;
    pci.pRasterizationState = &rs;
    pci.pMultisampleState = &ms;
    pci.pColorBlendState = &cb;
    pci.pDynamicState = &ds;
    pci.layout = layout_;
    pci.renderPass = rp;

    VkPipeline p;
    vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pci, nullptr, &p);
    return p;
}

VkPipeline PipelineBuilder::buildCompute() {
    VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    ci.stage = stages_[0];
    ci.layout = layout_;
    VkPipeline p;
    vkCreateComputePipelines(device_, VK_NULL_HANDLE, 1, &ci, nullptr, &p);
    return p;
}