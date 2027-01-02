#ifdef WIN32
#error This code unit is NOT for Windows
#endif

#include "window.h"

#include <cstdint>
#include <optional>
#include <print>
#include <queue>
#include <ranges>
#include <string_view>

#include <GLFW/glfw3.h>

#include "events/event.h"
#include "events/key.h"
#include "events/key_event.h"
#include "events/mouse_button_event.h"
#include "events/mouse_event.h"
#include "events/stop_event.h"
#include "graphics/opengl.h"
#include "log.h"
#include "utils/auto_release.h"
#include "utils/ensure.h"

namespace
{
    auto g_event_queue = std::queue<ufps::Event>{};
    auto g_process_mouse_events = false;
    auto g_cursor_mode = ufps::CursorMode::NORMAL;
    // raw motion delivers device units that are much larger than pixels, so it must be off in LOCKED mode to keep the deltas pixel-based
    auto g_raw_mouse_supported = false;
    // while invalid, the next event is ignored instead of producing a bogus delta
    auto g_last_mouse_valid = false;
    auto g_last_x = float{0.f};
    auto g_last_y = float{0.f};

    // in free mode the baseline must match the real cursor position; while the cursor is outside, GLFW keeps reporting
    // the last in-window position, so the next event is ignored instead of producing a bogus delta on re-entry
    auto sync_free_mode_mouse_position(GLFWwindow *window) -> bool
    {
        double x, y;
        ::glfwGetCursorPos(window, &x, &y);

        int fb_width, fb_height;
        ::glfwGetFramebufferSize(window, &fb_width, &fb_height);
        const auto inside = x >= 0. && y >= 0. && x < static_cast<double>(fb_width) && y < static_cast<double>(fb_height);

        if (inside)
        {
            g_last_x = static_cast<float>(x);
            g_last_y = static_cast<float>(y);
            g_last_mouse_valid = true;
        }
        else
        {
            g_last_mouse_valid = false;
        }

        return inside;
    }

    // mouse events queued while the baseline was stale must not be applied, so drop the ones queued by the
    // glfwPollEvents() already run this frame after switching modes; other event types are unaffected
    auto discard_queued_mouse_events() -> void
    {
        auto remaining = std::queue<ufps::Event>{};

        while (!std::ranges::empty(g_event_queue))
        {
            const auto event = g_event_queue.front();
            g_event_queue.pop();

            if (!std::holds_alternative<ufps::MouseEvent>(event))
            {
                remaining.emplace(event);
            }
        }

        g_event_queue = std::move(remaining);
    }

    auto gl_source_to_string(GLenum source) -> std::string_view
    {
        switch (source)
        {
        case GL_DEBUG_SOURCE_API:
            return "API";
        case GL_DEBUG_SOURCE_WINDOW_SYSTEM:
            return "Window System";
        case GL_DEBUG_SOURCE_SHADER_COMPILER:
            return "Shader Compiler";
        case GL_DEBUG_SOURCE_THIRD_PARTY:
            return "Third party";
        case GL_DEBUG_SOURCE_APPLICATION:
            return "APP";
        case GL_DEBUG_SOURCE_OTHER:
            return "OTHER";

        default:
            return std::to_string(source);
        }
    }

    auto gl_message_type_to_string(GLenum type) -> std::string_view
    {
        switch (type)
        {
        case GL_DEBUG_TYPE_ERROR:
            return "ERROR";
        case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR:
            return "DEPRECATED BEHAVIOR";
        case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:
            return "UNDEFINED  BEHAVIOR";
        case GL_DEBUG_TYPE_PORTABILITY:
            return "PORTABILITY";
        case GL_DEBUG_TYPE_PERFORMANCE:
            return "PERFORMANCE";
        case GL_DEBUG_TYPE_MARKER:
            return "MARKER";
        case GL_DEBUG_TYPE_PUSH_GROUP:
            return "PUSH GROUP";
        case GL_DEBUG_TYPE_POP_GROUP:
            return "POP GROUP";
        case GL_DEBUG_TYPE_OTHER:
            return "OTHER";

        default:
            return std::to_string(type);
        }
    }

