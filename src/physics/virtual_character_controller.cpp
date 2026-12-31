#include "physics/virtual_character_controller.h"

#include <chrono>
#include <ranges>

#include "log.h"
#include "math/vector3.h"
#include "physics/jolt.h"
#include "physics/physics_layers.h"

namespace
{
    constexpr auto default_jump_strength = 5.f;
}

namespace ufps
{
    VirtualCharacterController::VirtualCharacterController(::JPH::PhysicsSystem *ps)
        : _ps{ps},
          _shape{},
          _inner_shape{},
          _character{},
          _object_layer_filter{},
          _walk_direction{},
          _do_jump{false},
          _jump_strength{default_jump_strength}
    {
        _shape = ::JPH::RotatedTranslatedShapeSettings(
                     ::JPH::Vec3(0.f, .5f * 1.35f + 0.3f, 0.f),
                     ::JPH::Quat::sIdentity(),
                     new ::JPH::CapsuleShape(.5f * 1.35f, .3f))
                     .Create()
                     .Get();

        _inner_shape = ::JPH::RotatedTranslatedShapeSettings(
                           ::JPH::Vec3(0.f, .5f * 1.35f + 0.3f, 0.f),
                           ::JPH::Quat::sIdentity(),
                           new ::JPH::CapsuleShape(.5f * 1.35f, .3f * .9f))
                           .Create()
                           .Get();

        auto settings = ::JPH::Ref{new ::JPH::CharacterVirtualSettings{}};
        settings->mShape = _shape;
        settings->mInnerBodyShape = _inner_shape;
        settings->mInnerBodyLayer = static_cast<::JPH::ObjectLayer>(ObjectLayer::CHARACTER_CONTROLLER);

        _character = new ::JPH::CharacterVirtual(settings, ::JPH::Vec3::sZero(), ::JPH::Quat::sIdentity(), 0, _ps);

        _character->SetListener(this);
    }

    VirtualCharacterController::VirtualCharacterController(VirtualCharacterController &&other) noexcept
        : _ps{other._ps},
          _shape{std::move(other._shape)},
          _inner_shape{std::move(other._inner_shape)},
          _character{std::move(other._character)},
          _object_layer_filter{},
          _walk_direction{std::move(other._walk_direction)},
          _do_jump{other._do_jump},
          _jump_strength{other.jump_strength()}
    {
        _character->SetListener(this);
    }

    auto VirtualCharacterController::update(Duration delta, const Vector3 &gravity) -> void
    {
        thread_local auto temp_allocator = ::JPH::TempAllocatorImpl{10zu * 1024zu * 1024zu};

        const auto jolt_delta = std::chrono::duration_cast<std::chrono::duration<float>>(delta).count();

        constexpr auto speed = 4.5f;

        auto new_velocity = _walk_direction * speed;

        const auto jump = std::exchange(_do_jump, false);
        new_velocity.y = jump ? _jump_strength : _character->GetLinearVelocity().GetY();

        if (!jump && on_ground() && new_velocity.y < 0.f)
        {
            new_velocity.y = 0.f;
        }

        if (in_air())
        {
            const auto gravity_scale = new_velocity.y >= 0.f ? 1.5f : 1.0f;
            new_velocity.y += gravity.y * gravity_scale * jolt_delta;
        }

        _character->SetLinearVelocity(to_jolt(new_velocity));

        _character->Update(
            jolt_delta,
            -_character->GetUp() * _ps->GetGravity().Length(),
            _ps->GetDefaultBroadPhaseLayerFilter(static_cast<::JPH::ObjectLayer>(ObjectLayer::CHARACTER_CONTROLLER)),
            _object_layer_filter,
            {},
            {},
            temp_allocator);
    }

    auto VirtualCharacterController::walk_direction() const -> Vector3
    {
        return _walk_direction;
    }

    auto VirtualCharacterController::set_walk_direction(const Vector3 &walk_direction) -> void
    {
        _walk_direction = walk_direction;
    }

    auto VirtualCharacterController::jump() -> void
    {
        _do_jump = on_ground();
    }

    auto VirtualCharacterController::on_ground() const -> bool
    {
        return _character->GetGroundState() == ::JPH::CharacterVirtual::EGroundState::OnGround;
    }
    auto VirtualCharacterController::in_air() const -> bool
    {
        return _character->GetGroundState() == ::JPH::CharacterVirtual::EGroundState::InAir;
    }

    auto VirtualCharacterController::jump_strength() const -> float
    {
        return _jump_strength;
    }

    auto VirtualCharacterController::set_jump_strength(float jump_strength) -> void
    {
        _jump_strength = jump_strength;
    }

    auto VirtualCharacterController::debug_draw(PhysicsDebugRenderer &renderer) -> void
    {
        renderer.debug_type = DebugType::CHARACTER_CONTROLLER;
        _character->GetShape()->Draw(
            std::addressof(renderer),
            _character->GetCenterOfMassTransform(),
            ::JPH::Vec3::sOne(),
            ::JPH::Color::sOrange,
            false,
            true);
    }

    auto VirtualCharacterController::position() const -> Vector3
    {
        return to_native(_character->GetPosition());
    }

    auto VirtualCharacterController::set_position(const Vector3 &position) -> void
    {
        _character->SetPosition(to_jolt(position));
    }

    auto VirtualCharacterController::rotation() const -> Quaternion
    {
        return to_native(_character->GetRotation());
    }

    auto VirtualCharacterController::swap(VirtualCharacterController &other) noexcept -> void
    {
        std::ranges::swap(_ps, other._ps);
        std::ranges::swap(_shape, other._shape);
        std::ranges::swap(_inner_shape, other._inner_shape);
        std::ranges::swap(_character, other._character);
        std::ranges::swap(_walk_direction, other._walk_direction);
        std::ranges::swap(_jump_strength, other._jump_strength);
    }

    auto VirtualCharacterController::OnContactAdded(
        [[maybe_unused]] const ::JPH::CharacterVirtual *inCharacter,
        [[maybe_unused]] const ::JPH::CharacterContact &inContact,
        // [[maybe_unused]] const ::JPH::BodyID &inBodyID2,
        // [[maybe_unused]] const ::JPH::SubShapeID &inSubShapeID2,
        // [[maybe_unused]] ::JPH::RVec3Arg inContactPosition,
        // [[maybe_unused]] ::JPH::Vec3Arg inContactNormal,
        [[maybe_unused]] ::JPH::CharacterContactSettings &ioSettings) -> void
    {
        // const auto position = inContact.mPosition;
        // const auto normal = -inContact.mContactNormal;
    }
}