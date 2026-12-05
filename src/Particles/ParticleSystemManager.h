#pragma once
#include "ParticleSystem.h"
#include "../Commands/Command.h"
#include <vulkan/vulkan.h>

class ParticleSystemManager {
    ParticleSystem system_;
    VkDevice device_;

public:
    ParticleSystemManager(VkDevice d);
    void ensureCapacity(uint32_t n);
    void apply(const std::vector<Command>& cmds);
    ParticleSystem& system();
};