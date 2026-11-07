#include "core/gun.h"

#include <vector>

#include "audio/audio_manager.h"
#include "core/camera.h"
#include "core/clock.h"
#include "core/entity.h"
#include "events/input_map.h"
#include "math/ray.h"
#include "math/spring.h"

namespace ufps
{

    Gun::Gun(Description description)
        : _shoot_timer{},
          _fire_rate{description.fire_rate},
          _shot_recoil{description.shot_recoil},
          _recoil_spring{0.f, 0.f, 0.f, 2.f * std::numbers::pi_v<float>},
          _turn_spring{0.f, 0.f, 0.f, 4.f * std::numbers::pi_v<float>},
          _bob_spring{0.f, 0.f, 0.f, 4.f * std::numbers::pi_v<float>, 0.5f},
          _recoil_target{}
    {
    }

    auto Gun::update(Duration delta, Entity &entity, const InputMap &input_map, const Camera &camera) -> UpdateResult
    {
        auto result = UpdateResult{};

        const auto &[am] = services<AudioManager>();

        _shoot_timer += delta;

        if (const auto mouse_event = input_map.mouse_event; mouse_event && mouse_event->state() == MouseButtonState::DOWN)
        {
            if (_shoot_timer >= _fire_rate)
            {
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

        const auto gun_pos = _turn_spring.update(delta);

        static auto gun_roll = float{};
        const auto roll_delta = gun_pos - gun_roll;
        gun_roll = gun_pos;

        static auto gun_pitch = float{};
        const auto pitch_delta = result.final_recoil - gun_pitch;
        gun_pitch = result.final_recoil;

        const auto bob_amount = _bob_spring.update(delta);

        static auto bob = float{};
        const auto bob_delta = bob_amount - bob;
        bob = bob_amount;

        _turn_spring.add_impulse(input_map.delta_x * 0.05f);
        auto gun_transform = entity.local_transform() * Transform{{}, {1.f}, Quaternion{-roll_delta, 0.f, -pitch_delta}};
        gun_transform.position.y += bob_delta;
        entity.set_transform(gun_transform);

        return result;
    }

    auto Gun::description() const -> Description
    {
        return {.fire_rate = _fire_rate, .shot_recoil = _shot_recoil};
    }

}