    auto APIENTRY opengl_debug_callback(
        GLenum source,
        GLenum type,
        GLuint id,
        GLenum severity,
        GLsizei,
        const GLchar *message,
        const void *) -> void
    {
        if (type == GL_DEBUG_TYPE_ERROR)
        {
            ufps::die("{} {} {} {} {}", source, type, id, severity, message);
        }
        switch (severity)
        {
        case GL_DEBUG_SEVERITY_HIGH:
            ufps::log::error("{} - {} - {}: {}", gl_source_to_string(source), id, gl_message_type_to_string(type), message);
            break;
        case GL_DEBUG_SEVERITY_MEDIUM:
            ufps::log::warn("{} - {} - {}: {}", gl_source_to_string(source), id, gl_message_type_to_string(type), message);
            break;
        case GL_DEBUG_SEVERITY_LOW:
            ufps::log::debug("{} - {} - {}: {}", gl_source_to_string(source), id, gl_message_type_to_string(type), message);
            break;
        case GL_DEBUG_SEVERITY_NOTIFICATION:
            if (source == GL_DEBUG_SOURCE_SHADER_COMPILER && type == GL_DEBUG_TYPE_OTHER)
            {
                // just ignore shader compiler stats
                return;
            }
            ufps::log::debug("{} - {} - {}: {}", gl_source_to_string(source), id, gl_message_type_to_string(type), message);
            break;
        }
    }

    auto APIENTRY glfw_error_callback(int, const char *description) -> void
    {
        ufps::log::error("{}", description);
    }

    auto key_callback([[maybe_unused]] GLFWwindow *window, int key, int, int action, int) -> void
    {
        if (action == GLFW_PRESS)
        {
            g_event_queue.emplace(ufps::KeyEvent{static_cast<ufps::Key>(key), ufps::KeyState::DOWN});
            return;
        }
        if (action == GLFW_RELEASE)
        {
            g_event_queue.emplace(ufps::KeyEvent{static_cast<ufps::Key>(key), ufps::KeyState::UP});
            return;
        }
    }

    auto mouse_button_callback(GLFWwindow *window, int button, int action, int /*mods*/) -> void
    {
        if (!g_process_mouse_events)
        {
            return;
        }

        auto mb = ufps::MouseButton{};

        switch (button)
        {
        case GLFW_MOUSE_BUTTON_LEFT:
            mb = ufps::MouseButton::LEFT;
            break;
        case GLFW_MOUSE_BUTTON_MIDDLE:
            mb = ufps::MouseButton::MIDDLE;
            break;
        case GLFW_MOUSE_BUTTON_RIGHT:
            mb = ufps::MouseButton::RIGHT;
            break;
        }

        auto state = action == GLFW_PRESS ? ufps::MouseButtonState::DOWN : ufps::MouseButtonState::UP;

        double xpos, ypos;
        glfwGetCursorPos(window, &xpos, &ypos);

        g_event_queue.emplace(ufps::MouseButtonEvent{static_cast<float>(xpos), static_cast<float>(ypos), mb, state});
    }

    auto mouse_wheel_callback(GLFWwindow *, double, double ypos) -> void
    {
        if (!g_process_mouse_events)
        {
            return;
        }

        g_event_queue.emplace(ufps::MouseWheelEvent{static_cast<float>(ypos)});
    }

    auto mouse_cursor_entered_left_callback(GLFWwindow *, int entered) -> void
    {
        // while locked the cursor is confined to the window so events are always relevant;
        // GLFW may briefly report a leave as it warps the pointer back, which would freeze input otherwise
        if (g_cursor_mode == ufps::CursorMode::LOCKED)
        {
            return;
        }

        g_process_mouse_events = entered != 0;
    }

    auto mouse_callback(GLFWwindow * /*window*/, double xpos, double ypos) -> void
    {
        if (!g_process_mouse_events)
        {
            return;
        }

        auto xf = static_cast<float>(xpos);
        auto yf = static_cast<float>(ypos);

        // in LOCKED mode GLFW 3.5 delivers the accumulated virtual position instead of per-event deltas (and it is not reset
        // when re-locking), so the delta has to be computed against the last seen position just like in free mode
        if (!g_last_mouse_valid)
        {
            // first event after (re-)entering a mode, nothing to compare against
            g_last_x = xf;
            g_last_y = yf;
            g_last_mouse_valid = true;
            return;
        }

        auto dx = g_last_x - xf;
        auto dy = g_last_y - yf;

        g_event_queue.emplace(ufps::MouseEvent{dx, dy});

        g_last_x = xf;
        g_last_y = yf;
    }

    template <class T>
    auto resolve_gl_function(T &function, const std::string &name) -> void
    {
        const auto address = ::GL_GET_PROC_ADDRESS(name.c_str());
        ufps::ensure(address != nullptr, "failed to resolve {}", name);

        function = reinterpret_cast<T>(address);
    }

    auto resolve_global_gl_functions() -> void
    {
#define RESOLVE(TYPE, NAME) resolve_gl_function(NAME, #NAME);
        FOR_OPENGL_FUNCTIONS(RESOLVE);
    }

    auto setup_debug() -> void
    {
        ::glEnable(GL_DEBUG_OUTPUT);
        // ::glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        ::glDebugMessageCallback(opengl_debug_callback, nullptr);

        ::glfwSetErrorCallback(glfw_error_callback);
    }
}

