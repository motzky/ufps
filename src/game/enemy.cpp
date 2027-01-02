#include "game/enemy.h"

#include <chrono>
#include <memory>
#include <vector>

#include "core/clock.h"
#include "core/entity.h"
#include "core/entity_manager.h"
#include "core/player_actor.h"
#include "game/nav_mesh.h"

#include "animation/animation_controller.h"
#include "graphics/debug_layer.h"
#include "log.h"
#include "math/quaternion.h"
#include "math/random.h"
#include "math/transform.h"
#include "math/vector3.h"
#include "physics/virtual_character_controller.h"
#include "utils/ensure.h"

using namespace std::literals;

namespace
{
    static auto g_nav_mesh = std::unique_ptr<ufps::NavMesh>{};

    auto random_route(const ufps::Vector3 &start) -> std::vector<ufps::NavMesh::Node>
    {
        const auto start_index = g_nav_mesh->node(start);
        contract_assert(start_index);

        auto route = std::optional<std::vector<ufps::NavMesh::Node>>{};

        while (!route)
        {
            const auto end_index = g_nav_mesh->node(ufps::random::rand_element(g_nav_mesh->nodes()).position);
            contract_assert(end_index);

            route = g_nav_mesh->route(*start_index, *end_index);
        }

        return *route;
    }
}

namespace ufps
{
    Enemy::Enemy(EntityHandle entity, float initial_health, VirtualCharacterControllerHandle character_controller_handle, PlayerActor *player)
        : Actor{entity},
          _max_health{initial_health},
          _health{initial_health},
          _character_controller_handle{character_controller_handle},
          _player{player},
          _state{State::IDLE},
          _route{},
          _current_route{}
    {

        [[maybe_unused]] static const auto nav_mesh_init = []
        {
            g_nav_mesh = std::make_unique<NavMesh>();
            return true;
        }();

        _route = random_route(transform().position);
        _current_route = _route;

        const auto &[ps] = services<PhysicsSystem>();
        const auto controller = ps[_character_controller_handle];
        ensure(controller, "missing character controller");

        controller->set_position(transform().position);
    }

    auto Enemy::health() const -> float
    {
        return _health;
    }

    auto Enemy::change_health(float delta) -> float
    {
        _health = std::max(0.f, _health + delta);
        return _health;
    }

    auto Enemy::update(Duration /*delta*/) -> void
    {
        const auto &[ps, dl, em] = services<PhysicsSystem, DebugLayer, EntityManager>();
        auto controller = ps[_character_controller_handle];
        contract_assert(controller);

        auto transform = this->transform();

        transform.position = controller->position();

        switch (_state)
        {
            using enum State;
        case IDLE:
            if (_health < _max_health)
            {
                // em[_entity]->play_animation("Armature|Running", AnimationController::PlayMode::LOOP);
                _state = ROAMING;
            }
            break;
        case FLEE:
        case ROAMING:
        {
            if (std::ranges::empty(_current_route))
            {
                _route = random_route(transform.position);
                _current_route = _route;
            }

            contract_assert(!std::ranges::empty(_current_route));

            auto walk_direction = Vector3::normalize(_current_route.front().position - transform.position);
            walk_direction.y = 0.f;
            controller->set_walk_direction(walk_direction);

            dl.push_route(_route, transform.position.y, DebugType::NAV_MESH);

            if (Vector3::distance(transform.position, _current_route.front().position) < .1f)
            {
                _current_route = _current_route.subspan(1zu);
            }
            break;
        }
        case AGGRO:
        {
            auto walk_direction = Vector3::normalize(_player->transform().position - transform.position);
            walk_direction.y = 0.f;
            controller->set_walk_direction(walk_direction);

            break;
        }
        case DEAD:
            controller->set_walk_direction({});
            return;
        }

        const auto current_walk_direction = controller->walk_direction();
        if (std::hypot(current_walk_direction.x, current_walk_direction.z) > 0.001f)
        {
            const auto yaw = std::atan2(current_walk_direction.x, current_walk_direction.z);
            transform.rotation = Quaternion(yaw, 0.f, 0.f);
        }

        set_transform(transform);

        if (_health < .25f * _max_health)
        {
            _state = State::FLEE;
        }

        if (_state != State::DEAD && _health <= 0.f)
        {
            log::debug("is dead");
            em[_entity]->play_animation("Armature|Falling_Back_Death", AnimationController::PlayMode::SINGLE);
            _state = State::DEAD;
        }
    }

    auto Enemy::hit(const Ray &ray, const IntersectionResult &intersection) -> void
    {
        _health -= 10.f;
        enable_ragdoll();

        const auto rb = service<PhysicsSystem>()[intersection.body];
        contract_assert(rb);

        rb->apply_impulse(ray.direction * 1000.f, rb->transform().position);

        // if (_state == State::ROAMING)
        // {
        //     _state = State::AGGRO;
        // }
    }

    auto Enemy::is_dead() const -> bool
    {
        return _state == State::DEAD;
    }

    Enemy::operator bool() const
    {
        return _health != 0.f;
    }

    auto Enemy::character_controller() -> VirtualCharacterControllerHandle
    {
        return _character_controller_handle;
    }

    auto Enemy::enable_ragdoll() -> void
    {
        auto entity = service<EntityManager>()[_entity];
        contract_assert(entity);

        entity->enable_ragdoll();
    }
}