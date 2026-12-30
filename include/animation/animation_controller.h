#pragma once

#include <ranges>
#include <span>
#include <vector>

#include "animation/animation.h"
#include "animation/skeleton.h"
#include "core/clock.h"
#include "math/matrix4.h"

namespace ufps
{

    class AnimationController
    {
    public:
        constexpr AnimationController(Skeleton const *skeleton, Animation const *animation);

        constexpr auto update(Duration delta) -> void;

        constexpr auto bone_data() const -> std::span<const Matrix4>;

        constexpr auto parent_transform() const -> std::span<const Matrix4>;

    private:
        Duration _accumulated;
        Skeleton const *_skeleton;
        Animation const *_animation;
        std::vector<Matrix4> _bone_data;
        std::vector<Matrix4> _parent_transforms;
        std::size_t _current_keyframe;
    };

    constexpr AnimationController::AnimationController(Skeleton const *skeleton, Animation const *animation)
        : _accumulated{},
          _skeleton{skeleton},
          _animation{animation},
          _bone_data(std::ranges::size(_skeleton->nodes())),
          _parent_transforms(std::ranges::size(_skeleton->nodes())),
          _current_keyframe{}
    {
        _parent_transforms.front() = _skeleton->nodes()[0zu].bind_local;
        _bone_data[0zu] = _parent_transforms.front() * _skeleton->nodes()[0zu].inverse_bind;
    }

    constexpr auto AnimationController::update(Duration delta) -> void
    {
        _accumulated += delta;

        auto keyframes_total = static_cast<std::size_t>(_animation->frame_count());

        for (const auto &[index, node] : std::views::enumerate(_skeleton->nodes()) | std::views::drop(1zu))
        {
            auto animation_transform = node.bind_local;

            const auto keyframes = _animation->keyframes(node.name);
            if (!std::ranges::empty(keyframes) && _current_keyframe < std::ranges::size(keyframes))
            {
                animation_transform = keyframes[_current_keyframe].transform;
                keyframes_total = std::max(std::ranges::size(keyframes), keyframes_total);
            }

            _parent_transforms[index] = _parent_transforms[*node.parent] * animation_transform;
            _bone_data[index] = _parent_transforms[index] * node.inverse_bind;
        }

        _current_keyframe = (_current_keyframe + 1zu) % keyframes_total;
    }

    constexpr auto AnimationController::bone_data() const -> std::span<const Matrix4>
    {
        return _bone_data;
    }

    constexpr auto AnimationController::parent_transform() const -> std::span<const Matrix4>
    {
        return _parent_transforms;
    }
}