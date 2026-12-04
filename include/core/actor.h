#pragma once

#include "core/camera_manager.h"
#include "core/clock.h"
#include "core/entity_manager.h"
#include "math/transform.h"
#include "math/vector3.h"

namespace ufps
{
    class Actor
    {
    public:
        Actor(EntityHandle entity);
        virtual ~Actor() = default;

        Actor(const Actor &) = delete;
        auto operator=(const Actor &) -> Actor & = delete;
        Actor(Actor &&) = default;
        auto operator=(Actor &&) -> Actor & = default;

        virtual auto update(Duration elapsed) -> void = 0;

        auto &camera(this auto &&self);

        auto transform() const -> Transform;
        auto set_transform(const Transform &transform) -> void;
        auto translate(const Vector3 &delta) -> void;

        auto entity() const -> EntityHandle;

    protected:
        CameraHandle _camera;
        EntityHandle _entity;
    };

    auto &Actor::camera(this auto &&self)
    {
        return self._camera;
    }

}