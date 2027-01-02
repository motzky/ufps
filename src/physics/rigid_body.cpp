#include "physics/rigid_body.h"

#include "math/vector3.h"
#include "physics/jolt.h"
#include "utils/exception.h"

namespace ufps
{
    RigidBody::RigidBody(::JPH::BodyID body_id, ::JPH::BodyInterface *body_interface, ObjectLayer object_layer, MotionType motion_type)
        : _body_id{body_id},
          _body_interface{body_interface},
          _original_shape{body_interface->GetShape(_body_id)},
          _local_transform{{}, {1.f}, {}},
          _parent_transform{{}, {1.f}, {}},
          _applied_scale{1.f},
          _object_layer{object_layer},
          _motion_type{motion_type}
    {
    }

    auto RigidBody::native_handle() const -> ::JPH::BodyID
    {
        return _body_id;
    }

    auto RigidBody::user_data() const -> std::uint64_t
    {
        return _body_interface->GetUserData(_body_id);
    }

    auto RigidBody::object_layer() const -> ObjectLayer
    {
        return _object_layer;
    }

    auto RigidBody::motion_type() const -> MotionType
    {
        return _motion_type;
    }

    auto RigidBody::position() const -> Vector3
    {
        return to_native(_body_interface->GetPosition(_body_id));
    }

    auto RigidBody::transform() const -> Transform
    {
        return {to_native(_body_interface->GetWorldTransform(_body_id)) * Matrix4{_applied_scale, Matrix4::Scale{}}};
    }

    auto RigidBody::local_transform() const -> Transform
    {
        return _local_transform;
    }

    auto RigidBody::parent_transform() const -> Transform
    {
        return _parent_transform;
    }

    auto RigidBody::warp(const Vector3 &position) -> void
    {
        _body_interface->SetPosition(_body_id, to_jolt(position), ::JPH::EActivation::Activate);
    }

    auto RigidBody::apply_impulse(const Vector3 &impulse, const Vector3 &point) -> void
    {
        _body_interface->AddImpulse(_body_id, to_jolt(impulse), to_jolt(point));
    }

    auto RigidBody::set_local_transform(const Transform &transform) -> void
    {
        update_transforms(transform, _parent_transform);
    }

    auto RigidBody::set_parent_transform(const Transform &transform) -> void
    {
        update_transforms(_local_transform, transform);
    }

    auto RigidBody::set_state(ObjectLayer object_layer, MotionType motion_type) -> void
    {
        _object_layer = object_layer;
        _motion_type = motion_type;

        _body_interface->SetObjectLayer(_body_id, static_cast<::JPH::ObjectLayer>(object_layer));
        _body_interface->SetMotionType(_body_id, to_jolt(motion_type), ::JPH::EActivation::Activate);
    }

    auto RigidBody::update_transforms(const Transform &local, const Transform &parent) -> void
    {
        const auto world_transform = parent * local;

        if (world_transform.scale != _applied_scale)
        {
            const auto jolt_scale = to_jolt(world_transform.scale);

            auto scaled_result = _original_shape->ScaleShape(jolt_scale);

            if (scaled_result.HasError())
            {
                throw Exception("scale error: {}", scaled_result.GetError());
            }

            _body_interface->SetShape(_body_id, scaled_result.Get(), false, ::JPH::EActivation::Activate);

            _applied_scale = world_transform.scale;
        }

        _body_interface->SetPositionAndRotation(
            _body_id,
            to_jolt(world_transform.position),
            to_jolt(world_transform.rotation),
            ::JPH::EActivation::Activate);

        _local_transform = local;
        _parent_transform = parent;
    }

    auto RigidBody::description() const -> Description
    {
        return {
            .local_transform = _local_transform,
            .applied_scale = _applied_scale,
            .object_layer = _object_layer,
            .motion_type = _motion_type};
    }
}