namespace ufps
{
    Window::Window(std::uint32_t width, std::uint32_t height, std::uint32_t x, std::uint32_t y)
        : _windowHandle{}, _width(width), _height(height)
    {
        log::info("Running on *nix, creating window with GLFW");

        ufps::ensure(glfwInit(), "failed to initialize GLFW");

        ::glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        ::glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);

        if (x != 0 && y != 0)
        {
            ::glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        }

        _windowHandle = {::glfwCreateWindow(width, height, "Game Window", nullptr, nullptr),
                         ::glfwDestroyWindow};
        ufps::ensure(_windowHandle, "failed to create window");

        if (x != 0 && y != 0)
        {
            ::glfwSetWindowPos(_windowHandle, x, y);
            ::glfwShowWindow(_windowHandle);
        }

        log::debug("registering input callbacks...");

        ::glfwSetKeyCallback(_windowHandle, key_callback);
        g_raw_mouse_supported = ::glfwRawMouseMotionSupported();

        ::glfwSetCursorEnterCallback(_windowHandle, mouse_cursor_entered_left_callback);
        ::glfwSetCursorPosCallback(_windowHandle, mouse_callback);
        ::glfwSetMouseButtonCallback(_windowHandle, mouse_button_callback);
        ::glfwSetScrollCallback(_windowHandle, mouse_wheel_callback);

        // the game is a first-person view, so the cursor starts hidden and confined to the window
        set_cursor_mode(CursorMode::LOCKED);

        ::glfwMakeContextCurrent(_windowHandle);

        log::debug("resolving OpenGL functions...");

        ::resolve_global_gl_functions();
        ::setup_debug();

        ::glEnable(GL_DEPTH_TEST);

        auto vendor_str = ::glGetString(GL_VENDOR);
        ufps::log::info("Current render device vendor: {}", reinterpret_cast<const char *>(vendor_str));

        auto renderer_str = ::glGetString(GL_RENDERER);
        ufps::log::info("Current render device: {}", reinterpret_cast<const char *>(renderer_str));
    }

    auto Window::pump_event() const -> std::optional<Event>
    {
        ::glfwPollEvents();

        if (::glfwWindowShouldClose(_windowHandle))
        {
            return g_event_queue.emplace(StopEvent{});
        }

        if (!std::ranges::empty(g_event_queue))
        {
            const auto event = g_event_queue.front();
            g_event_queue.pop();
            return event;
        }

        return {};
    }

    auto Window::swap() const -> void
    {
        ::glfwSwapBuffers(_windowHandle);
    }

    auto Window::native_handle() const -> HandleType
    {
        return _windowHandle;
    }
    auto Window::width() const -> std::uint32_t
    {
        return _width;
    }
    auto Window::height() const -> std::uint32_t
    {
        return _height;
    }

    auto Window::set_title(const std::string &title) const -> void
    {
        ::glfwSetWindowTitle(_windowHandle, title.c_str());
    }

    auto Window::set_cursor_mode(CursorMode mode) const -> void
    {
        if (g_cursor_mode == mode)
        {
            return;
        }

        g_cursor_mode = mode;

        switch (mode)
        {
        case CursorMode::LOCKED:
            ::glfwSetInputMode(_windowHandle, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

            // raw motion would deliver device units instead of pixels, making the view rotate far too fast
            if (g_raw_mouse_supported)
            {
                ::glfwSetInputMode(_windowHandle, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE);
            }

            // in LOCKED mode the cursor is hidden and confined to the window, so mouse events are always relevant
            g_process_mouse_events = true;

            // glfwGetCursorPos reports a virtual position that is not necessarily what our callback last saw (it keeps
            // accumulating while we ignore events, e.g. behind the debug UI), so syncing against it would produce a bogus
            // delta on the first movement after (re-)locking; drop the next event instead to re-establish the baseline
            g_last_mouse_valid = false;
            discard_queued_mouse_events();
            break;

        case CursorMode::NORMAL:
            ::glfwSetInputMode(_windowHandle, GLFW_CURSOR, GLFW_CURSOR_NORMAL);

            if (g_raw_mouse_supported)
            {
                ::glfwSetInputMode(_windowHandle, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
            }

            // no enter/leave event fires if the cursor is already where it is, so determine the initial state manually;
            // with the cursor outside the window we must not process mouse events or deltas would be bogus
            g_process_mouse_events = ::sync_free_mode_mouse_position(_windowHandle);
            discard_queued_mouse_events();
            break;
        }
    }

    auto Window::cursor_mode() const -> CursorMode
    {
        return g_cursor_mode;
    }
}
