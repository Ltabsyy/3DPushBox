cmake_minimum_required(VERSION 3.20)
project(3dpushbox LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 纯规则库：不依赖 EGE，可被测试与求解器复用。
add_library(pushbox_rules STATIC
    src/level.cpp
    src/sim.cpp
    src/game.cpp
    src/solver.cpp
)
target_include_directories(pushbox_rules PUBLIC src)

set(APP_SOURCES
    src/main.cpp
    src/app.cpp
    src/platform.cpp
    src/scene.cpp
    src/raster.cpp
    src/texture.cpp
    src/ui.cpp
)

set(EGE_LIBS graphics gdiplus gdi32 imm32 msimg32 ole32 oleaut32 winmm uuid shell32)

# 正常游戏（Windows 子系统，无控制台）
add_executable(3dpushbox WIN32 ${APP_SOURCES})
target_link_libraries(3dpushbox PRIVATE pushbox_rules ${EGE_LIBS})

# 开发/截图用控制台版本
add_executable(3dpushbox_cli ${APP_SOURCES})
target_link_libraries(3dpushbox_cli PRIVATE pushbox_rules ${EGE_LIBS})

add_executable(pushbox_solve tools/solve.cpp)
target_link_libraries(pushbox_solve PRIVATE pushbox_rules)

enable_testing()
add_executable(pushbox_tests tests/rules_test.cpp)
target_link_libraries(pushbox_tests PRIVATE pushbox_rules)
add_test(NAME rules COMMAND pushbox_tests ${CMAKE_SOURCE_DIR}/levels)

# 发布版不依赖 MinGW 的 libgcc_s_seh-1 / libstdc++-6 / libwinpthread-1。
# 只静态链接工具链运行库，Windows 系统 DLL 仍走导入库。
if(MINGW)
    foreach(t 3dpushbox 3dpushbox_cli pushbox_solve pushbox_tests)
        target_link_options(${t} PRIVATE -static -static-libgcc -static-libstdc++ $<$<CONFIG:Release>:-s>)
    endforeach()
endif()
