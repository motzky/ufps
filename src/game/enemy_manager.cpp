#include "game/enemy_manager.h"

#include "core/clock.h"
#include "game/enemy.h"

namespace ufps
{
    auto EnemyManager::despawn(EnemyHandle handle) -> void
    {
        _enemies.remove(handle);
    }

    auto EnemyManager::update(Duration delta) -> void
    {
        for (auto &enemy : _enemies.data())
        {
            enemy.update(delta);
        }
    }

    auto EnemyManager::operator[](EnemyHandle handle) -> std::optional<Enemy &>
    {
        return _enemies[handle];
    }

    auto EnemyManager::operator[](EntityHandle handle) -> std::optional<Enemy &>
    {
        auto enemy = std::ranges::find_if(_enemies.data(), [handle](auto &e)
                                          { return e.entity() == handle; });
        return enemy == std::ranges::cend(_enemies.data()) ? std::nullopt : std::optional<Enemy &>(*enemy);
    }

}