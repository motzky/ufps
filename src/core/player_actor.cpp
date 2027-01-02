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
#include "physics/physics_layers.h"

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
        VirtualCharacterControllerHandle character_controller_handle,
        Scene &scene)
        : Actor{entity},
          _gun_handle{gun_handle},
          _gun{std::move(gun)},
          _input_map{input_map},
          _character_controller_handle{character_controller_handle},
          _scene{scene},
          _walk_sound_timer{},
          _yaw{std::numbers::pi_v<float>},
          _pitch{},
          _held_item{},
          _prev_right_click{false}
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
        const auto &[em, cm, am, pm, ps] = services<EntityManager, CameraManager, AudioManager, ParticleManager, PhysicsSystem>();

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

        const auto &[mouse_delta, final_recoil] = _gun.update_movement(delta, *gun_entity, _input_map);

        _pitch -= mouse_delta;
        _yaw += _input_map.delta_x;

        constexpr auto pitch_eps = 0.0001f;
        _pitch = std::clamp(_pitch, (-std::numbers::pi_v<float> / 2.f) + pitch_eps, (std::numbers::pi_v<float> / 2.f) - pitch_eps);

        auto character_controller = ps[_character_controller_handle];
        contract_assert(character_controller);

        if (_input_map.is_set(Key::SPACE))
        {
            character_controller->jump();
        }

        character_controller->set_walk_direction(walk_direction(_input_map, *camera));

        auto player = em[_entity];
        contract_assert(player);

        static constexpr auto capsule_offset = Vector3{0.f, 1.f, 0.f};

        auto new_transform = Transform{
            character_controller->position() + capsule_offset, {1.f}, Quaternion{_yaw, _pitch - final_recoil, 0.f}};

        set_transform(new_transform);

        _bullets_fired = _gun.update_bullets(delta, _input_map, *camera);

        const auto right_click_pressed = _input_map.mouse_event &&
                                         _input_map.mouse_event->button() == MouseButton::RIGHT &&
                                         _input_map.mouse_event->state() == MouseButtonState::DOWN &&
                                         !_prev_right_click;

        if (_held_item)
        {
            const auto rb = ps[_held_item];
            contract_assert(rb);

            rb->warp(camera->position() + (camera->direction() * 2.f));

            if (_input_map.mouse_event->button() == MouseButton::LEFT &&
                _input_map.mouse_event->state() == MouseButtonState::DOWN)
            {
                rb->set_state(ObjectLayer::PROP, MotionType::DYNAMIC);
                rb->apply_impulse(camera->direction() * 75.f, rb->transform().position);
                _held_item = {};
            }
            else if (right_click_pressed)
            {
                rb->set_state(ObjectLayer::PROP, MotionType::DYNAMIC);
                _held_item = {};
            }
        }
        else
        {
            if (right_click_pressed)
            {
                const auto ray = Ray{camera->position(), camera->direction()};
                if (const auto intersection = ps.cast_ray(ray); intersection)
                {
                    if (intersection->distance < 5.f)
                    {
                        if (const auto rb = ps[intersection->body]; rb)
                        {
                            if (rb->object_layer() == ObjectLayer::PROP)
                            {
                                rb->set_state(ObjectLayer::PROP, MotionType::STATIC);
                                _held_item = intersection->body;
                            }
                        }
                    }
                }
            }
        }
    }

    auto PlayerActor::yield_bullets_fired() -> std::vector<Ray>
    {
        auto tmp = std::vector<Ray>{};
        std::ranges::swap(tmp, _bullets_fired);
        return tmp;
    }

    auto PlayerActor::jump_strength() const -> float
    {
        const auto &[ps] = services<PhysicsSystem>();

        auto character_controller = ps[_character_controller_handle];
        contract_assert(character_controller);

        return character_controller->jump_strength();
    }
    auto PlayerActor::set_jump_strength(float jump_strength) -> void
    {
        const auto &[ps] = services<PhysicsSystem>();

        auto character_controller = ps[_character_controller_handle];
        contract_assert(character_controller);

        character_controller->set_jump_strength(jump_strength);
    }

}