#include "game/enemy_manager.h"

#include <ranges>

#include "core/camera_manager.h"
#include "core/clock.h"
#include "core/entity_manager.h"
#include "core/render_entity_manager.h"
#include "core/scene.h"
#include "core/service_locator.h"
#include "game/enemy.h"
#include "graphics/debug_layer.h"
#include "math/transform.h"
#include "window.h"

namespace ufps
{
    auto EnemyManager::spawn(
        const Transform &transform,
        float health,
        PlayerActor *player,
        Scene &scene,
        const Window &window) -> EnemyHandle
    {
        const auto &[ps, cm, em, rem] = services<PhysicsSystem, CameraManager, EntityManager, RenderEntityManager>();

        const auto enemy_camera_handle = cm.insert(
            {{},
             std::numbers::pi_v<float> / 4.f,
             static_cast<float>(window.width()),
             static_cast<float>(window.height()),
             .1f,
             100.f});
        const auto enemy_entity = em.insert({"enemy", EntityType::DYNAMIC, rem["Enemy1.fbx"], transform});
        em[enemy_entity]->set_camera(enemy_camera_handle);
        em[enemy_entity]->play_animation("Armature|Idle");
        em[enemy_entity]->set_ray_intersect_rigid_bodies(ps.create_meshes(BroadPhaseLayer::STATIC, ObjectLayer::ENEMIES, enemy_entity));

        scene.add(enemy_entity);

        return _enemies.emplace(enemy_entity, health, ps.create_virtual_character_controller(), player);
    }

    auto EnemyManager::despawn(EnemyHandle handle, Scene &scene) -> void
    {
        const auto enemy = _enemies[handle];
        contract_assert(enemy);

        const auto entity_handle = enemy->entity();
        scene.remove(entity_handle);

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
        const auto &[em, sm, rem, dl] = services<EntityManager, SkeletonManager, RenderEntityManager, DebugLayer>();

        for (const auto enemy_handle : _enemies.handles())
        {
            if (const auto enemy = _enemies[enemy_handle]; enemy)
            {
                enemy->update(delta);

                if (const auto entity = em[enemy->entity()]; entity)
                {
                    const auto model = Matrix4{entity->transform()};

                    for (const auto &render_entity_handle : entity->render_entities())
                    {
                        const auto render_entity = rem[render_entity_handle];
                        if (!render_entity)
                        {
                            continue;
                        }

                        const auto skeleton = sm[render_entity->skeleton_handle()];
                        if (!skeleton)
                        {
                            continue;
                        }

                        const auto nodes = skeleton->nodes();
                        auto parent_transforms = std::vector<Matrix4>(std::ranges::size(nodes));
                        parent_transforms.front() = nodes[0zu].bind_local;

                        const auto *current_animation = render_entity->current_animation();

                        for (const auto &[index, node] : std::views::enumerate(nodes) | std::views::drop(1zu))
                        {
                            auto animation_transform = node.bind_local;

                            if (current_animation)
                            {
                                const auto keyframes = current_animation->keyframes(node.name);
                                const auto current_keyframe = render_entity->current_keyframe();
                                if (!std::ranges::empty(keyframes) && current_keyframe < std::ranges::size(keyframes))
                                {
                                    animation_transform = keyframes[current_keyframe].transform;
                                }
                            }

                            const auto &parent = parent_transforms[*node.parent];
                            parent_transforms[index] = parent * animation_transform;

                            const auto end = Transform{model * parent}.position;
                            const auto start = Transform{model * parent_transforms[index]}.position;
                            const auto bone_cone = Cone{.origin = end, .extent = start - end, .theta = .2f};

                            dl.push_cone(bone_cone, Color::grey(), false, DebugLayerType::DEBUG);
                        }
                    }
                }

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