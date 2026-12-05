#include "Renderer.hpp"
#include "../core/Logger.hpp"
#include "../core/AppConfig.hpp"
#include <cstring>
#include <cmath>

namespace app {

// UBO layout должен совпадать с шейдером: mat4 + vec4 + vec2 + vec2 = 96 байт
struct SceneUBO {
    float viewProj[16];
    float cursor[4];   // xyz + time
    float resolution[2];
    float params[2];   // x = pointSizeScale
};

static math::Mat4 buildViewProj(int w, int h, float timeSec) {
    using namespace math;
    float aspect = (float)w / (float)std::max(1, h);
    Mat4 proj = Mat4::perspective(45.0f * 3.14159265f / 180.0f, aspect, 0.1f, 2000.0f);
    // Инвертируем Y для Vulkan clip space
    proj.m[5] = -proj.m[5];
    float radius = 300.0f;
    Vec3 eye{ std::sin(timeSec * 0.1f) * radius, 160.0f, std::cos(timeSec * 0.1f) * radius };
    Mat4 view = Mat4::lookAt(eye, Vec3{0,0,0}, Vec3{0,1,0});
    return proj * view;
}

Renderer::~Renderer() {
    if (!ctx_ || !ctx_->device) return;
    VkDevice d = ctx_->device;
    auto destroyPipe = [&](PipelineBundle& b) {
        if (b.pipeline) vkDestroyPipeline(d, b.pipeline, nullptr);
        if (b.layout) vkDestroyPipelineLayout(d, b.layout, nullptr);
        if (b.descPool) vkDestroyDescriptorPool(d, b.descPool, nullptr);
        if (b.descLayout) vkDestroyDescriptorSetLayout(d, b.descLayout, nullptr);
    };
    destroyPipe(particlePipe_);
    destroyPipe(linePipe_);
    for (auto fb : framebuffers_) if (fb) vkDestroyFramebuffer(d, fb, nullptr);
}

Renderer::Builder Renderer::builder() { return Builder(); }

std::unique_ptr<Renderer> Renderer::Builder::build(vkx::VulkanContext* ctx) {
    auto r = std::make_unique<Renderer>();
    r->setClearColor(clear_[0], clear_[1], clear_[2]);
    r->setPointSizeScale(scale_);
    r->init(ctx);
    return r;
}

void Renderer::notify(const std::string& e, const std::string& p) {
    for (auto* o : observers_) o->onEvent(e, p);
}

void Renderer::waitIdle() {
    if (ctx_ && ctx_->device) vkDeviceWaitIdle(ctx_->device);
}

bool Renderer::createGraphicsPipeline(PipelineBundle& out, VkPrimitiveTopology topology,
                                      bool additiveBlend, const std::string& vertPath,
                                      const std::string& fragPath) {
    VkDevice d = ctx_->device;
    try {
        out.vert = vkx::Factory::createShaderModule(d, vkx::readFile(vertPath));
        out.frag = vkx::Factory::createShaderModule(d, vkx::readFile(fragPath));
    } catch (const std::exception& ex) {
        LOG_ERROR(std::string("Shader load failed: ") + ex.what());
        return false;
    }

    // Descriptor set layout: 1 uniform buffer
    VkDescriptorSetLayoutBinding uboBind{};
    uboBind.binding = 0;
    uboBind.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    uboBind.descriptorCount = 1;
    uboBind.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    VkDescriptorSetLayoutCreateInfo dslci{};
    dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dslci.bindingCount = 1;
    dslci.pBindings = &uboBind;
    vkx::checkVk(vkCreateDescriptorSetLayout(d, &dslci, nullptr, &out.descLayout), "desc layout");

    VkPipelineLayoutCreateInfo plci{};
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 1;
    plci.pSetLayouts = &out.descLayout;
    vkx::checkVk(vkCreatePipelineLayout(d, &plci, nullptr, &out.layout), "pipeline layout");

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = out.vert.handle();
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = out.frag.handle();
    stages[1].pName = "main";

    // Vertex input: pos(vec3) + color(vec4) + size(float)
    VkVertexInputBindingDescription binding{};
    binding.binding = 0;
    binding.stride = sizeof(app::ParticleSystem::GpuVertex);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    VkVertexInputAttributeDescription attrs[3]{};
    attrs[0] = {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(app::ParticleSystem::GpuVertex, x)};
    attrs[1] = {1, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(app::ParticleSystem::GpuVertex, r)};
    attrs[2] = {2, 0, VK_FORMAT_R32_SFLOAT, offsetof(app::ParticleSystem::GpuVertex, size)};

    VkPipelineVertexInputStateCreateInfo vi{};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vi.vertexBindingDescriptionCount = 1;
    vi.pVertexBindingDescriptions = &binding;
    vi.vertexAttributeDescriptionCount = 3;
    vi.pVertexAttributeDescriptions = attrs;

    VkPipelineInputAssemblyStateCreateInfo ia{};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    ia.topology = topology;

    VkPipelineViewportStateCreateInfo vp{};
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vp.viewportCount = 1;
    vp.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo rs{};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo ms{};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState blend{};
    blend.blendEnable = VK_TRUE;
    if (additiveBlend) {
        blend.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        blend.colorBlendOp = VK_BLEND_OP_ADD;
        blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    } else {
        blend.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blend.colorBlendOp = VK_BLEND_OP_ADD;
        blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    }
    blend.colorWriteMask = 0xF;

    VkPipelineColorBlendStateCreateInfo cb{};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    cb.attachmentCount = 1;
    cb.pAttachments = &blend;

    VkDynamicState dyn[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo ds{};
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    ds.dynamicStateCount = 2;
    ds.pDynamicStates = dyn;

    VkGraphicsPipelineCreateInfo gp{};
    gp.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gp.stageCount = 2;
    gp.pStages = stages;
    gp.pVertexInputState = &vi;
    gp.pInputAssemblyState = &ia;
    gp.pViewportState = &vp;
    gp.pRasterizationState = &rs;
    gp.pMultisampleState = &ms;
    gp.pColorBlendState = &cb;
    gp.pDynamicState = &ds;
    gp.layout = out.layout;
    gp.renderPass = ctx_->renderPass;
    gp.subpass = 0;

    vkx::checkVk(vkCreateGraphicsPipelines(d, VK_NULL_HANDLE, 1, &gp, nullptr, &out.pipeline),
                 "vkCreateGraphicsPipelines");

    // Descriptor pool + per-image sets + UBOs
    VkDescriptorPoolSize psizes{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                                (uint32_t)ctx_->swapchainImageCount};
    VkDescriptorPoolCreateInfo dpci{};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = (uint32_t)ctx_->swapchainImageCount;
    dpci.poolSizeCount = 1;
    dpci.pPoolSizes = &psizes;
    vkx::checkVk(vkCreateDescriptorPool(d, &dpci, nullptr, &out.descPool), "desc pool");

    size_t n = ctx_->swapchainImageCount;
    out.perImageSets.resize(n);
    out.ubos.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        out.ubos.push_back(vkx::Factory::createBuffer(
            ctx_->allocator, sizeof(SceneUBO), VMA_MEMORY_USAGE_CPU_TO_GPU,
            VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true));

        VkDescriptorSetAllocateInfo dsai{};
        dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsai.descriptorPool = out.descPool;
        dsai.descriptorSetCount = 1;
        dsai.pSetLayouts = &out.descLayout;
        vkx::checkVk(vkAllocateDescriptorSets(d, &dsai, &out.perImageSets[i]), "alloc desc");

        VkDescriptorBufferInfo dbi{};
        dbi.buffer = out.ubos[i].handle();
        dbi.offset = 0;
        dbi.range = VK_WHOLE_SIZE;
        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = out.perImageSets[i];
        write.dstBinding = 0;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        write.pBufferInfo = &dbi;
        vkUpdateDescriptorSets(d, 1, &write, 0, nullptr);
    }
    return true;
}

void Renderer::init(vkx::VulkanContext* ctx) {
    ctx_ = ctx;
    particlePipe_ = {};
    linePipe_ = {};
    createGraphicsPipeline(particlePipe_, VK_PRIMITIVE_TOPOLOGY_POINT_LIST, true,
                           "shaders/particle.vert.spv", "shaders/particle.frag.spv");
    createGraphicsPipeline(linePipe_, VK_PRIMITIVE_TOPOLOGY_LINE_LIST, false,
                           "shaders/mesh.vert.spv", "shaders/mesh.frag.spv");
    createFramebuffers();
    recordCommandBuffers();
}

void Renderer::createFramebuffers() {
    VkDevice d = ctx_->device;
    for (auto fb : framebuffers_) if (fb) vkDestroyFramebuffer(d, fb, nullptr);
    framebuffers_.resize(ctx_->swapchainViews.size());
    for (size_t i = 0; i < ctx_->swapchainViews.size(); ++i) {
        VkImageView views[1] = { ctx_->swapchainViews[i] };
        VkFramebufferCreateInfo fci{};
        fci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fci.renderPass = ctx_->renderPass;
        fci.attachmentCount = 1;
        fci.pAttachments = views;
        fci.width = ctx_->swapchainExtent.width;
        fci.height = ctx_->swapchainExtent.height;
        fci.layers = 1;
        vkx::checkVk(vkCreateFramebuffer(d, &fci, nullptr, &framebuffers_[i]), "framebuffer");
    }
}

static void uploadGrid(Renderer* /*self*/, vkx::VulkanContext* ctx, vkx::Buffer& buf, size_t& count) {
    // Сетка XZ в плоскости y=0 + оси координат (паттерн COMPOSITE из простых линий)
    struct LineVert { float x,y,z, r,g,b,a; };
    std::vector<LineVert> verts;
    const float half = 200.0f;
    const float step = 25.0f;
    for (float t = -half; t <= half + 0.01f; t += step) {
        verts.push_back({-half, 0, t, 0.25f,0.25f,0.35f,1});
        verts.push_back({ half, 0, t, 0.25f,0.25f,0.35f,1});
        verts.push_back({t, 0, -half, 0.25f,0.25f,0.35f,1});
        verts.push_back({t, 0,  half, 0.25f,0.25f,0.35f,1});
    }
    // Оси
    verts.push_back({0,0,0, 1,0.2f,0.2f,1}); verts.push_back({half,0,0, 1,0.2f,0.2f,1}); // X red
    verts.push_back({0,0,0, 0.2f,1,0.2f,1}); verts.push_back({0,half*0.5f,0, 0.2f,1,0.2f,1}); // Y green
    verts.push_back({0,0,0, 0.2f,0.4f,1,1}); verts.push_back({0,0,half, 0.2f,0.4f,1,1}); // Z blue

    count = verts.size();
    buf.destroy();
    buf = vkx::Factory::createBuffer(ctx->allocator, sizeof(LineVert) * count,
                                     VMA_MEMORY_USAGE_CPU_TO_GPU,
                                     VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true);
    std::memcpy(buf.mapped(), verts.data(), sizeof(LineVert) * count);
}

void Renderer::recordCommandBuffers() {
    VkDevice d = ctx_->device;
    cmdBuffers_.resize(framebuffers_.size());
    VkCommandBufferAllocateInfo alloc{};
    alloc.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    alloc.commandPool = ctx_->commandPool;
    alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    alloc.commandBufferCount = (uint32_t)cmdBuffers_.size();
    vkx::checkVk(vkAllocateCommandBuffers(d, &alloc, cmdBuffers_.data()), "alloc cmdbuf");

    uploadGrid(this, ctx_, gridVertexBuffer_, gridVertexCount_);

    for (size_t i = 0; i < cmdBuffers_.size(); ++i) {
        VkCommandBufferBeginInfo bi{};
        bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        vkBeginCommandBuffer(cmdBuffers_[i], &bi);

        VkClearValue clear{};
        clear.color.float32[0] = clear_[0];
        clear.color.float32[1] = clear_[1];
        clear.color.float32[2] = clear_[2];
        clear.color.float32[3] = 1.0f;

        VkRenderPassBeginInfo rp{};
        rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rp.renderPass = ctx_->renderPass;
        rp.framebuffer = framebuffers_[i];
        rp.renderArea.extent = ctx_->swapchainExtent;
        rp.clearValueCount = 1;
        rp.pClearValues = &clear;
        vkCmdBeginRenderPass(cmdBuffers_[i], &rp, VK_SUBPASS_CONTENTS_INLINE);

        VkViewport vp{0, 0, (float)ctx_->swapchainExtent.width,
                      (float)ctx_->swapchainExtent.height, 0.0f, 1.0f};
        VkRect2D sc{{0,0}, ctx_->swapchainExtent};
        vkCmdSetViewport(cmdBuffers_[i], 0, 1, &vp);
        vkCmdSetScissor(cmdBuffers_[i], 0, 1, &sc);

        // Линии (сетка) — сначала без аддитивного блендинга
        if (linePipe_.pipeline && gridVertexCount_ > 0) {
            vkCmdBindPipeline(cmdBuffers_[i], VK_PIPELINE_BIND_POINT_GRAPHICS, linePipe_.pipeline);
            vkCmdBindDescriptorSets(cmdBuffers_[i], VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    linePipe_.layout, 0, 1, &linePipe_.perImageSets[i], 0, nullptr);
            VkDeviceSize off = 0;
            vkCmdBindVertexBuffers(cmdBuffers_[i], 0, 1, &gridVertexBuffer_.handle(), &off);
            vkCmdDraw(cmdBuffers_[i], (uint32_t)gridVertexCount_, 1, 0, 0);
        }

        // Частицы
        if (particlePipe_.pipeline) {
            vkCmdBindPipeline(cmdBuffers_[i], VK_PIPELINE_BIND_POINT_GRAPHICS, particlePipe_.pipeline);
            vkCmdBindDescriptorSets(cmdBuffers_[i], VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    particlePipe_.layout, 0, 1, &particlePipe_.perImageSets[i], 0, nullptr);
        }

        vkCmdEndRenderPass(cmdBuffers_[i]);
        vkEndCommandBuffer(cmdBuffers_[i]);
    }
}

void Renderer::draw(app::ParticleSystem& ps, float timeSec) {
    VkDevice d = ctx_->device;
    vkWaitForFences(d, 1, &ctx_->inFlightFences[currentImage_], VK_TRUE, UINT64_MAX);

    uint32_t imageIndex;
    VkResult r = vkAcquireNextImageKHR(d, ctx_->swapchain, UINT64_MAX,
                                       ctx_->imageAvailableSemaphores[currentImage_],
                                       VK_NULL_HANDLE, &imageIndex);
    if (r == VK_ERROR_OUT_OF_DATE_KHR) { notify("swapchain_outdated"); return; }

    vkResetFences(d, 1, &ctx_->inFlightFences[currentImage_]);

    // Обновить UBO (viewProj, курсор, scale) и вершинный буфер частиц
    math::Mat4 vp = buildViewProj(ctx_->swapchainExtent.width, ctx_->swapchainExtent.height, timeSec);
    Vec3 cur = ps.cursor();

    auto fillUbo = [&](PipelineBundle& b) {
        if (b.ubos.empty()) return;
        SceneUBO u{};
        std::memcpy(u.viewProj, vp.m, sizeof(vp.m));
        u.cursor[0]=cur.x; u.cursor[1]=cur.y; u.cursor[2]=cur.z; u.cursor[3]=timeSec;
        u.resolution[0]=(float)ctx_->swapchainExtent.width;
        u.resolution[1]=(float)ctx_->swapchainExtent.height;
        u.params[0]=pointSizeScale_; u.params[1]=0;
        if (b.ubos[imageIndex % b.ubos.size()].mapped())
            std::memcpy(b.ubos[imageIndex % b.ubos.size()].mapped(), &u, sizeof(u));
    };
    fillUbo(particlePipe_);
    fillUbo(linePipe_);

    // Запись динамической части команд (vertex buffer частиц может меняться по размеру)
    VkCommandBuffer cmd = cmdBuffers_[imageIndex];
    // Перезапишем весь комманд-буфер на лету (просто и корректно)
    vkResetCommandBuffer(cmd, 0);
    VkCommandBufferBeginInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    vkBeginCommandBuffer(cmd, &bi);
    VkClearValue clear{};
    clear.color.float32[0]=clear_[0]; clear.color.float32[1]=clear_[1];
    clear.color.float32[2]=clear_[2]; clear.color.float32[3]=1;
    VkRenderPassBeginInfo rp{};
    rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rp.renderPass = ctx_->renderPass;
    rp.framebuffer = framebuffers_[imageIndex];
    rp.renderArea.extent = ctx_->swapchainExtent;
    rp.clearValueCount = 1; rp.pClearValues = &clear;
    vkCmdBeginRenderPass(cmd, &rp, VK_SUBPASS_CONTENTS_INLINE);
    VkViewport vpi{0,0,(float)ctx_->swapchainExtent.width,(float)ctx_->swapchainExtent.height,0,1};
    VkRect2D sci{{0,0}, ctx_->swapchainExtent};
    vkCmdSetViewport(cmd,0,1,&vpi); vkCmdSetScissor(cmd,0,1,&sci);

    if (linePipe_.pipeline && gridVertexCount_ > 0) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, linePipe_.pipeline);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, linePipe_.layout,
                                0, 1, &linePipe_.perImageSets[imageIndex], 0, nullptr);
        VkDeviceSize off=0;
        vkCmdBindVertexBuffers(cmd, 0, 1, &gridVertexBuffer_.handle(), &off);
        vkCmdDraw(cmd, (uint32_t)gridVertexCount_, 1, 0, 0);
    }

    size_t vc = ps.gpuVertexCount();
    if (particlePipe_.pipeline && vc > 0) {
        // Буфер частиц: пересоздаём при нехватке места
        static vkx::Buffer particleVB;
        static size_t capacity = 0;
        if (capacity < vc) {
            particleVB.destroy();
            capacity = std::max<size_t>(vc, 4096);
            particleVB = vkx::Factory::createBuffer(ctx_->allocator,
                sizeof(app::ParticleSystem::GpuVertex) * capacity,
                VMA_MEMORY_USAGE_CPU_TO_GPU, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true);
        }
        std::memcpy(particleVB.mapped(), ps.gpuVertices().data(),
                    sizeof(app::ParticleSystem::GpuVertex) * vc);

        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, particlePipe_.pipeline);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, particlePipe_.layout,
                                0, 1, &particlePipe_.perImageSets[imageIndex], 0, nullptr);
        VkDeviceSize off=0;
        vkCmdBindVertexBuffers(cmd, 0, 1, &particleVB.handle(), &off);
        vkCmdDraw(cmd, (uint32_t)vc, 1, 0, 0);
    }
    vkCmdEndRenderPass(cmd);
    vkEndCommandBuffer(cmd);

    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    VkSemaphore waitSem = ctx_->imageAvailableSemaphores[currentImage_];
    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &waitSem;
    submit.pWaitDstStageMask = &waitStage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &cmd;
    VkSemaphore signalSem = ctx_->renderFinishedSemaphores[currentImage_];
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &signalSem;

    vkQueueSubmit(ctx_->graphicsQueue, 1, &submit, ctx_->inFlightFences[currentImage_]);

    VkPresentInfoKHR present{};
    present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &signalSem;
    present.swapchainCount = 1;
    present.pSwapchains = &ctx_->swapchain;
    present.pImageIndices = &imageIndex;
    VkResult pr = vkQueuePresentKHR(ctx_->presentQueue, &present);
    if (pr == VK_ERROR_OUT_OF_DATE_KHR || pr == VK_SUBOPTIMAL_KHR) notify("swapchain_outdated");

    currentImage_ = (currentImage_ + 1) % ctx_->inFlightFences.size();
}

} // namespace app
