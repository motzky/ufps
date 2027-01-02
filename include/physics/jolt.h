#pragma once

#include <limits>

#if !defined(JPH_DEBUG_RENDERER)
#define JPH_DEBUG_RENDERER
#endif

#include <Jolt/Jolt.h>

#include <Jolt/Core/Core.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystem.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/Memory.h>
#include <Jolt/Core/Mutex.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Math/Float3.h>
#include <Jolt/Math/Quat.h>
#include <Jolt/Math/Real.h>
#include <Jolt/Math/Vec3.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Body/BodyLockMulti.h>
#include <Jolt/Physics/Body/MotionType.h>
#include <Jolt/Physics/Character/Character.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterMask.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterMask.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Constraints/ConeConstraint.h>
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>
#include <Jolt/Physics/EActivation.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Renderer/DebugRenderer.h>
#include <Jolt/Renderer/DebugRendererSimple.h>

#include "graphics/color.h"
#include "math/matrix4.h"
#include "math/quaternion.h"
#include "math/ray.h"
#include "math/vector3.h"
#include "physics/physics_layers.h"
#include "utils/formatter.h"

namespace ufps
{
    constexpr auto to_native(const ::JPH::Vec3 &vec) -> Vector3
    {
        return std::bit_cast<Vector4>(vec);
    }

    constexpr auto to_jolt(const Vector3 vec) -> ::JPH::Vec3
    {
        return {vec.x, vec.y, vec.z};
    }

    constexpr auto to_native(const ::JPH::Color &c) -> Color
    {
        return {c.r / 255.f, c.g / 255.f, c.b / 255.f};
    }

    constexpr auto to_native(const ::JPH::Mat44 &m) -> Matrix4
    {
        return std::bit_cast<Matrix4>(m);
    }

    constexpr auto to_native(const ::JPH::Quat &q) -> Quaternion
    {
        return std::bit_cast<Quaternion>(q);
    }

    constexpr auto to_jolt(const Color color) -> ::JPH::Vec3
    {
        return {color.r, color.g, color.b};
    }

    constexpr auto to_jolt(const Quaternion q) -> ::JPH::Quat
    {
        return std::bit_cast<::JPH::Quat>(q);
    }

    constexpr auto to_jolt(const Ray &ray, float distance = 600.f) -> ::JPH::RRayCast
    {
        return {to_jolt(ray.origin), to_jolt(ray.direction * distance)};
    }

    constexpr auto to_jolt(ufps::MotionType &layer) -> ::JPH::EMotionType
    {
        switch (layer)
        {
            using enum ufps::MotionType;
        case STATIC:
            return ::JPH::EMotionType::Static;
        case DYNAMIC:
            return ::JPH::EMotionType::Dynamic;
        }

        throw ufps::Exception("unknown layer type: {}", layer);
    }

}