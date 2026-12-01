
#include "core/game.h"
#include "utils/exception.h"

auto start(int argc, char **argv) -> int
{
    if (ufps::version::tweak == 0)
    {
        ufps::log::info("starting ufps {}.{}.{}", ufps::version::year, ufps::version::month, ufps::version::day);
    }
    else
    {
        ufps::log::info("starting ufps {}.{}.{}.{}", ufps::version::year, ufps::version::month, ufps::version::day, ufps::version::tweak);
    }

    const auto args = std::vector<std::string_view>(argv + 1u, argv + argc);

    ufps::log::info("args: {}", args);

    auto game = ufps::Game{};

    game.run();

    return 0;
}

auto main(int argc, char **argv) -> int
{
    auto return_code = 0;
    try
    {
        return_code = start(argc, argv);
    }
    catch (const ufps::Exception &err)
    {
        ufps::log::error("{}", err);
        return_code = -1;
    }
    catch (const std::exception &e)
    {
        ufps::log::error("{}", e.what());
        return_code = -1;
    }
    catch (...)
    {
        ufps::log::error("unhadnled unknown exception");
        return_code = -1;
    }

#ifndef WIN32
    ::glfwTerminate();
#endif

    return return_code;
}