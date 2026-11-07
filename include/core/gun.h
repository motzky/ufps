#pragma once

#include <vector>

#include "core/camera.h"
#include "core/clock.h"
#include "core/entity.h"
#include "events/input_map.h"
#include "math/bounded_number.h"
#include "math/ray.h"
#include "math/spring.h"

namespace ufps
{
    class Gun
    {
    public:
        struct Description
        {
            Duration fire_rate;
            BoundedFloat<0.f, 1.f> shot_recoil;
        };

        struct UpdateResult
        {
            float final_mouse_y_delta;
            float final_recoil;
            std::vector<Ray> bullets_fired;
        };

        Gun(Description description);

        auto update(Duration delta, Entity &entity, const InputMap &input_map, const Camera &camera) -> UpdateResult;

        auto description() const -> Description;

    private:
        Duration _shoot_timer;
        Duration _fire_rate;
        BoundedFloat<0.f, 1.f> _shot_recoil;
        Spring _recoil_spring;
        Spring _turn_spring;
        Spring _bob_spring;
        float _recoil_target;
    };
}