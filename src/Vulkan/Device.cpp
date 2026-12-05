#include "Device.h"
#include <vector>
#include <stdexcept>

VulkanDevice& VulkanDevice::instance() {
    static VulkanDevice inst;
    if (!inst.initialized_) inst.init();
    return inst;
}

void VulkanDevice::init() {
    VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    ai.pApplicationName = "Particles";
    ai.apiVersion = VK_API_VERSION_1_3;

    uint32_t glfwExtN = 0;
    const char** glfwExt = glfwGetRequiredInstanceExtensions(&glfwExtN);

    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &ai;
    ici.enabledExtensionCount = glfwExtN;
    ici.ppEnabledExtensionNames = glfwExt;
    vkCreateInstance(&ici, nullptr, &instance_);

    uint32_t n = 1;
    vkEnumeratePhysicalDevices(instance_, &n, &gpu_);

    uint32_t qfn = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(gpu_, &qfn, nullptr);
    std::vector<VkQueueFamilyProperties> qfp(qfn);
    vkGetPhysicalDeviceQueueFamilyProperties(gpu_, &qfn, qfp.data());

    for (uint32_t i = 0; i < qfn; ++i) {
        if (qfp[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) gfxFamily_ = i;
        if (qfp[i].queueFlags & VK_QUEUE_COMPUTE_BIT) cmpFamily_ = i;
    }

    float prio = 1.f;
    VkDeviceQueueCreateInfo qci[2]{};
    qci[0] = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, gfxFamily_, 1, &prio};
    qci[1] = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, cmpFamily_, 1, &prio};

    const char* ext[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = (gfxFamily_ == cmpFamily_) ? 1 : 2;
    dci.pQueueCreateInfos = qci;
    dci.enabledExtensionCount = 1;
    dci.ppEnabledExtensionNames = ext;
    vkCreateDevice(gpu_, &dci, nullptr, &device_);

    vkGetDeviceQueue(device_, gfxFamily_, 0, &gfxQueue_);
    vkGetDeviceQueue(device_, cmpFamily_, 0, &cmpQueue_);
    initialized_ = true;
}

VkDevice VulkanDevice::device() const { return device_; }
VkQueue VulkanDevice::gfxQueue() const { return gfxQueue_; }
VkQueue VulkanDevice::cmpQueue() const { return cmpQueue_; }
uint32_t VulkanDevice::gfxFamily() const { return gfxFamily_; }
uint32_t VulkanDevice::cmpFamily() const { return cmpFamily_; }

VulkanDevice::~VulkanDevice() {
    if (device_) vkDestroyDevice(device_, nullptr);
    if (instance_) vkDestroyInstance(instance_, nullptr);
}