#pragma once
#include "Particle.h"
#include <vector>
#include <memory>

class AttractionStrategy {
public:
    virtual ~AttractionStrategy() = default;
    virtual glm::vec3 force(const Particle& p, const glm::vec3& cursor) const = 0;
};

class LinearAttraction : public AttractionStrategy {
public:
    glm::vec3 force(const Particle& p, const glm::vec3& c) const override;
};

class GravityAttraction : public AttractionStrategy {
public:
    glm::vec3 force(const Particle& p, const glm::vec3& c) const override;
};

class ParticleSystem {
    std::vector<std::unique_ptr<Particle>> pool_;
    std::vector<Particle*> alive_;
    std::unique_ptr<AttractionStrategy> strategy_;
    glm::vec3 cursor_{0};

public:
    ParticleSystem();
    void setStrategy(std::unique_ptr<AttractionStrategy> s);
    void setCursor(const glm::vec3& c);
    void add(uint32_t n);
    void remove(uint32_t n);
    void update(float dt);
    const std::vector<Particle*>& alive() const;
    size_t size() const;
};