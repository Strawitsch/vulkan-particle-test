#include "Particle.h"

std::unique_ptr<Particle> Particle::clone() const {
    return std::make_unique<Particle>(*this);
}