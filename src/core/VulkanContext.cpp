#include "VulkanContext.hpp"
#include "../core/Logger.hpp"
#include <GLFW/glfw3.h>
#include <cstring>
#include <algorithm>

// VMA требует определения функций один раз в программе.
static VKAPI_ATTR VkBool32 VKAPI_CALL vmaDefaultAllocateFunction() { return VK_TRUE; }

namespace vkx {

// =================== STRATEGY: GLFW backend ===================

class GlfwWindowBackend : public IWindowBackend {
public:
    bool create(int width, int height, const std::string& title) override {
        if (!glfwInit()) return false;
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
        window_ = glfwCreateWindow(width, height, title.c_str(), nullptr, nullptr);
        return window_ != nullptr;
    }
    void destroy() override {
        if (window_) { glfwDestroyWindow(window_); window_ = nullptr; }
        glfwTerminate();
    }
    VkSurfaceKHR createSurface(VkInstance instance) override {
        VkSurfaceKHR surface = VK_NULL_HANDLE;
        if (glfwCreateWindowSurface(instance, window_, nullptr, &surface) != VK_SUCCESS)
            throw std::runtime_error("Failed to create window surface");
        return surface;
    }
    bool pollEvents(bool* shouldClose) override {
        glfwPollEvents();
        *shouldClose = glfwWindowShouldClose(window_);
        return true;
    }
    void getCursorPos(float* x, float* y) override {
        double dx, dy;
        glfwGetCursorPos(window_, &dx, &dy);
        *x = (float)dx; *y = (float)dy;
    }
    void getFramebufferSize(int* w, int* h) override {
        int fw, fh;
        glfwGetFramebufferSize(window_, &fw, &fh);
        *w = fw; *h = fh;
    }
    bool keyPressed(int key) override {
        return glfwGetKey(window_, key) == GLFW_PRESS;
    }
    // Расширения для инстанса, требуемые GLFW
    static std::vector<const char*> requiredExtensions() {
        uint32_t count = 0;
        const char** exts = glfwGetRequiredInstanceExtensions(&count);
        return std::vector<const char*>(exts, exts + count);
    }
private:
    GLFWwindow* window_ = nullptr;
};

std::unique_ptr<IWindowBackend> createGlfwBackend() {
    return std::make_unique<GlfwWindowBackend>();
}

std::vector<const char*> glfwInstanceExtensions() {
    return GlfwWindowBackend::requiredExtensions();
}

// =================== ABSTRACT FACTORY ===================

VkInstance DefaultVkFactory::createInstance(const std::vector<const char*>& extensions,
                                            uint32_t apiVersion) {
    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.apiVersion = apiVersion;
    app.pApplicationName = "ParticleVulkan";
    app.pEngineName = "PatternEngine";

    VkInstanceCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ci.pApplicationInfo = &app;
    ci.enabledExtensionCount = (uint32_t)extensions.size();
    ci.ppEnabledExtensionNames = extensions.data();

    VkInstance inst;
    checkVk(vkCreateInstance(&ci, nullptr, &inst), "vkCreateInstance");
    return inst;
}

VkDevice DefaultVkFactory::createDevice(VkPhysicalDevice phys, uint32_t gfx, uint32_t pres,
                                        const std::vector<const char*>& deviceExts) {
    std::set<uint32_t> families = {gfx, pres};
    std::vector<VkDeviceQueueCreateInfo> queueInfos;
    float priority = 1.0f;
    for (uint32_t fam : families) {
        VkDeviceQueueCreateInfo q{};
        q.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        q.queueFamilyIndex = fam;
        q.queueCount = 1;
        q.pQueuePriorities = &priority;
        queueInfos.push_back(q);
    }

    VkPhysicalDeviceFeatures features{};
    features.wideLines = VK_FALSE;
    features.fillModeNonSolid = VK_TRUE; // для линий сетки

    VkDeviceCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    ci.queueCreateInfoCount = (uint32_t)queueInfos.size();
    ci.pQueueCreateInfos = queueInfos.data();
    ci.pEnabledFeatures = &features;
    ci.enabledExtensionCount = (uint32_t)deviceExts.size();
    ci.ppEnabledExtensionNames = deviceExts.data();

    VkDevice dev;
    checkVk(vkCreateDevice(phys, &ci, nullptr, &dev), "vkCreateDevice");
    return dev;
}

VkRenderPass DefaultVkFactory::createRenderPass(VkDevice device, VkFormat colorFormat) {
    VkAttachmentDescription color{};
    color.format = colorFormat;
    color.samples = VK_SAMPLE_COUNT_1_BIT;
    color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    color.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    color.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference colorRef{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &colorRef;

    VkSubpassDependency dep{};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.srcAccessMask = 0;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo rp{};
    rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rp.attachmentCount = 1;
    rp.pAttachments = &color;
    rp.subpassCount = 1;
    rp.pSubpasses = &sub;
    rp.dependencyCount = 1;
    rp.pDependencies = &dep;

    VkRenderPass pass;
    checkVk(vkCreateRenderPass(device, &rp, nullptr, &pass), "vkCreateRenderPass");
    return pass;
}

VkCommandPool DefaultVkFactory::createCommandPool(VkDevice device, uint32_t queueFamily) {
    VkCommandPoolCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    ci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    ci.queueFamilyIndex = queueFamily;
    VkCommandPool pool;
    checkVk(vkCreateCommandPool(device, &ci, nullptr, &pool), "vkCreateCommandPool");
    return pool;
}

// =================== VulkanContext ===================

VulkanContext::VulkanContext(std::unique_ptr<IWindowBackend> backend,
                             std::unique_ptr<VkAbstractFactory> factory)
    : backend_(std::move(backend)), factory_(std::move(factory)) {}

VulkanContext::~VulkanContext() {
    if (device) vkDeviceWaitIdle(device);
    cleanupSwapchain();
    if (allocator) vmaDestroyAllocator(allocator);
    if (commandPool && device) vkDestroyCommandPool(device, commandPool, nullptr);
    if (renderPass && device) vkDestroyRenderPass(device, renderPass, nullptr);
    if (device) vkDestroyDevice(device, nullptr);
    if (surface && instance) vkDestroySurfaceKHR(instance, surface, nullptr);
    if (instance) vkDestroyInstance(instance, nullptr);
    if (backend_) backend_->destroy();
}

std::vector<const char*> VulkanContext::requiredInstanceExtensions() {
    auto exts = glfwInstanceExtensions();
    exts.push_back(VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME);
    return exts;
}

void VulkanContext::init(const std::string& appName, const std::vector<const char*>& validationLayers) {
    // 1. Окно (STRATEGY)
    // Размер окна берётся из конфигурации вызывающим кодом.
    // 2. Instance (FACTORY)
    auto instExts = requiredInstanceExtensions();
    std::vector<const char*> layers = validationLayers;
    VkInstanceCreateInfo dummyCheck{}; (void)dummyCheck;

    // Валидационные слои включаются в pNext через отладочный util — здесь упрощённо:
    enabledLayers_ = layers;

    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.apiVersion = VK_API_VERSION_1_2;
    app.pApplicationName = appName.c_str();

    VkInstanceCreateInfo ici{};
    ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ici.pApplicationInfo = &app;
    ici.enabledExtensionCount = (uint32_t)instExts.size();
    ici.ppEnabledExtensionNames = instExts.data();
    ici.enabledLayerCount = (uint32_t)layers.size();
    ici.ppEnabledLayerNames = layers.data();
    checkVk(vkCreateInstance(&ici, nullptr, &instance), "vkCreateInstance");

    // 3. Surface (через стратегию окна)
    surface = backend_->createSurface(instance);

    // 4. Physical device
    pickPhysicalDevice();

    // 5. Логические очереди + device
    std::vector<const char*> devExts = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    device = factory_->createDevice(physicalDevice, graphicsQueueFamily, presentQueueFamily, devExts);
    vkGetDeviceQueue(device, graphicsQueueFamily, 0, &graphicsQueue);
    vkGetDeviceQueue(device, presentQueueFamily, 0, &presentQueue);

    // 6. Allocator (VMA)
    createAllocator();

    // 7. Render pass + command pool
    renderPass = factory_->createRenderPass(device, swapchainFormat);
    commandPool = factory_->createCommandPool(device, graphicsQueueFamily);
}

void VulkanContext::createAllocator() {
    VmaVulkanFunctions funcs{};
    funcs.vkGetInstanceProcAddr = vkGetInstanceProcAddr;
    funcs.vkGetDeviceProcAddr = vkGetDeviceProcAddr;
    VmaAllocatorCreateInfo ci{};
    ci.physicalDevice = physicalDevice;
    ci.device = device;
    ci.instance = instance;
    ci.pVulkanFunctions = &funcs;
    ci.vulkanApiVersion = VK_API_VERSION_1_2;
    checkVk(vmaCreateAllocator(&ci, &allocator), "vmaCreateAllocator");
}

SwapchainSupportDetails VulkanContext::querySwapchainSupport(VkPhysicalDevice dev) {
    SwapchainSupportDetails d;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(dev, surface, &d.capabilities);
    uint32_t n = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(dev, surface, &n, nullptr);
    d.formats.resize(n);
    vkGetPhysicalDeviceSurfaceFormatsKHR(dev, surface, &n, d.formats.data());
    vkGetPhysicalDeviceSurfacePresentModesKHR(dev, surface, &n, nullptr);
    d.presentModes.resize(n);
    vkGetPhysicalDeviceSurfacePresentModesKHR(dev, surface, &n, d.presentModes.data());
    return d;
}

bool VulkanContext::checkDeviceSuitable(VkPhysicalDevice dev) {
    SwapchainSupportDetails supp = querySwapchainSupport(dev);
    return !supp.formats.empty() && !supp.presentModes.empty();
}

void VulkanContext::pickPhysicalDevice() {
    uint32_t count = 0;
    vkEnumeratePhysicalDevices(instance, &count, nullptr);
    std::vector<VkPhysicalDevice> devices(count);
    vkEnumeratePhysicalDevices(instance, &count, devices.data());

    for (auto dev : devices) {
        uint32_t qfCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(dev, &qfCount, nullptr);
        std::vector<VkQueueFamilyProperties> qfs(qfCount);
        vkGetPhysicalDeviceQueueFamilyProperties(dev, &qfCount, qfs.data());

        uint32_t gfx = UINT32_MAX, pres = UINT32_MAX;
        for (uint32_t i = 0; i < qfCount; ++i) {
            if (qfs[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) gfx = i;
            VkBool32 presentSupport = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(dev, i, surface, &presentSupport);
            if (presentSupport) pres = i;
        }
        if (gfx == UINT32_MAX || pres == UINT32_MAX) continue;
        if (!checkDeviceSuitable(dev)) continue;

        physicalDevice = dev;
        graphicsQueueFamily = gfx;
        presentQueueFamily = pres;
        LOG_INFO("Selected Vulkan physical device.");
        return;
    }
    throw std::runtime_error("No suitable Vulkan GPU found");
}

void VulkanContext::createSwapchain(int width, int height) {
    SwapchainSupportDetails supp = querySwapchainSupport(physicalDevice);

    VkSurfaceFormatKHR format = supp.formats[0];
    for (const auto& f : supp.formats)
        if (f.format == VK_FORMAT_B8G8R8A8_UNORM && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
            { format = f; break; }
    swapchainFormat = format.format;

    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
    for (auto m : supp.presentModes)
        if (m == VK_PRESENT_MODE_MAILBOX_KHR) { presentMode = m; break; }

    VkExtent2D extent = supp.capabilities.currentExtent;
    if (extent.width == 0xFFFFFFFFu) {
        extent.width  = std::clamp((uint32_t)width, supp.capabilities.minImageExtent.width,
                                   supp.capabilities.maxImageExtent.width);
        extent.height = std::clamp((uint32_t)height, supp.capabilities.minImageExtent.height,
                                   supp.capabilities.maxImageExtent.height);
    }
    swapchainExtent = extent;

    uint32_t imageCount = supp.capabilities.minImageCount + 1;
    if (supp.capabilities.maxImageCount > 0 && imageCount > supp.capabilities.maxImageCount)
        imageCount = supp.capabilities.maxImageCount;

    VkSwapchainCreateInfoKHR ci{};
    ci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    ci.surface = surface;
    ci.minImageCount = imageCount;
    ci.imageFormat = format.format;
    ci.imageColorSpace = format.colorSpace;
    ci.imageExtent = extent;
    ci.imageArrayLayers = 1;
    ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    ci.preTransform = supp.capabilities.currentTransform;
    ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    ci.presentMode = presentMode;
    ci.clipped = VK_TRUE;
    ci.oldSwapchain = VK_NULL_HANDLE;

    if (graphicsQueueFamily != presentQueueFamily) {
        uint32_t idxs[2] = {graphicsQueueFamily, presentQueueFamily};
        ci.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        ci.queueFamilyIndexCount = 2;
        ci.pQueueFamilyIndices = idxs;
    } else {
        ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    }

    VkSwapchainKHR sc;
    checkVk(vkCreateSwapchainKHR(device, &ci, nullptr, &sc), "vkCreateSwapchainKHR");
    swapchain = sc;

    vkGetSwapchainImagesKHR(device, swapchain, &imageCount, nullptr);
    swapchainImages.resize(imageCount);
    vkGetSwapchainImagesKHR(device, swapchain, &imageCount, swapchainImages.data());
    swapchainImageCount = imageCount;

    createImageViews();
    // Пересоздать render pass под выбранный формат
    if (renderPass) vkDestroyRenderPass(device, renderPass, nullptr);
    renderPass = factory_->createRenderPass(device, swapchainFormat);
}

void VulkanContext::createImageViews() {
    swapchainViews.resize(swapchainImages.size());
    for (size_t i = 0; i < swapchainImages.size(); ++i) {
        VkImageViewCreateInfo ci{};
        ci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        ci.image = swapchainImages[i];
        ci.viewType = VK_IMAGE_VIEW_TYPE_2D;
        ci.format = swapchainFormat;
        ci.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        ci.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        ci.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        ci.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
        ci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        ci.subresourceRange.baseMipLevel = 0;
        ci.subresourceRange.levelCount = 1;
        ci.subresourceRange.baseArrayLayer = 0;
        ci.subresourceRange.layerCount = 1;
        checkVk(vkCreateImageView(device, &ci, nullptr, &swapchainViews[i]), "vkCreateImageView");
    }
}

void VulkanContext::createSyncObjects() {
    size_t n = std::max<size_t>(swapchainImageCount, 2);
    imageAvailableSemaphores.resize(n);
    renderFinishedSemaphores.resize(n);
    inFlightFences.resize(n);
    VkSemaphoreCreateInfo sci{}; sci.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkFenceCreateInfo fci{}; fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    for (size_t i = 0; i < n; ++i) {
        checkVk(vkCreateSemaphore(device, &sci, nullptr, &imageAvailableSemaphores[i]), "sem");
        checkVk(vkCreateSemaphore(device, &sci, nullptr, &renderFinishedSemaphores[i]), "sem");
        checkVk(vkCreateFence(device, &fci, nullptr, &inFlightFences[i]), "fence");
    }
}

void VulkanContext::cleanupSwapchain() {
    if (!device) return;
    for (auto v : swapchainViews) if (v) vkDestroyImageView(device, v, nullptr);
    swapchainViews.clear();
    swapchainImages.clear();
    if (swapchain) { vkDestroySwapchainKHR(device, swapchain, nullptr); swapchain = VK_NULL_HANDLE; }
}

void VulkanContext::recreateSwapchain(int width, int height) {
    vkDeviceWaitIdle(device);
    cleanupSwapchain();
    createSwapchain(width, height);
}

void VulkanContext::beginSwapchain(int width, int height) {
    createSwapchain(width, height);
    createSyncObjects();
}

bool VulkanContext::createWindow(int w, int h, const std::string& title) {
    return backend_->create(w, h, title);
}
bool VulkanContext::pollEvents(bool* shouldClose) { return backend_->pollEvents(shouldClose); }
void VulkanContext::getCursorPos(float* x, float* y) { backend_->getCursorPos(x, y); }
void VulkanContext::getFramebufferSize(int* w, int* h) { backend_->getFramebufferSize(w, h); }
bool VulkanContext::keyPressed(int key) { return backend_->keyPressed(key); }

// Фабрика бэкенда окна (SIMPLE FACTORY для стратегий)
std::unique_ptr<IWindowBackend> createGlfwBackend();
std::vector<const char*> glfwInstanceExtensions();

} // namespace vkx
