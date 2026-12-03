#include "game/enemy.h"

#include "core/clock.h"
#include "core/entity.h"
#include "core/entity_manager.h"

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
    }

    Enemy::operator bool() const
    {
        return _health != 0.f;
    }

}