#include "core/game.h"

#include <memory>
#include <numbers>
#include <ranges>
#include <sstream>
#include <variant>
#include <vector>

#ifndef WIN32
#include <GLFW/glfw3.h>
#endif

#include <yaml-cpp/yaml.h>

#include "animation/animation.h"
#include "animation/skeleton.h"
#include "animation/skeleton_manager.h"
#include "audio/audio_manager.h"
#include "concurrency/awaitable_manager.h"
#include "concurrency/task.h"
#include "concurrency/thread_pool.h"
#include "config.h"
#include "core/actor.h"
#include "core/camera_manager.h"
#include "core/clock.h"
#include "core/entity.h"
#include "core/entity_manager.h"
#include "core/flycam_actor.h"
#include "core/gun.h"
#include "core/light_manager.h"
#include "core/manifest_descriptions.h"
#include "core/player_actor.h"
#include "core/render_entity.h"
#include "core/render_entity_manager.h"
#include "core/scene.h"
#include "core/service_locator.h"
#include "events/input_map.h"
#include "events/mouse_wheel_event.h"
#include "game/enemy.h"
#include "game/enemy_manager.h"
#include "game/nav_mesh.h"
#include "graphics/color.h"
#include "graphics/command_buffer.h"
#include "graphics/debug_layer.h"
#include "graphics/debug_renderer.h"
#include "graphics/mesh_data.h"
#include "graphics/mesh_manager.h"
#include "graphics/multi_buffer.h"
#include "graphics/particle_manager.h"
#include "graphics/persistent_buffer.h"
#include "graphics/renderer.h"
#include "graphics/sampler.h"
#include "graphics/shapes.h"
#include "graphics/texture.h"
#include "graphics/texture_manager.h"
#include "graphics/utils.h"
#include "graphics/vertex_data.h"
#include "log.h"
#include "math/cone.h"
#include "math/random.h"
#include "math/ray.h"
#include "math/transform.h"
#include "math/vector3.h"
#include "physics/physics_layers.h"
#include "physics/physics_system.h"
#include "physics/rigid_body.h"
#include "resources/embedded_resource_loader.h"
#include "resources/file_resource_loader.h"
#include "resources/resource_loader.h"
#include "serialization/yaml_serializer.h"
#include "utils/data_buffer.h"
#include "utils/decompress.h"
#include "utils/ensure.h"
#include "utils/exception.h"
#include "utils/time_logger.h"
#include "window.h"

namespace
{
    auto build_mesh_lookup(ufps::ResourceLoader &resource_loader) -> ufps::StringUnorderedMap<std::vector<ufps::MeshView>>
    {
        const auto time_logger = ufps::TimeLogger{};

        auto mesh_lookup = ufps::StringUnorderedMap<std::vector<ufps::MeshView>>{};

        const auto manifest_str = resource_loader.load_string("configs/model_manifest.yaml");
        const auto manifest = ufps::yaml::deserialize<ufps::ModelManifestDescription>(manifest_str);
        ensure(manifest);

        return manifest->models |
               std::views::transform([](const auto &e)
                                     {
            const auto &[name, manifests] = e;
            return std::pair{
                name,
                manifests |
                    std::views::transform([](const auto &m)
                                          { return m.mesh_view; }) |
                    std::ranges::to<std::vector>()}; }) |
               std::ranges::to<ufps::StringUnorderedMap<std::vector<ufps::MeshView>>>();
    }

