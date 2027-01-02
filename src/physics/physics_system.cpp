#include "physics/physics_system.h"

#include <cstdarg>
#include <cstdio>
#include <optional>
#include <ranges>
#include <string_view>

#include "core/entity.h"
#include "core/entity_manager.h"
#include "core/service_locator.h"
#include "graphics/mesh_manager.h"
#include "log.h"
#include "math/vector3.h"
#include "physics/jolt.h"
#include "physics/physics_debug_renderer.h"
#include "physics/physics_layers.h"
#include "physics/rigid_body.h"
#include "physics/utils.h"
#include "physics/virtual_character_controller.h"
#include "utils/ensure.h"
#include "utils/formatter.h"

using namespace std::literals;

namespace
{
    struct HandlePair
    {
        ufps::EntityHandle entity;
        ufps::RigidBodyHandle body;
    };

    auto to_activation(ufps::MotionType motion_type) -> ::JPH::EActivation
    {
        switch (motion_type)
        {
            using enum ufps::MotionType;
        case STATIC:
            return ::JPH::EActivation::DontActivate;
        case DYNAMIC:
            return ::JPH::EActivation::Activate;
        }

        throw ufps::Exception("unknown motion type: {}", motion_type);
    }

    auto jolt_trace(const char *fmt, ...) -> void
    {
        ::va_list list;
        va_start(list);

        auto buffer = std::array<char, 1024zu>{};
        const auto write_count = ::vsnprintf(buffer.data(), sizeof(buffer), fmt, list);

        ::va_end(list);

        ufps::ensure(write_count > 0, "failed to jolt trace");

        const auto error_str = std::string_view(buffer.data(), write_count);
        if (error_str.starts_with("Error"))
        {
            throw ufps::Exception("{}", error_str);
        }

        ufps::log::info("jolt_trace: {}", error_str);
    }

    auto jolt_init = []
    {
        ::JPH::RegisterDefaultAllocator();
        ::JPH::Trace = jolt_trace;
        ::JPH::Factory::sInstance = new ::JPH::Factory{};
        ::JPH::RegisterTypes();

        return true;
    }();
}

namespace ufps
{
    PhysicsSystem::PhysicsSystem(DebugRenderMode debug_render_mode)
        : _broad_phase_layer{},
          _object_vs_broadphase_layer_filter{},
          _object_layer_pair_filter{},
          _cast_ray_layer_filter{},
          _ignore_layer_draw_filter{ObjectLayer::LEVEL_GEOMETRY},
          _static_broad_phase_layer_filter{},
          _temp_allocator{10u * 1024u * 1024u},
          _job_system{::JPH::cMaxPhysicsJobs, ::JPH::cMaxPhysicsBarriers, static_cast<int>(std::thread::hardware_concurrency() - 1zu)},
          _physics_system{},
          _rigid_bodies{},
          _character_controllers{},
          _debug_renderer{debug_render_mode == DebugRenderMode::ON ? std::make_optional<PhysicsDebugRenderer>() : std::nullopt},
          _mesh_shape_cache{}
    {
        constexpr auto max_bodies = 4096u;
        constexpr auto max_body_mutexes = 0u;
        constexpr auto max_body_pairs = 10240u;
        constexpr auto max_contact_constraints = 10240u;

        _physics_system.Init(
            max_bodies,
            max_body_mutexes,
            max_body_pairs,
            max_contact_constraints,
            _broad_phase_layer,
            _object_vs_broadphase_layer_filter,
            _object_layer_pair_filter);

        _physics_system.SetGravity({0.f, -9.81f, 0.f});
        _physics_system.SetContactListener(this);
    }

