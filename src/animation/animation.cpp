#include "animation/animation.h"

#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "animation/keyframe.h"

namespace
{
    auto extract_node_names(const auto &keyframe_data) -> std::vector<std::string_view>
    {
        return std::views::keys(keyframe_data) |
               std::views::transform([](const auto &e)
                                     { return std::string_view{e}; }) |
               std::ranges::to<std::vector>();
    }
}

namespace ufps
{
    Animation::Animation(std::string name, KeyframeData keyframe_data)
        : _name{name},
          _keyframe_data{std::move(keyframe_data)},
          _node_names{extract_node_names(_keyframe_data)}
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

    auto Animation::node_names() const -> std::span<const std::string_view>
    {
        return _node_names;
    }
}