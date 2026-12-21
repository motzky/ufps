#include "animation/skeleton.h"

#include <algorithm>
#include <format>
#include <ranges>
#include <sstream>
#include <string_view>
#include <vector>

#include "math/matrix4.h"
#include "utils/formatter.h"

namespace ufps
{

    auto Skeleton::Node::to_string() const -> std::string
    {
        return std::format("{} {}", name, parent.transform([](auto e)
                                                           { return std::to_string(e); })
                                              .value_or("<no name>"));
    }

    Skeleton::Skeleton(std::string_view name, std::vector<Node> nodes)
        : _name{name},
          _nodes{std::move(nodes)}
    {
    }

    Skeleton::Skeleton(std::string_view name, std::span<Node> nodes)
        : _name{name},
          _nodes{std::ranges::cbegin(nodes), std::ranges::cend(nodes)}
    {
    }

    Skeleton::Skeleton(const Description &desc)
        : Skeleton{desc.name, desc.nodes}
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

    auto Skeleton::description() const -> Description
    {
        return {
            .name = _name,
            .nodes = _nodes};
    }

    auto Skeleton::nodes() const -> std::span<const Node>
    {
        return _nodes;
    }
}