    auto PhysicsSystem::create_box(
        const AABB &aabb,
        const Vector3 &position,
        ObjectLayer object_layer,
        MotionType motion_type,
        EntityHandle entity) -> RigidBodyHandle
    {
        const auto half_extents =
            Vector3{(aabb.max.x - aabb.min.x) / 2.f, (aabb.max.y - aabb.min.y) / 2.f, (aabb.max.z - aabb.min.z) / 2.f};

        auto box_shape_settings = ::JPH::BoxShapeSettings{to_jolt(half_extents)};
        box_shape_settings.SetEmbedded();

        auto box_result = box_shape_settings.Create();
        if (box_result.HasError())
        {
            throw Exception("box error: {}", box_result.GetError());
        }

        const auto &box = box_result.Get();

        auto body_settings = ::JPH::BodyCreationSettings{
            box,
            to_jolt(position),
            ::JPH::Quat::sIdentity(),
            to_jolt(motion_type),
            static_cast<::JPH::ObjectLayer>(object_layer)};
        body_settings.mAllowDynamicOrKinematic = true;

        auto &interface = _physics_system.GetBodyInterface();

        const auto body_id = interface.CreateAndAddBody(body_settings, to_activation(motion_type));
        contract_assert(!body_id.IsInvalid());

        auto rb = _rigid_bodies.emplace(body_id, std::addressof(interface), object_layer, motion_type);

        static_assert(sizeof(HandlePair) == sizeof(std::uint64_t));

        const auto handle_pair = HandlePair{.entity = entity, .body = rb};
        const auto user_data = std::bit_cast<std::uint64_t>(handle_pair);

        interface.SetUserData(body_id, user_data);

        return rb;
    }

    auto PhysicsSystem::create_meshes(
        ObjectLayer object_layer,
        MotionType motion_type,
        EntityHandle entity_handle) -> std::vector<RigidBodyHandle>
    {
        auto handles = std::vector<RigidBodyHandle>{};

        const auto &[em, rem, mm] = services<EntityManager, RenderEntityManager, MeshManager>();

        const auto &entity = em[entity_handle];
        contract_assert(entity);

        for (const auto render_entity_handle : entity->render_entities())
        {
            const auto &render_entity = rem[render_entity_handle];
            contract_assert(render_entity);

            const auto mesh_view = render_entity->mesh_view();

            auto shape = ::JPH::Ref<::JPH::Shape>{};
            const auto find_shape = _mesh_shape_cache.find(mesh_view);
            if (find_shape == std::ranges::cend(_mesh_shape_cache))
            {
                const auto jolt_vertex_list =
                    mm.vertex_data(mesh_view) |
                    std::views::transform([](const auto &e)
                                          { return std::bit_cast<::JPH::Float3>(e.position); }) |
                    std::ranges::to<::JPH::Array<::JPH::Float3>>();

                const auto jolt_index_list =
                    mm.index_data(mesh_view) |
                    std::views::chunk(3u) |
                    std::views::transform([](const auto &e)
                                          { return ::JPH::IndexedTriangle{e[0], e[1], e[2]}; }) |
                    std::ranges::to<::JPH::Array<::JPH::IndexedTriangle>>();

                auto mesh_shape_settings = ::JPH::MeshShapeSettings{jolt_vertex_list, jolt_index_list};
                mesh_shape_settings.SetEmbedded();

                auto mesh_result = mesh_shape_settings.Create();
                if (mesh_result.HasError())
                {
                    throw Exception("mesh error: {}", mesh_result.GetError());
                }

                const auto &mesh_shape = mesh_result.Get();
                _mesh_shape_cache.insert({mesh_view, mesh_shape});
                shape = mesh_shape;
            }
            else
            {
                shape = find_shape->second;
            }

            const auto body_settings = ::JPH::BodyCreationSettings{
                shape,
                to_jolt(entity->transform().position),
                ::JPH::Quat::sIdentity(),
                to_jolt(motion_type),
                static_cast<::JPH::ObjectLayer>(object_layer)};

            auto &interface = _physics_system.GetBodyInterface();

            const auto body_id = interface.CreateAndAddBody(body_settings, to_activation(motion_type));
            contract_assert(!body_id.IsInvalid());

            auto rb = _rigid_bodies.emplace(body_id, std::addressof(interface), object_layer, motion_type);

            static_assert(sizeof(HandlePair) == sizeof(std::uint64_t));

            const auto handle_pair = HandlePair{.entity = entity_handle, .body = rb};
            const auto user_data = std::bit_cast<std::uint64_t>(handle_pair);

            interface.SetUserData(body_id, user_data);

            handles.push_back(rb);
        }

        _physics_system.OptimizeBroadPhase();

        return handles;
    }

