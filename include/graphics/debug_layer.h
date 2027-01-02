#pragma once

#include <shared_mutex>

#include "concurrency/concurrent_queue.h"
#include "core/camera.h"
#include "game/nav_mesh.h"
#include "graphics/color.h"
#include "graphics/line_data.h"
#include "math/aabb.h"
#include "math/cone.h"
#include "math/matrix4.h"
#include "math/transform.h"
#include "math/vector3.h"

namespace ufps
{
    enum class DebugLayerType
    {
        NONE,
        DEFAULT,
        DEBUG,
        ALL,
    };

    enum class DebugType
    {
        GUN_CONE,
        PHYSICS,
        HIT_BOX,
        NAV_MESH,
        LIGHT,
        ENTITY,
        CAMERA,
        CHARACTER_CONTROLLER,
        SKELETON,
        PROP,
        CONSTRAINTS,
    };

    struct CubeData
    {
        Transform transform;
        Color color;
    };

    class DebugLayer
    {
    public:
        DebugLayer();

        auto push_line(const Vector3 &start, const Vector3 &end, const Color &color, DebugType type) -> void;

        auto push_cube(const Transform &tranform, const Color &color, DebugType type) -> void;

        auto push_aabb(const AABB &aabb, const Transform &transform, const Color &color, DebugType type) -> void;

        auto push_frustrum(const Camera &camera, const Color &color, DebugType type) -> void;

        auto push_cone(const Cone &cone, const Color &color, DebugType type, bool cap_only = false) -> void;

        auto push_nav_mesh(const NavMesh &nav_mesh, DebugType type) -> void;

        auto push_route(std::span<const NavMesh::Node> nodes, float y_offset, DebugType type) -> void;

        auto layer_type(DebugType type) -> DebugLayerType;

        auto set_layer_type(DebugType type, DebugLayerType layer_type) -> void;

        auto yield_lines(DebugLayerType type) -> std::queue<LineData>;

        auto yield_cubes(DebugLayerType type) -> std::queue<CubeData>;

        auto clear() -> void;

    private:
        ConcurrentQueue<LineData> _default_lines_queue;
        ConcurrentQueue<LineData> _debug_lines_queue;
        ConcurrentQueue<CubeData> _default_cubes_queue;
        ConcurrentQueue<CubeData> _debug_cubes_queue;
        std::unordered_map<DebugType, DebugLayerType> _type_map;
    };

}