    auto create_services() -> std::unique_ptr<ufps::Services>
    {
        const auto time_logger = ufps::TimeLogger{};

        auto resource_loader = std::unique_ptr<ufps::ResourceLoader>();
        if constexpr (ufps::config::use_embedded_resource_loader)
        {
            ufps::log::info("using embedded resource loader");
            resource_loader = std::make_unique<ufps::EmbeddedResourceLoader>();
        }
        else
        {
            ufps::log::info("using file resource loader");
            resource_loader = std::make_unique<ufps::FileResourceLoader>(std::vector<std::filesystem::path>{"assets", "build/build_assets"});
        }

        auto texture_manager = std::make_unique<ufps::TextureManager>();

        auto pool = std::make_unique<ufps::ThreadPool>();
        auto awaitable_manager = std::make_unique<ufps::AwaitableManager>(*pool);

        auto mesh_manager = std::make_unique<ufps::MeshManager>(
            ufps::decompress(resource_loader->load_data_buffer("blobs/vertex_data.bin")),
            ufps::decompress(resource_loader->load_data_buffer("blobs/index_data.bin")),
            build_mesh_lookup(*resource_loader));

        auto physics = std::make_unique<ufps::PhysicsSystem>(ufps::DebugRenderMode::ON);

        auto services = std::make_unique<ufps::Services>(
            std::move(awaitable_manager),
            std::move(mesh_manager),
            std::move(physics),
            std::move(texture_manager),
            std::move(pool),
            std::make_unique<ufps::RenderEntityManager>(),
            std::make_unique<ufps::EntityManager>(),
            std::make_unique<ufps::LightManager>(),
            std::make_unique<ufps::CameraManager>(),
            ufps::CameraHandle{},
            std::make_unique<ufps::DebugLayer>(),
            std::make_unique<ufps::AudioManager>(*resource_loader),
            std::make_unique<ufps::ParticleManager>(),
            std::move(resource_loader),
            std::make_unique<ufps::SkeletonManager>());

        ufps::set_services(services.get());

        return services;
    }

    auto load_all_textures(const ufps::Sampler &sampler) -> void
    {
        const auto time_logger = ufps::TimeLogger{};

        ufps::log::debug("services: {}", static_cast<void *>(ufps::impl::g_services));
        const auto &[rl, tm] = ufps::services<ufps::ResourceLoader, ufps::TextureManager>();

        const auto texture_manifest_str = rl.load_string("configs/texture_manifest.yaml");
        const auto texture_manifest = ufps::yaml::deserialize<ufps::TextureManifestDescription>(texture_manifest_str);
        ensure(texture_manifest);

        auto texture_blob = ufps::DataBuffer{};

        {
            // const auto decompress_time_logger = ufps::TimeLogger{};
            texture_blob = ufps::decompress(rl.load_data_buffer("blobs/texture_data.bin"));
        }

        auto textures = std::vector<ufps::Texture>{};
        textures.reserve(std::ranges::size(texture_manifest->textures));

        for (const auto &[name, manifest] : texture_manifest->textures)
        {
            const auto raw_texture_data = std::span{texture_blob.data() + manifest.offset, manifest.size};
            const auto texture_data = ufps::load_texture(raw_texture_data, manifest.is_srgb);

            textures.push_back({texture_data, name, sampler});
        }

        tm.add(std::move(textures));
    }

