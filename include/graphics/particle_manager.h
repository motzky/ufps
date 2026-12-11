#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "math/cone.h"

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

        auto spawn_sparks(const Cone &cone, std::uint32_t count) -> void;

        template <class Self>
        auto particles(this Self &&self)
        {
            using SpanType = std::conditional_t<std::is_const_v<std::remove_reference_t<Self>>, const Particle, Particle>;
            return std::span<SpanType>(self._particles);
        }

    private:
        std::vector<Particle> _particles;
        std::vector<Particle>::iterator _next;
    };
}
