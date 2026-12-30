#pragma once

#include <memory>

#include "core/actor.h"
#include "core/clock.h"
#include "core/entity_manager.h"
#include "core/flycam_actor.h"
#include "core/player_actor.h"
#include "core/scene.h"
#include "core/service_locator.h"
#include "events/input_map.h"
#include "game/enemy_manager.h"
#include "graphics/debug_renderer.h"
#include "graphics/sampler.h"
#include "window.h"

namespace ufps
{
    class Game
    {
    public:
        Game();
        ~Game();

        auto run() -> void;

    private:
        auto load_scene() -> void;
        auto frame_start() -> bool;
        auto pump_events() -> bool;
        auto update() -> bool;
        auto process_awaitables() -> bool;
        auto render() -> bool;
        auto frame_end() -> bool;

        Window _window;
        InputMap _input_map;
        Sampler _default_sampler;
        Duration _delta;
        TimePoint _start_time;
        std::unique_ptr<Scene> _scene;
        std::unique_ptr<DebugRenderer> _renderer;
        std::unique_ptr<PlayerActor> _player_actor;
        std::unique_ptr<FlyCamActor> _flycam_actor;
        Actor *_view_actor;
        Actor *_update_actor;
        bool _show_debug_ui;
        bool _update_game;
        // std::size_t _allocation_tracker;
        std::unique_ptr<Services> _services;
        EnemyManager _enemy_manager;
    };
}