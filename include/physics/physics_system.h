#pragma once

#include <optional>
#include <unordered_map>

#include "core/entity.h"
#include "core/sparse_set.h"
#include "math/aabb.h"
#include "math/ray.h"
#include "math/vector3.h"
#include "physics/jolt.h"
#include "physics/physics_debug_renderer.h"
#include "physics/physics_layers.h"
#include "physics/rigid_body.h"
#include "physics/utils.h"
#include "physics/virtual_character_controller.h"

namespace ufps
{
    using ConstraintHandle = SparseSet<::JPH::TwoBodyConstraint *>::handle_type;

    struct IntersectionResult
    {
        EntityHandle entity;
        RigidBodyHandle body;
        Vector3 position;
        Vector3 normal;
        float distance;
    };

    enum class DebugRenderMode
    {
        ON,
        OFF
    };

    class PhysicsSystem : public ::JPH::ContactListener
    {
    public:
        PhysicsSystem(DebugRenderMode debug_render = DebugRenderMode::OFF);
        ~PhysicsSystem() = default;
        PhysicsSystem(const PhysicsSystem &) = delete;
        auto operator=(const PhysicsSystem &) -> PhysicsSystem & = delete;
        PhysicsSystem(PhysicsSystem &&) = delete;
        auto operator=(PhysicsSystem &&) -> PhysicsSystem & = delete;

        auto create_box(
            const AABB &aabb,
            const Vector3 &position,
            ObjectLayer object_layer,
            MotionType motion_type,
            EntityHandle entity) -> RigidBodyHandle;

        auto create_meshes(ObjectLayer object_layer, MotionType motion_type, EntityHandle entity_hanlde) -> std::vector<RigidBodyHandle>;

        auto create_rigid_body(const RigidBody::Description &description, EntityHandle entity) -> RigidBodyHandle;
        auto create_constraint(RigidBodyHandle rb1, RigidBodyHandle rb2, const Vector3 &anchor) -> ConstraintHandle;
        auto remove(RigidBodyHandle handle) -> void;
        auto remove(std::span<RigidBodyHandle> handles) -> void;

        auto create_virtual_character_controller() -> VirtualCharacterControllerHandle;
        auto remove(VirtualCharacterControllerHandle handle) -> void;
        auto duplicate(RigidBodyHandle handle) -> RigidBodyHandle;

        auto operator[](this auto &&self, RigidBodyHandle);

        auto operator[](this auto &&self, VirtualCharacterControllerHandle);

        auto update(Duration delta) -> void;

        auto draw_debug(const Vector3 &position, bool debug_mode) -> void;

        auto cast_ray(const Ray &ray) const -> std::optional<IntersectionResult>;

        auto debug_renderer() -> std::optional<PhysicsDebugRenderer &>;

        auto gravity() const -> Vector3;
        auto set_gravity(const Vector3 &gravity) -> void;

        auto sweep(const Vector3 &start, const Vector3 &end, float sphere_radius) const -> bool;

    private:
        SimpleBroadPhaseLayer _broad_phase_layer;
        SimpleObjectVsBroadPhaseLayerFilter _object_vs_broadphase_layer_filter;
        SimpleObjectLayerPairFilter _object_layer_pair_filter;
        CastRayOBjectLayerFilter _cast_ray_layer_filter;
        IgnoreLayerDrawFilter _ignore_layer_draw_filter;
        StaticBroadPhaseLayerFilter _static_broad_phase_layer_filter;
        ::JPH::TempAllocatorImpl _temp_allocator;
        ::JPH::JobSystemThreadPool _job_system;
        ::JPH::PhysicsSystem _physics_system;
        SparseSet<RigidBody> _rigid_bodies;
        SparseSet<VirtualCharacterController> _character_controllers;
        SparseSet<::JPH::TwoBodyConstraint *> _constraints;
        std::optional<PhysicsDebugRenderer> _debug_renderer;
        std::unordered_map<MeshView, ::JPH::Ref<::JPH::Shape>> _mesh_shape_cache;
    };

    auto PhysicsSystem::operator[](this auto &&self, RigidBodyHandle handle)
    {
        return self._rigid_bodies[handle];
    }
    auto PhysicsSystem::operator[](this auto &&self, VirtualCharacterControllerHandle handle)
    {
        return self._character_controllers[handle];
    }
}