#include "animation/skeleton.h"

#include <algorithm>
#include <format>
#include <ranges>
#include <sstream>
#include <string_view>
#include <vector>

#include "animation/animation.h"
#include "math/matrix4.h"
#include "utils/formatter.h"
#include "utils/string_unordered_map.h"

namespace
{
    auto extract_animation_names(ufps::StringUnorderedMap<ufps::Animation> animations) -> std::vector<std::string>
    {
        return std::views::keys(animations) |
               std::views::transform([](const auto &e)
                                     { return std::string{e}; }) |
               std::ranges::to<std::vector>();
    }
}

namespace ufps
{

    auto Skeleton::Node::to_string() const -> std::string
    {
        return std::format("{} {}", name, parent.transform([](auto e)
                                                           { return std::to_string(e); })
                                              .value_or("<no name>"));
    }

    Skeleton::Skeleton(std::string_view name, std::vector<Node> nodes, StringUnorderedMap<Animation> animations)
        : _name{name},
          _nodes{std::move(nodes)},
          _animations{std::move(animations)},
          _animation_names{extract_animation_names(_animations)}
    {
    }

    Skeleton::Skeleton(std::string_view name, std::span<Node> nodes, StringUnorderedMap<Animation> animations)
        : _name{name},
          _nodes{std::ranges::cbegin(nodes), std::ranges::cend(nodes)},
          _animations{std::move(animations)},
          _animation_names{extract_animation_names(_animations)}
    {
    }

    auto Skeleton::name() const -> std::string_view
    {
        return _name;
    }

    auto Skeleton::node(std::size_t index) const -> const Node &
    {
        return _nodes[index];
    }

    auto Skeleton::validate() const -> bool
    {
        if (std::ranges::empty(_nodes))
        {
            return false;
        }

        if (_nodes.front().parent)
        {
            return false;
        }

        return std::ranges::all_of(
            std::views::enumerate(_nodes) | std::views::drop(1zu),
            [](const auto &e)
            {
                const auto &[index, node] = e;
                return node.parent && *(node.parent) < static_cast<std::size_t>(index);
            });
    }

    auto Skeleton::to_string() const -> std::string
    {
        auto ss = std::stringstream{};

        ss << std::format("skeleton: {}\n", _name);

        for (const auto &node : _nodes)
        {
            ss << std::format("{}\n", node);
        }

        return ss.str();
    }

    auto Skeleton::node_index(std::string_view name) const -> std::optional<std::size_t>
    {
        const auto node = std::ranges::find(_nodes, name, &Node::name);
        return node == std::ranges::cend(_nodes) ? std::nullopt : std::make_optional(std::ranges::distance(std::ranges::cbegin(_nodes), node));
    }

    auto Skeleton::nodes() const -> std::span<const Node>
    {
        return _nodes;
    }

    auto Skeleton::animation(std::string_view name) const -> const Animation &
    {
        auto animation = _animations.find(name);
        return animation->second;
    }

    auto Skeleton::animation_names() const -> std::span<const std::string>
    {
        return _animation_names;
    }

}