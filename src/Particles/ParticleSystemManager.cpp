#include "ParticleSystemManager.h"

ParticleSystemManager::ParticleSystemManager(VkDevice d) : device_(d) {}

void ParticleSystemManager::ensureCapacity(uint32_t n) {
}

void ParticleSystemManager::apply(const std::vector<Command>& cmds) {
    for (auto& c : cmds) {
        std::visit([this](auto& cmd) {
            using T = std::decay_t<decltype(cmd)>;
            if constexpr (std::is_same_v<T, AddParticlesCmd>)
                system_.add(cmd.count);
            else if constexpr (std::is_same_v<T, RemoveParticlesCmd>)
                system_.remove(cmd.count);
            else if constexpr (std::is_same_v<T, SetCursorCmd>)
                system_.setCursor({cmd.x, cmd.y, cmd.z});
        }, c);
    }
}

ParticleSystem& ParticleSystemManager::system() {
    return system_;
}