#include "game/enemy_manager.h"

#include <chrono>
#include <ranges>

#include "animation/skeleton_manager.h"
#include "core/camera_manager.h"
#include "core/clock.h"
#include "core/entity_manager.h"
#include "core/light_manager.h"
#include "core/render_entity_manager.h"
#include "core/scene.h"
#include "core/service_locator.h"
#include "game/enemy.h"
#include "graphics/color.h"
#include "graphics/debug_layer.h"
#include "math/transform.h"
#include "math/utils.h"
#include "math/vector3.h"
#include "physics/physics_layers.h"
#include "physics/physics_system.h"
#include "physics/rigid_body.h"
#include "window.h"

using namespace std::literals;

namespace ufps
{
    auto EnemyManager::spawn(
        const Transform &transform,
        float health,
        PlayerActor *player,
        Scene &scene,
        const Window &window) -> EnemyHandle
    {
        const auto &[ps, cm, em, rem, sm, lm] = services<PhysicsSystem, CameraManager, EntityManager, RenderEntityManager, SkeletonManager, LightManager>();

        const auto enemy_camera_handle = cm.insert(
            {{},
             std::numbers::pi_v<float> / 4.f,
             static_cast<float>(window.width()),
             static_cast<float>(window.height()),
             .1f,
             100.f});

        const auto enemy_entity_handle = em.insert({"enemy", EntityType::DYNAMIC, rem["Enemy1.fbx"], transform});
        auto enemy_entity = em[enemy_entity_handle];
        contract_assert(enemy_entity);

        enemy_entity->set_camera(enemy_camera_handle);
        enemy_entity->play_animation("Armature|Idle", AnimationController::PlayMode::LOOP);
        enemy_entity->update(0ms);

        static const auto hit_boxes = StringUnorderedMap<Vector3>{
            {"mixamorig:Hips", {1.f}},
            {"mixamorig:Spine", {2.f}},
            {"mixamorig:Spine1", {2.f}},
            {"mixamorig:Spine2", {2.f}},
            {"mixamorig:LeftShoulder", {1.f}},
            {"mixamorig:RightShoulder", {1.f}},
            {"mixamorig:LeftArm", {1.f}},
            {"mixamorig:RightArm", {1.f}},
            {"mixamorig:LeftForeArm", {1.f}},
            {"mixamorig:RightForeArm", {1.f}},
            {"mixamorig:LeftHand", {1.f}},
            {"mixamorig:RightHand", {1.f}},
            {"mixamorig:LeftUpLeg", {1.f}},
            {"mixamorig:RightUpLeg", {1.f}},
            {"mixamorig:LeftLeg", {1.f}},
            {"mixamorig:RightLeg", {1.f}},
            {"mixamorig:LeftFoot", {1.f}},
            {"mixamorig:RightFoot", {1.f}},
            {"mixamorig:LeftToeBase", {1.f}},
            {"mixamorig:RightToeBase", {1.f}},
            {"mixamorig:Neck", {1.f}},
            {"mixamorig:Head", {1.f}},
        };

        // these are the bones of the original armature
        // static const auto hit_boxes = StringMap<Vector3>{
        //     {"ball_l", {1.0f}},
        //     {"ball_r", {1.0f}},
        //     {"calf_l", {1.0f}},
        //     {"calf_r", {1.0f}},
        //     {"clavicle_l", {1.0f}},
        //     {"clavicle_r", {1.0f}},
        //     {"foot_l", {1.0f}},
        //     {"foot_r", {1.0f}},
        //     {"hand_l", {1.0f}},
        //     {"hand_r", {1.0f}},
        //     {"head", {2.0f}},
        //     {"lowerarm_l", {1.0f}},
        //     {"lowerarm_r", {1.0f}},
        //     {"lowerarm_twist_01_l", {1.0f}},
        //     {"lowerarm_twist_01_r", {1.0f}},
        //     {"spine_01", {2.0f}},
        //     {"spine_02", {2.0f}},
        //     {"spine_03", {2.0f}},
        //     {"thigh_l", {1.0f}},
        //     {"thigh_r", {1.0f}},
        //     {"upperarm_l", {1.0f}},
        //     {"upperarm_r", {1.0f}},
        // };

        for (const auto render_entity_handle : enemy_entity->render_entities())
        {
            const auto render_entity = rem[render_entity_handle];
            contract_assert(render_entity);

            const auto skeleton_handle = render_entity->skeleton_handle();
            const auto skeleton = sm[skeleton_handle];
            contract_assert(skeleton);

            const auto nodes = skeleton->nodes();
            const auto parent_transforms = enemy_entity->parent_bone_transforms(render_entity_handle);
            const auto &model = enemy_entity->transform();

            auto bind_poses = std::vector<Transform>(std::ranges::size(nodes));
            bind_poses.front() = nodes.front().bind_local;

            for (const auto &[index, node] : std::views::enumerate(nodes) | std::views::drop(1zu))
            {
                const auto hit_box = hit_boxes.find(node.name);
                if (hit_box != std::ranges::cend(hit_boxes))
                {
                    const auto parent_index = *node.parent;
                    const auto &parent = parent_transforms[parent_index];
                    bind_poses[index] = parent * node.bind_local;

                    const auto length = Vector3::distance(parent.position, parent_transforms[index].position);
                    const auto half = Vector3{.5f * std::max(length, .1f), .5f, .5f};
                    const auto local = bone_hitbox(parent.position, parent_transforms[index].position);

                    const auto rb_handle = ps.create_box(
                        {.min = -half, .max = half},
                        (model * local).position,
                        ObjectLayer::HIT_BOX,
                        MotionType::STATIC,
                        enemy_entity_handle);

                    auto rb = ps[rb_handle];
                    contract_assert(rb);

                    rb->set_parent_transform(model);
                    rb->set_local_transform(local);
                    enemy_entity->add_hit_box(render_entity_handle, node.name, rb_handle);
                }
            }
        }

        scene.add(enemy_entity_handle);

        {
            const auto enemy_light_entity = em.insert({"enemy_light", EntityType::DYNAMIC, {}, {}});
            const auto light = lm.insert({{}, Color::white(), 1.f, .1f, .1f, 32.f, 5.f});
            em[enemy_light_entity]->set_light(light);

            enemy_entity->attach_to_bone(enemy_entity->render_entities()[1], "mixamorig:LeftHand", enemy_light_entity);
            scene.add(enemy_light_entity);
        }

        log::debug("emplacing new enemy");

        return _enemies.emplace(enemy_entity_handle, health, ps.create_virtual_character_controller(), player);
    }

    auto EnemyManager::despawn(EnemyHandle handle, Scene &scene) -> void
    {
        log::debug("DESPAWN!!!");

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
                if (enemy->health() <= 0.f && !enemy->is_dead())
                {
                    _dead_enemies.push_back(enemy_handle);
                }

                enemy->update(delta);

                if (const auto entity = em[enemy->entity()]; entity)
                {
                    const auto model = entity->transform();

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
                        auto parent_transforms = entity->parent_bone_transforms(render_entity_handle);

                        for (const auto &[index, node] : std::views::enumerate(nodes) | std::views::drop(1zu))
                        {
                            const auto &parent = parent_transforms[*node.parent];

                            const auto end = Transform{model * parent}.position;
                            const auto start = Transform{model * parent_transforms[index]}.position;
                            const auto bone_cone = Cone{.origin = end, .extent = start - end, .theta = .2f};

                            dl.push_cone(bone_cone, Color::grey(), DebugType::SKELETON, false);
                        }
                    }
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