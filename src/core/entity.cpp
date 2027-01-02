#include "core/entity.h"

#include <ranges>

#include "animation/animation_controller.h"
#include "animation/skeleton_manager.h"
#include "core/camera_manager.h"
#include "core/entity_manager.h"
#include "core/light_manager.h"
#include "core/render_entity_manager.h"
#include "core/service_locator.h"
#include "math/matrix4.h"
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
          _children{},
          _camera{},
          _animation_data{},
          _is_ragdoll{false},
          _bone_attachments{}
    {
        _animation_data.insert_range(
            _render_entities |
            std::views::transform(
                [](const auto e)
                {
                    return std::make_pair(e, AnimationData{});
                }));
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
        _animation_data.insert_range(
            render_entities |
            std::views::transform(
                [](const auto e)
                {
                    return std::make_pair(e, AnimationData{});
                }));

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

    auto Entity::add_hit_box(RenderEntityHandle handle, std::string_view bone, RigidBodyHandle rigid_body_handle) -> void
    {
        auto animation_data = _animation_data.find(handle);
        contract_assert(animation_data != std::ranges::cend(_animation_data));

        const auto &[rem, sm] = services<RenderEntityManager, SkeletonManager>();

        const auto render_entity = rem[handle];
        contract_assert(render_entity);

        const auto skeleton = sm[render_entity->skeleton_handle()];
        contract_assert(skeleton);

        auto &hit_boxes = animation_data->second.hit_boxes;

        const auto node_index = skeleton->node_index(bone);
        contract_assert(node_index);

        if (std::ranges::size(hit_boxes) <= *node_index)
        {
            hit_boxes.resize(*node_index + 1zu);
        }

        hit_boxes[*node_index] = rigid_body_handle;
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

        auto &&[em, ps] = services<EntityManager, PhysicsSystem>();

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
    }

    auto Entity::update_transforms(const Transform &local, const Transform &parent) -> void
    {
        _transform = parent * local;
        _local_transform = local;
        _parent_transform = parent;

        auto &&[em, ps, cm, lm] = services<EntityManager, PhysicsSystem, CameraManager, LightManager>();

        for (auto handle : _children)
        {
            const auto child = em[handle];
            child->set_parent_transform(_transform);
        }

        auto hit_boxes = std::views::values(_animation_data) | std::views::transform([](auto &e)
                                                                                     { return e.hit_boxes; });

        for (auto rb_handle : std::views::concat(_rigid_bodies, _ray_intersect_rigid_bodies, std::views::join(hit_boxes)))
        {
            if (const auto &rb = ps[rb_handle]; rb)
            {
                rb->set_parent_transform(_transform);
            }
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
        contract_assert(!_is_ragdoll);

        log::debug("play_animation: {}", animation_name);
        const auto &[rem, sm] = services<RenderEntityManager, SkeletonManager>();

        for (auto handle : _render_entities)
        {
            log::debug("setting animation for child");
            const auto render_entity = rem[handle];
            contract_assert(render_entity);

            const auto skeleton = sm[render_entity->skeleton_handle()];
            contract_assert(skeleton);

            auto animation_data = _animation_data.find(handle);
            contract_assert(animation_data != std::ranges::cend(_animation_data));

            auto &[controller, hit_boxes, ragdoll_rigid_bodies] = animation_data->second;
            controller = {std::addressof(*skeleton), std::addressof(skeleton->animation(animation_name)), play_mode};
            hit_boxes.resize(std::ranges::size(controller->bone_data()));
            ragdoll_rigid_bodies.clear();
        }
    }

    auto Entity::update(Duration delta) -> void
    {
        const auto &[ps, rem, sm, em] = services<PhysicsSystem, RenderEntityManager, SkeletonManager, EntityManager>();

        for (auto &[render_entity_handle, animation_data] : _animation_data)
        {
            auto &[controller, hit_boxes, ragdoll_rigid_bodies] = animation_data;

            if (!controller)
            {
                continue;
            }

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

            if (!std::ranges::empty(hit_boxes))
            {
                const auto nodes = skeleton->nodes();
                const auto parent_transforms = controller->parent_transforms();

                for (const auto &[index, rb_handle] : std::views::enumerate(hit_boxes))
                {
                    if (static_cast<std::size_t>(index) >= std::ranges::size(parent_transforms) &&
                        static_cast<std::size_t>(index) >= std::ranges::size(nodes))
                    {
                        break;
                    }

                    if (const auto rb = ps[rb_handle]; rb)
                    {
                        const auto parent = *nodes[index].parent;

                        rb->set_local_transform(bone_hitbox(
                            parent_transforms[parent].position,
                            parent_transforms[index].position,
                            rb->local_transform().rotation));
                    }
                }
            }
            else if (!std::ranges::empty(ragdoll_rigid_bodies))
            {
                for (const auto &[index, handle] : std::views::enumerate(ragdoll_rigid_bodies))
                {
                    if (const auto rb = ps[handle]; rb)
                    {
                        controller->set_transform(index, rb->transform());
                    }
                }
            }

            controller->update(delta);

            for (const auto &[render_entity_handle, attachment_data] : _bone_attachments)
            {
                for (const auto &[bone_index, entity_handle] : attachment_data)
                {
                    const auto entity = em[entity_handle];
                    contract_assert(entity);

                    const auto animation_data = _animation_data.find(render_entity_handle);
                    contract_assert(animation_data != std::ranges::cend(_animation_data));

                    entity->set_parent_transform(
                        _transform * animation_data->second.controller->parent_transforms()[bone_index]);
                }
            }
        }
    }

    auto Entity::bone_data(RenderEntityHandle handle) const -> std::span<const Transform>
    {
        auto animation_data = _animation_data.find(handle);
        contract_assert(animation_data != std::ranges::cend(_animation_data));

        return animation_data != std::ranges::cend(_animation_data) && animation_data->second.controller
                   ? animation_data->second.controller->bone_data()
                   : std::span<const Transform>{};
    }

    auto Entity::parent_bone_transforms(RenderEntityHandle handle) const -> std::span<const Transform>
    {
        auto animation_data = _animation_data.find(handle);
        contract_assert(animation_data != std::ranges::cend(_animation_data));

        return animation_data != std::ranges::cend(_animation_data) && animation_data->second.controller
                   ? animation_data->second.controller->parent_transforms()
                   : std::span<const Transform>{};
    }

    auto Entity::enable_ragdoll() -> void
    {
        if (_is_ragdoll)
        {
            return;
        }

        _is_ragdoll = true;

        auto &&[ps, sm, rem] = services<PhysicsSystem, SkeletonManager, RenderEntityManager>();

        for (auto &[render_entity_handle, animation_data] : _animation_data)
        {
            auto &[controller, hit_boxes, ragdoll_rigid_bodies] = animation_data;
            contract_assert(controller);
            controller->enable_manual(_transform);

            for (const auto rb_handle : hit_boxes)
            {
                if (const auto rb = ps[rb_handle]; rb)
                {
                    rb->set_state(ObjectLayer::PROP, MotionType::DYNAMIC);
                }
            }

            ragdoll_rigid_bodies = std::exchange(hit_boxes, std::vector<RigidBodyHandle>{});

            const auto render_entity = rem[render_entity_handle];
            contract_assert(render_entity);

            const auto skeleton = sm[render_entity->skeleton_handle()];
            contract_assert(skeleton);

            for (const auto &[index, rb_handle] : std::views::enumerate(ragdoll_rigid_bodies))
            {
                if (rb_handle)
                {
                    auto i = index;
                    auto parent_rb = RigidBodyHandle{};

                    while (i != 0zu)
                    {
                        const auto &node = skeleton->node(i);
                        if (const auto parent_index = node.parent; parent_index)
                        {
                            if (ragdoll_rigid_bodies[*parent_index])
                            {
                                parent_rb = ragdoll_rigid_bodies[*parent_index];
                                break;
                            }
                            i = *parent_index;
                        }
                        else
                        {
                            break;
                        }
                    }

                    if (parent_rb)
                    {
                        ps.create_constraint(parent_rb, rb_handle);
                    }
                }
            }
        }
    }

    auto Entity::attach_to_bone(RenderEntityHandle render_entity_handle, std::string_view bone_name, EntityHandle entity_handle) -> void
    {
        const auto &[rem, sm, em] = services<RenderEntityManager, SkeletonManager, EntityManager>();

        const auto render_entity = rem[render_entity_handle];
        contract_assert(render_entity);

        const auto skeleton = sm[render_entity->skeleton_handle()];
        contract_assert(skeleton);

        const auto node_index = skeleton->node_index(bone_name);
        contract_assert(node_index);

        const auto entity = em[entity_handle];
        contract_assert(entity);

        const auto animation_data = _animation_data.find(render_entity_handle);
        contract_assert(animation_data != std::ranges::cend(_animation_data));

        entity->set_parent_transform(_transform * animation_data->second.controller->parent_transforms()[*node_index]);

        _bone_attachments[render_entity_handle].emplace_back(*node_index, entity_handle);
    }
}