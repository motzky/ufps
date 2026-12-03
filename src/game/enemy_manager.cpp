#include "game/enemy_manager.h"

#include "core/clock.h"
#include "game/enemy.h"

namespace ufps
{
    auto EnemyManager::despawn(EnemyHandle handle) -> void
    {
        _enemies.remove(handle);
    }

    auto EnemyManager::update(Duration /*delta*/) -> void
    {
    }

}