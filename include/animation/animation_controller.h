#pragma once

#include <algorithm>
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
        enum class PlayMode
        {
            SINGLE,
            LOOP,
        };

        constexpr AnimationController(Skeleton const *skeleton, Animation const *animation, PlayMode play_mode);

        constexpr auto update(Duration delta) -> void;

        constexpr auto bone_data() const -> std::span<const Transform>;

        constexpr auto parent_transforms() const -> std::span<const Transform>;

        constexpr auto set_parent_transforms(std::span<const Transform> transforms) -> void //
            pre(_is_manual)                                                                 //
            pre(std::ranges::size(transforms) == std::ranges::size(_parent_transforms));

        constexpr auto enable_manual() -> void;

    private:
        Duration _accumulated;
        Skeleton const *_skeleton;
        Animation const *_animation;
        std::vector<Transform> _bone_data;
        std::vector<Transform> _parent_transforms;
        std::size_t _current_keyframe;
        PlayMode _play_mode;
        bool _is_manual;
    };

    constexpr AnimationController::AnimationController(Skeleton const *skeleton, Animation const *animation, PlayMode play_mode)
        : _accumulated{},
          _skeleton{skeleton},
          _animation{animation},
          _bone_data{std::ranges::size(_skeleton->nodes())},
          _parent_transforms{std::ranges::size(_skeleton->nodes())},
          _current_keyframe{},
          _play_mode{play_mode},
          _is_manual{false}
    {
        _parent_transforms.front() = _skeleton->nodes()[0zu].bind_local;
        _bone_data[0zu] = _parent_transforms.front() * _skeleton->nodes()[0zu].inverse_bind;
    }

    constexpr auto AnimationController::update(Duration delta) -> void
    {
        if (_is_manual)
        {
            return;
        }

        const auto frame_duration = _animation->frame_duration().count();
        const auto keyframes_count = _animation->keyframes_count();

        if (_play_mode == PlayMode::SINGLE && _current_keyframe == keyframes_count - 1zu)
        {
            return;
        }

        _accumulated += delta;

        while (_accumulated.count() >= frame_duration)
        {
            ++_current_keyframe;
            _accumulated -= _animation->frame_duration();

            if (_play_mode == PlayMode::SINGLE && _current_keyframe == keyframes_count - 1zu)
            {
                break;
            }

            _current_keyframe = (_current_keyframe + 1zu) % keyframes_count;
        }

        const auto next_frame = (_current_keyframe + 1zu) % keyframes_count;
        const auto interp_amount = static_cast<float>(_accumulated.count() / frame_duration);

        for (const auto &[index, node] : std::views::enumerate(_skeleton->nodes()) | std::views::drop(1zu))
        {
            auto animation_transform = node.bind_local;

            const auto keyframes = _animation->keyframes(node.name);
            if (!std::ranges::empty(keyframes))
            {
                const auto num_frames = std::ranges::size(keyframes);
                if (_current_keyframe < num_frames - 1zu)
                {
                    animation_transform = Transform::interpolate(
                        interp_amount,
                        keyframes[_current_keyframe].transform,
                        keyframes[next_frame].transform);
                }
                else
                {
                    // the percentage of the whole animation in terms of animation->keyframes_count()
                    const auto animation_pct = _current_keyframe / static_cast<float>(keyframes_count);
                    // compute the current frame for this channel
                    const auto current_frame = static_cast<std::size_t>(std::floor(num_frames * animation_pct));
                    if (current_frame < num_frames - 2zu)
                    {
                        animation_transform = Transform::interpolate(
                            animation_pct,
                            keyframes[current_frame].transform,
                            keyframes[current_frame + 1zu].transform);
                    }
                    else
                    {
                        animation_transform = keyframes[current_frame].transform;
                    }
                }
            }

            _parent_transforms[index] = _parent_transforms[*node.parent] * animation_transform;
            _bone_data[index] = _parent_transforms[index] * node.inverse_bind;
        }
    }

    constexpr auto AnimationController::bone_data() const -> std::span<const Transform>
    {
        return _bone_data;
    }

    constexpr auto AnimationController::parent_transforms() const -> std::span<const Transform>
    {
        return _parent_transforms;
    }

    constexpr auto AnimationController::set_parent_transforms(std::span<const Transform> transforms) -> void
    {
        std::ranges::copy(transforms, std::ranges::begin(_parent_transforms));
        _bone_data.front() = {};

        for (const auto &[index, node] : std::views::enumerate(_skeleton->nodes()))
        {
            _bone_data[index] = _parent_transforms[index] * node.inverse_bind;
        }
    }

    constexpr auto AnimationController::enable_manual() -> void
    {
        _is_manual = true;
    }
}