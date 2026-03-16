cmake_minimum_required(VERSION 3.25)

project(DefGame VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
enable_testing()

add_executable(defgame_app
  src/app/main.cpp
  src/capture/capture_backend.cpp
  src/presentation/presenter.cpp
  src/telemetry/frame_metrics.cpp
  src/runtime/runtime_app.cpp
)

target_include_directories(defgame_app PRIVATE src)
target_compile_definitions(defgame_app PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_link_libraries(defgame_app PRIVATE d3d11 dxgi windowsapp)

add_executable(smoke_runtime_boot
  tests/smoke/runtime_boot_smoke.cpp
)

target_include_directories(smoke_runtime_boot PRIVATE src)
target_compile_definitions(smoke_runtime_boot PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)

add_test(NAME smoke_runtime_boot COMMAND smoke_runtime_boot)
set_tests_properties(smoke_runtime_boot PROPERTIES LABELS "smoke;phase1")
