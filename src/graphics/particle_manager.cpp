#include "graphics/particle_manager.h"

#include <ranges>
#include <span>
#include <vector>

#include "math/vector3.h"

namespace ufps
{
    ParticleManager::ParticleManager()
        : _particles{100zu, {.position = {}, .life = 0.f, .velocity = {}}},
          _next{std::ranges::begin(_particles)}
    {
    }

    auto ParticleManager::spawn_sparks(const Vector3 &position, const Vector3 &velocity) -> void
    {
        *_next = {
            .position = position,
            .life = 1.f,
            .velocity = velocity,
            .pad = 1.f};

        ++_next;

        if (_next == std::ranges::end(_particles))
        {
            _next = std::ranges::begin(_particles);
        }
    }

    auto ParticleManager::particles() const -> std::span<const Particle>
    {
        return _particles;
    }

    auto ParticleManager::particles() -> std::span<Particle>
    {
        return _particles;
    }
}