    auto load_render_entity_manager() -> void
    {
        const auto time_logger = ufps::TimeLogger{};

        auto &&[rem, mm, tm, rl, sm] = ufps::services<ufps::RenderEntityManager, ufps::MeshManager, ufps::TextureManager, ufps::ResourceLoader, ufps::SkeletonManager>();

        const auto model_manifest_str = rl.load_string("configs/model_manifest.yaml");
        const auto model_manifest = ufps::yaml::deserialize<ufps::ModelManifestDescription>(model_manifest_str);
        ensure(model_manifest);

        for (const auto &[name, manifests] : model_manifest->models)
        {
            auto render_entities = std::vector<ufps::RenderEntity>{};

            for (const auto &[mesh_name,
                              mesh_view,
                              albedo_name,
                              normal_name,
                              specular_name,
                              roughness_name,
                              ao_name,
                              emissive_name,
                              normal_compressed,
                              opacity,
                              emissive_intensity] : manifests)
            {

                const auto albedo_index = albedo_name.empty()
                                              ? 65567
                                              : tm.bindless_handle(albedo_name);

                const auto normal_index = normal_name.empty()
                                              ? 65567
                                              : tm.bindless_handle(normal_name);
                const auto specular_index = specular_name.empty()
                                                ? 65567
                                                : tm.bindless_handle(specular_name);

                const auto roughness_index = roughness_name.empty()
                                                 ? 65567
                                                 : tm.bindless_handle(roughness_name);

                const auto ao_index = ao_name.empty()
                                          ? 65567
                                          : tm.bindless_handle(ao_name);

                const auto emissive_index = emissive_name.empty()
                                                ? 65567
                                                : tm.bindless_handle(emissive_name);

                render_entities.push_back(
                    {mesh_name,
                     mesh_view,
                     albedo_index,
                     normal_index,
                     specular_index,
                     roughness_index,
                     ao_index,
                     emissive_index,
                     normal_compressed,
                     opacity,
                     emissive_intensity,
                     sm[mesh_name]});
            }
            rem.register_group(name, std::move(render_entities));
        }

        const auto cube_mesh_views = mm.load("cube", std::vector{ufps::shapes::cube()});
        rem.register_group(
            "cube",
            {{"cube",
              cube_mesh_views.front(),
              tm.bindless_handle("textures/default_BaseColor.dds"),
              tm.bindless_handle("textures/default_Normal.dds"),
              tm.bindless_handle("textures/default_Metallic.dds"),
              tm.bindless_handle("textures/default_Roughness.dds"),
              tm.bindless_handle("textures/default_AO.dds"),
              tm.bindless_handle("textures/default_Emissive.dds"),
              true,
              1.f,
              0.f}});

        const auto mesh_data = std::vector{ufps::shapes::sprite()};
        const auto mesh_views = mm.load("sprite", mesh_data);

        rem.register_group(
            "sprite",
            {{
                "sprite",
                mesh_views.front(),
                tm.bindless_handle("textures/default_BaseColor.dds"),
                tm.bindless_handle("textures/default_Normal.dds"),
                tm.bindless_handle("textures/default_Metallic.dds"),
                tm.bindless_handle("textures/default_Roughness.dds"),
                tm.bindless_handle("textures/default_AO.dds"),
                tm.bindless_handle("textures/default_Emissive.dds"),
                true,
                1.f,
                0.f,
            }});
    }

    auto load_skeleton_manager() -> void
    {
        const auto time_logger = ufps::TimeLogger{};

        const auto &[rl, sm] = ufps::services<ufps::ResourceLoader, ufps::SkeletonManager>();

        const auto skeleton_manifest_str = rl.load_string("configs/skeleton_manifest.yaml");
        const auto skeleton_manifest = ufps::yaml::deserialize<ufps::SkeletonManifestDescription>(skeleton_manifest_str);
        ufps::ensure(skeleton_manifest);

        const auto skeleton_data_blob = ufps::decompress(rl.load_data_buffer("blobs/skeleton_data.bin"));
        const auto skeleton_data_str = std::string(reinterpret_cast<const char *>(std::ranges::data(skeleton_data_blob)), std::ranges::size(skeleton_data_blob));
        auto skeleton_nodes = ufps::yaml::deserialize<ufps::SkeletonNodeManifest>(skeleton_data_str);
        ufps::ensure(skeleton_nodes);

        for (const auto &[name, manifest] : skeleton_manifest->skeletons)
        {
            const auto &[offset, size, animation_manifest] = manifest;
            const auto current_nodes = std::span{std::ranges::data(skeleton_nodes->nodes) + offset, size};

            auto animations = ufps::StringUnorderedMap<ufps::Animation>{};
            for (const auto &[name, keyframe_manifest] : animation_manifest)
            {
                auto keyframes =
                    keyframe_manifest.keyframes |
                    std::views::transform(
                        [](const auto &e)
                        {
                            return std::make_pair(
                                e.first,
                                e.second |
                                    std::views::transform(
                                        [](const auto &kf)
                                        {
                                            return ufps::Keyframe{
                                                .transform = {kf.position, kf.scale, kf.rotation},
                                            };
                                        }) |
                                    std::ranges::to<std::vector>());
                        }) |
                    std::ranges::to<ufps::StringUnorderedMap<std::vector<ufps::Keyframe>>>();

                animations.emplace(name, ufps::Animation{name, std::move(keyframes), keyframe_manifest.frame_duration, keyframe_manifest.frame_count});
            }

            sm.insert({name, current_nodes, animations});
        }
    }

