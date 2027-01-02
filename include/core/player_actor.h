#pragma once

#include "core/actor.h"
#include "core/clock.h"
#include "core/entity_manager.h"
#include "core/gun.h"
#include "core/scene.h"
#include "events/input_map.h"
#include "physics/rigid_body.h"
#include "physics/virtual_character_controller.h"

namespace ufps
{
    class PlayerActor : public Actor
    {
    public:
        PlayerActor(
            EntityHandle entity,
            EntityHandle gun_entity,
            Gun gun,
            const InputMap &input_map,
            VirtualCharacterControllerHandle character_controller_handle,
            Scene &scene);
        ~PlayerActor() override = default;

        auto gun() const -> const Gun &;
        auto set_gun(Gun gun) -> void;

        auto update(Duration delta) -> void override;

        auto yield_bullets_fired() -> std::vector<Ray>;

        auto jump_strength() const -> float;

        auto set_jump_strength(float jump_strength) -> void;

    private:
        EntityHandle _gun_handle;
        Gun _gun;
        const InputMap &_input_map;
        VirtualCharacterControllerHandle _character_controller_handle;
        Scene &_scene;
        Duration _walk_sound_timer;
        float _yaw;
        float _pitch;
        std::vector<Ray> _bullets_fired;
        RigidBodyHandle _held_item;
        bool _prev_right_click;
    };

}