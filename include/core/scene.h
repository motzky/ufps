#pragma once

#include <algorithm>
#include <deque>
#include <ios>
#include <optional>
#include <ranges>
#include <vector>

#include "core/camera_manager.h"
#include "core/entity.h"
#include "core/entity_manager.h"
#include "core/light_manager.h"
#include "core/post_processing_options.h"
#include "core/render_entity_manager.h"
#include "core/service_locator.h"
#include "core/sparse_set.h"
#include "graphics/color.h"
#include "graphics/decal.h"
#include "graphics/point_light.h"
#include "graphics/texture_manager.h"
#include "math/matrix4.h"
#include "math/ray.h"
#include "math/utils.h"
#include "math/vector3.h"
#include "math/vector4.h"
#include "physics/physics_system.h"

namespace ufps
{
    class Scene
    {
    public:
        struct Description
        {
            PostProcessingOptions post_processing_options;
            Color ambient;
            std::vector<Entity::Description> entities;
        };

        constexpr Scene(const Description &description);

        constexpr auto add(EntityHandle handle) -> void;

        constexpr auto entities() const -> std::span<const EntityHandle>;

        constexpr auto gun() const -> EntityHandle;

        constexpr auto &ambient_light(this auto &&self);

        constexpr auto &post_processing_options(this auto &&self);

        constexpr auto description(this auto &&self) -> Description;

        constexpr auto remove(EntityHandle entity) -> void;

        constexpr auto decals() const -> std::span<const Decal>;

        constexpr auto add_decal(const Transform &transform, std::string_view decal_texture) -> void;

    private:
        PostProcessingOptions _post_processing_options;
        std::vector<EntityHandle> _entities;
        EntityHandle _gun;
        Color _ambient;
        ToneMapOptions _tone_map_options;
        SSAOOptions _ssao_options;
        ExposureOptions _exposure_options;
        FogOptions _fog_options;
        ChromaticAberrationOptions _chromatic_aberration_options;
        VignetteOptions _vignette_options;
        FilmGrainOptions _film_grain_options;
        BloomOptions _bloom_options;
        std::vector<Decal> _decals;
        std::vector<Decal>::iterator _next_decal;
        bool _decals_full;
    };

    constexpr Scene::Scene(const Description &description)
        : _post_processing_options{description.post_processing_options},
          _entities{},
          _gun{},
          _ambient{description.ambient},
          _decals{100zu},
          _next_decal{std::ranges::begin(_decals)},
          _decals_full{false}
    {
        auto &&[em, rem, ps, lm, cm] = services<EntityManager, RenderEntityManager, PhysicsSystem, LightManager, CameraManager>();

        auto lookup = StringUnorderedMap<EntityHandle>{};

        for (const auto &entity_description : description.entities)
        {
            const auto new_entity_handle = em.insert({entity_description.name, {}, entity_description.transform});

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
                new_entity->set_ray_intersect_rigid_bodies(
                    ps.create_meshes(BroadPhaseLayer::STATIC, ObjectLayer::LEVEL_GEOMETRY, new_entity_handle));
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

    constexpr auto Scene::add(EntityHandle handle) -> void
    {
        _entities.push_back(handle);
    }

    constexpr auto Scene::entities() const -> std::span<const EntityHandle>
    {
        return _entities;
    }

    constexpr auto Scene::gun() const -> EntityHandle
    {
        return _gun;
    }

    constexpr auto &Scene::ambient_light(this auto &&self)
    {
        return self._ambient;
    }

    constexpr auto &Scene::post_processing_options(this auto &&self)
    {
        return self._post_processing_options;
    }

    constexpr auto Scene::description(this auto &&self) -> Description
    {
        const auto &[em, cm] = services<EntityManager, CameraManager>();

        auto entities = self._entities |
                        std::views::filter([&](auto &e)
                                           { return !!em[e]; }) |
                        std::views::transform([&](auto e)
                                              { return em[e]->description(); }) |
                        std::ranges::to<std::vector>();

        if (const auto gun = em[self._gun]; gun)
        {
            entities.push_back(gun->description());
        }

        return Description{
            .post_processing_options = self._post_processing_options,
            .ambient = self._ambient,
            .entities = std::move(entities)};
    }

    constexpr auto Scene::remove(EntityHandle handle) -> void
    {
        const auto iter = std::ranges::find(_entities, handle);
        contract_assert(iter != std::ranges::cend(_entities));

        const auto &[ps, cm, em] = services<PhysicsSystem, CameraManager, EntityManager>();

        const auto entity = em[handle];
        contract_assert(entity);

        ps.remove(entity->rigid_bodies());
        ps.remove(entity->ray_intersect_rigid_bodies());

        if (entity->camera())
        {
            cm.remove(entity->camera());
        }

        _entities.erase(iter);
    }

    constexpr auto Scene::decals() const -> std::span<const Decal>
    {
        const auto begin = std::ranges::cbegin(_decals);
        const auto end = _decals_full ? std::ranges::cend(_decals) : _next_decal;

        return {begin, end};
    }

    constexpr auto Scene::add_decal(const Transform &transform, std::string_view decal_texture) -> void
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

}