#include "graphics/debug_layer.h"

#include <cmath>
#include <inplace_vector>
#include <memory>
#include <meta>
#include <ranges>
#include <shared_mutex>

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
    DebugLayer::DebugLayer()
    {
        template for (constexpr auto type : std::define_static_array(std::meta::enumerators_of(^^DebugType)))
        {
            _type_map[[:type:]] = DebugLayerType::DEBUG;
        }

        _type_map[DebugType::GUN_CONE] = DebugLayerType::ALL;
        _type_map[DebugType::NAV_MESH] = DebugLayerType::ALL;
        _type_map[DebugType::PROP] = DebugLayerType::ALL;
        _type_map[DebugType::HIT_BOX] = DebugLayerType::ALL;
        _type_map[DebugType::CONSTRAINTS] = DebugLayerType::ALL;
    }

    auto DebugLayer::push_line(const Vector3 &start, const Vector3 &end, const Color &color, DebugType type) -> void
    {
        const auto layer_type = _type_map[type];

        switch (layer_type)
        {
            using enum DebugLayerType;

        case NONE:
            break;
        case ALL:
            [[fallthrough]];
        case DEFAULT:
            _default_lines_queue.push(LineData{start, color}, LineData{end, color});
            break;
        case DEBUG:
            _debug_lines_queue.push(LineData{start, color}, LineData{end, color});
            break;
        }
    }

    auto DebugLayer::push_cube(const Transform &transform, const Color &color, DebugType type) -> void
    {
        const auto layer_type = _type_map[type];

        switch (layer_type)
        {
            using enum DebugLayerType;

        case NONE:
            break;
        case ALL:
            [[fallthrough]];
        case DEFAULT:
            _default_cubes_queue.push({transform, color});
            break;
        case DEBUG:
            _debug_cubes_queue.push({transform, color});
            break;
        }
    }

    auto DebugLayer::push_aabb(const AABB &aabb, const Transform &transform, const Color &color, DebugType type) -> void
    {
        const auto layer_type = _type_map[type];

        if (layer_type == DebugLayerType::NONE)
        {
            return;
        }

        const auto mat = Matrix4{transform};
        auto *q = layer_type == DebugLayerType::DEBUG || layer_type == DebugLayerType::ALL ? std::addressof(_debug_lines_queue) : std::addressof(_default_lines_queue);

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

    auto DebugLayer::push_frustrum(const Camera &camera, const Color &color, DebugType type) -> void
    {
        const auto layer_type = _type_map[type];

        if (layer_type == DebugLayerType::NONE)
        {
            return;
        }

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

    auto DebugLayer::push_cone(const Cone &cone, const Color &color, DebugType type, bool cap_only) -> void
    {
        const auto layer_type = _type_map[type];

        if (layer_type == DebugLayerType::NONE)
        {
            return;
        }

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

    auto DebugLayer::push_nav_mesh(const NavMesh &nav_mesh, DebugType type) -> void
    {
        const auto layer_type = _type_map[type];

        if (layer_type == DebugLayerType::NONE)
        {
            return;
        }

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

        if (layer_type == DebugLayerType::DEFAULT || layer_type == DebugLayerType::ALL)
        {
            _default_lines_queue.push_range(edge_lines);
        }
        else
        {
            _debug_lines_queue.push_range(edge_lines);
        }
    }

    auto DebugLayer::push_route(std::span<const NavMesh::Node> nodes, float y_offset, DebugType type) -> void
    {
        const auto layer_type = _type_map[type];

        if (layer_type == DebugLayerType::NONE)
        {
            return;
        }

        auto edge_lines = std::vector<LineData>{};
        edge_lines.reserve(std::ranges::size(nodes) * 2zu);

        static const auto offset = Vector3{0.f, y_offset, 0.f};

        for (auto i = 0zu; i < std::ranges::size(nodes) - 1zu; ++i)
        {
            edge_lines.emplace_back(nodes[i].position + offset, Color::red());
            edge_lines.emplace_back(nodes[i + 1zu].position + offset, Color::red());
        }

        if (layer_type == DebugLayerType::DEFAULT || layer_type == DebugLayerType::ALL)
        {
            _default_lines_queue.push_range(edge_lines);
        }
        else
        {
            _debug_lines_queue.push_range(edge_lines);
        }
    }

    auto DebugLayer::layer_type(DebugType type) -> DebugLayerType
    {
        return _type_map[type];
    }

    auto DebugLayer::set_layer_type(DebugType type, DebugLayerType layer_type) -> void
    {
        _type_map[type] = layer_type;
    }

    auto DebugLayer::yield_lines(DebugLayerType type) -> std::queue<LineData>
    {
        switch (type)
        {
            using enum DebugLayerType;

        case NONE:
            return {};
        case ALL:
            [[fallthrough]];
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

        case NONE:
            return {};
        case ALL:
            [[fallthrough]];
        case DEFAULT:
            return _default_cubes_queue.yield();
        case DEBUG:
            return _debug_cubes_queue.yield();
        }

        throw Exception("unknown type: {}", type);
    }

    auto DebugLayer::clear() -> void
    {
        _debug_lines_queue.yield();
        _default_lines_queue.yield();
        _default_cubes_queue.yield();
        _debug_cubes_queue.yield();
    }
}