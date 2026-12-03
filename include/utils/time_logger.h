#pragma once

#include <source_location>

#include "core/clock.h"
#include "log.h"

namespace ufps
{
    class TimeLogger
    {
    public:
        TimeLogger(std::source_location location = std::source_location::current())
            : _start{Clock::now()},
              _location(std::move(location))
        {
        }

        ~TimeLogger()
        {
            log::info(
                "{} {}({}) finished in: {}",
                _location.file_name(),
                _location.function_name(),
                _location.line(),
                std::chrono::duration_cast<std::chrono::duration<float>>(Clock::now() - _start));
        }

    private:
        TimePoint _start;
        std::source_location _location;
    };
}