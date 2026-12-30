#pragma once

#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "animation/keyframe.h"
#include "core/clock.h"
#include "utils/string_unordered_map.h"

namespace ufps
{
    namespace impl
    {
        auto all_keyframes_equal_length(const auto &keyframe_data) -> bool
        {
            const auto vec_lengths =
                std::views::values(keyframe_data) |
                std::views::transform([](const auto &e)
                                      { return std::ranges::size(e); });

            return std::ranges::adjacent_find(vec_lengths, std::ranges::not_equal_to()) == std::ranges::cend(vec_lengths);
        }
    }

    class Animation
    {
    public:
        using KeyframeData = StringUnorderedMap<std::vector<Keyframe>>;

        Animation(std::string name, KeyframeData keyframe_data, Duration frame_duration, std::uint32_t frame_count) //
            pre(frame_duration.count() > 0)                                                                         //
            pre(frame_count > 0u)                                                                                   //
            ;

        auto name() const -> std::string_view;
        auto keyframes(std::string_view name) const -> std::span<const Keyframe>;

        auto node_names() const -> std::span<const std::string>;

        auto frame_duration() const -> Duration;

        auto frame_count() const -> std::uint32_t;

        auto keyframes_count() const -> std::size_t;

    private:
        std::string _name;
        StringUnorderedMap<std::vector<Keyframe>> _keyframe_data;
        std::vector<std::string> _node_names;
        Duration _frame_duration;
        std::uint32_t _frame_count;
        std::size_t _keyframes_count;
    };
}