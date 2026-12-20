#include "graphics/debug_layer.h"

#include <cmath>
#include <inplace_vector>
#include <memory>
#include <ranges>

#include "concurrency/concurrent_queue.h"
#include "graphics/color.h"
#include "graphics/line_data.h"
#include "math/aabb.h"
#include "math/matrix3.h"
#include "math/vector3.h"
#include "utils/exception.h"
#include "utils/formatter.h"

namespace ufps
{
    auto DebugLayer::push_line(const Vector3 &start, const Vector3 &end, const Color &color, DebugLayerType type) -> void
    {
        switch (type)
        {
            using enum DebugLayerType;

        case DEFAULT:
            _default_lines_queue.push(LineData{start, color}, LineData{end, color});
            break;
        case DEBUG:
            _debug_lines_queue.push(LineData{start, color}, LineData{end, color});
            break;
        }
    }

    auto DebugLayer::push_cube(const Transform &transform, const Color &color, DebugLayerType type) -> void
    {
        switch (type)
        {
            using enum DebugLayerType;

        case DEFAULT:
            _default_cube_queue.push({transform, color});
            break;
        case DEBUG:
            _debug_cube_queue.push({transform, color});
            break;
        }
    }

    auto DebugLayer::push_aabb(const AABB &aabb, const Transform &transform, const Color &color, DebugLayerType type) -> void
    {
        const auto mat = Matrix4{transform};
        auto *q = type == DebugLayerType::DEBUG ? std::addressof(_debug_lines_queue) : std::addressof(_default_lines_queue);

        q->push(
            LineData{mat * Vector4{aabb.max.x, aabb.max.y, aabb.max.z, 1.f}, color}, LineData{mat * Vector4{aabb.min.x, aabb.max.y, aabb.max.z, 1.f}, color},
            LineData{mat * Vector4{aabb.min.x, aabb.max.y, aabb.max.z, 1.f}, color}, LineData{mat * Vector4{aabb.min.x, aabb.max.y, aabb.min.z, 1.f}, color},
            LineData{mat * Vector4{aabb.min.x, aabb.max.y, aabb.min.z, 1.f}, color}, LineData{mat * Vector4{aabb.max.x, aabb.max.y, aabb.min.z, 1.f}, color},
            LineData{mat * Vector4{aabb.max.x, aabb.max.y, aabb.min.z, 1.f}, color}, LineData{mat * Vector4{aabb.max.x, aabb.max.y, aabb.max.z, 1.f}, color}, //
            LineData{mat * Vector4{aabb.max.x, aabb.max.y, aabb.max.z, 1.f}, color}, LineData{mat * Vector4{aabb.max.x, aabb.min.y, aabb.max.z, 1.f}, color},
            LineData{mat * Vector4{aabb.min.x, aabb.max.y, aabb.max.z, 1.f}, color}, LineData{mat * Vector4{aabb.min.x, aabb.min.y, aabb.max.z, 1.f}, color},
            LineData{mat * Vector4{aabb.min.x, aabb.max.y, aabb.min.z, 1.f}, color}, LineData{mat * Vector4{aabb.min.x, aabb.min.y, aabb.min.z, 1.f}, color},
            LineData{mat * Vector4{aabb.max.x, aabb.max.y, aabb.min.z, 1.f}, color}, LineData{mat * Vector4{aabb.max.x, aabb.min.y, aabb.min.z, 1.f}, color}, //
            LineData{mat * Vector4{aabb.max.x, aabb.min.y, aabb.max.z, 1.f}, color}, LineData{mat * Vector4{aabb.min.x, aabb.min.y, aabb.max.z, 1.f}, color},
            LineData{mat * Vector4{aabb.min.x, aabb.min.y, aabb.max.z, 1.f}, color}, LineData{mat * Vector4{aabb.min.x, aabb.min.y, aabb.min.z, 1.f}, color},
            LineData{mat * Vector4{aabb.min.x, aabb.min.y, aabb.min.z, 1.f}, color}, LineData{mat * Vector4{aabb.max.x, aabb.min.y, aabb.min.z, 1.f}, color},
            LineData{mat * Vector4{aabb.max.x, aabb.min.y, aabb.min.z, 1.f}, color}, LineData{mat * Vector4{aabb.max.x, aabb.min.y, aabb.max.z, 1.f}, color});
    }

