#include "core/scene.h"

#include <algorithm>
#include <deque>
#include <ios>
#include <optional>
#include <ranges>
#include <type_traits>
#include <vector>

#include "core/entity.h"
#include "core/entity_manager.h"
#include "core/light_manager.h"
#include "core/post_processing_options.h"
#include "core/render_entity.h"
#include "core/render_entity_manager.h"
#include "core/service_locator.h"
#include "core/sparse_set.h"
#include "graphics/color.h"
#include "graphics/decal.h"
#include "graphics/mesh_manager.h"
#include "graphics/point_light.h"
#include "graphics/texture_manager.h"
#include "log.h"
#include "math/matrix4.h"
#include "math/ray.h"
#include "math/transform.h"
#include "math/utils.h"
#include "math/vector3.h"
#include "math/vector4.h"
#include "physics/physics_layers.h"
#include "physics/physics_system.h"
#include "utils/string_unordered_map.h"

namespace ufps
{
    Scene::Scene(const Description &description)
        : _post_processing_options{description.post_processing_options},
          _static_entities{},
          _dynamic_entities{},
          _gun{},
          _ambient{description.ambient},
          _decals{100zu},
          _next_decal{std::ranges::begin(_decals)},
          _decals_full{false},
          _is_static_dirty{false}
    {
        auto &&[em, rem, ps, lm, cm] = services<EntityManager, RenderEntityManager, PhysicsSystem, LightManager, CameraManager>();

        auto lookup = StringUnorderedMap<EntityHandle>{};

        for (const auto &entity_description : description.entities)
        {
            const auto new_entity_handle = em.insert({entity_description.name, entity_description.type, {}, entity_description.transform});

            auto new_entity = em[new_entity_handle];
            new_entity->set_transform(entity_description.transform);

            new_entity->set_emissive_strength(entity_description.emissive_strength);

            for (const auto &group_name : entity_description.render_entities)
            {
                new_entity->add_render_entities(rem[group_name]);
            }

            for (const auto &rb_desc : entity_description.rigid_bodies)
            {
                const auto rb = ps.create_rigid_body(rb_desc, new_entity_handle);
                new_entity->add_rigid_body(rb);
            }

            if (entity_description.can_intersect_ray)
            {
                new_entity->set_ray_intersect_rigid_bodies(ps.create_meshes(
                    BroadPhaseLayer::STATIC, ObjectLayer::LEVEL_GEOMETRY, MotionType::STATIC, new_entity_handle));
            }

            if (entity_description.camera)
            {
                const auto camera_handle = cm.insert(*entity_description.camera);
                new_entity->set_camera(camera_handle);
            }

            if (entity_description.light)
            {
                const auto light_handle = lm.insert(*entity_description.light);
                new_entity->set_light(light_handle);
            }

            if (new_entity->name() == "gun")
            {
                _gun = new_entity_handle;
            }
            else
            {
                add(new_entity_handle);
            }
            lookup[entity_description.name] = new_entity_handle;
        }

        for (const auto &entity_description : description.entities)
        {
            const auto &entity = lookup[entity_description.name];

            for (const auto &child : entity_description.children)
            {
                if (em[entity]->name() == "player" && child == "gun" && _gun)
                {
                    em[entity]->add_child(_gun);
                    continue;
                }
                const auto child_handle = lookup.find(child);
                ensure(child_handle != std::ranges::cend(lookup), "child {} not found", child);

                em[entity]->add_child(child_handle->second);
            }
        }
    }

    auto Scene::add(EntityHandle handle) -> void
    {
        const auto entity = service<EntityManager>()[handle];
        contract_assert(entity);

        if (entity->type() == EntityType::DYNAMIC)
        {
            _dynamic_entities.push_back(handle);
        }
        else
        {
            _static_entities.push_back(handle);
            set_is_static_dirty();
        }
    }

    auto Scene::dynamic_entities() const -> std::span<const EntityHandle>
    {
        return _dynamic_entities;
    }

    auto Scene::static_entities() const -> std::span<const EntityHandle>
    {
        return _static_entities;
    }

    auto Scene::gun() const -> EntityHandle
    {
        return _gun;
    }

    auto Scene::description() -> Description
    {
        const auto &[em, cm] = services<EntityManager, CameraManager>();

        auto entities = std::views::concat(static_entities(), dynamic_entities()) |
                        std::views::filter([&](auto &e)
                                           { return !!em[e]; }) |
                        std::views::transform([&](auto e)
                                              { return em[e]->description(); }) |
                        std::ranges::to<std::vector>();

        if (const auto gun = em[_gun]; gun)
        {
            entities.push_back(gun->description());
        }

        return Description{
            .post_processing_options = _post_processing_options,
            .ambient = _ambient,
            .entities = std::move(entities)};
    }

    auto Scene::remove(EntityHandle handle) -> void
    {
        const auto &[ps, cm, em] = services<PhysicsSystem, CameraManager, EntityManager>();

        const auto entity = em[handle];
        contract_assert(entity);

        ps.remove(entity->rigid_bodies());
        ps.remove(entity->ray_intersect_rigid_bodies());

        if (entity->camera())
        {
            cm.remove(entity->camera());
        }

        if (entity->type() == EntityType::DYNAMIC)
        {
            std::erase(_dynamic_entities, handle);
        }
        else
        {
            std::erase(_static_entities, handle);
            set_is_static_dirty();
        }
    }

    auto Scene::decals() const -> std::span<const Decal>
    {
        const auto begin = std::ranges::cbegin(_decals);
        const auto end = _decals_full ? std::ranges::cend(_decals) : _next_decal;

        return {begin, end};
    }

    auto Scene::add_decal(const Transform &transform, std::string_view decal_texture) -> void
    {
        const auto &tm = service<TextureManager>();

        const auto mat = Matrix4{transform};
        const auto pos = transform.position;
        const auto normal = Vector3::normalize({mat[4], mat[5], mat[6]});

        if (std::ranges::none_of(
                _decals,
                [pos, normal](const auto &mat)
                {
                    const auto decal_pos = Vector3{mat[12], mat[13], mat[14]};
                    const auto decal_normal = Vector3::normalize({mat[4], mat[5], mat[6]});

                    const auto distance = Vector3::distance(pos, decal_pos);
                    const auto normal_alignment = Vector3::dot(normal, decal_normal);

                    return distance < .01f && normal_alignment > .95f;
                },
                &Decal::transform))
        {
            *_next_decal = Decal{transform, tm.bindless_handle(decal_texture)};
            ++_next_decal;

            if (_next_decal == std::ranges::cend(_decals))
            {
                _decals_full = true;
                _next_decal = std::ranges::begin(_decals);
            }
        }
    }

    auto Scene::check_and_reset_static_dirty() -> bool
    {
        return std::exchange(_is_static_dirty, false);
    }

    auto Scene::set_is_static_dirty() -> void
    {
        _is_static_dirty = true;
    }

}
