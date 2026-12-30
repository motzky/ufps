cmake_minimum_required(VERSION 3.30)

project(
    ufps
    VERSION 2026.12.20.0
    DESCRIPTION "A simple C++/OpenGL FPS following Nathan's stream"
    LANGUAGES C CXX
)

set(CMAKE_CONFIGURATION_TYPES Debug;Release)

include(FetchContent)

set(CMAKE_SKIP_PACKAGE_ALL_DEPENDENCY ON)

if(MSVC)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(UFPS_USE_EMBEDDED_RESOURCE_LOADER "Use EmbeddedResourceLoader" OFF)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
)

FetchContent_GetProperties(googletest)

if (MSVC)
    set(USE_STATIC_MSVC_RUNTIME_LIBRARY ON CACHE BOOL "" FORCE)
	if (USE_STATIC_MSVC_RUNTIME_LIBRARY)
		set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
	endif()
    set(USE_STATIC_MSVC_RUNTIME_LIBRARY ON CACHE BOOL "" FORCE)
endif()

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(CPP_RTTI_ENABLED ON CACHE BOOL "" FORCE)
set(ENABLE_ALL_WARNINGS OFF CACHE BOOL "" FORCE)

set(PROFILER_IN_DEBUG_AND_RELEASE OFF CACHE BOOL "" FORCE)
set(FLOATING_POINT_EXCEPTIONS_ENABLED OFF CACHE BOOL "" FORCE)
set(ENABLE_OBJECT_STREAM OFF CACHE BOOL "" FORCE)
set(ENABLE_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
set(ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(GENERATE_DEBUG_SYMBOLS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    JoltPhysics
    GIT_REPOSITORY https://github.com/jrouwe/JoltPhysics.git
    # GIT_TAG v5.5.0
    GIT_TAG ae286263420d0b1a8713d1519009b5ee264296a1
    SOURCE_SUBDIR "Build"
)

FetchContent_MakeAvailable(JoltPhysics)

set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ZLIB ON CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ALL_EXPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_FBX_IMPORTER ON CACHE BOOL "" FORCE)
set(ASSIMP_NO_EXPORT ON CACHE BOOL "" FORCE)

FetchContent_Declare(
    assimp
    GIT_REPOSITORY https://github.com/assimp/assimp.git
    GIT_TAG v6.0.4
)

FetchContent_MakeAvailable(assimp)

FetchContent_Declare(
  yaml-cpp
  GIT_REPOSITORY https://github.com/jbeder/yaml-cpp
  GIT_TAG yaml-cpp-0.9.0)

  FetchContent_MakeAvailable(yaml-cpp)

if(NOT MSVC)
    target_compile_options(yaml-cpp PRIVATE -O3)
endif()

set(ZSTD_BUILD_STATIC ON)
set(ZSTD_BUILD_SHARED OFF)

FetchContent_Declare(
    zstd
    GIT_REPOSITORY https://github.com/facebook/zstd
    GIT_TAG v1.5.7
    SOURCE_SUBDIR build/cmake
)

FetchContent_MakeAvailable(zstd)

if(NOT MSVC)
    target_compile_options(libzstd_static PRIVATE -O3)
endif()

if(UNIX)
find_package(glfw3 REQUIRED)
find_package(Backtrace REQUIRED)
endif()

FetchContent_Declare(
    faudio
    GIT_REPOSITORY https://github.com/FNA-XNA/FAudio.git
    GIT_TAG 26.10    
)

FetchContent_MakeAvailable(faudio)

# find_package(Freetype)
# if(${Freetype_FOUND})
#     set(FREETYPE_LIBRARY_NAME Freetype::Freetype)
# else()
#     FetchContent_Declare(
#         freetype
#         GIT_REPOSITORY https://github.com/freetype/freetype.git
#         GIT_TAG VER-2-14-1    
#     )
#     FetchContent_MakeAvailable(freetype)
#     set(FREETYPE_LIBRARY_NAME freetype)
# endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(FETCHCONTENT_QUIET FALSE)

include_directories(include)
if(WIN32)
include_directories(third_party)
endif()


# set(LOG_ENABLE_DEBUG false)
# set(LOG_ASSIMP false)
# set(OPENGL_ENABLE_DEBUG false)
# set(LOG_TO_FILE false)

# if(${CONFIG_TYPE_UPPER} STREQUAL "DEBUG")
    set(LOG_ENABLE_DEBUG true)
    set(LOG_ASSIMP true)
    set(OPENGL_ENABLE_DEBUG true)
    set(LOG_TO_FILE true)
# endif()

## TODO ##
# foreach(CONFIG_TYPE ${CMAKE_CONFIGURATION_TYPES})
#     string(TOUPPER ${CONFIG_TYPE} CONFIG_TYPE_UPPER)

#     set(IS_DEBUG FALSE)
#     if(CONFIG_TYPE_UPPER STREQUAL "DEBUG")
#         set(IS_DEBUG TRUE)
#     endif()

#     set(CONFIG_FILE_INPUT  "${CMAKE_CURRENT_SOURCE_DIR}/build_config.h.in")
#     set(CONFIG_FILE_OUTPUT "${GENERATED_SOURCE_DIR}/build_config_${CONFIG_TYPE}.h")

#     configure_file(${CONFIG_FILE_INPUT} ${CONFIG_FILE_OUTPUT} @ONLY)
# endforeach()

# # Add include directory so the generated headers can be found
# target_include_directories(MyTarget PRIVATE "${GENERATED_SOURCE_DIR}")

# # Use generator expression to include correct header for each config

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    # need to use latest docking branch due to support for #define IMGUI_IMPL_GLFW_DISABLE_X11
    # GIT_TAG v1.92.5-docking
    GIT_TAG docking
)
FetchContent_MakeAvailable(imgui)

FetchContent_Declare(
    imguizmo
    GIT_REPOSITORY https://github.com/CedricGuillemet/ImGuizmo.git
    GIT_TAG b796ac3b861afc6e91ca74e4611effd9c9527367
)

FetchContent_MakeAvailable(imguizmo)

FetchContent_Declare(
    stb_lib
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 5c205738c191bcb0abc65c4febfa9bd25ff35234
)

FetchContent_MakeAvailable(stb_lib)

add_subdirectory(src)
add_subdirectory(tools)

enable_testing()
include(CTest)
add_subdirectory(tests)

set(CPACK_PACKAGE_NAME "ufps")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_GENERATOR "ZIP")
set(CPACK_ARCHIVE_COMPONENT_INSTALL OFF)
set(CPACK_SOURCE_IGNORE_FILES "build")
# set(CPACK_COMPONENTS_ALL application)
include(CPack)

