cmake_minimum_required(VERSION 3.21)
project(MXBFpvDrone LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
add_compile_options(/utf-8)
# Resident loader: plugin interface, hooks, race data, controller routing.
add_library(mxb_fpvdrone SHARED loader.cpp pad_route.cpp)
set_target_properties(mxb_fpvdrone PROPERTIES SUFFIX ".dlo")
target_link_libraries(mxb_fpvdrone PRIVATE opengl32 gdi32 user32)
# Hot-reloadable drone core.
add_library(fpvdrone_core SHARED core.cpp)
set_target_properties(fpvdrone_core PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/core")
target_link_libraries(fpvdrone_core PRIVATE opengl32 gdi32 user32 psapi ole32 windowscodecs comdlg32 winhttp)
add_executable(route_test pad_route.cpp)
target_compile_definitions(route_test PRIVATE ROUTE_TEST)

# Model loader and geometry regression test (no Windows/OpenGL dependencies).
add_executable(parametric_test tests/parametric_test.cpp)
add_executable(parametric_draw_test tests/parametric_draw_test.cpp)
add_executable(windows_smoke tests/windows_smoke.cpp)
add_executable(lighting_test tests/lighting_test.cpp)
