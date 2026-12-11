#pragma once

#include <chrono>
#include <format>
#include <source_location>
#include <string>

#include <source_location>

#include "core/clock.h"
#include "log.h"

using namespace std::literals;

namespace ufps
{
    class TimeLogger
    {
    public:
        TimeLogger(Duration threshold = 0ms, std::source_location location = std::source_location::current())
            : _start{Clock::now()},
              _location(std::move(location)),
              _threshold{threshold},
              _message{}
        {
        }

        TimeLogger(
            std::string message,
            Duration threshold = 0ms,
            std::source_location location = std::source_location::current())
            : _start{Clock::now()},
              _location{std::move(location)},
              _threshold{threshold},
              _message{std::move(message)}
        {
        }

        ~TimeLogger()
        {
            const auto elapsed = std::chrono::duration_cast<std::chrono::duration<float>>(Clock::now() - _start);

            if (elapsed >= _threshold)
            {
                log::info(
                    "{} {}({}) finished in: {}",
                    _location.file_name(),
                    _location.function_name(),
                    _location.line(),
                    elapsed);
            }
        }

    private:
        TimePoint _start;
        std::source_location _location;
        Duration _threshold;
        std::string _message;
    };
}