#pragma once

#include "core/sparse_set.h"
#include "math/transform.h"
#include "math/vector3.h"
#include "physics/jolt.h"
#include "physics/physics_layers.h"

namespace ufps
{

    class RigidBody
    {
    public:
        struct Description
        {
            Matrix4 local_transform;
            Vector3 applied_scale;
            BroadPhaseLayer broad_phase_layer;
            ObjectLayer object_layer;
            MotionType motion_type;
        };

        RigidBody(::JPH::BodyID body_id, ::JPH::BodyInterface *body_interface, BroadPhaseLayer broad_phase_layer, ObjectLayer object_layer, MotionType motion_type);

        RigidBody(const RigidBody &) = delete;
        auto operator=(const RigidBody &) -> RigidBody & = delete;
        RigidBody(RigidBody &&) = default;
        auto operator=(RigidBody &&) -> RigidBody & = default;

        auto native_handle() const -> ::JPH::BodyID;
        auto user_data() const -> std::uint64_t;
        auto object_layer() const -> ObjectLayer;
        auto motion_type() const -> MotionType;
        auto set_state(ObjectLayer object_layer, MotionType motion_type) -> void;

        auto position() const -> Vector3;
        auto transform() const -> Transform;
        auto local_transform() const -> Transform;
        auto parent_transform() const -> Transform;

        auto apply_impulse(const Vector3 &impulse, const Vector3 &point) -> void;

        auto set_local_transform(const Transform &transform) -> void;
        auto set_parent_transform(const Transform &transform) -> void;

        auto description() const -> Description;

    private:
        auto update_transforms(const Transform &local, const Transform &parent) -> void;

        ::JPH::BodyID _body_id;
        ::JPH::BodyInterface *_body_interface;
        ::JPH::RefConst<::JPH::Shape> _original_shape;
        Transform _local_transform;
        Transform _parent_transform;
        Vector3 _applied_scale;
        BroadPhaseLayer _broad_phase_layer;
        ObjectLayer _object_layer;
        MotionType _motion_type;
    };

    using RigidBodyHandle = SparseSet<RigidBody>::handle_type;

}
