#pragma once

#include <format>
#include <string>

namespace ufps
{
    class MouseWheelEvent
    {
    public:
        constexpr MouseWheelEvent(float delta_z);

        constexpr auto delta_z() const -> float;

        constexpr auto to_string() const -> std::string;

    private:
        float _delta_z;
    };

    constexpr MouseWheelEvent::MouseWheelEvent(float delta_z)
        : _delta_z{delta_z}
    {
    }

    constexpr auto MouseWheelEvent::delta_z() const -> float
    {
        return _delta_z;
    }

    constexpr auto MouseWheelEvent::to_string() const -> std::string
    {
        return std::format("MouseWheelEvent {}", _delta_z);
    }
}