#include "animation/animation.h"

#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "animation/keyframe.h"
#include "core/clock.h"

namespace
{
    auto extract_node_names(const auto &keyframe_data) -> std::vector<std::string>
    {
        return std::views::keys(keyframe_data) |
               std::views::transform([](const auto &e)
                                     { return std::string{e}; }) |
               std::ranges::to<std::vector>();
    }

    auto get_keyframes_count(const auto &keyframe_data) -> std::size_t
    {
        const auto values = std::views::values(keyframe_data);
        const auto first = std::ranges::cbegin(values);
        return first == std::ranges::cend(values) ? 0zu : std::ranges::size(*first);
    }
}

namespace ufps
{
    Animation::Animation(std::string name, KeyframeData keyframe_data, Duration frame_duration, std::uint32_t frame_count)
        : _name{name},
          _keyframe_data{std::move(keyframe_data)},
          _node_names{extract_node_names(_keyframe_data)},
          _frame_duration{frame_duration},
          _frame_count{frame_count},
          _keyframes_count{get_keyframes_count(_keyframe_data)}
    {
    }

    auto Animation::name() const -> std::string_view
    {
        return _name;
    }

    auto Animation::keyframes(std::string_view name) const -> std::span<const Keyframe>
    {
        auto keyframes = _keyframe_data.find(name);
        return keyframes == std::ranges::cend(_keyframe_data) ? std::span<const Keyframe>{} : keyframes->second;
    }

    auto Animation::node_names() const -> std::span<const std::string>
    {
        return _node_names;
    }

    auto Animation::frame_duration() const -> Duration
    {
        return _frame_duration;
    }

    auto Animation::frame_count() const -> std::uint32_t
    {
        return _frame_count;
    }

    auto Animation::keyframes_count() const -> std::size_t
    {
        return _keyframes_count;
    }
}