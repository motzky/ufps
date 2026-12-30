#pragma once

#include <ranges>
#include <span>
#include <vector>

#include "animation/animation.h"
#include "animation/skeleton.h"
#include "core/clock.h"
#include "log.h"
#include "math/transform.h"

namespace ufps
{

    class AnimationController
    {
    public:
        constexpr AnimationController(Skeleton const *skeleton, Animation const *animation);

        constexpr auto update(Duration delta) -> void;

        constexpr auto bone_data() const -> std::span<const Transform>;

        constexpr auto parent_transform() const -> std::span<const Transform>;

    private:
        Duration _accumulated;
        Skeleton const *_skeleton;
        Animation const *_animation;
        std::vector<Transform> _bone_data;
        std::vector<Transform> _parent_transforms;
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

        const auto frame_duration = _animation->frame_duration().count();

        for (const auto &[index, node] : std::views::enumerate(_skeleton->nodes()) | std::views::drop(1zu))
        {
            auto animation_transform = node.bind_local;

            const auto keyframes = _animation->keyframes(node.name);
            if (!std::ranges::empty(keyframes))
            {
                const auto num_frames = std::ranges::size(keyframes);
                if (_current_keyframe < num_frames)
                {
                    animation_transform = keyframes[_current_keyframe].transform;
                }
                else
                {
                    const auto pct = _current_keyframe / static_cast<float>(keyframes_total);
                    const auto current_frame = static_cast<std::size_t>(std::floor(num_frames * pct));
                    animation_transform = keyframes[current_frame].transform;
                }
            }

            _parent_transforms[index] = _parent_transforms[*node.parent] * animation_transform;
            _bone_data[index] = _parent_transforms[index] * node.inverse_bind;
        }

        while (_accumulated.count() >= frame_duration)
        {
            _current_keyframe = (_current_keyframe + 1zu) % keyframes_total;
            _accumulated -= _animation->frame_duration();
        }
    }

    constexpr auto AnimationController::bone_data() const -> std::span<const Transform>
    {
        return _bone_data;
    }

    constexpr auto AnimationController::parent_transform() const -> std::span<const Transform>
    {
        return _parent_transforms;
    }
}