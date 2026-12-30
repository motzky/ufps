FetchContent_MakeAvailable(googletest)

include(GoogleTest)

mark_as_advanced(BUILD_GMOCK BUILD_GTEST gtest_hide_internal_symbols)

add_executable(unit_tests
    animation_tests.cpp
    auto_release_tests.cpp
    awaitable_manager_tests.cpp
    bounded_number_tests.cpp
    concurrent_queue_tests.cpp
    ensure_tests.cpp
    formatter_tests.cpp
    input_map_tests.cpp
    matrix3_tests.cpp
    matrix4_tests.cpp
    multi_buffer_tests.cpp
    sparse_set_tests.cpp
    task_tests.cpp
    thread_tests.cpp
    thread_pool_tests.cpp
    transform_test.cpp
    quaternion_tests.cpp
    vector3_tests.cpp
    yaml_serializer_tests.cpp
)

target_compile_features(unit_tests PUBLIC cxx_std_23)

target_link_libraries(unit_tests gmock_main ufpslib)
gtest_discover_tests(unit_tests DISCOVERY_MODE PRE_TEST)

