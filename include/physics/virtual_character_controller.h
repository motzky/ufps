#pragma once

#include "core/clock.h"
#include "core/sparse_set.h"
#include "math/quaternion.h"
#include "math/spring.h"
#include "math/vector3.h"
#include "physics/jolt.h"
#include "physics/physics_debug_renderer.h"
#include "physics/utils.h"

namespace ufps
{
    class VirtualCharacterController : public ::JPH::CharacterContactListener
    {
    public:
        VirtualCharacterController(::JPH::PhysicsSystem *ps);

        VirtualCharacterController(const VirtualCharacterController &) = delete;
        auto operator=(const VirtualCharacterController &) -> VirtualCharacterController & = delete;
        VirtualCharacterController(VirtualCharacterController &&) noexcept;
        auto operator=(VirtualCharacterController &&) -> VirtualCharacterController & = delete;

        auto update(Duration delta, const Vector3 &gravity) -> void;

        auto walk_direction() const -> Vector3;
        auto set_walk_direction(const Vector3 &walk_direction) -> void;

        auto jump() -> void;

        auto on_ground() const -> bool;
        auto in_air() const -> bool;

        auto jump_strength() const -> float;
        auto set_jump_strength(float jump_strength) -> void;

        auto debug_draw(PhysicsDebugRenderer &renderer) -> void;

        auto position() const -> Vector3;
        auto set_position(const Vector3 &position) -> void;

        auto rotation() const -> Quaternion;

        auto swap(VirtualCharacterController &other) noexcept -> void;

    protected:
        auto OnContactAdded(
            const ::JPH::CharacterVirtual *inCharacter,
            const ::JPH::CharacterContact &inContact,
            ::JPH::CharacterContactSettings &ioSettings) -> void override;

    private:
        ::JPH::PhysicsSystem *_ps;
        ::JPH::RefConst<::JPH::Shape> _shape;
        ::JPH::RefConst<::JPH::Shape> _inner_shape;
        ::JPH::Ref<::JPH::CharacterVirtual> _character;
        CharacterControllerCollisionObjectLayerFilter _object_layer_filter;
        Vector3 _walk_direction;
        bool _do_jump;
        float _jump_strength;
    };

    inline auto swap(VirtualCharacterController &a, VirtualCharacterController &b) noexcept -> void
    {
        a.swap(b);
    }

    using VirtualCharacterControllerHandle = SparseSet<VirtualCharacterController>::handle_type;
}