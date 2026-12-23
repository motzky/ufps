#pragma once

#include "math/transform.h"

namespace ufps
{
    struct Keyframe
    {
        Transform transform;

        constexpr auto operator==(const Keyframe &) const -> bool = default;
    };

}