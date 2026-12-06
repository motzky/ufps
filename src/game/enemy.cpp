#include "game/enemy.h"

#include <chrono>

#include "core/clock.h"
#include "core/entity.h"
#include "core/entity_manager.h"
#include "log.h"
#include "math/vector3.h"
#include "physics/virtual_character_controller.h"

using namespace std::literals;

namespace ufps
{
    Enemy::Enemy(EntityHandle entity, float initial_health, VirtualCharacterControllerHandle character_controller_handle)
        : Actor{entity},
          _max_health{initial_health},
          _health{initial_health},
          _character_controller_handle{character_controller_handle}
    {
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
        if (_target_position)
        {
            const auto time_elapsed = Clock::now() - _target_position->start;

            const auto time_elapsed_s = std::chrono::duration_cast<std::chrono::duration<float>>(time_elapsed).count();
            const auto target_duration_s = std::chrono::duration_cast<std::chrono::duration<float>>(_target_position->duration).count();

            auto lerp_amount = time_elapsed_s / target_duration_s;
            lerp_amount = 1.f - (1.f - lerp_amount) * (1.f - lerp_amount);

            auto transform = this->transform();

            if (lerp_amount >= 0.f)
            {
                transform.position.lerp(lerp_amount, _target_position->position);
            }
            else
            {
                transform.position = _target_position->position;
                _target_position.reset();
            }

            set_transform(transform);
        }

        if (_target_size)
        {
            const auto time_elapsed = Clock::now() - _target_size->start;

            const auto time_elapsed_s = std::chrono::duration_cast<std::chrono::duration<float>>(time_elapsed).count();
            const auto target_duration_s = std::chrono::duration_cast<std::chrono::duration<float>>(_target_size->duration).count();

            auto lerp_amount = time_elapsed_s / target_duration_s;
            lerp_amount = 1.f - (1.f - lerp_amount) * (1.f - lerp_amount);

            auto transform = this->transform();

            if (lerp_amount >= 0.f)
            {
                transform.scale.lerp(lerp_amount, _target_size->position);
            }
            else
            {
                transform.scale = std::min(_target_size->position.x, .1f);
                _target_size.reset();
            }

            set_transform(transform);
        }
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

        _target_size = {
            .start = Clock::now(),
            .duration = 500ms,
            .position = transform.scale * (_health / _max_health),
        };

        if (_target_size->position.x < .2f)
        {
            _target_size->position = {.2f};
        }
    }

    Enemy::operator bool() const
    {
        return _health != 0.f;
    }

}