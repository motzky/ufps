#pragma once

#include <chrono>
#include <cmath>

#include "core/clock.h"

namespace ufps
{
    class Spring
    {
    public:
        enum class DampingMode
        {
            OVER,
            CRITICAL,
            UNDER,
        };

        constexpr Spring(
            float position,
            float velocity,
            float equilibrium_position,
            float angular_frequency,
            DampingMode damping_mode,
            float damping_ratio);

        constexpr auto add_impulse(float pos_delta) -> void;

        constexpr auto set_equilibrium_position(float equilibrium) -> void;

        constexpr auto update(Duration delta) -> float;

    private:
        float _position;
        float _velocity;
        float _equilibrium_position;
        float _angular_frequency;
        DampingMode _damping_mode;
        float _damping_ratio;

        float _pos_pos_coef;
        float _pos_vel_coef;
        float _vel_pos_coef;
        float _vel_vel_coef;
    };

    constexpr Spring::Spring(
        float position,
        float velocity,
        float equilibrium_position,
        float angular_frequency,
        DampingMode damping_mode,
        float damping_ratio)
        : _position{position},
          _velocity{velocity},
          _equilibrium_position{equilibrium_position},
          _angular_frequency{angular_frequency},
          _damping_mode{damping_mode},
          _damping_ratio{damping_ratio},
          _pos_pos_coef{1.f},
          _pos_vel_coef{},
          _vel_pos_coef{},
          _vel_vel_coef{1.f}
    {
        contract_assert(damping_ratio >= 0.f);
        contract_assert(angular_frequency >= 0.f);

        if (damping_mode == DampingMode::OVER)
        {
            contract_assert(damping_ratio > 1.f);
        }
        else if (damping_mode == DampingMode::UNDER)
        {
            contract_assert(damping_ratio < 1.f);
        }
    }

    constexpr auto Spring::add_impulse(float pos_delta) -> void
    {
        _position += pos_delta;
    }

    constexpr auto Spring::set_equilibrium_position(float equilibrium) -> void
    {
        _equilibrium_position = equilibrium;
    }

    constexpr auto Spring::update(Duration delta) -> float
    {
        const auto delta_time = std::chrono::duration_cast<std::chrono::duration<float>>(delta).count();
        switch (_damping_mode)
        {
            using enum DampingMode;

        case OVER:
        {
            const auto za = -_angular_frequency * _damping_ratio;
            const auto zb = _angular_frequency * sqrtf(_damping_ratio * _damping_ratio - 1.0f);
            const auto z1 = za - zb;
            const auto z2 = za + zb;

            const auto e1 = expf(z1 * delta_time);
            const auto e2 = expf(z2 * delta_time);

            const auto invTwoZb = 1.0f / (2.0f * zb); // = 1 / (z2 - z1)

            const auto e1_Over_TwoZb = e1 * invTwoZb;
            const auto e2_Over_TwoZb = e2 * invTwoZb;

            const auto z1e1_Over_TwoZb = z1 * e1_Over_TwoZb;
            const auto z2e2_Over_TwoZb = z2 * e2_Over_TwoZb;

            _pos_pos_coef = e1_Over_TwoZb * z2 - z2e2_Over_TwoZb + e2;
            _pos_vel_coef = -e1_Over_TwoZb + e2_Over_TwoZb;
            _vel_pos_coef = (z1e1_Over_TwoZb - z2e2_Over_TwoZb + e2) * z2;
            _vel_vel_coef = -z1e1_Over_TwoZb + z2e2_Over_TwoZb;

            break;
        }
        case CRITICAL:
        {
            const auto exp_term = expf(-_angular_frequency * delta_time);
            const auto timeExp = delta_time * exp_term;
            const auto timeExpFreq = timeExp * _angular_frequency;

            _pos_pos_coef = timeExpFreq + exp_term;
            _pos_vel_coef = timeExp;

            _vel_pos_coef = -_angular_frequency * timeExpFreq;
            _vel_vel_coef = -timeExpFreq + exp_term;
            break;
        }
        case UNDER:
        {
            const auto omega_zeta = _angular_frequency * _damping_ratio;
            const auto alpha = _angular_frequency * sqrtf(1.0f - _damping_ratio * _damping_ratio);

            const auto exp_term = expf(-omega_zeta * delta_time);
            const auto cos_term = cosf(alpha * delta_time);
            const auto sin_term = sinf(alpha * delta_time);

            const auto invAlpha = 1.0f / alpha;
            const auto exp_sin = exp_term * sin_term;
            const auto exp_cos = exp_term * cos_term;
            const auto exp_omega_zeta_sin_over_alpha = exp_term * omega_zeta * sin_term * invAlpha;

            _pos_pos_coef = exp_cos + exp_omega_zeta_sin_over_alpha;
            _pos_vel_coef = exp_sin * invAlpha;

            _vel_pos_coef = -exp_sin * alpha - omega_zeta * exp_omega_zeta_sin_over_alpha;
            _vel_vel_coef = exp_cos - exp_omega_zeta_sin_over_alpha;
            break;
        }

        default:
            break;
        }

        const auto old_pos = _position - _equilibrium_position;
        const auto old_vel = _velocity;

        _position = old_pos * _pos_pos_coef + old_vel * _pos_vel_coef + _equilibrium_position;
        _velocity = old_pos * _vel_pos_coef + old_vel * _vel_vel_coef;

        return _position;
    }

}