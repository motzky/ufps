#pragma once

#include <optional>

#include "core/actor.h"
#include "core/clock.h"
#include "core/entity.h"
#include "core/sparse_set.h"
#include "math/vector3.h"
#include "physics/physics_system.h"
#include "physics/virtual_character_controller.h"

namespace ufps
{
    class Enemy : public Actor
    {
    public:
        Enemy(EntityHandle entity, float initial_health, VirtualCharacterControllerHandle character_controller_handle) //
            pre(initial_health > 0.f);

        auto health() const -> float;
        auto change_health(float delta) -> float;
        auto update(Duration delta) -> void;
        auto hit(const Ray &bullet, const IntersectionResult &intersection) -> void;
        explicit operator bool() const;

    private:
        struct LerpPosition
        {
            TimePoint start;
            Duration duration;
            Vector3 position;
        };

        float _max_health;
        float _health;
        std::optional<LerpPosition> _target_position;
        std::optional<LerpPosition> _target_size;
        VirtualCharacterControllerHandle _character_controller_handle;
    };

    using EnemyHandle = SparseSet<Enemy>::handle_type;
}