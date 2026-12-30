#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>
#include <string>

#include "animation/skeleton_manager.h"
#include "core/service_locator.h"
#include "graphics/mesh_manager.h"
#include "graphics/mesh_view.h"
#include "math/aabb.h"
#include "math/matrix4.h"
#include "math/quaternion.h"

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
            post(_current_animation);

        constexpr auto update_bones() -> std::span<const Matrix4>;

        constexpr auto bone_data() const -> std::span<const Matrix4>;
        constexpr auto current_animation() const -> Animation const *;
        constexpr auto current_keyframe() const -> std::size_t;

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
        std::vector<Matrix4> _bone_data;
        Animation const *_current_animation;
        std::size_t _current_keyframe;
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
          _current_animation{},
          _current_keyframe{}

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

        _current_animation = std::addressof(skeleton->animation(animation_name));
    }

    constexpr auto RenderEntity::update_bones() -> std::span<const Matrix4>
    {
        if (!_skeleton_handle)
        {
            return {};
        }

        const auto &[sm] = services<SkeletonManager>();

        const auto skeleton = sm[_skeleton_handle];
        contract_assert(skeleton);

        if (std::ranges::size(_bone_data) != std::ranges::size(skeleton->nodes()))
        {
            _bone_data.resize(std::ranges::size(skeleton->nodes()));
        }

        auto parent_transforms = std::vector<Matrix4>(std::ranges::size(_bone_data));
        parent_transforms.front() = skeleton->nodes()[0zu].bind_local;
        _bone_data[0zu] = parent_transforms[0zu] * skeleton->nodes()[0zu].inverse_bind;

        [[maybe_unused]] auto keyframes_total = 1zu;

        for (const auto &[index, node] : std::views::enumerate(skeleton->nodes()) | std::views::drop(1zu))
        {
            auto animation_transform = node.bind_local;
            if (_current_animation)
            {
                const auto keyframes = _current_animation->keyframes(node.name);
                if (!std::ranges::empty(keyframes) && _current_keyframe < std::ranges::size(keyframes))
                {
                    animation_transform = keyframes[_current_keyframe].transform;
                    keyframes_total = std::max(std::ranges::size(keyframes), keyframes_total);
                }
            }

            parent_transforms[index] = parent_transforms[*node.parent] * animation_transform;
            _bone_data[index] = parent_transforms[index] * node.inverse_bind;
        }

        _current_keyframe = (_current_keyframe + 1zu) % keyframes_total;

        return _bone_data;
    }

    constexpr auto RenderEntity::bone_data() const -> std::span<const Matrix4>
    {
        return _bone_data;
    }

    constexpr auto RenderEntity::current_animation() const -> Animation const *
    {
        return _current_animation;
    }

    constexpr auto RenderEntity::current_keyframe() const -> std::size_t
    {
        return _current_keyframe;
    }

}