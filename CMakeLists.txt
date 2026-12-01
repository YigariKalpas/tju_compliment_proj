cmake_minimum_required(VERSION 3.20)
project(mini_c LANGUAGES CXX)

# ── 全局开关 ────────────────────────────────────────────────────────────────
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()

option(MC_WERROR "把编译告警当作错误（CI 与本地默认都建议开）" ON)

# ── 告警 ────────────────────────────────────────────────────────────────────
function(mc_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- $<$<BOOL:${MC_WERROR}>:/WX>)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic
            $<$<BOOL:${MC_WERROR}>:-Werror>)
    endif()
endfunction()

# ── 核心静态库（后续 lexgen / parsegen / ir 都往里加源文件）────────────────────
add_library(mc_core STATIC
    src/common/bitset.cpp
    src/common/diagnostic.cpp
)
target_include_directories(mc_core PUBLIC src)
mc_set_warnings(mc_core)

# ── 可执行入口 ──────────────────────────────────────────────────────────────
add_executable(mc src/cli/main.cpp)
target_link_libraries(mc PRIVATE mc_core)
mc_set_warnings(mc)

# ── 测试（自带轻量断言，不依赖外网；GoogleTest 可在内网可用时替换）──────────────
enable_testing()
add_executable(mc_tests
    tests/tinytest.cpp
    tests/unit/test_bitset.cpp
    tests/unit/test_diagnostic.cpp
)
target_include_directories(mc_tests PRIVATE tests)
target_link_libraries(mc_tests PRIVATE mc_core)
mc_set_warnings(mc_tests)
add_test(NAME unit COMMAND mc_tests)
