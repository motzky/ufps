#pragma once

#include <algorithm>
#include <deque>
#include <ios>
#include <optional>
#include <ranges>
#include <span>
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

        Scene(const Description &description);

        auto add(EntityHandle handle) -> void;

        auto all_entities() const;
        auto dynamic_entities() const -> std::span<const EntityHandle>;
        auto static_entities() const -> std::span<const EntityHandle>;

        auto gun() const -> EntityHandle;

        auto &ambient_light(this auto &&self);

        auto &post_processing_options(this auto &&self);

        auto description() -> Description;

        auto remove(EntityHandle entity) -> void;

        auto decals() const -> std::span<const Decal>;

        auto add_decal(const Transform &transform, std::string_view decal_texture) -> void;

        auto check_and_reset_static_dirty() -> bool;

        auto set_is_static_dirty() -> void;

    private:
        PostProcessingOptions _post_processing_options;
        std::vector<EntityHandle> _static_entities;
        std::vector<EntityHandle> _dynamic_entities;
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
        bool _is_static_dirty;
    };

    auto &Scene::ambient_light(this auto &&self)
    {
        return self._ambient;
    }

    auto &Scene::post_processing_options(this auto &&self)
    {
        return self._post_processing_options;
    }

    inline auto Scene::all_entities() const
    {
        return std::views::concat(static_entities(), dynamic_entities());
    }

}