#include "game/enemy.h"

#include <chrono>

#include "core/clock.h"
#include "core/entity.h"
#include "core/entity_manager.h"
#include "log.h"

using namespace std::literals;

namespace ufps
{
    Enemy::Enemy(EntityHandle entity, float initial_health)
        : Actor{entity},
          _health{initial_health}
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
            const auto lerp_amount = time_elapsed_s / target_duration_s;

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
    }

    Enemy::operator bool() const
    {
        return _health != 0.f;
    }

}