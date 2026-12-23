#include "animation/animation.h"

#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "animation/keyframe.h"

namespace ufps
{
    Animation::Animation(std::string name, KeyframeData keyframe_data)
        : _name{name},
          _keyframe_data{std::move(keyframe_data)}
    {
    }

    auto Animation::name() const -> std::string_view
    {
        return _name;
    }

    auto Animation::keyframes(std::string_view name) const -> std::span<const Keyframe>
    {
        auto keyframes = _keyframe_data.find(name);
        return keyframes->second;
    }
}