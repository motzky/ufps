#include "game/enemy_manager.h"

#include "core/clock.h"
#include "core/service_locator.h"
#include "game/enemy.h"

namespace ufps
{
    auto EnemyManager::despawn(EnemyHandle handle) -> void
    {
        const auto enemy = _enemies[handle];
        contract_assert(enemy);

        auto &ps = service<PhysicsSystem>();
        ps.remove(enemy->character_controller());

        _enemies.remove(handle);
    }

    auto EnemyManager::yield_dead_enemies() -> std::vector<EnemyHandle>
    {
        auto tmp = std::vector<EnemyHandle>{};
        std::ranges::swap(tmp, _dead_enemies);

        return tmp;
    }

    auto EnemyManager::update(Duration delta) -> void
    {
        for (const auto enemy_handle : _enemies.handles())
        {
            if (const auto enemy = _enemies[enemy_handle]; enemy)
            {
                enemy->update(delta);

                if (enemy->health() <= 0.f)
                {
                    _dead_enemies.push_back(enemy_handle);
                }
            }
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