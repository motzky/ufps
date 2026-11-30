#pragma once

#include <span>
#include <vector>

#include "math/vector3.h"

namespace ufps
{
    struct alignas(16) Particle
    {
        Vector3 position;
        float life;
        Vector3 velocity;
        float pad = {};
    };

    class ParticleManager
    {
    public:
        ParticleManager();

        auto spawn_sparks(const Vector3 &position, const Vector3 &velocity) -> void;

        auto particles() const -> std::span<const Particle>;
        auto particles() -> std::span<Particle>;

    private:
        std::vector<Particle> _particles;
        std::vector<Particle>::iterator _next;
    };
}
