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
  src/telemetry/metrics_overlay.cpp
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

add_executable(smoke_metrics_pipeline
  tests/smoke/metrics_pipeline_smoke.cpp
)

target_include_directories(smoke_metrics_pipeline PRIVATE src)
target_compile_definitions(smoke_metrics_pipeline PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)

add_test(NAME smoke_metrics_pipeline COMMAND smoke_metrics_pipeline)
set_tests_properties(smoke_metrics_pipeline PROPERTIES LABELS "smoke;phase1")

add_executable(defgame_benchmark
  src/tools/benchmark_cli.cpp
  src/capture/capture_backend.cpp
  src/presentation/presenter.cpp
  src/telemetry/frame_metrics.cpp
  src/telemetry/metrics_overlay.cpp
  src/runtime/runtime_app.cpp
)

target_include_directories(defgame_benchmark PRIVATE src)
target_compile_definitions(defgame_benchmark PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_link_libraries(defgame_benchmark PRIVATE d3d11 dxgi windowsapp)

add_executable(defgame_launcher
  src/launcher/main.cpp
  src/launcher/launcher_window.cpp
  src/config/game_catalog.cpp
  src/gpu/adapter_catalog.cpp
  src/session/session_request.cpp
  src/session/session_orchestrator.cpp
)

target_include_directories(defgame_launcher PRIVATE src)
target_compile_definitions(defgame_launcher PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_link_libraries(defgame_launcher PRIVATE dxgi comctl32 windowsapp)
add_dependencies(defgame_launcher defgame_app)

add_executable(smoke_session_shell_boot
  tests/smoke/session_shell_boot_smoke.cpp
)

target_include_directories(smoke_session_shell_boot PRIVATE src)
target_compile_definitions(smoke_session_shell_boot PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)

add_test(NAME smoke_session_shell_boot COMMAND smoke_session_shell_boot)
set_tests_properties(smoke_session_shell_boot PROPERTIES LABELS "smoke;phase2")

add_executable(fake_game_fixture
  tests/fixtures/fake_game.cpp
)

target_include_directories(fake_game_fixture PRIVATE src)
target_compile_definitions(fake_game_fixture PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)

add_executable(smoke_session_launch
  tests/smoke/session_launch_smoke.cpp
)

target_include_directories(smoke_session_launch PRIVATE src)
target_compile_definitions(smoke_session_launch PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
add_dependencies(smoke_session_launch defgame_launcher fake_game_fixture)

add_test(NAME smoke_session_launch COMMAND smoke_session_launch)
set_tests_properties(smoke_session_launch PROPERTIES LABELS "smoke;phase2")
