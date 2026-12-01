#include "core/player_actor.h"

#include <numbers>

#include "audio/audio_manager.h"
#include "core/actor.h"
#include "core/camera.h"
#include "core/gun.h"
#include "core/scene.h"
#include "core/service_locator.h"
#include "events/input_map.h"
#include "graphics/color.h"
#include "graphics/particle_manager.h"
#include "math/random.h"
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
        EntityHandle gun_handle,
        Gun gun,
        const InputMap &input_map,
        VirtualCharacterController &character_controller,
        Scene &scene)
        : Actor{entity},
          _gun_handle{gun_handle},
          _gun{std::move(gun)},
          _input_map{input_map},
          _character_controller{character_controller},
          _scene{scene},
          _walk_sound_timer{},
          _yaw{std::numbers::pi_v<float>},
          _pitch{}
    {
        service<CameraHandle>() = _camera;
    }

    auto PlayerActor::gun() const -> const Gun &
    {
        return _gun;
    }

    auto PlayerActor::set_gun(Gun gun) -> void
    {
        _gun = std::move(gun);
    }

    auto PlayerActor::update(Duration delta) -> void
    {
        const auto &[em, cm, am, pm] = services<EntityManager, CameraManager, AudioManager, ParticleManager>();

        _walk_sound_timer += delta;

        if (_input_map.is_any_set<Key::W, Key::S, Key::A, Key::D>())
        {
            if (_walk_sound_timer >= 600ms)
            {
                am.play("walk.wav");
                _walk_sound_timer = {};
            }
        }

        const auto camera = cm[_camera];
        contract_assert(camera);

        auto gun_entity = em[_gun_handle];
        contract_assert(gun_entity);

        const auto &[mouse_delta, final_recoil, bullets_fired] = _gun.update(delta, *gun_entity, _input_map, *camera);

        _pitch -= mouse_delta;
        _yaw += _input_map.delta_x;

        constexpr auto pitch_eps = 0.0001f;
        _pitch = std::clamp(_pitch, (-std::numbers::pi_v<float> / 2.f) + pitch_eps, (std::numbers::pi_v<float> / 2.f) - pitch_eps);

        _character_controller.set_walk_direction(walk_direction(_input_map, *camera));

        auto player = em[_entity];
        contract_assert(player);

        const auto &transform = player->transform();

        auto new_transform = Transform{_character_controller.position(), {1.f}, Quaternion{_yaw, _pitch - final_recoil, 0.f}};
        new_transform.position.y = transform.position.y;

        player->set_transform(new_transform);

        // static const auto textures = std::array<std::string_view, 4zu>{{
        //     "textures/bullet_hole1.dds",
        //     "textures/bullet_hole2.dds",
        //     "textures/bullet_hole3.dds",
        //     "textures/bullet_hole4.dds",
        // }};

        // for (const auto &bullet_ray : bullets_fired)
        // {
        //     if (const auto intersection = _scene.intersect_ray(bullet_ray); intersection)
        //     {
        //         _scene.add_decal(
        //             {intersection->position,
        //              {.05f, .01f, .05f},
        //              Quaternion{{0.f, 1.f, 0.f}, intersection->normal} * Quaternion{{0.f, 1.f, 0.f}, random::rand_real(0.f, 2.f * std::numbers::pi_v<float>)}},
        //             random::rand_element(textures));

        //         pm.spawn_sparks(intersection->position, intersection->normal * 2.f);
        //         for (auto i = 0; i < 10; ++i)
        //         {
        //             pm.spawn_sparks(
        //                 intersection->position,
        //                 intersection->normal +
        //                     Vector3{
        //                         random::rand_real(-.5f, .5f),
        //                         random::rand_real(-.5f, .5f),
        //                         random::rand_real(-.5f, .5f)} *
        //                         2.f);
        //         }
        //     }
        // }
    }
}