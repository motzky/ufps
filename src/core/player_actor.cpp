#include "core/player_actor.h"

#include "audio/audio_manager.h"
#include "core/actor.h"
#include "core/camera.h"
#include "core/scene.h"
#include "core/service_locator.h"
#include "events/input_map.h"
#include "graphics/color.h"
#include "graphics/debug_layer.h"
#include "math/ray.h"
#include "math/spring.h"
#include "math/transform.h"
#include "math/vector3.h"

using namespace std::literals;

namespace
{
    auto walk_direction(const ufps::InputMap &input_map, const ufps::Camera &camera) -> ufps::Vector3
    {
        auto direction = ufps::Vector3{};

        const auto camera_direction = camera.direction();
        const auto forward = ufps::Vector3::normalize({camera_direction.x, 0.f, camera_direction.z});

        if (input_map[ufps::Key::W])
        {
            direction += forward;
        }
        if (input_map[ufps::Key::S])
        {
            direction -= forward;
        }
        if (input_map[ufps::Key::D])
        {
            direction += camera.right();
        }
        if (input_map[ufps::Key::A])
        {
            direction -= camera.right();
        }
        // if (key_map[ufps::Key::SPACE])
        // {
        //     direction += camera.up();
        // }
        // if (key_map[ufps::Key::LCTRL])
        // {
        //     direction -= camera.up();
        // }

        // auto factor = 96.f;
        // if (key_map[ufps::Key::LSHIFT])
        // {
        //     factor /= 4.f;
        // }

        // return direction / factor;
        return ufps::Vector3::normalize(direction);
    }

}

namespace ufps
{
    PlayerActor::PlayerActor(
        EntityHandle entity,
        EntityHandle gun,
        const InputMap &input_map,
        VirtualCharacterController &character_controller,
        const Scene &scene)
        : Actor{entity},
          _gun{gun},
          _input_map{input_map},
          _character_controller{character_controller},
          _scene{scene},
          _walk_sound_timer{},
          _recoil_spring{0.f, 0.f, 0.f, 2.f * std::numbers::pi_v<float>},
          _turn_spring{0.f, 0.f, 0.f, 4.f * std::numbers::pi_v<float>},
          _bob_spring{0.f, 0.f, 0.f, 4.f * std::numbers::pi_v<float>, 0.5f},
          _yaw{std::numbers::pi_v<float>},
          _pitch{},
          _recoil_target{}
    {
        service<CameraHandle>() = _camera;
    }

    auto PlayerActor::update(Duration delta) -> void
    {
        const auto &[em, cm, dl, am] = services<EntityManager, CameraManager, DebugLayer, AudioManager>();

        _shoot_timer += delta;
        _walk_sound_timer += delta;

        if (_input_map.is_any_set<Key::W, Key::S, Key::A, Key::D>())
        {
            if (_walk_sound_timer >= 600ms)
            {
                am.play("walk.wav");
                _bob_spring.add_impulse(0.01f);
                _walk_sound_timer = {};
            }
        }

        const auto camera = cm[_camera];
        contract_assert(camera);

        if (const auto mouse_event = _input_map.mouse_event; mouse_event && mouse_event->state() == MouseButtonState::DOWN)
        {
            if (_shoot_timer >= 100ms)
            {
                _shoot_timer = {};
                _recoil_target += 0.02f;

                am.play("single-laser-shot.wav");

                const auto bullet_ray = Ray{camera->transform().position, camera->direction() * 100.f};

                if (const auto intersection = _scene.intersect_ray(bullet_ray); intersection)
                {
                    _pew_pew_lines.push_back(std::make_tuple(intersection->position, intersection->position + (intersection->normal * 0.5f), Color::blue()));

                    _pew_pew_lines.push_back(std::make_tuple(bullet_ray.origin, bullet_ray.origin + (bullet_ray.direction * intersection->distance), Color::hot_pink()));
                }
                else
                {
                    _pew_pew_lines.push_back(std::make_tuple(bullet_ray.origin, bullet_ray.origin + (bullet_ray.direction * 100.f), Color::red()));
                }
            }
        }
        else
        {
            _recoil_target = {};
        }

        _recoil_spring.set_equilibrium_position(_recoil_target);
        const auto recoil = _recoil_spring.update(delta);

        auto mouse_delta = _input_map.delta_y;

        if (mouse_delta > 0.f && recoil > 0.f)
        {
            const auto compensation = std::min(mouse_delta, recoil);
            _recoil_spring.add_impulse(-compensation);
            _recoil_target = std::max(0.f, _recoil_target - compensation);
            _recoil_spring.set_equilibrium_position(_recoil_target);
        }

        _pitch -= mouse_delta;
        _yaw += _input_map.delta_x;

        constexpr auto pitch_eps = 0.0001f;
        _pitch = std::clamp(_pitch, (-std::numbers::pi_v<float> / 2.f) + pitch_eps, (std::numbers::pi_v<float> / 2.f) - pitch_eps);

        _character_controller.set_walk_direction(walk_direction(_input_map, *camera));

        auto player = em[_entity];
        contract_assert(player);

        const auto transform = player->transform();

        auto new_transform = Transform{_character_controller.position(), {1.f}, Quaternion{_yaw, _pitch - recoil, 0.f}};
        new_transform.position.y = transform.position.y;

        player->set_transform(new_transform);

        auto gun = em[_gun];
        contract_assert(gun);

        const auto gun_pos = _turn_spring.update(delta);

        static auto gun_roll = float{};
        const auto roll_delta = gun_pos - gun_roll;
        gun_roll = gun_pos;

        static auto gun_pitch = float{};
        const auto pitch_delta = recoil - gun_pitch;
        gun_pitch = recoil;

        const auto bob_amount = _bob_spring.update(delta);

        static auto bob = float{};
        const auto bob_delta = bob_amount - bob;
        bob = bob_amount;

        _turn_spring.add_impulse(_input_map.delta_x * 0.05f);
        auto gun_transform = gun->local_transform() * Transform{{}, {1.f}, Quaternion{-roll_delta, 0.f, -pitch_delta}};
        gun_transform.position.y += bob_delta;
        gun->set_transform(gun_transform);

        for (const auto &[start, end, color] : _pew_pew_lines)
        {
            dl.push_line(start, end, color, DebugLayerType::DEFAULT);
        }
    }
}