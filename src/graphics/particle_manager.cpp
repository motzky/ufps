#include "graphics/particle_manager.h"

#include <ranges>
#include <span>
#include <vector>

#include "math/cone.h"
#include "math/random.h"
#include "math/vector3.h"

namespace ufps
{
    ParticleManager::ParticleManager()
        : _particles{100zu, {.position = {}, .life = 0.f, .velocity = {}}},
          _next{std::ranges::begin(_particles)}
    {
    }

    auto ParticleManager::spawn_sparks(const Cone &cone, std::uint32_t count) -> void
    {
        const auto position = cone.origin;
        for (auto i = 0u; i < count; ++i)
        {
            *_next = {
                .position = position,
                .life = 6.f,
                .velocity = random::rand_vector3(cone),
                .pad = 1.f};

            ++_next;

            if (_next == std::ranges::end(_particles))
            {
                _next = std::ranges::begin(_particles);
            }
        }
    }
}