    auto PhysicsSystem::create_rigid_body(const RigidBody::Description &description, EntityHandle entity) -> RigidBodyHandle
    {
        const auto transform = Transform{description.local_transform};
        const auto handle = create_box(
            {{-1.f}, {1.f}},
            transform.position,
            description.object_layer,
            description.motion_type,
            entity);
        _rigid_bodies[handle]->set_local_transform(transform);

        return handle;
    }

    auto PhysicsSystem::duplicate(RigidBodyHandle handle) -> RigidBodyHandle
    {
        const auto &rb = (*this)[handle];
        contract_assert(rb);

        const auto handle_pair = std::bit_cast<HandlePair>(rb->user_data());
        contract_assert(handle_pair.body == handle);

        return create_rigid_body(rb->description(), handle_pair.entity);
    }

    auto PhysicsSystem::create_constraint(RigidBodyHandle rb1_handle, RigidBodyHandle rb2_handle, const Vector3 &anchor) -> ConstraintHandle
    {
        const auto rb1 = (*this)[rb1_handle];
        contract_assert(rb1);

        const auto rb2 = (*this)[rb2_handle];
        contract_assert(rb2);

        auto jolt_ids = std::array<::JPH::BodyID, 2zu>{rb1->native_handle(), rb2->native_handle()};

        const auto &lock_interface = _physics_system.GetBodyLockInterface();
        auto lock = ::JPH::BodyLockMultiWrite{lock_interface, std::ranges::data(jolt_ids), std::ranges::size(jolt_ids)};

        if (auto *b1 = lock.GetBody(0); b1)
        {
            if (auto *b2 = lock.GetBody(1); b2)
            {
                auto settings = ::JPH::ConeConstraintSettings{};
                settings.mHalfConeAngle = .75f;
                settings.mSpace = ::JPH::EConstraintSpace::WorldSpace;
                settings.mPoint1 = to_jolt(anchor);
                settings.mPoint2 = to_jolt(anchor);
                auto *constraint = settings.Create(*b1, *b2);
                contract_assert(constraint);

                _physics_system.AddConstraint(static_cast<::JPH::TwoBodyConstraint *>(constraint));

                return _constraints.emplace(constraint);
            }
        }

        return {};
    }

    auto PhysicsSystem::remove(RigidBodyHandle handle) -> void
    {
        const auto &rb = (*this)[handle];
        contract_assert(rb);

        _physics_system.GetBodyInterface().RemoveBody(rb->native_handle());

        _rigid_bodies.remove(handle);
    }

    auto PhysicsSystem::remove(std::span<RigidBodyHandle> handles) -> void
    {
        for (const auto handle : handles)
        {
            remove(handle);
        }
    }

    auto PhysicsSystem::create_virtual_character_controller() -> VirtualCharacterControllerHandle
    {
        return _character_controllers.emplace(std::addressof(_physics_system));
    }

    auto PhysicsSystem::remove(VirtualCharacterControllerHandle handle) -> void
    {
        _character_controllers.remove(handle);
    }

    auto PhysicsSystem::update(Duration delta) -> void
    {
        static auto last_update = Duration{};

        last_update += delta;

        if (last_update > 33ms)
        {
            const auto tick = 33ms;
            const auto jolt_tick = std::chrono::duration_cast<std::chrono::duration<float>>(33ms).count();

            for (auto &controller : _character_controllers.data())
            {
                controller.update(tick, to_native(_physics_system.GetGravity()));
            }

            _physics_system.Update(jolt_tick, 1, &_temp_allocator, &_job_system);

            last_update = Duration{};
        }
    }

