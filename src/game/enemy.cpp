#include "game/enemy.h"

#include <chrono>

#include "core/clock.h"
#include "core/entity.h"
#include "core/entity_manager.h"
#include "log.h"
#include "math/vector3.h"
#include "physics/virtual_character_controller.h"
#include "utils/ensure.h"

using namespace std::literals;

namespace ufps
{
    Enemy::Enemy(EntityHandle entity, float initial_health, VirtualCharacterControllerHandle character_controller_handle)
        : Actor{entity},
          _max_health{initial_health},
          _health{initial_health},
          _character_controller_handle{character_controller_handle}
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

    auto Enemy::update(Duration /*delta*/) -> void
    {
        const auto &[ps] = services<PhysicsSystem>();
        const auto controller = ps.virtual_character_controller(_character_controller_handle);
        contract_assert(controller);

        auto transform = this->transform();

        if (_target_position)
        {
            const auto time_elapsed = Clock::now() - _target_position->start;

            const auto time_elapsed_s = std::chrono::duration_cast<std::chrono::duration<float>>(time_elapsed).count();
            const auto target_duration_s = std::chrono::duration_cast<std::chrono::duration<float>>(_target_position->duration).count();

            auto lerp_amount = time_elapsed_s / target_duration_s;
            lerp_amount = 1.f - (1.f - lerp_amount) * (1.f - lerp_amount);

            if (lerp_amount >= 0.f)
            {
                controller->set_walk_direction(Vector3::normalize(_target_position->position - transform.position));
            }
            else
            {
                _target_position.reset();
                controller->set_walk_direction({});
            }

            set_transform(transform);
        }

        transform.position = controller->position();
        set_transform(transform);
    }

    auto Enemy::hit(const Ray &bullet, const IntersectionResult &) -> void
    {
        auto transform = this->transform();
        auto new_pos = transform.position + bullet.direction * 2.f;
        new_pos.y = transform.position.y;

        _target_position = {
            .start = Clock::now(),
            .duration = 500ms,
            .position = new_pos,
        };

        _health -= 10.f;
    }

    Enemy::operator bool() const
    {
        return _health != 0.f;
    }

}