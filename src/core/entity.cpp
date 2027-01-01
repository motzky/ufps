#include "core/entity.h"

#include <ranges>

#include "animation/animation_controller.h"
#include "animation/skeleton_manager.h"
#include "core/camera_manager.h"
#include "core/entity_manager.h"
#include "core/light_manager.h"
#include "core/service_locator.h"
#include "math/transform.h"
#include "math/utils.h"
#include "physics/physics_layers.h"
#include "physics/physics_system.h"

namespace ufps
{
    Entity::Entity(std::string name, EntityType type, std::span<const RenderEntityHandle> render_entities, Transform transform)
        : _name{std::move(name)},
          _type{type},
          _render_entities{std::ranges::cbegin(render_entities), std::ranges::cend(render_entities)},
          _rigid_bodies{},
          _ray_intersect_rigid_bodies{},
          _light{},
          _local_transform{std::move(transform)},
          _parent_transform{{}, {1.f}, {}},
          _transform{_parent_transform * _local_transform},
          _aabb{create_aabb(_render_entities)},
          _emissive_strength{1.f},
          _is_ragdoll{false}
    {
    }

    auto Entity::name() const -> std::string_view
    {
        return _name;
    }

    auto Entity::type() const -> EntityType
    {
        return _type;
    }

    auto Entity::set_name(std::string name) -> void
    {
        _name = std::move(name);
    }

    auto Entity::render_entities() const -> std::span<const RenderEntityHandle>
    {
        return _render_entities;
    }

    auto Entity::add_render_entities(std::span<const RenderEntityHandle> render_entities) -> void
    {
        _render_entities.append_range(render_entities);
        _aabb = create_aabb(_render_entities);
    }

    auto Entity::remove(RenderEntityHandle handle) -> void
    {
        std::erase(_render_entities, handle);
    }

    auto Entity::transform() const -> const Transform &
    {
        return _transform;
    }

    auto Entity::local_transform() const -> const Transform &
    {
        return _local_transform;
    }

    auto Entity::parent_transform() const -> const Transform &
    {
        return _parent_transform;
    }

    auto Entity::aabb() const -> const AABB &
    {
        return _aabb;
    }

    auto Entity::emissive_strength() const -> float
    {
        return _emissive_strength;
    }

    auto Entity::set_emissive_strength(float strength) -> void
    {
        _emissive_strength = strength;
    }

    auto Entity::add_rigid_body(RigidBodyHandle handle) -> void
    {
        _rigid_bodies.push_back(handle);
        auto body = service<PhysicsSystem>()[handle];
        if (body)
        {
            body->set_parent_transform(_transform);
        }
    }

    auto Entity::set_ray_intersect_rigid_bodies(std::vector<RigidBodyHandle> handles) -> void
    {
        _ray_intersect_rigid_bodies = std::move(handles);
    }

    auto Entity::set_hit_boxes(RenderEntityHandle handle, std::vector<RigidBodyHandle> handles) -> void
    {
        _hit_boxes[handle] = std::move(handles);
    }

    auto Entity::rigid_bodies() -> std::span<RigidBodyHandle>
    {
        return _rigid_bodies;
    }

    auto Entity::ray_intersect_rigid_bodies() -> std::span<RigidBodyHandle>
    {
        return _ray_intersect_rigid_bodies;
    }

    auto Entity::light() const -> LightHandle
    {
        return _light;
    }

    auto Entity::set_light(LightHandle handle) -> void
    {
        _light = handle;
    }

    auto Entity::set_parent_transform(const Transform &transform) -> void
    {
        update_transforms(_local_transform, transform);
    }

    auto Entity::children() -> std::span<const EntityHandle>
    {
        return _children;
    }

    auto Entity::description() const -> Description
    {
        const auto &[em, rem, ps, cm, lm] = services<EntityManager, RenderEntityManager, PhysicsSystem, CameraManager, LightManager>();

        auto render_entities = _render_entities |
                               std::views::filter([&](auto e)
                                                  { return !!rem[e]; }) |
                               std::views::transform([&](auto e)
                                                     { return std::string{rem[e]->group_name()}; }) |
                               std::ranges::to<std::vector>();

        std::ranges::sort(render_entities);
        const auto [first, last] = std::ranges::unique(render_entities);
        render_entities.erase(first, last);

        const auto camera = cm[_camera];
        const auto light = lm[_light];

        return {
            .name = _name,
            .type = _type,
            .emissive_strength = _emissive_strength,
            .transform = _local_transform,
            .aabb = _aabb,
            .rigid_bodies = _rigid_bodies |
                            std::views::transform([&](auto e)
                                                  { return ps[e]; }) |
                            std::views::filter([](const auto &e)
                                               { return !!e; }) |
                            std::views::transform([](const auto &e)
                                                  { return e->description(); }) |
                            std::ranges::to<std::vector>(),
            .render_entities = std::move(render_entities),
            .children = _children |
                        std::views::transform([&](auto e)
                                              { return em[e]; }) |
                        std::views::filter([](const auto &e)
                                           { return !!e; }) |
                        std::views::transform([](const auto &e)
                                              { return std::string{e->name()}; }) |
                        std::ranges::to<std::vector>(),
            .camera = camera.transform([](const auto &e)
                                       { return e.description(); }),
            .light = light.transform([](const auto &e)
                                     { return e; }),
            .can_intersect_ray = !std::ranges::empty(_ray_intersect_rigid_bodies),
        };
    }

