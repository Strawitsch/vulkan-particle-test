#pragma once

// =====================================================================
// Паттерны RAII (обёртки ресурсов) + FACTORY METHOD (создание объектов Vulkan)
// VkTypes.hpp — современные обёртки над Vulkan-ручками. Все ресурсы
// освобождаются деструкторами (RAII), копирование запрещено, перемещение разрешено.
// =====================================================================

#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 1
#include <vk_mem_alloc.h>
#include <vulkan/vulkan.h>
#include <utility>
#include <cstdio>
#include <string>
#include <vector>
#include <stdexcept>
#include <cstdint>
#include "../core/Logger.hpp"

namespace vkx {

// --- Вспомогательные функции ---
inline void checkVk(VkResult r, const char* what) {
    if (r != VK_SUCCESS) {
        std::string msg = std::string("Vulkan error ") + std::to_string((int)r) + " at " + what;
        LOG_ERROR(msg);
        throw std::runtime_error(msg);
    }
}

inline std::vector<char> readFile(const std::string& path) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) throw std::runtime_error("Cannot open file: " + path);
    std::fseek(f, 0, SEEK_END);
    long sz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    std::vector<char> buf(sz);
    if (std::fread(buf.data(), 1, sz, f) != (size_t)sz) {
        std::fclose(f);
        throw std::runtime_error("Cannot read file: " + path);
    }
    std::fclose(f);
    return buf;
}

// --- RAII: буфер ---
class Buffer {
public:
    Buffer() = default;
    Buffer(VkDevice device, VkBuffer buffer, VmaAllocator alloc, VmaAllocation allocation)
        : device_(device), buffer_(buffer), alloc_(alloc), allocation_(allocation) {}
    ~Buffer() { destroy(); }

    Buffer(Buffer&& o) noexcept { *this = std::move(o); }
    Buffer& operator=(Buffer&& o) noexcept {
        if (this != &o) {
            destroy();
            device_ = o.device_; buffer_ = o.buffer_; alloc_ = o.alloc_; allocation_ = o.allocation_;
            o.alloc_ = nullptr; o.buffer_ = VK_NULL_HANDLE; o.allocation_ = nullptr;
        }
        return *this;
    }
    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;

    VkBuffer handle() const { return buffer_; }
    void* mapped() const { return mapped_; }
    void setMapped(void* p) { mapped_ = p; }

    void destroy() {
        if (alloc_ && allocation_) { vmaDestroyBuffer(alloc_, buffer_, allocation_); }
        alloc_ = nullptr; buffer_ = VK_NULL_HANDLE; allocation_ = nullptr; mapped_ = nullptr;
    }

private:
    VkDevice       device_ = VK_NULL_HANDLE;
    VkBuffer       buffer_ = VK_NULL_HANDLE;
    VmaAllocator   alloc_  = nullptr;
    VmaAllocation  allocation_ = nullptr;
    void*          mapped_ = nullptr;
};

// --- RAII: изображение ---
class Image {
public:
    Image() = default;
    Image(VkDevice device, VkImage image, VmaAllocator alloc, VmaAllocation allocation,
          VkFormat format, VkExtent2D extent)
        : device_(device), image_(image), alloc_(alloc), allocation_(allocation),
          format_(format), extent_(extent) {}
    ~Image() { destroy(); }
    Image(Image&& o) noexcept { *this = std::move(o); }
    Image& operator=(Image&& o) noexcept {
        if (this != &o) {
            destroy();
            device_=o.device_; image_=o.image_; alloc_=o.alloc_; allocation_=o.allocation_;
            format_=o.format_; extent_=o.extent_; view_=o.view_;
            o.alloc_=nullptr; o.image_=VK_NULL_HANDLE; o.allocation_=nullptr; o.view_=VK_NULL_HANDLE;
        }
        return *this;
    }
    Image(const Image&) = delete;
    Image& operator=(const Image&) = delete;