    auto DebugLayer::push_frustrum(const Camera &camera, const Color &color, DebugLayerType type) -> void
    {
        const auto &proj = camera.data().projection;
        const auto &view = camera.data().view;
        const auto &cam_pos = camera.data().position;

        const auto inv_vp = Matrix4::invert(proj * view);

        constexpr auto ndc_far_corners = std::array<Vector4, 4>{{{-1.f, 1.f, 1.f, 1.f},
                                                                 {1.f, 1.f, 1.f, 1.f},
                                                                 {1.f, -1.f, 1.f, 1.f},
                                                                 {-1.f, -1.f, 1.f, 1.f}}};

        static constexpr auto debug_distance = 3.0f;

        auto far_corners = std::array<Vector3, 4>{};
        for (auto i = 0zu; i < 4zu; ++i)
        {
            const auto world_h = inv_vp * ndc_far_corners[i];
            const auto world_pos = Vector3(world_h) / world_h.w;
            const auto ray_dir = Vector3::normalize(world_pos - cam_pos);

            far_corners[i] = cam_pos + ray_dir * debug_distance;
        }

        for (auto i = 0zu; i < 4zu; ++i)
        {
            push_line(cam_pos, far_corners[i], color, type);
        }

        for (auto i = 0zu; i < 4zu; ++i)
        {
            push_line(far_corners[i], far_corners[(i + 1) % 4], color, type);
        }
    }

    auto DebugLayer::push_cone(const Cone &cone, const Color &color, bool cap_only, DebugLayerType type) -> void
    {
        static constexpr auto segments = 20zu;

        const auto distance = cone.extent.length();
        const auto radius = distance * std::tan(cone.theta);
        const auto step = 2.f * std::numbers::pi_v<float> / segments;
        const auto normal = Vector3::normalize(cone.extent);

        const auto reference = std::abs(normal.y) < .999f ? Vector3{0.f, 1.f, 0.f} : Vector3{1.f, 0.f, 0.f};

        const auto tangent = Vector3::normalize(Vector3::cross(normal, reference));
        const auto bitangent = Vector3::cross(normal, tangent);

        const auto rotate_mat = Matrix3{tangent, normal, bitangent};

        const auto circle_point = [&](std::size_t index)
        {
            const auto angle = index * step;
            return cone.origin + rotate_mat * Vector3{radius * std::cos(angle), distance, radius * std::sin(angle)};
        };

        const auto points = std::views::iota(0zu, segments) |
                            std::views::transform(circle_point) |
                            std::ranges::to<std::inplace_vector<Vector3, segments>>();

        for (auto i = 0zu; i < segments; ++i)
        {
            const auto start = points[i];
            const auto end = points[(i + 1zu) % segments];

            push_line(start, end, color, type);

            if (!cap_only)
            {
                push_line(start, cone.origin, color, type);
            }
        }
    }

    auto DebugLayer::push_nav_mesh(const NavMesh &nav_mesh, DebugLayerType type) -> void
    {
        constexpr static auto line_offset = Vector3{0.f, .5f, 0.f};

        const auto nodes = nav_mesh.nodes();

        auto edge_lines = std::vector<LineData>{};
        edge_lines.reserve(std::ranges::size(nodes) * 16u);

        for (const auto &[index, node] : std::views::enumerate(nodes))
        {
            push_aabb(node.box, {node.position, {1.f}, {}}, Color::blue(), type);

            for (const auto edge : nav_mesh.edges(index))
            {
                edge_lines.emplace_back(node.position + line_offset, Color::dark_pink());
                edge_lines.emplace_back(nodes[edge].position + line_offset, Color::dark_pink());
            }
        }

        if (type == DebugLayerType::DEBUG)
        {
            _debug_lines_queue.push_range(edge_lines);
        }
        else
        {
            _default_lines_queue.push_range(edge_lines);
        }
    }

    auto DebugLayer::push_route(std::span<const NavMesh::Node> nodes, float y_offset, DebugLayerType type) -> void
    {
        auto edge_lines = std::vector<LineData>{};
        edge_lines.reserve(std::ranges::size(nodes) * 2zu);

        static const auto offset = Vector3{0.f, y_offset, 0.f};

        for (auto i = 0zu; i < std::ranges::size(nodes) - 1zu; ++i)
        {
            edge_lines.emplace_back(nodes[i].position + offset, Color::red());
            edge_lines.emplace_back(nodes[i + 1zu].position + offset, Color::red());
        }

        if (type == DebugLayerType::DEBUG)
        {
            _debug_lines_queue.push_range(edge_lines);
        }
        else
        {
            _default_lines_queue.push_range(edge_lines);
        }
    }

    auto DebugLayer::yield_lines(DebugLayerType type) -> std::queue<LineData>
    {
        switch (type)
        {
            using enum DebugLayerType;

        case DEFAULT:
            return _default_lines_queue.yield();
        case DEBUG:
            return _debug_lines_queue.yield();
        }

        throw Exception("unknown type: {}", type);
    }

    auto DebugLayer::yield_cubes(DebugLayerType type) -> std::queue<CubeData>
    {
        switch (type)
        {
            using enum DebugLayerType;

        case DEFAULT:
            return _default_cube_queue.yield();
        case DEBUG:
            return _debug_cube_queue.yield();
        }

        throw Exception("unknown type: {}", type);
    }
}