    auto load_scene_description() -> ufps::Scene::Description
    {
        const auto time_logger = ufps::TimeLogger{};

        const auto &[rl] = ufps::services<ufps::ResourceLoader>();

        auto ss = std::stringstream{};
        auto scene_description_yaml = std::ifstream{"scene.yaml"};

        if (scene_description_yaml.is_open())
        {
            ss << scene_description_yaml.rdbuf();
        }
        else
        {
            if constexpr (ufps::config::use_embedded_resource_loader)
            {
                auto scene_description_str = rl.load_string("configs/scene.yaml");
                ss << scene_description_str;
            }
        }

        auto scene_desc = ufps::yaml::deserialize<ufps::Scene::Description>(ss.str());
        ufps::ensure(scene_desc);

        return *scene_desc;
    }

    auto load_gun_description() -> ufps::Gun::Description
    {
        const auto time_logger = ufps::TimeLogger{};

        const auto &[rl] = ufps::services<ufps::ResourceLoader>();

        auto ss = std::stringstream{};

        auto gun_description_yaml = std::ifstream("gun.yaml");
        if (gun_description_yaml.is_open())
        {
            ss << gun_description_yaml.rdbuf();
        }
        else
        {
            if constexpr (ufps::config::use_embedded_resource_loader)
            {
                auto descr_str = rl.load_string("configs/gun.yaml");
                ss << descr_str;
            }
        }

        auto gun_description = ufps::yaml::deserialize<ufps::Gun::Description>(ss.str());
        ufps::ensure(gun_description);

        return *gun_description;
    }

    auto pulse_light(ufps::EntityHandle handle) -> ufps::Task
    {
        const auto &[awaitable, em, lm] = ufps::services<ufps::AwaitableManager, ufps::EntityManager, ufps::LightManager>();
        auto fake_time = 0.f;

        for (;;)
        {
            const auto entity = em[handle];
            if (!entity)
            {
                ufps::log::info("ending pulse_light coroutine due to missing entity");
                co_return;
            }

            const auto light = lm[entity->light()];
            if (!light)
            {
                ufps::log::info("ending pulse_light coroutine due to missing light");
                co_return;
            }

            light->intensity = 2.f + (5.f * ((std::sin(fake_time) + 1.f) / 2.f));
            entity->set_emissive_strength(light->intensity);

            fake_time += 0.01f;

            co_await awaitable;
        }
    }
}

namespace ufps
{
    Game::Game()
        : _window{Window{1920u, 1080u, 0u, 0u}},
          _input_map{},
          _default_sampler{FilterType::LINEAR_MIPMAP,
                           FilterType::LINEAR,
                           WrapMode::REPEAT,
                           WrapMode::REPEAT,
                           "sampler"},
          _delta{},
          _start_time{},
          _scene{},
          _renderer{},
          _player_actor{},
          _flycam_actor{},
          _view_actor{},
          _update_actor{},
          _show_debug_ui{false},
          _update_game{true},
          // _allocation_tracker{},
          _services{create_services()},
          _enemy_manager{}
    {
        load_all_textures(_default_sampler);
        load_skeleton_manager();
        load_render_entity_manager();
    }

    Game::~Game()
    {
        const auto &[am, tp] = services<AwaitableManager, ThreadPool>();

        am.pump();
        tp.drain();

        // auto profile_data = tp.profile_data();

        // for (const auto &[index, thread_data] : std::views::enumerate(profile_data))
        // {
        //     log::info("thread id: {}", index);

        //     const auto sorted_data =
        //         thread_data |
        //         std::views::transform([](const auto &p) { return std::make_pair(std::get<1>(p), std::get<0>(p)); }) |
        //         std::ranges::to<std::map<std::size_t, StackTraceBuffer, std::greater<std::size_t>>>();

        //     for (auto &data : sorted_data | std::views::take(2))
        //     {
        //         auto &stack = const_cast<StackTraceBuffer &>(std::get<1>(data));
        //         auto &counter = std::get<0>(data);

        //         log::info("{}", counter);
        //         const auto symbols = resolve_symbols(stack);

        //         auto symbol_str = std::stringstream{};
        //         for (const auto &symbol : symbols)
        //         {
        //             symbol_str << symbol << '\n';
        //         }

        //         log::info("{}", symbol_str.str());
        //     }

        //     break;
        // }
    }

