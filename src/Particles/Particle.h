#pragma once
#include <glm/glm.hpp>
#include <memory>

struct ParticleData {
    glm::vec4 baseColor{1, 1, 1, 1};
    float size = 1.0f;
};

class Particle {
public:
    glm::vec4 pos{0, 0, 0, 1};
    glm::vec4 vel{0, 0, 0, 0};
    glm::vec4 color{1, 1, 1, 1};
    float life = 1.0f;
    bool alive = true;

    std::unique_ptr<Particle> clone() const;
};