    auto Entity::set_transform(const Transform &transform) -> void
    {
        if (_is_ragdoll)
        {
            return;
        }

        auto &&[em, ps, cm, lm] = services<EntityManager, PhysicsSystem, CameraManager, LightManager>();

        update_transforms(transform, _parent_transform);

        for (auto handle : _children)
        {
            const auto child = em[handle];
            child->set_parent_transform(_transform);
        }

        _rigid_bodies = _rigid_bodies |
                        std::views::filter([&ps](auto e)
                                           { return !!ps[e]; }) |
                        std::ranges::to<std::vector>();

        for (const auto handle : _rigid_bodies)
        {
            ps[handle]->set_parent_transform(_transform);
        }

        if (_camera)
        {
            const auto camera = cm[_camera];
            contract_assert(camera);

            camera->set_parent_transform(_transform);
        }

        if (_light)
        {
            const auto light = lm[_light];
            contract_assert(light);

            light->position = _transform.position;
        }
    }

    auto Entity::update_transforms(const Transform &local, const Transform &parent) -> void
    {
        _transform = parent * local;
        _local_transform = local;
        _parent_transform = parent;

        auto &&[em, ps] = services<EntityManager, PhysicsSystem>();

        for (auto handle : _children)
        {
            const auto child = em[handle];
            child->set_parent_transform(_transform);
        }

        for (auto rb_handle : std::views::concat(_rigid_bodies, _ray_intersect_rigid_bodies, std::views::join(std::views::values(_hit_boxes))))
        {
            if (const auto &rb = ps[rb_handle]; rb)
            {
                rb->set_parent_transform(_transform);
            }
        }
    }

    auto Entity::add_child(EntityHandle child) -> void
    {
        auto &em = service<EntityManager>();

        const auto entity = em[child];
        contract_assert(entity);

        entity->set_parent_transform(_transform);

        _children.push_back(child);
    }

    auto Entity::camera() const -> CameraHandle
    {
        return _camera;
    }

    auto Entity::set_camera(CameraHandle handle) -> void
    {
        _camera = handle;
    }

    auto Entity::play_animation(std::string_view animation_name, AnimationController::PlayMode play_mode) -> void
    {
        log::debug("play_animation: {}", animation_name);
        const auto &[rem, sm] = services<RenderEntityManager, SkeletonManager>();

        for (auto handle : _render_entities)
        {
            log::debug("setting animation for child");
            const auto render_entity = rem[handle];
            contract_assert(render_entity);

            const auto skeleton = sm[render_entity->skeleton_handle()];
            contract_assert(skeleton);

            _animation_controllers.insert_or_assign(
                handle,
                AnimationController{std::addressof(*skeleton), std::addressof(skeleton->animation(animation_name)), play_mode});
        }
    }

    auto Entity::update(Duration delta) -> void
    {
        const auto &[ps, rem, sm] = services<PhysicsSystem, RenderEntityManager, SkeletonManager>();

        for (auto &[render_entity_handle, animation_controller] : _animation_controllers)
        {
            animation_controller.update(delta);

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

            const auto boxes = _hit_boxes.find(render_entity_handle);
            if (boxes != std::ranges::cend(_hit_boxes))
            {

                const auto nodes = skeleton->nodes();
                const auto parent_transforms = animation_controller.parent_transforms();

                for (const auto &[index, rb_handle] : std::views::enumerate(boxes->second))
                {
                    const auto child_index = index + 1zu;
                    if (child_index >= std::ranges::size(parent_transforms) && child_index >= std::ranges::size(nodes))
                    {
                        break;
                    }

                    if (const auto rb = ps[rb_handle]; rb)
                    {
                        const auto parent = *nodes[child_index].parent;

                        rb->set_local_transform(bone_hitbox(
                            parent_transforms[parent].position,
                            parent_transforms[child_index].position,
                            rb->local_transform().rotation));
                    }
                }
            }

            const auto ragdoll_boxes = _ragdoll_rigid_bodies.find(render_entity_handle);
            if (ragdoll_boxes != std::ranges::cend(_ragdoll_rigid_bodies))
            {
                const auto ragdoll_transforms = ragdoll_boxes->second |
                                                std::views::transform(
                                                    [&](const auto &e)
                                                    {
                                                        const auto rb = ps[e];
                                                        contract_assert(rb);

                                                        return rb->transform();
                                                    }) |
                                                std::ranges::to<std::vector>();

                animation_controller.set_parent_transforms(ragdoll_transforms);
            }
        }
    }

    auto Entity::bone_data(RenderEntityHandle handle) const -> std::span<const Transform>
    {
        auto ac = _animation_controllers.find(handle);
        return ac != std::ranges::cend(_animation_controllers) ? ac->second.bone_data() : std::span<const Transform>{};
    }

    auto Entity::parent_bone_transforms(RenderEntityHandle handle) const -> std::span<const Transform>
    {
        auto ac = _animation_controllers.find(handle);
        return ac != std::ranges::cend(_animation_controllers) ? ac->second.parent_transforms() : std::span<const Transform>{};
    }

    auto Entity::enable_ragdoll() -> void
    {
        _is_ragdoll = true;

        auto &ps = service<PhysicsSystem>();

        for (auto &[render_entity_handle, rb_handles] : _hit_boxes)
        {
            for (const auto rb_handle : rb_handles)
            {
                const auto rb = ps[rb_handle];
                contract_assert(rb);

                rb->set_state(ObjectLayer::PROP, MotionType::DYNAMIC);
                _ragdoll_rigid_bodies[render_entity_handle].push_back(rb_handle);
            }

            const auto controller = _animation_controllers.find(render_entity_handle);
            if (controller != std::ranges::cend(_animation_controllers))
            {
                controller->second.enable_manual();
            }
        }

        _hit_boxes.clear();
        _transform = {};
    }
}