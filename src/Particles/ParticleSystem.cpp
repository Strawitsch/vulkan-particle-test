#include "ParticleSystem.h"
#include <cstdlib>

glm::vec3 LinearAttraction::force(const Particle& p, const glm::vec3& c) const {
    return glm::normalize(c - glm::vec3(p.pos)) * 2.0f;
}

glm::vec3 GravityAttraction::force(const Particle& p, const glm::vec3& c) const {
    auto d = c - glm::vec3(p.pos);
    float r2 = std::max(glm::dot(d, d), 0.01f);
    return glm::normalize(d) * (5.0f / r2);
}

ParticleSystem::ParticleSystem() : strategy_(std::make_unique<GravityAttraction>()) {}

void ParticleSystem::setStrategy(std::unique_ptr<AttractionStrategy> s) {
    strategy_ = std::move(s);
}

void ParticleSystem::setCursor(const glm::vec3& c) {
    cursor_ = c;
}

void ParticleSystem::add(uint32_t n) {
    for (uint32_t i = 0; i < n; ++i) {
        auto p = std::make_unique<Particle>();
        p->pos = glm::vec4(cursor_ + glm::vec3(rand() % 100 / 100.f - 0.5f,
                                               rand() % 100 / 100.f - 0.5f,
                                               rand() % 100 / 100.f - 0.5f) * 2.0f, 1);
        p->color = glm::vec4(float(rand() % 100) / 100.f, float(rand() % 100) / 100.f, 1, 1);
        pool_.push_back(std::move(p));
        alive_.push_back(pool_.back().get());
    }
}

void ParticleSystem::remove(uint32_t n) {
    for (uint32_t i = 0; i < n && !alive_.empty(); ++i) {
        alive_.back()->alive = false;
        alive_.pop_back();
    }
    std::erase_if(pool_, [](const auto& p) { return !p->alive; });
}

void ParticleSystem::update(float dt) {
    for (auto* p : alive_) {
        auto f = strategy_->force(*p, cursor_);
        p->vel.xyz() += f * dt;
        p->vel.xyz() *= 0.98f;
        p->pos.xyz() += p->vel.xyz() * dt;
    }
}

const std::vector<Particle*>& ParticleSystem::alive() const {
    return alive_;
}

size_t ParticleSystem::size() const {
    return alive_.size();
}