#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string>

#include "animation/animation_controller.h"
#include "animation/skeleton_manager.h"
#include "core/clock.h"
#include "core/service_locator.h"
#include "graphics/mesh_manager.h"
#include "graphics/mesh_view.h"
#include "math/aabb.h"
#include "math/quaternion.h"
#include "math/transform.h"

namespace ufps
{
    namespace impl
    {
        constexpr auto calculate_aabb(ufps::MeshView mesh_view) -> ufps::AABB
        {
            const auto vertices = ufps::service<ufps::MeshManager>().vertex_data(mesh_view);

            auto initial_aabb = ufps::AABB{
                .min = {std::numeric_limits<float>::max()},
                .max = {std::numeric_limits<float>::lowest()}};

            return std::ranges::fold_left(
                vertices,
                initial_aabb,
                [](const auto &a, const auto &b)
                {
                    return ufps::AABB{
                        .min = {
                            std::min(a.min.x, b.position.x),
                            std::min(a.min.y, b.position.y),
                            std::min(a.min.z, b.position.z),
                        },
                        .max = {
                            std::max(a.max.x, b.position.x),
                            std::max(a.max.y, b.position.y),
                            std::max(a.max.z, b.position.z),
                        }};
                });
        }
    }

    class RenderEntity
    {
    public:
        constexpr RenderEntity(
            std::string group_name,
            MeshView mesh_view,
            std::uint64_t albedo_texture_bindless_handle,
            std::uint64_t normal_texture_bindless_handle,
            std::uint64_t specular_texture_bindless_handle,
            std::uint64_t roughness_texture_bindless_handle,
            std::uint64_t ao_texture_bindless_handle,
            std::uint64_t emissive_texture_bindless_handle,
            bool normal_compressed,
            float opacity,
            float emissive_intensity,
            SkeletonHandle skeleton_handle = {});

        constexpr auto group_name() const -> std::string_view;
        constexpr auto mesh_view() const -> MeshView;
        constexpr auto albedo_texture_bindless_handle() const -> std::uint64_t;
        constexpr auto normal_texture_bindless_handle() const -> std::uint64_t;
        constexpr auto specular_texture_bindless_handle() const -> std::uint64_t;
        constexpr auto roughness_texture_bindless_handle() const -> std::uint64_t;
        constexpr auto ao_texture_bindless_handle() const -> std::uint64_t;
        constexpr auto emissive_texture_bindless_handle() const -> std::uint64_t;
        constexpr auto normal_compressed() const -> bool;
        constexpr auto opacity() const -> float;
        constexpr auto emissive_intensity() const -> float;
        constexpr auto aabb() const -> const AABB &;
        constexpr auto skeleton_handle() const -> SkeletonHandle;

        constexpr auto play_animation(std::string_view animation_name) -> void //
            post(_animation_controller);

        constexpr auto update(Duration delta) -> void;

        constexpr auto bone_data() const -> std::span<const Transform>;
        constexpr auto parent_bone_transforms() const -> std::span<const Transform>;

    private:
        std::string _group_name;
        MeshView _mesh_view;
        std::uint64_t _albedo_texture_bindless_handle;
        std::uint64_t _normal_texture_bindless_handle;
        std::uint64_t _specular_texture_bindless_handle;
        std::uint64_t _roughness_texture_bindless_handle;
        std::uint64_t _ao_texture_bindless_handle;
        std::uint64_t _emissive_texture_bindless_handle;
        bool _normal_compressed;
        float _opacity;
        float _emissive_intensity;
        AABB _aabb;
        SkeletonHandle _skeleton_handle;
        std::optional<AnimationController> _animation_controller;
    };

    constexpr RenderEntity::RenderEntity(
        std::string group_name,
        MeshView mesh_view,
        std::uint64_t albedo_texture_bindless_handle,
        std::uint64_t normal_texture_bindless_handle,
        std::uint64_t specular_texture_bindless_handle,
        std::uint64_t roughness_texture_bindless_handle,
        std::uint64_t ao_texture_bindless_handle,
        std::uint64_t emissive_texture_bindless_handle,
        bool normal_compressed,
        float opacity,
        float emissive_intensity,
        SkeletonHandle skeleton_handle)
        : _group_name{group_name},
          _mesh_view{mesh_view},
          _albedo_texture_bindless_handle{albedo_texture_bindless_handle},
          _normal_texture_bindless_handle{normal_texture_bindless_handle},
          _specular_texture_bindless_handle{specular_texture_bindless_handle},
          _roughness_texture_bindless_handle{roughness_texture_bindless_handle},
          _ao_texture_bindless_handle{ao_texture_bindless_handle},
          _emissive_texture_bindless_handle{emissive_texture_bindless_handle},
          _normal_compressed{normal_compressed},
          _opacity{opacity},
          _emissive_intensity{emissive_intensity},
          _aabb{impl::calculate_aabb(mesh_view)},
          _skeleton_handle{skeleton_handle},
          _animation_controller{}

    {
    }

    constexpr auto RenderEntity::group_name() const -> std::string_view
    {
        return _group_name;
    }

    constexpr auto RenderEntity::mesh_view() const -> MeshView
    {
        return _mesh_view;
    }

    constexpr auto RenderEntity::albedo_texture_bindless_handle() const -> std::uint64_t
    {
        return _albedo_texture_bindless_handle;
    }

    constexpr auto RenderEntity::normal_texture_bindless_handle() const -> std::uint64_t
    {
        return _normal_texture_bindless_handle;
    }

    constexpr auto RenderEntity::specular_texture_bindless_handle() const -> std::uint64_t
    {
        return _specular_texture_bindless_handle;
    }

    constexpr auto RenderEntity::roughness_texture_bindless_handle() const -> std::uint64_t
    {
        return _roughness_texture_bindless_handle;
    }

    constexpr auto RenderEntity::ao_texture_bindless_handle() const -> std::uint64_t
    {
        return _ao_texture_bindless_handle;
    }

    constexpr auto RenderEntity::emissive_texture_bindless_handle() const -> std::uint64_t
    {
        return _emissive_texture_bindless_handle;
    }

    constexpr auto RenderEntity::normal_compressed() const -> bool
    {
        return _normal_compressed;
    }

    constexpr auto RenderEntity::opacity() const -> float
    {
        return _opacity;
    }

    constexpr auto RenderEntity::emissive_intensity() const -> float
    {
        return _emissive_intensity;
    }

    constexpr auto RenderEntity::aabb() const -> const AABB &
    {
        return _aabb;
    }

    constexpr auto RenderEntity::skeleton_handle() const -> SkeletonHandle
    {
        return _skeleton_handle;
    }

    constexpr auto RenderEntity::play_animation(std::string_view animation_name) -> void
    {
        const auto &[sm] = services<SkeletonManager>();

        const auto skeleton = sm[_skeleton_handle];
        contract_assert(skeleton);

        _animation_controller = std::make_optional<AnimationController>(std::addressof(*skeleton), std::addressof(skeleton->animation(animation_name)));
    }

    constexpr auto RenderEntity::update(Duration delta) -> void
    {
        if (!_animation_controller)
        {
            return;
        }

        _animation_controller->update(delta);
    }

    constexpr auto RenderEntity::bone_data() const -> std::span<const Transform>
    {
        return _animation_controller ? _animation_controller->bone_data() : std::span<const Transform>{};
    }

    constexpr auto RenderEntity::parent_bone_transforms() const -> std::span<const Transform>
    {
        return _animation_controller ? _animation_controller->parent_transform() : std::span<Transform>{};
    }

}