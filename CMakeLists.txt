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
        target_compile_options(${target} PRIVATE /utf-8 /W4 /permissive- $<$<BOOL:${MC_WERROR}>:/WX>)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic
            $<$<BOOL:${MC_WERROR}>:-Werror>)
    endif()
endfunction()

# ════════════════════════════════════════════════════════════════════════════
# 模块划分严格对应 README §4 的目录层次；依赖方向单向（上层 → 下层），
# 便于 A/B/C/D 四线并行开发时"改一个模块不影响别人的链接"。
#
#   mc_common  ← 基础设施（位集、诊断）
#   mc_front   ← 扫描器运行时 / AST / 语义检查
#   mc_ir      ← TAC 发射与解释器（依赖 front 的 AST）
#   mc_lexgen  ← 词法生成器（A 线）
#   mc_parsegen← 语法生成器（B 线）
#   mc_viz     ← DOT 导出（D 线）
#   mc / mc-gen← 两个可执行入口
# ════════════════════════════════════════════════════════════════════════════

# ── 基础设施 ────────────────────────────────────────────────────────────────
add_library(mc_common STATIC
    src/common/bitset.cpp
    src/common/diagnostic.cpp
)
# 头文件按 "common/xxx.h"、"front/xxx.h" 的路径引用，因此把 src/ 作为公共 include 根。
target_include_directories(mc_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
mc_set_warnings(mc_common)

# ── 前端：token / AST / 语义检查 ─────────────────────────────────────────────
add_library(mc_front STATIC
    src/front/token.cpp
    src/front/ast.cpp
    src/front/ast_arena.cpp
    src/front/scanner.cpp
    src/front/parser.cpp
    src/front/sema.cpp
    gen/lexer.gen.cpp
    gen/parser.gen.cpp
)
target_link_libraries(mc_front PUBLIC mc_common)
mc_set_warnings(mc_front)

# ── 词法生成器（A 线）────────────────────────────────────────────────────────
add_library(mc_lexgen STATIC
    src/lexgen/lexgen.cpp
    src/lexgen/regex.cpp
    src/lexgen/automata.cpp
    src/lexgen/automata_export.cpp
    src/lexgen/codegen.cpp
)
target_link_libraries(mc_lexgen PUBLIC mc_common PRIVATE mc_viz)
mc_set_warnings(mc_lexgen)

# ── 语法生成器（B 线）────────────────────────────────────────────────────────
add_library(mc_parsegen STATIC
    src/parsegen/parsegen.cpp
    src/parsegen/grammar.cpp
    src/parsegen/lr.cpp
    src/parsegen/automaton.cpp
    src/parsegen/table.cpp
)
target_link_libraries(mc_parsegen PUBLIC mc_common)
mc_set_warnings(mc_parsegen)

add_executable(lr-debug src/cli/lr_debug.cpp)
target_link_libraries(lr-debug PRIVATE mc_parsegen)
mc_set_warnings(lr-debug)

# ── 中间代码（C 线）─────────────────────────────────────────────────────────
add_library(mc_ir STATIC
    src/ir/quad.cpp
    src/ir/tac.cpp
    src/ir/interp.cpp
)
target_link_libraries(mc_ir PUBLIC mc_front)
mc_set_warnings(mc_ir)

# ── 图导出（D 线）───────────────────────────────────────────────────────────
add_library(mc_viz STATIC src/viz/dot.cpp)
target_link_libraries(mc_viz PUBLIC mc_common)
mc_set_warnings(mc_viz)

# ── 可执行入口 ──────────────────────────────────────────────────────────────
# mc：编译/解释驱动（骨架阶段只有 --version / --selftest / --help）
add_executable(mc src/cli/main.cpp)
target_link_libraries(mc PRIVATE mc_common mc_front mc_lexgen mc_parsegen mc_ir mc_viz)
mc_set_warnings(mc)

# mc-gen：由 specs/ 生成分析器源码，产物落 gen/（README §3.2）
add_executable(mc-gen src/cli/mc_gen_main.cpp)
target_link_libraries(mc-gen PRIVATE mc_common mc_front mc_lexgen mc_parsegen)
mc_set_warnings(mc-gen)

# ── 测试（自带轻量断言，不依赖外网；GoogleTest 可在内网可用时替换）──────────────
enable_testing()
add_executable(mc_tests
    tests/tinytest.cpp
    tests/unit/test_bitset.cpp
    tests/unit/test_grammar.cpp
    tests/unit/test_lr.cpp
    tests/unit/test_parsegen.cpp
    tests/unit/test_diagnostic.cpp
    tests/unit/test_token.cpp
    tests/unit/test_ast.cpp
    tests/unit/test_ast_arena.cpp
    tests/unit/test_sema.cpp
    tests/unit/test_quad_format.cpp
    tests/unit/test_tac_lower.cpp
    tests/unit/test_interp.cpp
    tests/unit/test_scanner.cpp
    tests/unit/test_lexgen.cpp
    tests/unit/test_lexgen_automata.cpp
    tests/unit/test_golden_tokens.cpp
    tests/unit/test_dot.cpp
    tests/unit/test_skeleton.cpp
)
target_include_directories(mc_tests PRIVATE tests)
target_compile_definitions(mc_tests PRIVATE MC_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
                                               MC_BUILD_DIR="${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(mc_tests PRIVATE mc_common mc_front mc_lexgen mc_parsegen mc_ir mc_viz)
mc_set_warnings(mc_tests)
add_test(NAME unit COMMAND mc_tests)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME lr_stages COMMAND "${Python3_EXECUTABLE}" -X utf8
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/lr/check.py" $<TARGET_FILE:lr-debug>)
endif()

# 可选教学对照工具，使用独立实现解释 FIRST / LR / LALR。
# 默认关闭，正式 mc / mc-gen 继续使用 src/parsegen 中的实现。
option(MC_BUILD_LEARNING_TOOLS "构建教学对照程序与输入实验" OFF)
if(MC_BUILD_LEARNING_TOOLS)
    add_executable(lr-reference tools/learning/lr_reference.cpp)
    target_link_libraries(lr-reference PRIVATE mc_parsegen)
    mc_set_warnings(lr-reference)
    if(MINGW)
        target_link_options(lr-reference PRIVATE -municode)
    endif()

    add_executable(scan-tokens tools/learning/scan_tokens.cpp)
    target_link_libraries(scan-tokens PRIVATE mc_front)
    mc_set_warnings(scan-tokens)

    if(Python3_Interpreter_FOUND)
        add_test(NAME learning_stages COMMAND "${Python3_EXECUTABLE}" -X utf8
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/lr/check.py" $<TARGET_FILE:lr-reference>)
        add_test(NAME learning_inputs COMMAND "${Python3_EXECUTABLE}" -X utf8
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/learning/check.py"
            --reference $<TARGET_FILE:lr-reference> --scanner $<TARGET_FILE:scan-tokens>)
    endif()
endif()