    auto Game::run() -> void
    {
        load_scene();

        for (;;)
        {
            const auto running =
                frame_start() &&
                pump_events() &&
                update() &&
                process_awaitables() &&
                render() &&
                frame_end();

            if (!running)
            {
                break;
            }
        }
    }

    auto Game::load_scene() -> void
    {
        const auto &[rl, am, lm, em, ps, rem, cm] = services<
            ResourceLoader,
            AudioManager,
            LightManager,
            EntityManager,
            PhysicsSystem,
            RenderEntityManager,
            CameraManager>();

        _scene = std::make_unique<Scene>(load_scene_description());

        const auto point_light_handles = lm.handles();

        auto alert_light = EntityHandle{};
        for (const auto handle : em.handles())
        {
            const auto entity = em[handle];
            if (!entity)
            {
                continue;
            }

            if (entity->name() == "north_corridor_0_alert_light")
            {
                alert_light = handle;
                break;
            }
        }

        for (auto x = 0zu; x < 10zu; ++x)
        {
            for (auto y = 0zu; y < 10zu; ++y)
            {
                ps.create_box(
                    {.min = {-.1f}, .max = {.1f}},
                    {x * .2f + 1.f, y * .2f + .1f, -5.f},
                    ObjectLayer::PROP,
                    MotionType::DYNAMIC,
                    {});
            }
        }

        pulse_light(alert_light);

        auto gun = Gun{load_gun_description()};

        const auto entity_handles = em.handles();
        auto player_entity_handle = std::ranges::find_if(entity_handles, [&](auto e)
                                                         { return em[e]->name() == "player"; });
        ensure(player_entity_handle != std::ranges::cend(entity_handles), "no player in scene");

        _player_actor = std::make_unique<PlayerActor>(
            *player_entity_handle, _scene->gun(), std::move(gun), _input_map, ps.create_virtual_character_controller(), *_scene);

        auto flycam_entity_handle = std::ranges::find_if(entity_handles, [&](auto e)
                                                         { return em[e]->name() == "flycam"; });
        ensure(flycam_entity_handle != std::ranges::cend(entity_handles), "no flycam in scene");

        _flycam_actor = std::make_unique<FlyCamActor>(*flycam_entity_handle, _input_map);

        _view_actor = _player_actor.get();
        _update_actor = _player_actor.get();

        // const auto enemy_transform = Transform{{0.f, 0.f, -10.f}, {.007f}, {{1.f, 0.f, 0.f}, -std::numbers::pi_v<float> / 2.f}};
        const auto enemy_transform = Transform{{0.f, 0.f, -10.f}, {.1f}, {}};
        _enemy_manager.spawn(enemy_transform, 100.f, _player_actor.get(), *_scene, _window);

        _renderer = std::make_unique<DebugRenderer>(_window, *_player_actor);
        _renderer->set_update_game_flag(&_update_game);

        am.play("bgm.wav", PlayMode::LOOP);

        _start_time = Clock::now();
    }

    auto Game::frame_start() -> bool
    {
        // _allocation_tracker = g_metrics.total_allocated_butes.load(std::memory_order_relaxed);

        _input_map.delta_x = 0.f;
        _input_map.delta_y = 0.f;

        return true;
    }

