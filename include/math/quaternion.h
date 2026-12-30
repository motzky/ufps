#pragma once

#include <cmath>
#include <contracts>
#include <format>
#include <string>

#include "math/vector3.h"

namespace ufps
{
    class Quaternion
    {
    public:
        constexpr Quaternion();

        constexpr Quaternion(float x, float y, float z, float w);

        constexpr Quaternion(const Vector3 &axis, float angle);

        constexpr Quaternion(const Vector3 &a, const Vector3 &b);

        constexpr Quaternion(float yaw, float pitch, float roll);

        static constexpr auto normalize(const Quaternion &q) -> Quaternion;

        constexpr auto is_normalized() const -> bool;

        static constexpr auto slerp(float t, const Quaternion &q1, const Quaternion &q2) -> Quaternion //
            pre(t >= 0.f)                                                                              //
            pre(q1.is_normalized())                                                                    //
            pre(q2.is_normalized());

        static constexpr auto rotate(const Quaternion &q, const Vector3 &v) -> Vector3 //
            pre(q.is_normalized());

        static constexpr auto dot(const Quaternion &q1, const Quaternion &q2) -> float;

        constexpr auto operator==(const Quaternion &) const -> bool = default;

        auto to_string() const -> std::string;

        float x;
        float y;
        float z;
        float w;
    };

    constexpr auto operator*=(Quaternion &q1, const Quaternion &q2) -> Quaternion &
    {
        auto result = Quaternion{};
        result.x = q1.w * q2.x + q1.x * q2.w + q1.y * q2.z - q1.z * q2.y;
        result.y = q1.w * q2.y - q1.x * q2.z + q1.y * q2.w + q1.z * q2.x;
        result.z = q1.w * q2.z + q1.x * q2.y - q1.y * q2.x + q1.z * q2.w;
        result.w = q1.w * q2.w - q1.x * q2.x - q1.y * q2.y - q1.z * q2.z;

        q1 = result;
        return q1;
    }

    constexpr auto operator*(const Quaternion &q1, const Quaternion &q2) -> Quaternion
    {
        auto tmp{q1};
        return tmp *= q2;
    }

    constexpr auto operator*(const Quaternion &q, float s) -> Quaternion
    {
        return {q.x * s, q.y * s, q.z * s, q.w * s};
    }

    constexpr auto operator*=(Quaternion &q, float s) -> Quaternion &
    {
        q = q * s;
        return q;
    }

    constexpr auto operator*(float s, const Quaternion &q) -> Quaternion
    {
        return {q.x * s, q.y * s, q.z * s, q.w * s};
    }

    constexpr auto operator*=(float s, Quaternion &q) -> Quaternion &
    {
        q = q * s;
        return q;
    }

    constexpr auto operator+(const Quaternion &q1, const Quaternion &q2) -> Quaternion
    {
        return {q1.x + q2.x, q1.y + q2.y, q1.z + q2.z, q1.w + q2.w};
    }

    constexpr auto operator+=(Quaternion &a, const Quaternion &b) -> Quaternion &
    {
        a = a + b;
        return a;
    }

    constexpr auto operator-(const Quaternion &q) -> Quaternion
    {
        return {-q.x, -q.y, -q.z, -q.w};
    }

    constexpr Quaternion::Quaternion()
        : Quaternion(0.f, 0.f, 0.f, 1.f)
    {
    }

    constexpr Quaternion::Quaternion(float x, float y, float z, float w)
        : x{x},
          y{y},
          z{z},
          w{w}
    {
    }

    constexpr Quaternion::Quaternion(const Vector3 &axis, float angle)
    {
        const auto sin_half = std::sin(angle / 2.f);
        const auto cos_half = std::cos(angle / 2.f);

        x = axis.x * sin_half;
        y = axis.y * sin_half;
        z = axis.z * sin_half;
        w = cos_half;

        *this = normalize(*this);
    }

    constexpr Quaternion::Quaternion(const Vector3 &a, const Vector3 &b)
    {
        const auto d = Vector3::dot(a, b);

        if (d < -0.999999f)
        {
            auto axis = Vector3::cross({1.0f, 0.0f, 0.0f}, a);

            if (axis.length() < 0.001f)
            {
                axis = Vector3::cross({0.0f, 1.0f, 0.0f}, a);
            }

            axis = Vector3::normalize(axis);

            *this = {axis.x, axis.y, axis.z, 0.0f};
            return;
        }

        const auto v = Vector3::cross(a, b);

        *this = normalize({v.x, v.y, v.z, 1.0f + d});
    }

    constexpr Quaternion::Quaternion(float yaw, float pitch, float roll)
    {
        const auto qx = Quaternion{{1.f, 0.f, 0.f}, pitch};
        const auto qy = Quaternion{{0.f, 1.f, 0.f}, yaw};
        const auto qz = Quaternion{{0.f, 0.f, 1.f}, roll};

        *this = normalize(qz * qy * qx);
    }

    constexpr auto Quaternion::normalize(const Quaternion &q) -> Quaternion
    {
        const auto det = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
        contract_assert(det != 0.f);

        return {
            q.x / det,
            q.y / det,
            q.z / det,
            q.w / det};
    }

    constexpr auto Quaternion::is_normalized() const -> bool
    {
        static constexpr auto epsilon = 1e-4f;
        const auto squared_magnitude = std::pow(x, 2.f) + std::pow(y, 2.f) + std::pow(z, 2.f) + std::pow(w, 2.f);

        return std::abs(squared_magnitude - 1.f) < epsilon;
    }

    constexpr auto Quaternion::slerp(float t, const Quaternion &q1, const Quaternion &q2) -> Quaternion
    {
        t = std::clamp(t, 0.f, 1.f);

        auto q = q2;
        auto d = std::clamp(dot(q1, q), -1.f, 1.f);

        if (d < 0.f)
        {
            q = -q;
            d = -d;
        }

        const auto theta = std::acos(d);

        static constexpr auto epsilon = 1e-4f;

        if (std::abs(theta) < epsilon)
        {
            return {std::lerp(q1.x, q.x, t), std::lerp(q1.y, q.y, t), std::lerp(q1.z, q.z, t), std::lerp(q1.w, q.w, t)};
        }

        return ((std::sin((1.f - t) * theta) / std::sin(theta)) * q1) + ((std::sin(t * theta) / std::sin(theta)) * q);
    }

    constexpr auto Quaternion::rotate(const Quaternion &q, const Vector3 &v) -> Vector3
    {
        const auto u = Vector3{q.x, q.y, q.z};

        return v + (2.f * q.w * Vector3::cross(u, v)) + 2.f * (Vector3::cross(u, Vector3::cross(u, v)));
    }

    constexpr auto Quaternion::dot(const Quaternion &q1, const Quaternion &q2) -> float
    {
        return q1.x * q2.x + q1.y * q2.y + q1.z * q2.z + q1.w * q2.w;
    }

    inline auto Quaternion::to_string() const -> std::string
    {
        return std::format("x={} y={} z={} w={}", x, y, z, w);
    }

}
