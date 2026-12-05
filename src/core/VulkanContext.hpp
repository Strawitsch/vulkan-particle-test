#pragma once

// =====================================================================
// Паттерны: ABSTRACT FACTORY (VkAbstractFactory) + FACTORY METHOD,
// STRATEGY (IWindowBackend), RAII.
// VulkanContext инкапсулирует "сырое" создание instance/device/swapchain/
// renderpass/commandpool и делегирует создание окна стратегии-бэкенду.
// =====================================================================

#include <vulkan/vulkan.h>
#include <string>
#include <vector>
#include <memory>
#include <set>
#include "../core/VkTypes.hpp"

namespace vkx {

// --- STRATEGY: интерфейс оконного бэкенда ---
class IWindowBackend {
public:
    virtual ~IWindowBackend() = default;
    virtual bool create(int width, int height, const std::string& title) = 0;
    virtual void destroy() = 0;
    virtual VkSurfaceKHR createSurface(VkInstance instance) = 0;
    virtual bool pollEvents(bool* shouldClose) = 0;   // возвращает true если есть новые события
    virtual void getCursorPos(float* x, float* y) = 0;
    virtual void getFramebufferSize(int* w, int* h) = 0;
    virtual bool keyPressed(int key) = 0;             // для горячих клавиш
};

// --- Фабрика Vulkan-объектов (ABSTRACT FACTORY) ---
class VkAbstractFactory {
public:
    virtual ~VkAbstractFactory() = default;
    virtual VkInstance createInstance(const std::vector<const char*>& extensions,
                                      uint32_t apiVersion) = 0;
    virtual VkDevice   createDevice(VkPhysicalDevice phys, uint32_t graphicsQueueFamily,
                                    uint32_t presentQueueFamily,
                                    const std::vector<const char*>& deviceExts) = 0;
    virtual VkRenderPass createRenderPass(VkDevice device, VkFormat colorFormat) = 0;
    virtual VkCommandPool createCommandPool(VkDevice device, uint32_t queueFamily) = 0;
};

// Конкретная фабрика (может быть заменена на "mobile"/"debug" варианты).
class DefaultVkFactory : public VkAbstractFactory {
public:
    VkInstance createInstance(const std::vector<const char*>& extensions,
                              uint32_t apiVersion) override;
    VkDevice   createDevice(VkPhysicalDevice phys, uint32_t graphicsQueueFamily,
                            uint32_t presentQueueFamily,
                            const std::vector<const char*>& deviceExts) override;
    VkRenderPass createRenderPass(VkDevice device, VkFormat colorFormat) override;
    VkCommandPool createCommandPool(VkDevice device, uint32_t queueFamily) override;
};

struct SwapchainSupportDetails {
    VkSurfaceCapabilitiesKHR        capabilities;
    std::vector<VkSurfaceFormatKHR> formats;
    std::vector<VkPresentModeKHR>   presentModes;
};

// --- Контекст: владеет всеми глобальными Vulkan-объектами (RAII) ---
class VulkanContext {
public:
    VulkanContext(std::unique_ptr<IWindowBackend> backend,
                  std::unique_ptr<VkAbstractFactory> factory);
    ~VulkanContext();

    void init(const std::string& appName, const std::vector<const char*>& validationLayers);
    bool createWindow(int width, int height, const std::string& title);
    bool pollEvents(bool* shouldClose);
    void getCursorPos(float* x, float* y);
    void getFramebufferSize(int* w, int* h);
    bool keyPressed(int key);
    void beginSwapchain(int width, int height);
    void cleanupSwapchain();
    void recreateSwapchain(int width, int height);

    // Селекция physical device с учётом surface-поддержки
    void pickPhysicalDevice();

    VkInstance         instance      = VK_NULL_HANDLE;
    VkPhysicalDevice   physicalDevice= VK_NULL_HANDLE;
    VkDevice           device        = VK_NULL_HANDLE;
    VmaAllocator       allocator     = nullptr;
    VkQueue            graphicsQueue = VK_NULL_HANDLE;
    VkQueue            presentQueue  = VK_NULL_HANDLE;
    uint32_t           graphicsQueueFamily = 0;
    uint32_t           presentQueueFamily  = 0;

    VkSurfaceKHR       surface       = VK_NULL_HANDLE;
    VkSwapchainKHR     swapchain     = VK_NULL_HANDLE;
    VkFormat           swapchainFormat = VK_FORMAT_B8G8R8A8_UNORM;
    VkExtent2D         swapchainExtent{};
    std::vector<VkImage>         swapchainImages;
    std::vector<VkImageView>     swapchainViews;
    VkRenderPass       renderPass    = VK_NULL_HANDLE;
    VkCommandPool      commandPool   = VK_NULL_HANDLE;
    std::vector<VkSemaphore> imageAvailableSemaphores;
    std::vector<VkSemaphore> renderFinishedSemaphores;
    std::vector<VkFence>     inFlightFences;
    size_t             swapchainImageCount = 0;

    IWindowBackend*       backend()  { return backend_.get(); }
    VkAbstractFactory*    factory()  { return factory_.get(); }

    PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr_ = nullptr;

private:
    void createAllocator();
    void createSwapchain(int width, int height);
    void createImageViews();
    void createSyncObjects();
    std::vector<const char*> requiredInstanceExtensions();
    bool checkDeviceSuitable(VkPhysicalDevice dev);
    SwapchainSupportDetails querySwapchainSupport(VkPhysicalDevice dev);

    std::unique_ptr<IWindowBackend>   backend_;
    std::unique_ptr<VkAbstractFactory> factory_;
    std::vector<const char*>          enabledLayers_;
};

} // namespace vkx