    VkImage handle() const { return image_; }
    VkImageView view() const { return view_; }
    void setView(VkImageView v) { view_ = v; }
    VkFormat format() const { return format_; }
    VkExtent2D extent() const { return extent_; }

    void destroy() {
        if (device_ && view_ != VK_NULL_HANDLE) { vkDestroyImageView(device_, view_, nullptr); view_ = VK_NULL_HANDLE; }
        if (alloc_ && allocation_) { vmaDestroyImage(alloc_, image_, allocation_); }
        alloc_ = nullptr; image_ = VK_NULL_HANDLE; allocation_ = nullptr;
    }

private:
    VkDevice      device_ = VK_NULL_HANDLE;
    VkImage       image_  = VK_NULL_HANDLE;
    VmaAllocator  alloc_  = nullptr;
    VmaAllocation allocation_ = nullptr;
    VkImageView   view_   = VK_NULL_HANDLE;
    VkFormat      format_ = VK_FORMAT_UNDEFINED;
    VkExtent2D    extent_{};
};

// --- RAII: модуль шейдера ---
class ShaderModule {
public:
    ShaderModule() = default;
    ShaderModule(VkDevice device, VkShaderModule mod) : device_(device), module_(mod) {}
    ~ShaderModule() { destroy(); }
    ShaderModule(ShaderModule&& o) noexcept : device_(o.device_), module_(o.module_) { o.module_ = VK_NULL_HANDLE; }
    ShaderModule& operator=(ShaderModule&& o) noexcept {
        if (this != &o) { destroy(); device_=o.device_; module_=o.module_; o.module_=VK_NULL_HANDLE; }
        return *this;
    }
    ShaderModule(const ShaderModule&) = delete;
    ShaderModule& operator=(const ShaderModule&) = delete;
    VkShaderModule handle() const { return module_; }
    void destroy() { if (device_ && module_) { vkDestroyShaderModule(device_, module_, nullptr); module_ = VK_NULL_HANDLE; } }
private:
    VkDevice       device_ = VK_NULL_HANDLE;
    VkShaderModule module_ = VK_NULL_HANDLE;
};

// --- FACTORY METHOD: статические фабрики создания ресурсов ---
class Factory {
public:
    static Buffer createBuffer(VmaAllocator alloc, VkDeviceSize size,
                               VmaMemoryUsage usage, VkBufferUsageFlags usageFlags,
                               bool hostVisible = false) {
        VkBufferCreateInfo bufInfo{};
        bufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufInfo.size = size;
        bufInfo.usage = usageFlags;
        bufInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

        VmaAllocationCreateInfo vmaInfo{};
        vmaInfo.usage = usage;
        if (hostVisible) vmaInfo.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT;

        VmaAllocationInfo allocResult{};
        VkBuffer buffer;
        VmaAllocation allocation;
        checkVk(vmaCreateBuffer(alloc, &bufInfo, &vmaInfo, &buffer, &allocation, &allocResult),
                "vmaCreateBuffer");
        Buffer b(buffer ? getDevice(alloc) : VK_NULL_HANDLE, buffer, alloc, allocation);
        if (hostVisible) b.setMapped(allocResult.pMappedData);
        return b;
    }

    // Хитрость: VmaAllocator позволяет получить device
    static VkDevice getDevice(VmaAllocator allocator) {
        VmaAllocatorInfo info;
        vmaGetAllocatorInfo(allocator, &info);
        return info.device;
    }

    static ShaderModule createShaderModule(VkDevice device, const std::vector<char>& code) {
        VkShaderModuleCreateInfo ci{};
        ci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        ci.codeSize = code.size();
        ci.pCode = reinterpret_cast<const uint32_t*>(code.data());
        VkShaderModule mod;
        checkVk(vkCreateShaderModule(device, &ci, nullptr, &mod), "vkCreateShaderModule");
        return ShaderModule(device, mod);
    }
};

} // namespace vkx
