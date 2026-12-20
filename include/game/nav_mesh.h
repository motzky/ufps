#pragma once

#include <contracts>
#include <cstddef>
#include <optional>
#include <ranges>
#include <span>
#include <unordered_map>
#include <vector>

#include "math/aabb.h"
#include "math/vector3.h"

namespace ufps
{
    class NavMesh
    {
    public:
        struct Node
        {
            AABB box;
            Vector3 position;
        };

        NavMesh();

        auto nodes() const -> std::span<const Node>;

        auto edges(std::size_t node_index) const -> std::span<const std::size_t> //
            pre(node_index < std::ranges::size(_nodes));

        auto route(std::size_t start_node_index, std::size_t end_node_index) -> std::optional<std::vector<Node>>;

        auto node(const Vector3 &position) const -> std::optional<std::size_t>;

    private:
        std::vector<Node> _nodes;
        std::unordered_map<std::size_t, std::vector<std::size_t>> _edges;
    };
}