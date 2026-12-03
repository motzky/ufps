#pragma once

#include <vector>

#include "core/camera.h"
#include "core/clock.h"
#include "core/entity.h"
#include "events/input_map.h"
#include "math/bounded_number.h"
#include "math/cone.h"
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
            BoundedFloat<0.f, 1.f> bob_amplitude;
            BoundedFloat<0.f, 10.f> bob_frequency;
            Duration bob_settle_time;
        };

        struct UpdateResult
        {
            float final_mouse_y_delta;
            float final_recoil;
        };

        Gun(Description description);

        auto update_movement(Duration delta, Entity &entity, const InputMap &input_map) -> UpdateResult;

        auto update_bullets(Duration delta, const InputMap &input_map, const Camera &camera) -> std::vector<Ray>;

        auto description() const -> Description;

        auto fire_sound_name() const -> std::string_view;

        auto fire_cone() const -> Cone;

        auto max_fire_cone() const -> Cone;

    private:
        Transform _rest_transform;
        bool _rest_transform_set;
        Description _description;
        float _recoil_target;
        Duration _shoot_timer;
        Duration _fire_rate;
        Spring _recoil_spring;
        Spring _yaw_spring;
        Spring _pitch_spring;
        Spring _kick_spring;
        Spring _bob_reset;
        float _bob_elapsed_time;
        float _min_cone_theta;
        float _max_bullet_distance;
        Cone _fire_cone;
        Cone _max_fire_cone;
    };
}