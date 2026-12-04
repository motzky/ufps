#include "core/actor.h"

#include "core/camera.h"
#include "core/camera_manager.h"
#include "core/clock.h"
#include "core/entity_manager.h"
#include "core/service_locator.h"
#include "math/transform.h"
#include "math/vector3.h"

namespace ufps
{
    Actor::Actor(EntityHandle entity)
        : _camera{},
          _entity{entity}
    {
        const auto &[em, cm] = services<EntityManager, CameraManager>();
        const auto e = em[_entity];
        ensure(e, "entity missing");

        const auto camera_handle = e->camera();
        ensure(!!camera_handle, "no camera attached to entity");

        const auto cam = cm[camera_handle];
        ensure(cam, "camera missing");

        _camera = camera_handle;
    }

    auto Actor::transform() const -> Transform
    {
        const auto &[em] = services<EntityManager>();
        const auto e = em[_entity];
        ensure(e, "entity missing");

        return e->transform();
    }

    auto Actor::set_transform(const Transform &transform) -> void
    {
        const auto &[em] = services<EntityManager>();
        const auto e = em[_entity];
        ensure(e, "entity missing");

        e->set_transform(transform);
    }

    auto Actor::translate(const Vector3 &delta) -> void
    {
        const auto &[em] = services<EntityManager>();
        const auto e = em[_entity];
        contract_assert(e);

        auto transform = e->transform();
        transform.position += delta;
        e->set_transform(transform);
    }

    auto Actor::entity() const -> EntityHandle
    {
        return _entity;
    }

}