    auto Game::pump_events() -> bool
    {
        auto running = true;
        auto event = _window.pump_event();

        while (event && running)
        {
            std::visit(
                [&](auto &&arg)
                {
                    using T = std::decay_t<decltype(arg)>;

                    if constexpr (std::same_as<T, StopEvent>)
                    {
                        log::info("stopping");
                        running = false;
                    }
                    if constexpr (std::same_as<T, KeyEvent>)
                    {

                        if (_input_map[Key::ESC])
                        {
                            if (_show_debug_ui)
                            {
                                log::info("hiding Debug UI");
                                _show_debug_ui = false;
                                _renderer->set_enabled(_show_debug_ui);
                                _window.set_cursor_mode(CursorMode::LOCKED);
                            }
                            else
                            {
                                log::info("stopping");
                                running = false;
                            }
                        }
                        // else if (arg.key() == Key::F1 && arg.state() == KeyState::UP)
                        else if (_input_map[Key::F1])
                        {
                            if (!_show_debug_ui)
                            {
                                log::info("showing Debug UI");
                            }
                            else
                            {
                                log::info("hiding Debug UI");
                            }
                            _show_debug_ui = !_show_debug_ui;
                            _update_game = !_update_game;
                            _renderer->set_enabled(_show_debug_ui);
                            // the debug UI needs a visible, free cursor; first-person view uses the locked one
                            _window.set_cursor_mode(_show_debug_ui ? CursorMode::NORMAL : CursorMode::LOCKED);
                            if (_show_debug_ui)
                            {
                                _view_actor = static_cast<Actor *>(_flycam_actor.get());
                                _update_actor = static_cast<Actor *>(_flycam_actor.get());
                            }
                            else
                            {
                                _view_actor = static_cast<Actor *>(_player_actor.get());
                                _update_actor = static_cast<Actor *>(_player_actor.get());
                            }

                            service<CameraHandle>() = _view_actor->camera();

                            auto &cm = service<CameraManager>();

                            cm[_flycam_actor->camera()]->set_transform(cm[_player_actor->camera()]->local_transform());
                            _flycam_actor->set_transform(_player_actor->transform());
                        }

                        if (_show_debug_ui)
                        {
                            if (arg.key() == Key::C && arg.state() == ufps::KeyState::DOWN)
                            {
                                _update_actor = _update_actor == _player_actor.get() ? static_cast<Actor *>(_flycam_actor.get()) : static_cast<Actor *>(_player_actor.get());
                            }
                        }

                        _input_map.set(arg);
                        _renderer->add_key_event(arg);
                    }
                    else if constexpr (std::same_as<T, MouseEvent>)
                    {
                        if (!_show_debug_ui || _input_map[Key::LSHIFT])
                        {
                            // both cursor modes deliver pixel-based deltas, so one sensitivity works for both
                            static constexpr auto sensitivity = float{0.002f};
                            _input_map.delta_x += arg.delta_x() * sensitivity;
                            _input_map.delta_y += arg.delta_y() * sensitivity;
                        }
                    }
                    else if constexpr (std::same_as<T, MouseButtonEvent>)
                    {
                        if (_show_debug_ui)
                        {
                            _renderer->add_mouse_event(arg);
                        }
                        else
                        {
                            _input_map.mouse_event = arg;
                        }
                    }
                    else if constexpr (std::same_as<T, MouseWheelEvent>)
                    {
                        _renderer->add_mouse_wheel_event(arg);
                    }
                },
                *event);

            event = _window.pump_event();
        }

        return running;
    }

