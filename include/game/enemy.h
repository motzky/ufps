#pragma once

#include <optional>
#include <vector>

#include "core/actor.h"
#include "core/clock.h"
#include "core/entity.h"
#include "core/sparse_set.h"
#include "game/nav_mesh.h"
#include "math/vector3.h"
#include "physics/physics_system.h"
#include "physics/virtual_character_controller.h"

namespace ufps
{
    class PlayerActor;

    class Enemy : public Actor
    {
        enum class State
        {
            IDLE,
            ROAMING,
            AGGRO,
            FLEE,
            DEAD
        };

    public:
        Enemy(EntityHandle entity, float initial_health, VirtualCharacterControllerHandle character_controller_handle, PlayerActor *player) //
            pre(initial_health > 0.f && player != nullptr);

        auto health() const -> float;
        auto change_health(float delta) -> float;
        auto update(Duration delta) -> void;
        auto hit(const Ray &bullet, const IntersectionResult &intersection) -> void;
        explicit operator bool() const;
        auto character_controller() -> VirtualCharacterControllerHandle;

        auto is_dead() const -> bool;
        auto enable_ragdoll() -> void;

    private:
        float _max_health;
        float _health;
        VirtualCharacterControllerHandle _character_controller_handle;
        PlayerActor *_player;
        State _state;
        std::vector<NavMesh::Node> _route;
        std::span<NavMesh::Node> _current_route;
    };

    using EnemyHandle = SparseSet<Enemy>::handle_type;
}