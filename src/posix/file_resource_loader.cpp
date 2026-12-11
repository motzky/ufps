#include "resources/file_resource_loader.h"

#include <cstddef>
#include <filesystem>

#include "resources/file.h"
#include "utils/auto_release.h"
#include "utils/data_buffer.h"
#include "utils/ensure.h"
#include "utils/time_logger.h"

using namespace std::literals;

namespace ufps
{

    FileResourceLoader::FileResourceLoader(const std::vector<std::filesystem::path> &roots)
        : _roots{roots}
    {
        for (const auto &root : _roots)
        {
            if (!std::filesystem::exists(root))
            {
                throw Exception("resource root does not exists: {}", root.string());
            }
        }
    }

    auto FileResourceLoader::has_resource(std::string_view name) -> bool
    {
        for (const auto &root : _roots)
        {
            auto path = root / name;

            if (std::filesystem::exists(path))
            {
                return true;
            }
        }

        return false;
    }

    auto FileResourceLoader::load_string(std::string_view name) -> std::string
    {
        for (const auto &root : _roots)
        {
            auto path = root / name;

            if (std::filesystem::exists(path))
            {
                const auto file = File{path};
                auto str_view = file.as_string();

                const auto time_logger = ufps::TimeLogger{std::format("loading: {}", path), 1s};
                return {str_view.data(), str_view.length()};
            }
        }

        throw Exception("cannot find {}", name);
    }

    auto FileResourceLoader::load_data_buffer(std::string_view name) -> DataBuffer
    {
        for (const auto &root : _roots)
        {
            auto path = root / name;

            if (std::filesystem::exists(path))
            {
                auto file = File{path};

                auto span = file.as_bytes();

                const auto time_logger = ufps::TimeLogger{std::format("loading: {}", path), 1s};
                return {span.data(), span.data() + span.size_bytes()};
            }
        }

        throw Exception("cannot find {}", name);
    }

    auto FileResourceLoader::resources(std::string_view type) -> std::vector<std::string>
    {
        return _roots |
               std::views::filter([&](const auto &e)
                                  { return std::filesystem::is_directory(e / type); }) |
               std::views::transform(
                   [&](const auto &e)
                   {
                       const auto dir_iter = std::filesystem::directory_iterator{e / type};
                       return dir_iter |
                              std::views::filter([&](const auto &e)
                                                 { return e.is_regular_file(); }) |
                              std::views::transform([&](const auto &e)
                                                    { return std::format("{}/{}", type, e.path().filename().string()); }) |
                              std::ranges::to<std::vector>();
                   }) |
               std::views::join | std::ranges::to<std::vector>();
    }
}