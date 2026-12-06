#include "game/enemy.h"

#include <chrono>

#include "core/clock.h"
#include "core/entity.h"
#include "core/entity_manager.h"
#include "core/player_actor.h"
#include "log.h"
#include "math/vector3.h"
#include "physics/virtual_character_controller.h"
#include "utils/ensure.h"

using namespace std::literals;

namespace ufps
{
    Enemy::Enemy(EntityHandle entity, float initial_health, VirtualCharacterControllerHandle character_controller_handle, PlayerActor *player)
        : Actor{entity},
          _max_health{initial_health},
          _health{initial_health},
          _character_controller_handle{character_controller_handle},
          _player{player},
          _hit_cooldown{}
    {
        const auto &[ps] = services<PhysicsSystem>();
        const auto controller = ps.virtual_character_controller(_character_controller_handle);
        ensure(controller, "missing character controller");

        controller->set_position(transform().position);
    }

    auto Enemy::health() const -> float
    {
        return _health;
    }

    auto Enemy::change_health(float delta) -> float
    {
        _health = std::max(0.f, _health + delta);
        return _health;
    }

    auto Enemy::update(Duration delta) -> void
    {
        const auto &[ps] = services<PhysicsSystem>();
        auto controller = ps.virtual_character_controller(_character_controller_handle);
        contract_assert(controller);

        auto transform = this->transform();

        auto walk_direction = Vector3{};

        transform.position = controller->position();
        set_transform(transform);

        if (_hit_cooldown <= 0ms)
        {
            walk_direction += Vector3::normalize(_player->transform().position - transform.position);
        }
        else
        {
            _hit_cooldown -= delta;
        }

        controller->set_walk_direction(walk_direction);
    }

    auto Enemy::hit(const Ray &, const IntersectionResult &) -> void
    {
        _hit_cooldown = 500ms;
        _health -= 10.f;
    }

    Enemy::operator bool() const
    {
        return _health != 0.f;
    }

    auto Enemy::character_controller() -> VirtualCharacterControllerHandle
    {
        return _character_controller_handle;
    }
}