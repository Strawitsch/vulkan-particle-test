#include "Renderer.h"
#include <stdexcept>
#include <array>

Renderer::Renderer(GLFWwindow* w) : window_(w) {
    auto& dev = VulkanDevice::instance();
    device_ = dev.device();
    gfxQueue_ = dev.gfxQueue();
    cmpQueue_ = dev.cmpQueue();

    swapchain_ = std::make_unique<SwapChain>(device_, window_);
    createRenderPass();
    createFramebuffers();
    createDescriptors();
    createBuffers(1024);
    createPipelines();
    createSyncObjects();

    VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    poolInfo.queueFamilyIndex = dev.gfxFamily();
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    vkCreateCommandPool(device_, &poolInfo, nullptr, &cmdPool_);

    cmdBuffers_.resize(1);
    VkCommandBufferAllocateInfo allocInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    allocInfo.commandPool = cmdPool_;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = 1;
    vkAllocateCommandBuffers(device_, &allocInfo, cmdBuffers_.data());
}

void Renderer::createRenderPass() {
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = swapchain_->format();
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0;
    colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorAttachmentRef;

    VkRenderPassCreateInfo renderPassInfo{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &colorAttachment;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;

    vkCreateRenderPass(device_, &renderPassInfo, nullptr, &renderPass_);
}

void Renderer::createFramebuffers() {
    framebuffers_.resize(swapchain_->images().size());
    for (size_t i = 0; i < swapchain_->images().size(); i++) {
        VkImageView imageView;
        VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        viewInfo.image = swapchain_->images()[i];
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = swapchain_->format();
        viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        viewInfo.subresourceRange.levelCount = 1;
        viewInfo.subresourceRange.layerCount = 1;
        vkCreateImageView(device_, &viewInfo, nullptr, &imageView);

        VkFramebufferCreateInfo fbInfo{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        fbInfo.renderPass = renderPass_;
        fbInfo.attachmentCount = 1;
        fbInfo.pAttachments = &imageView;
        fbInfo.width = swapchain_->extent().width;
        fbInfo.height = swapchain_->extent().height;
        fbInfo.layers = 1;

        vkCreateFramebuffer(device_, &fbInfo, nullptr, &framebuffers_[i]);
    }
}

void Renderer::createDescriptors() {
    VkDescriptorSetLayoutBinding ssboBinding{};
    ssboBinding.binding = 0;
    ssboBinding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    ssboBinding.descriptorCount = 1;
    ssboBinding.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT;

    VkDescriptorSetLayoutBinding uboBinding{};
    uboBinding.binding = 1;
    uboBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    uboBinding.descriptorCount = 1;
    uboBinding.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    std::array<VkDescriptorSetLayoutBinding, 2> bindings = {ssboBinding, uboBinding};
    VkDescriptorSetLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
    layoutInfo.pBindings = bindings.data();

    vkCreateDescriptorSetLayout(device_, &layoutInfo, nullptr, &dsLayout_);

    VkDescriptorPoolSize poolSize{};
    poolSize.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    poolSize.descriptorCount = 10;

    VkDescriptorPoolSize poolSize2{};
    poolSize2.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    poolSize2.descriptorCount = 10;

    std::array<VkDescriptorPoolSize, 2> poolSizes = {poolSize, poolSize2};
    VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    poolInfo.maxSets = 10;
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();

    vkCreateDescriptorPool(device_, &poolInfo, nullptr, &dsPool_);

    VkDescriptorSetAllocateInfo allocInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    allocInfo.descriptorPool = dsPool_;
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts = &dsLayout_;

    dsSets_.resize(1);
    vkAllocateDescriptorSets(device_, &allocInfo, dsSets_.data());
}

void Renderer::createBuffers(uint32_t capacity) {
    if (ssbo_) {
        vkDestroyBuffer(device_, ssbo_, nullptr);
        vkFreeMemory(device_, ssboMem_, nullptr);
    }

    capacity_ = capacity;
    VkDeviceSize bufferSize = sizeof(Particle) * capacity;

    VkBufferCreateInfo bufferInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bufferInfo.size = bufferSize;
    bufferInfo.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    vkCreateBuffer(device_, &bufferInfo, nullptr, &ssbo_);

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(device_, ssbo_, &memRequirements);

    VkMemoryAllocateInfo allocInfo{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = 0;

    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(VulkanDevice::instance().gpu(), &memProperties);
    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
        if ((memRequirements.memoryTypeBits & (1 << i)) &&
            (memProperties.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) {
            allocInfo.memoryTypeIndex = i;
            break;
        }
    }

    vkAllocateMemory(device_, &allocInfo, nullptr, &ssboMem_);
    vkBindBufferMemory(device_, ssbo_, ssboMem_, 0);

    if (!ubo_) {
        VkBufferCreateInfo uboInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        uboInfo.size = sizeof(glm::vec4) * 2;
        uboInfo.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
        uboInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

        vkCreateBuffer(device_, &uboInfo, nullptr, &ubo_);

        VkMemoryRequirements uboMemReq;
        vkGetBufferMemoryRequirements(device_, ubo_, &uboMemReq);

        VkMemoryAllocateInfo uboAllocInfo{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        uboAllocInfo.allocationSize = uboMemReq.size;
        for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
            if ((uboMemReq.memoryTypeBits & (1 << i)) &&
                (memProperties.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) {
                uboAllocInfo.memoryTypeIndex = i;
                break;
            }
        }

        vkAllocateMemory(device_, &uboAllocInfo, nullptr, &uboMem_);
        vkBindBufferMemory(device_, ubo_, uboMem_, 0);
    }

    VkDescriptorBufferInfo ssboBufferInfo{};
    ssboBufferInfo.buffer = ssbo_;
    ssboBufferInfo.offset = 0;
    ssboBufferInfo.range = bufferSize;

    VkDescriptorBufferInfo uboBufferInfo{};
    uboBufferInfo.buffer = ubo_;
    uboBufferInfo.offset = 0;
    uboBufferInfo.range = sizeof(glm::vec4) * 2;

    std::array<VkWriteDescriptorSet, 2> descriptorWrites{};

    descriptorWrites[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrites[0].dstSet = dsSets_[0];
    descriptorWrites[0].dstBinding = 0;
    descriptorWrites[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    descriptorWrites[0].descriptorCount = 1;
    descriptorWrites[0].pBufferInfo = &ssboBufferInfo;

    descriptorWrites[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrites[1].dstSet = dsSets_[0];
    descriptorWrites[1].dstBinding = 1;
    descriptorWrites[1].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    descriptorWrites[1].descriptorCount = 1;
    descriptorWrites[1].pBufferInfo = &uboBufferInfo;

    vkUpdateDescriptorSets(device_, static_cast<uint32_t>(descriptorWrites.size()), descriptorWrites.data(), 0, nullptr);
}

void Renderer::createPipelines() {
    VkPushConstantRange pushConstantRange{};
    pushConstantRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    pushConstantRange.offset = 0;
    pushConstantRange.size = sizeof(glm::vec4);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &dsLayout_;

    vkCreatePipelineLayout(device_, &pipelineLayoutInfo, nullptr, &gfxLayout_);
    vkCreatePipelineLayout(device_, &pipelineLayoutInfo, nullptr, &cmpLayout_);

    gfxPipe_ = PipelineBuilder(device_)
        .addStage(VK_SHADER_STAGE_VERTEX_BIT, "shaders/particle.vert.spv")
        .addStage(VK_SHADER_STAGE_FRAGMENT_BIT, "shaders/particle.frag.spv")
        .layout(gfxLayout_)
        .buildGraphics(renderPass_);

    cmpPipe_ = PipelineBuilder(device_)
        .addStage(VK_SHADER_STAGE_COMPUTE_BIT, "shaders/particle.comp.spv")
        .layout(cmpLayout_)
        .buildCompute();
}

void Renderer::createSyncObjects() {
    VkSemaphoreCreateInfo semaphoreInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    vkCreateSemaphore(device_, &semaphoreInfo, nullptr, &imageAvailable_);
    vkCreateSemaphore(device_, &semaphoreInfo, nullptr, &renderFinished_);
    vkCreateFence(device_, &fenceInfo, nullptr, &inFlight_);
}

void Renderer::ensureCapacity(uint32_t n) {
    if (n > capacity_) createBuffers(n);
}

void Renderer::updateUBO(const glm::vec3& cursor, float dt, uint32_t count) {
    struct UBO {
        glm::vec3 cursorPos;
        float dt;
        uint32_t count;
        float attraction;
        glm::vec2 pad;
    } uboData{cursor, dt, count, 5.0f};

    void* data;
    vkMapMemory(device_, uboMem_, 0, sizeof(uboData), 0, &data);
    memcpy(data, &uboData, sizeof(uboData));
    vkUnmapMemory(device_, uboMem_);
}

void Renderer::uploadParticles(const std::vector<Particle*>& alive) {
    if (alive.empty()) return;

    void* data;
    vkMapMemory(device_, ssboMem_, 0, alive.size() * sizeof(Particle), 0, &data);
    memcpy(data, alive.data(), alive.size() * sizeof(Particle));
    vkUnmapMemory(device_, ssboMem_);
}

void Renderer::draw(uint32_t count) {
    vkWaitForFences(device_, 1, &inFlight_, VK_TRUE, UINT64_MAX);
    vkResetFences(device_, 1, &inFlight_);

    uint32_t imageIndex;
    vkAcquireNextImageKHR(device_, swapchain_->swapchain(), UINT64_MAX, imageAvailable_, VK_NULL_HANDLE, &imageIndex);

    vkResetCommandBuffer(cmdBuffers_[0], 0);

    VkCommandBufferBeginInfo beginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    vkBeginCommandBuffer(cmdBuffers_[0], &beginInfo);

    VkComputePipelineStageInfo computeStage{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_STAGE_INFO};
    vkCmdBindPipeline(cmdBuffers_[0], VK_PIPELINE_BIND_POINT_COMPUTE, cmpPipe_);
    vkCmdBindDescriptorSets(cmdBuffers_[0], VK_PIPELINE_BIND_POINT_COMPUTE, cmpLayout_, 0, 1, &dsSets_[0], 0, nullptr);
    vkCmdDispatch(cmdBuffers_[0], (count + 63) / 64, 1, 1);

    VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT;
    vkCmdPipelineBarrier(cmdBuffers_[0], VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, 0, 1, &barrier, 0, nullptr, 0, nullptr);

    VkRenderPassBeginInfo renderPassInfo{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    renderPassInfo.renderPass = renderPass_;
    renderPassInfo.framebuffer = framebuffers_[imageIndex];
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = swapchain_->extent();

    VkClearValue clearColor = {{{0.0f, 0.0f, 0.0f, 1.0f}}};
    renderPassInfo.clearValueCount = 1;
    renderPassInfo.pClearValues = &clearColor;

    vkCmdBeginRenderPass(cmdBuffers_[0], &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(cmdBuffers_[0], VK_PIPELINE_BIND_POINT_GRAPHICS, gfxPipe_);
    vkCmdBindDescriptorSets(cmdBuffers_[0], VK_PIPELINE_BIND_POINT_GRAPHICS, gfxLayout_, 0, 1, &dsSets_[0], 0, nullptr);

    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(swapchain_->extent().width);
    viewport.height = static_cast<float>(swapchain_->extent().height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(cmdBuffers_[0], 0, 1, &viewport);

    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = swapchain_->extent();
    vkCmdSetScissor(cmdBuffers_[0], 0, 1, &scissor);

    vkCmdDraw(cmdBuffers_[0], count, 1, 0, 0);
    vkCmdEndRenderPass(cmdBuffers_[0]);

    vkEndCommandBuffer(cmdBuffers_[0]);

    VkSubmitInfo submitInfo{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    VkSemaphore waitSemaphores[] = {imageAvailable_};
    VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.pWaitDstStageMask = waitStages;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = cmdBuffers_.data();

    VkSemaphore signalSemaphores[] = {renderFinished_};
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    vkQueueSubmit(gfxQueue_, 1, &submitInfo, inFlight_);

    VkPresentInfoKHR presentInfo{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;

    VkSwapchainKHR swapChains[] = {swapchain_->swapchain()};
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = swapChains;
    presentInfo.pImageIndices = &imageIndex;

    vkQueuePresentKHR(gfxQueue_, &presentInfo);
}

Renderer::~Renderer() {
    vkDestroySemaphore(device_, imageAvailable_, nullptr);
    vkDestroySemaphore(device_, renderFinished_, nullptr);
    vkDestroyFence(device_, inFlight_, nullptr);
    vkDestroyCommandPool(device_, cmdPool_, nullptr);
    vkDestroyPipeline(device_, gfxPipe_, nullptr);
    vkDestroyPipeline(device_, cmpPipe_, nullptr);
    vkDestroyPipelineLayout(device_, gfxLayout_, nullptr);
    vkDestroyPipelineLayout(device_, cmpLayout_, nullptr);
    vkDestroyDescriptorSetLayout(device_, dsLayout_, nullptr);
    vkDestroyDescriptorPool(device_, dsPool_, nullptr);
    vkDestroyBuffer(device_, ssbo_, nullptr);
    vkFreeMemory(device_, ssboMem_, nullptr);
    vkDestroyBuffer(device_, ubo_, nullptr);
    vkFreeMemory(device_, uboMem_, nullptr);
    for (auto fb : framebuffers_) vkDestroyFramebuffer(device_, fb, nullptr);
    vkDestroyRenderPass(device_, renderPass_, nullptr);
}