    auto PhysicsSystem::draw_debug(const Vector3 &position, bool debug_mode) -> void
    {
        auto &dl = service<DebugLayer>();

        const auto should_draw = [&](DebugType type)
        {
            const auto layer_type = dl.layer_type(type);

            switch (layer_type)
            {
                using enum DebugLayerType;

            case NONE:
                return false;
            case ALL:
                return true;
            case DEFAULT:
                return !debug_mode;
            case DEBUG:
                return debug_mode;
            }

            return false;
        };

        if (_debug_renderer)
        {
            _debug_renderer->SetCameraPos(to_jolt(position));

            static const auto settings = ::JPH::BodyManager::DrawSettings{};

            if (should_draw(DebugType::PHYSICS))
            {
                auto filter = SelectLayerDrawFilter{ObjectLayer::WORLD_COLLIDERS};
                _debug_renderer->debug_type = DebugType::PHYSICS;
                _physics_system.DrawBodies(
                    settings,
                    std::addressof(*_debug_renderer),
                    std::addressof(filter));
            }

            if (should_draw(DebugType::CHARACTER_CONTROLLER))
            {
                auto filter = SelectLayerDrawFilter{ObjectLayer::CHARACTER_CONTROLLER};
                _debug_renderer->debug_type = DebugType::CHARACTER_CONTROLLER;
                _physics_system.DrawBodies(
                    settings,
                    std::addressof(*_debug_renderer),
                    std::addressof(filter));
            }

            if (should_draw(DebugType::HIT_BOX))
            {
                auto filter = SelectLayerDrawFilter{ObjectLayer::HIT_BOX};
                _debug_renderer->debug_type = DebugType::HIT_BOX;
                _physics_system.DrawBodies(
                    settings,
                    std::addressof(*_debug_renderer),
                    std::addressof(filter));
            }

            if (should_draw(DebugType::PROP))
            {
                auto filter = SelectLayerDrawFilter{ObjectLayer::PROP};
                _debug_renderer->debug_type = DebugType::PROP;
                _physics_system.DrawBodies(
                    settings,
                    std::addressof(*_debug_renderer),
                    std::addressof(filter));
            }

            if (should_draw(DebugType::CONSTRAINTS))
            {
                _debug_renderer->debug_type = DebugType::CONSTRAINTS;
                _physics_system.DrawConstraints(std::addressof(*_debug_renderer));
            }

            for (auto &controller : _character_controllers.data())
            {
                controller.debug_draw(*_debug_renderer);
            }
        }
    }

    auto PhysicsSystem::cast_ray(const Ray &ray) const -> std::optional<IntersectionResult>
    {
        const auto jolt_ray = to_jolt(ray);
        auto hit_result = ::JPH::RayCastResult{};

        const auto hit = _physics_system.GetNarrowPhaseQuery().CastRay(jolt_ray, hit_result, {}, _cast_ray_layer_filter);

        if (hit)
        {
            auto &interface = _physics_system.GetBodyInterface();
            const auto body_id = hit_result.mBodyID;
            const auto handle_pair = std::bit_cast<HandlePair>(interface.GetUserData(body_id));

            if (const auto lock = ::JPH::BodyLockRead{_physics_system.GetBodyLockInterface(), body_id}; lock.Succeeded())
            {
                const auto hit_pos = jolt_ray.GetPointOnRay(hit_result.mFraction);

                const auto &body = lock.GetBody();
                const auto normal = body.GetWorldSpaceSurfaceNormal(hit_result.mSubShapeID2, hit_pos);

                return IntersectionResult{
                    .entity = handle_pair.entity,
                    .body = handle_pair.body,
                    .position = to_native(hit_pos),
                    .normal = to_native(normal),
                    .distance = (hit_pos - jolt_ray.mOrigin).Length(),
                };
            }
        }

        return {};
    }

    auto PhysicsSystem::debug_renderer() -> std::optional<PhysicsDebugRenderer &>
    {
        return _debug_renderer.transform([](auto &e) -> decltype(auto)
                                         { return e; });
    }

    auto PhysicsSystem::gravity() const -> Vector3
    {
        return to_native(_physics_system.GetGravity());
    }
    auto PhysicsSystem::set_gravity(const Vector3 &gravity) -> void
    {
        _physics_system.SetGravity(to_jolt(gravity));
    }

    auto PhysicsSystem::sweep(const Vector3 &start, const Vector3 &end, float sphere_radius) const -> bool
    {
        const auto sphere = ::JPH::SphereShape{sphere_radius};
        const auto displacement = end - start;

        const auto cast = ::JPH::RShapeCast::sFromWorldTransform(
            &sphere, ::JPH::Vec3::sReplicate(1.f), ::JPH::RMat44::sTranslation(to_jolt(start)), to_jolt(displacement));

        const auto settings = ::JPH::ShapeCastSettings{};
        auto collector = ::JPH::ClosestHitCollisionCollector<::JPH::CastShapeCollector>{};

        _physics_system.GetNarrowPhaseQuery().CastShape(cast, settings, ::JPH::RVec3::sZero(), collector, _static_broad_phase_layer_filter);

        return collector.HadHit();
    }

}