#include "core/gun.h"

#include <vector>

#include "audio/audio_manager.h"
#include "core/camera.h"
#include "core/clock.h"
#include "core/entity.h"
#include "events/input_map.h"
#include "math/ray.h"
#include "math/spring.h"

namespace
{
    constexpr auto duration_to_angular_frequency(ufps::Duration duration) -> float
    {
        constexpr static auto settling_constant = 5.8339f;
        return settling_constant / std::chrono::duration_cast<std::chrono::duration<float>>(duration).count();
    }
}

namespace ufps
{

    Gun::Gun(Description description)
        : _rest_transform{},
          _rest_transform_set{false},
          _shoot_timer{},
          _fire_rate{description.fire_rate},
          _shot_recoil{description.shot_recoil},
          _recoil_spring{0.f, 0.f, 0.f, 2.f * std::numbers::pi_v<float>},
          _yaw_spring{0.f, 0.f, 0.f, duration_to_angular_frequency(description.yaw_settle_time)},
          _yaw_gain{description.yaw_gain},
          _yaw_settle_time{description.yaw_settle_time},
          _pitch_spring{0.f, 0.f, 0.f, duration_to_angular_frequency(description.pitch_settle_time)},
          _pitch_gain{description.pitch_gain},
          _pitch_settle_time{description.pitch_settle_time},
          _recoil_target{},
          _kick_spring{0.f, 0.f, 0.f, duration_to_angular_frequency(description.kick_settle_time)},
          _kick_distance{description.kick_distance},
          _kick_pitch{description.kick_pitch},
          _kick_settle_time{description.kick_settle_time}
    {
    }

    auto Gun::update(Duration delta, Entity &entity, const InputMap &input_map, const Camera &camera) -> UpdateResult
    {
        if (!_rest_transform_set)
        {
            _rest_transform = entity.local_transform();
            _rest_transform_set = true;
        }

        auto result = UpdateResult{};

        const auto &[am] = services<AudioManager>();

        _shoot_timer += delta;

        if (const auto mouse_event = input_map.mouse_event; mouse_event && mouse_event->state() == MouseButtonState::DOWN)
        {
            if (_shoot_timer >= _fire_rate)
            {
                _kick_spring.add_impulse(1.f);

                _shoot_timer = {};
                _recoil_target += _shot_recoil;

                am.play("single-laser-shot.wav");

                result.bullets_fired.push_back({camera.transform().position, camera.direction() * 100.f});
            }
        }
        else
        {
            _recoil_target = {};
        }

        _recoil_spring.set_equilibrium_position(_recoil_target);

        result.final_recoil = _recoil_spring.update(delta);
        result.final_mouse_y_delta = input_map.delta_y;

        if (result.final_mouse_y_delta > 0.f && result.final_recoil > 0.f)
        {
            const auto compensation = std::min(result.final_mouse_y_delta, result.final_recoil);
            _recoil_spring.add_impulse(-compensation);
            _recoil_target = std::max(0.f, _recoil_target - compensation);
            _recoil_spring.set_equilibrium_position(_recoil_target);

            result.final_mouse_y_delta -= compensation;
        }

        _yaw_spring.add_impulse(input_map.delta_x * _yaw_gain);
        const auto yaw_offset = _yaw_spring.update(delta);

        _pitch_spring.add_impulse(input_map.delta_y * _pitch_gain);
        const auto _pitch_offset = _pitch_spring.update(delta);

        const auto kick_recoil = _kick_spring.update(delta);

        auto gun_transform =
            _rest_transform *
            Transform{
                {0.f, 0.f, _kick_distance * kick_recoil},
                {1.f},
                Quaternion{-_pitch_offset, 0.f, yaw_offset + static_cast<float>(_kick_pitch) * kick_recoil}};

        entity.set_transform(gun_transform);

        return result;
    }

    auto Gun::description() const -> Description
    {
        return {
            .fire_rate = _fire_rate,
            .shot_recoil = _shot_recoil,
            .yaw_gain = _yaw_gain,
            .yaw_settle_time = _yaw_settle_time,
            .pitch_gain = _pitch_gain,
            .pitch_settle_time = _pitch_settle_time,
            .kick_distance = _kick_distance,
            .kick_pitch = _kick_pitch,
            .kick_settle_time = _kick_settle_time};
    }

}