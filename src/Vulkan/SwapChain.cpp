#include "SwapChain.h"
#include <stdexcept>

SwapChain::SwapChain(VkDevice device, GLFWwindow* window) : device_(device) {
    glfwCreateWindowSurface(VulkanDevice::instance().instance(), window, nullptr, &surface_);

    VkSurfaceCapabilitiesKHR caps;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(VulkanDevice::instance().gpu(), surface_, &caps);

    uint32_t formatCount;
    vkGetPhysicalDeviceSurfaceFormatsKHR(VulkanDevice::instance().gpu(), surface_, &formatCount, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(VulkanDevice::instance().gpu(), surface_, &formatCount, formats.data());

    format_ = formats[0].format;
    extent_ = caps.currentExtent;

    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    ci.surface = surface_;
    ci.minImageCount = 3;
    ci.imageFormat = format_;
    ci.imageColorSpace = formats[0].colorSpace;
    ci.imageExtent = extent_;
    ci.imageArrayLayers = 1;
    ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ci.preTransform = caps.currentTransform;
    ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    ci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    ci.clipped = VK_TRUE;

    vkCreateSwapchainKHR(device_, &ci, nullptr, &swapchain_);

    uint32_t imageCount;
    vkGetSwapchainImagesKHR(device_, swapchain_, &imageCount, nullptr);
    images_.resize(imageCount);
    vkGetSwapchainImagesKHR(device_, swapchain_, &imageCount, images_.data());
}

VkSwapchainKHR SwapChain::swapchain() const { return swapchain_; }
const std::vector<VkImage>& SwapChain::images() const { return images_; }
VkFormat SwapChain::format() const { return format_; }
VkExtent2D SwapChain::extent() const { return extent_; }

SwapChain::~SwapChain() {
    if (swapchain_) vkDestroySwapchainKHR(device_, swapchain_, nullptr);
    if (surface_) vkDestroySurfaceKHR(VulkanDevice::instance().instance(), surface_, nullptr);
}