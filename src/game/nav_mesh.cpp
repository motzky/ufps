#include "game/nav_mesh.h"

#include <algorithm>
#include <contracts>
#include <cstddef>
#include <numeric>
#include <optional>
#include <queue>
#include <ranges>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "core/entity_manager.h"
#include "core/service_locator.h"
#include "math/vector3.h"
#include "physics/physics_system.h"

namespace
{
    auto simplify_route(std::vector<ufps::NavMesh::Node> route) -> std::vector<ufps::NavMesh::Node> //
        pre(std::ranges::size(route) >= 2zu)
    {
        if (std::ranges::size(route) == 2zu)
        {
            return route;
        }

        constexpr static auto sweep_radius = .3f;
        constexpr static auto offset = ufps::Vector3{0.f, 1.f, 0.f};
        const auto &[ps] = ufps::services<ufps::PhysicsSystem>();

        auto simple = std::vector{route.front()};

        auto last = std::ranges::cend(route) - 1zu;
        auto begin = std::ranges::cbegin(route);

        while (begin != std::ranges::cend(route) - 1zu)
        {
            if (ps.sweep(begin->position + offset, last->position + offset, sweep_radius))
            {
                --last;
            }
            else
            {
                simple.push_back(*last);
                begin = last;
                last = std::ranges::cend(route) - 1zu;
            }
        }

        return simple;
    }
}

namespace ufps
{
    NavMesh::NavMesh()
        : _nodes{},
          _edges{}
    {
        const auto &[em] = services<EntityManager>();

        _nodes = em.data() |
                 std::views::filter([](const auto &e)
                                    { return e.name().starts_with("floor") && e.name() != "floor"; }) |
                 std::views::transform(
                     [](const auto &e)
                     {
                         auto half_adj = (e.aabb().max + e.aabb().min) * .5f;
                         half_adj.y = 0.f;

                         auto box = e.aabb();
                         box.min -= half_adj;
                         box.max -= half_adj;
                         return Node{.box = box, .position = e.transform().position + half_adj};
                     }) |
                 std::ranges::to<std::vector>();

        const auto width = static_cast<int>(std::sqrt(std::ranges::size(_nodes)));
        log::debug("width: {} count: {}", width, std::ranges::size(_nodes));

        static int index_range[] = {-1, 0, 1};

        for (auto x = 0; x < width; ++x)
        {
            for (auto y = 0; y < width; ++y)
            {
                const auto index = x + (y * width);
                for (const auto &pair : std::views::cartesian_product(index_range, index_range))
                {
                    const auto &[dx, dy] = pair;

                    if (dx == 0 && dy == 0)
                    {
                        continue;
                    }

                    const auto next_x = x + dx;
                    const auto next_y = y + dy;

                    if (std::clamp(next_x, 0, width - 1) == next_x && std::clamp(next_y, 0, width - 1) == next_y)
                    {
                        _edges[index].push_back(next_x + (next_y * width));
                    }
                }
            }
        }
    }

    auto NavMesh::route(std::size_t start_node_index, std::size_t end_node_index) -> std::optional<std::vector<Node>>
    {
        struct AStar : Node
        {
            AStar(const Node &node, std::size_t index, float f = std::numeric_limits<float>::infinity())
                : Node{node},
                  f{f},
                  index{index}
            {
            }

            auto operator<(const AStar &other) const -> bool
            {
                return f > other.f;
            }

            float f;
            std::size_t index;
        };

        auto q = std::priority_queue<AStar>{};
        q.emplace(_nodes[start_node_index], start_node_index);

        auto seen = std::unordered_set<std::size_t>{start_node_index};

        auto g = std::unordered_map<std::size_t, float>{{start_node_index, 0.f}};
        auto came_from = std::unordered_map<std::size_t, std::size_t>{};

        constexpr static auto sweep_radius = .3f;
        constexpr static auto offset = Vector3{0.f, 1.f, 0.f};
        const auto &[ps] = services<PhysicsSystem>();

        while (!std::ranges::empty(q))
        {
            const auto current = q.top();
            q.pop();

            if (current.index == end_node_index)
            {
                // locally ignore gcc compiler warning caused by post() condition
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
                auto path = std::vector<Node>{_nodes[current.index]};
#pragma GCC diagnostic pop
                auto cursor = current.index;
                while (cursor != start_node_index)
                {
                    cursor = came_from[cursor];
                    path.push_back(_nodes[cursor]);
                }

                std::ranges::reverse(path);

                return std::ranges::size(path) < 2zu ? std::nullopt : std::make_optional(simplify_route(path));
            }

            for (const auto &neighbor : _edges[current.index])
            {
                auto tentative_g = g[current.index] + Vector3::distance(current.position, _nodes[neighbor].position);

                if (ps.sweep(current.position + offset, _nodes[neighbor].position + offset, sweep_radius))
                {
                    tentative_g = std::numeric_limits<float>::infinity();
                }

                const auto neighbor_g_find = g.find(neighbor);
                const auto neighbor_g = neighbor_g_find == std::ranges::cend(g) ? std::numeric_limits<float>::infinity()
                                                                                : neighbor_g_find->second;

                if (tentative_g < neighbor_g)
                {
                    came_from[neighbor] = current.index;
                    g[neighbor] = tentative_g;
                    if (!seen.contains(neighbor))
                    {
                        seen.insert(neighbor);
                        q.emplace(
                            _nodes[neighbor],
                            neighbor,
                            tentative_g + Vector3::distance(_nodes[neighbor].position, _nodes[end_node_index].position));
                    }
                }
            }
        }

        return std::nullopt;
    }

    auto NavMesh::node(const Vector3 &position) const -> std::optional<std::size_t>
    {
        const auto find_node = std::ranges::find_if(
            _nodes,
            [&](const auto &e)
            {
                const auto world_min = e.box.min + e.position;
                const auto world_max = e.box.max + e.position;
                return position.x <= world_max.x && position.x >= world_min.x &&
                       position.z <= world_max.z && position.z >= world_min.z;
            });

        return find_node == std::ranges::cend(_nodes) ? std::nullopt : std::make_optional(std::ranges::distance(std::ranges::cbegin(_nodes), find_node));
    }

    auto NavMesh::nodes() const -> std::span<const Node>
    {
        return _nodes;
    }

    auto NavMesh::edges(std::size_t node_index) const -> std::span<const std::size_t>
    {
        return _edges.find(node_index)->second;
    }

}