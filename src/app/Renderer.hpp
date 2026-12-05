#pragma once

// =====================================================================
// Паттерны: BUILDER (сборка графических конвейеров), FACADE (единый вход
// для рендера), OBSERVER (уведомления о событиях: resize, count changed).
// Renderer строит pipeline для частиц и для линий (сетка/гизмо) через Builder.
// =====================================================================

#include <vulkan/vulkan.h>
#include <memory>
#include <vector>
#include <functional>
#include <string>
#include "../core/VkTypes.hpp"
#include "../core/VulkanContext.hpp"
#include "../app/ParticleSystem.hpp"

namespace app {

// --- Паттерн OBSERVER ---
class IRenderObserver {
public:
    virtual ~IRenderObserver() = default;
    virtual void onEvent(const std::string& event, const std::string& payload) = 0;
};

class Renderer {
public:
    // BUILDER для создания Renderer
    class Builder;
    static Builder builder();

    ~Renderer();

    void init(vkx::VulkanContext* ctx);
    void createFramebuffers();
    void recordCommandBuffers();
    void draw(app::ParticleSystem& ps, float timeSec);
    void waitIdle();

    void attachObserver(IRenderObserver* obs) { observers_.push_back(obs); }
    void notify(const std::string& e, const std::string& p = "");

    void setClearColor(float r, float g, float b) { clear_[0]=r; clear_[1]=g; clear_[2]=b; }
    void setPointSizeScale(float s) { pointSizeScale_ = s; }

private:
    struct PipelineBundle {
        vkx::ShaderModule vert, frag;
        VkPipeline pipeline = VK_NULL_HANDLE;
        VkPipelineLayout layout = VK_NULL_HANDLE;
        VkDescriptorSetLayout descLayout = VK_NULL_HANDLE;
        VkDescriptorPool descPool = VK_NULL_HANDLE;
        std::vector<VkDescriptorSet> perImageSets;
        std::vector<vkx::Buffer> ubos;
    };

    bool createGraphicsPipeline(PipelineBundle& out, VkPrimitiveTopology topology,
                                bool additiveBlend, const std::string& vertPath,
                                const std::string& fragPath);

    vkx::VulkanContext* ctx_ = nullptr;
    std::vector<VkFramebuffer> framebuffers_;
    std::vector<VkCommandBuffer> cmdBuffers_;

    PipelineBundle particlePipe_;
    PipelineBundle linePipe_;

    vkx::Buffer gridVertexBuffer_;
    size_t gridVertexCount_ = 0;

    uint32_t currentImage_ = 0;
    float clear_[3] = {0.02f, 0.02f, 0.05f};
    float pointSizeScale_ = 1.0f;

    std::vector<IRenderObserver*> observers_;
};

// --- Конкретный BUILDER ---
class Renderer::Builder {
public:
    Builder& clearColor(float r, float g, float b) { clear_[0]=r; clear_[1]=g; clear_[2]=b; return *this; }
    Builder& pointSizeScale(float s) { scale_ = s; return *this; }
    std::unique_ptr<Renderer> build(vkx::VulkanContext* ctx);
private:
    float clear_[3] = {0.02f, 0.02f, 0.05f};
    float scale_ = 1.0f;
};

} // namespace app
