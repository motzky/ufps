#include "core/gun.h"

#include <chrono>
#include <vector>

#include "core/camera.h"
#include "core/clock.h"
#include "core/entity.h"
#include "events/input_map.h"
#include "math/cone.h"
#include "math/random.h"
#include "math/ray.h"
#include "math/spring.h"
#include "math/vector3.h"

using namespace std::literals;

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
          _description{description},
          _recoil_target{},
          _shoot_timer{},
          _fire_rate{description.fire_rate},
          _recoil_spring{0.f, 0.f, 0.f, 2.f * std::numbers::pi_v<float>},
          _yaw_spring{0.f, 0.f, 0.f, duration_to_angular_frequency(description.yaw_settle_time)},
          _pitch_spring{0.f, 0.f, 0.f, duration_to_angular_frequency(description.pitch_settle_time)},
          _kick_spring{0.f, 0.f, 0.f, duration_to_angular_frequency(description.kick_settle_time) * .5f},
          _bob_reset{0.f, 0.f, 0.f, duration_to_angular_frequency(description.bob_settle_time) * .1f},
          _bob_elapsed_time{},
          _min_cone_theta{.001f},
          _max_bullet_distance{30.f},
          _fire_cone{.origin = {}, .extent = {}, .theta = _min_cone_theta},
          _max_fire_cone{.origin = {}, .extent = {}, .theta = _min_cone_theta * 15.f}
    {
    }

    auto Gun::update_movement(Duration delta, Entity &entity, const InputMap &input_map) -> UpdateResult
    {
        if (!_rest_transform_set)
        {
            _rest_transform = entity.local_transform();
            _rest_transform_set = true;
        }

        auto result = UpdateResult{};

        auto bob = float{};
        _bob_elapsed_time += std::chrono::duration_cast<std::chrono::duration<float>>(delta).count();

        if (input_map.is_any_set<Key::W, Key::A, Key::S, Key::D>())
        {
            bob = std::sin(_bob_elapsed_time * _description.bob_frequency) * _description.bob_amplitude;
            _bob_reset.set_position(bob);
        }
        else
        {
            _bob_elapsed_time = {};
            bob = _bob_reset.update(delta);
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

        _yaw_spring.add_impulse(input_map.delta_x * _description.yaw_gain);
        const auto yaw_offset = _yaw_spring.update(delta);

        _pitch_spring.add_impulse(input_map.delta_y * _description.pitch_gain);
        const auto _pitch_offset = _pitch_spring.update(delta);

        // Different from nbaggs !
        // He has to invert the direction, while we have a gun transform that corrects it, so
        // we can use the spring as is
        const auto kick_recoil = _kick_spring.update(delta);

        auto gun_transform =
            Transform{
                {0.f, bob, -(_description.kick_distance * kick_recoil)},
                {1.f},
                Quaternion{-_pitch_offset, 0.f, yaw_offset}} *
            _rest_transform;

        entity.set_transform(gun_transform);

        return result;
    }

    auto Gun::update_bullets(Duration delta, const InputMap &input_map, const Camera &camera) -> std::vector<Ray>
    {
        auto bullets_fired = std::vector<Ray>{};

        _shoot_timer += delta;

        if (const auto mouse_event = input_map.mouse_event; mouse_event && mouse_event->button() == MouseButton::LEFT && mouse_event->state() == MouseButtonState::DOWN)
        {
            if (_shoot_timer >= _fire_rate)
            {
                _kick_spring.add_impulse(1.f);

                _shoot_timer = {};
                _recoil_target += _description.shot_recoil;

                const auto bullet_direction = random::rand_vector3(Vector3::normalize(camera.direction()), _fire_cone.theta);

                bullets_fired.push_back({camera.transform().position, bullet_direction * 100.f});
                _fire_cone.theta = std::min(_max_fire_cone.theta, _fire_cone.theta + .001f);
            }
        }
        else
        {
            _recoil_target = {};
            _fire_cone.theta = std::max(_min_cone_theta, _fire_cone.theta - .001f);
        }

        _fire_cone.origin = camera.position();
        _fire_cone.extent = Vector3::normalize(camera.direction()) * _max_bullet_distance;

        _max_fire_cone.origin = _fire_cone.origin;
        _max_fire_cone.extent = _fire_cone.extent;

        return bullets_fired;
    }

    auto Gun::description() const -> Description
    {
        return _description;
    }

    auto Gun::fire_sound_name() const -> std::string_view
    {
        return "single-laser-shot.wav"sv;
    }

    auto Gun::fire_cone() const -> Cone
    {
        return _fire_cone;
    }

    auto Gun::max_fire_cone() const -> Cone
    {
        return _max_fire_cone;
    }
}