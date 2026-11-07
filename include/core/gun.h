#pragma once

#include <vector>

#include "core/camera.h"
#include "core/clock.h"
#include "core/entity.h"
#include "events/input_map.h"
#include "math/bounded_number.h"
#include "math/ray.h"
#include "math/spring.h"
#include "math/transform.h"

namespace ufps
{
    class Gun
    {
    public:
        struct Description
        {
            Duration fire_rate;
            BoundedFloat<0.f, 1.f> shot_recoil;
            BoundedFloat<0.f, 1.f> yaw_gain;
            Duration yaw_settle_time;
            BoundedFloat<0.f, 1.f> pitch_gain;
            Duration pitch_settle_time;
            BoundedFloat<0.f, .15f> kick_distance;
            BoundedFloat<0.f, .2f> kick_pitch;
            Duration kick_settle_time;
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
        Transform _rest_transform;
        bool _rest_transform_set;
        Duration _shoot_timer;
        Duration _fire_rate;
        BoundedFloat<0.f, 1.f> _shot_recoil;
        Spring _recoil_spring;
        Spring _yaw_spring;
        BoundedFloat<0.f, 2.f> _yaw_gain;
        Duration _yaw_settle_time;
        Spring _pitch_spring;
        BoundedFloat<0.f, 2.f> _pitch_gain;
        Duration _pitch_settle_time;
        float _recoil_target;
        Spring _kick_spring;
        BoundedFloat<0.f, .15f> _kick_distance;
        BoundedFloat<0.f, .2f> _kick_pitch;
        Duration _kick_settle_time;
    };
}