    auto Game::update() -> bool
    {
        const auto &[em, ps, pm, am, dl] = services<EntityManager, PhysicsSystem, ParticleManager, AudioManager, DebugLayer>();

        _update_actor->update(_delta);

        ps.draw_debug(_view_actor->transform().position, _show_debug_ui);

        auto fire_cone = _player_actor->gun().fire_cone();
        auto fire_cone_color = Color::white();
        auto max_fire_cone = _player_actor->gun().max_fire_cone();
        const auto max_distance = fire_cone.extent.length();

        if (const auto gun_ray_intersection = ps.cast_ray({fire_cone.origin, fire_cone.extent}); gun_ray_intersection)
        {
            if (gun_ray_intersection->distance <= max_distance)
            {
                fire_cone_color = Color::yellow();

                const auto rb = ps[gun_ray_intersection->body];
                if (rb && rb->object_layer() == ObjectLayer::HIT_BOX)
                {
                    fire_cone_color = Color::red();
                }

                if (rb && rb->object_layer() == ObjectLayer::PROP && gun_ray_intersection->distance < 5.f)
                {
                    fire_cone_color = Color::blue();
                }

                fire_cone.extent = Vector3::normalize(fire_cone.extent) * (gun_ray_intersection->distance * .99f);
                max_fire_cone.extent = fire_cone.extent;
            }
        }

        dl.push_cone(fire_cone, fire_cone_color, DebugType::GUN_CONE, true);
        dl.push_cone(max_fire_cone, Color::magenta(), DebugType::GUN_CONE, false);

        if (!_update_game)
        {
            return true;
        }

        for (auto &handle : _scene->all_entities())
        {
            const auto entity = em[handle];
            contract_assert(entity);

            entity->update(_delta);
        }

        ps.update(_delta);

        const auto bullets_fired = _player_actor->yield_bullets_fired();

        static const auto textures = std::array<std::string_view, 4zu>{{
            "textures/bullet_hole1.dds",
            "textures/bullet_hole2.dds",
            "textures/bullet_hole3.dds",
            "textures/bullet_hole4.dds",
        }};

        for (const auto &bullet_ray : bullets_fired)
        {
            am.play(_player_actor->gun().fire_sound_name(), PlayMode::SINGLE, random::rand_real(1.f, 1.4f));

            if (const auto intersection = ps.cast_ray(bullet_ray); intersection)
            {
                if (intersection->distance < max_distance)
                {
                    const auto rb = ps[intersection->body];
                    if (!rb)
                    {
                        continue;
                    }

                    switch (rb->object_layer())
                    {
                        using enum ObjectLayer;
                    case HIT_BOX:
                    {
                        if (const auto enemy = _enemy_manager[intersection->entity]; enemy)
                        {
                            enemy->hit(bullet_ray, *intersection);
                        }
                        break;
                    }
                    case PROP:
                    {
                        rb->apply_impulse(bullet_ray.direction * 3.f, intersection->position);
                        break;
                    }
                    default:
                    {
                        _scene->add_decal(
                            {intersection->position,
                             {.05f, .01f, .05f},
                             Quaternion{{0.f, 1.f, 0.f}, intersection->normal} * Quaternion{{0.f, 1.f, 0.f}, random::rand_real(0.f, 2.f * std::numbers::pi_v<float>)}},
                            random::rand_element(textures));
                        break;
                    }
                    }

                    pm.spawn_sparks(
                        {.origin = intersection->position, .extent = intersection->normal * 2.f, .theta = .5f},
                        10u);
                }
            }
        }

        _enemy_manager.update(_delta);

        const auto dead_enemies = _enemy_manager.yield_dead_enemies();

        for ([[maybe_unused]] const auto enemy_handle : dead_enemies)
        {
            //_enemy_manager.despawn(enemy_handle, *_scene);

            for (auto i = 0; i < 1; ++i)
            {
                auto enemy_transform =
                    Transform{{random::rand_real(-30.f, 30.f), 0.f, random::rand_real(-30.f, 30.f)}, {.1f}, {}};

                while (Vector3::distance(enemy_transform.position, _player_actor->transform().position) < 5.f)
                {
                    enemy_transform.position = {random::rand_real(-30.f, 30.f), 2.f, random::rand_real(-30.f, 30.f)};
                }

                _enemy_manager.spawn(enemy_transform, 100.f, _player_actor.get(), *_scene, _window);
            }
        }

        return true;
    }

    auto Game::process_awaitables() -> bool
    {
        const auto &[am, tp] = services<AwaitableManager, ThreadPool>();

        am.pump();
        tp.drain();

        return true;
    }

    auto Game::render() -> bool
    {
        _renderer->render(*_scene, _delta);

        _window.swap();

        return true;
    }

    auto Game::frame_end() -> bool
    {
        if (!_show_debug_ui)
        {
            // TODO: Put cursor in the window's center
        }

        // const auto end_frame_allocated_bytes = g_metrics.total_allocated_bytes.load(std::memory_order_relaxed);
        // g_metrics.frame_allocated_bytes.store(end_frame_allocated_bytes - allocation_tracker_, std::memory_order_relaxed);

        _delta = std::chrono::duration_cast<Duration>(Clock::now() - _start_time);
        _start_time = Clock::now();

        service<DebugLayer>().clear();

        return true;
    }

}