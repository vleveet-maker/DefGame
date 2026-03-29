cmake_minimum_required(VERSION 3.25)

project(DefGame VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(cmake/onnxruntime.cmake)
include(CTest)
enable_testing()

option(DEFGAME_ENABLE_ONNXRUNTIME "Enable ONNX Runtime integration for external ONNX models" ON)
set(DEFGAME_HAS_ONNXRUNTIME OFF)
if(DEFGAME_ENABLE_ONNXRUNTIME)
  defgame_prepare_onnxruntime()
endif()

function(defgame_apply_runtime_target_settings target_name)
  target_include_directories(${target_name} PRIVATE src)
  target_compile_definitions(
    ${target_name}
    PRIVATE
      WIN32_LEAN_AND_MEAN
      NOMINMAX
      UNICODE
      _UNICODE
      DEFGAME_HAS_ONNXRUNTIME=$<IF:$<BOOL:${DEFGAME_HAS_ONNXRUNTIME}>,1,0>)
  target_link_libraries(${target_name} PRIVATE d3d11 dxgi windowsapp)

  if(DEFGAME_HAS_ONNXRUNTIME)
    target_link_libraries(${target_name} PRIVATE onnxruntime::onnxruntime)
    if(DEFGAME_ONNXRUNTIME_DLL)
      add_custom_command(
        TARGET ${target_name}
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${DEFGAME_ONNXRUNTIME_DLL}"
                "$<TARGET_FILE_DIR:${target_name}>")
    endif()
    if(DEFGAME_ONNXRUNTIME_PROVIDERS_DLL)
      add_custom_command(
        TARGET ${target_name}
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${DEFGAME_ONNXRUNTIME_PROVIDERS_DLL}"
                "$<TARGET_FILE_DIR:${target_name}>")
    endif()
    if(DEFGAME_ONNXRUNTIME_CUDA_DLL)
      add_custom_command(
        TARGET ${target_name}
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${DEFGAME_ONNXRUNTIME_CUDA_DLL}"
                "$<TARGET_FILE_DIR:${target_name}>")
    endif()
    if(DEFGAME_ONNXRUNTIME_TENSORRT_DLL)
      add_custom_command(
        TARGET ${target_name}
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${DEFGAME_ONNXRUNTIME_TENSORRT_DLL}"
                "$<TARGET_FILE_DIR:${target_name}>")
    endif()
    foreach(extra_dll IN LISTS DEFGAME_ONNXRUNTIME_EXTRA_DLLS)
      add_custom_command(
        TARGET ${target_name}
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${extra_dll}"
                "$<TARGET_FILE_DIR:${target_name}>")
    endforeach()
  endif()

  set(DEFGAME_OPENVINO_GENAI_WORKER "${CMAKE_SOURCE_DIR}/scripts/openvino_genai_worker.py")
  if(EXISTS "${DEFGAME_OPENVINO_GENAI_WORKER}")
    add_custom_command(
      TARGET ${target_name}
      POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target_name}>/scripts"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
              "${DEFGAME_OPENVINO_GENAI_WORKER}"
              "$<TARGET_FILE_DIR:${target_name}>/scripts/openvino_genai_worker.py")
  endif()
endfunction()

add_executable(defgame_app
  src/app/main.cpp
  src/capture/capture_backend.cpp
  src/config/accelerator_backend_catalog.cpp
  src/config/inference_profile_catalog.cpp
  src/presentation/presenter.cpp
  src/telemetry/metrics_overlay.cpp
  src/telemetry/frame_metrics.cpp
  src/runtime/ai_pipeline.cpp
  src/runtime/diagnostic_remaster.cpp
  src/runtime/runtime_app.cpp
)

defgame_apply_runtime_target_settings(defgame_app)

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
  src/config/accelerator_backend_catalog.cpp
  src/config/inference_profile_catalog.cpp
  src/presentation/presenter.cpp
  src/telemetry/frame_metrics.cpp
  src/telemetry/metrics_overlay.cpp
  src/runtime/ai_pipeline.cpp
  src/runtime/diagnostic_remaster.cpp
  src/runtime/runtime_app.cpp
)

defgame_apply_runtime_target_settings(defgame_benchmark)

add_executable(defgame_launcher
  src/launcher/main.cpp
  src/launcher/launcher_window.cpp
  src/adaptive/profile_resolver.cpp
  src/compatibility/compatibility_catalog.cpp
  src/config/accelerator_backend_catalog.cpp
  src/config/game_catalog.cpp
  src/config/inference_profile_catalog.cpp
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

add_executable(fake_window_game_fixture
  tests/fixtures/fake_window_game.cpp
)

target_include_directories(fake_window_game_fixture PRIVATE src)
target_compile_definitions(fake_window_game_fixture PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)

add_executable(smoke_session_launch
  tests/smoke/session_launch_smoke.cpp
)

target_include_directories(smoke_session_launch PRIVATE src)
target_compile_definitions(smoke_session_launch PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
add_dependencies(smoke_session_launch defgame_launcher fake_game_fixture)

add_test(NAME smoke_session_launch COMMAND smoke_session_launch)
set_tests_properties(smoke_session_launch PROPERTIES LABELS "smoke;phase2")

add_executable(smoke_runtime_ai_modes
  tests/smoke/runtime_ai_modes_smoke.cpp
)

target_include_directories(smoke_runtime_ai_modes PRIVATE src)
target_compile_definitions(smoke_runtime_ai_modes PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
add_dependencies(smoke_runtime_ai_modes defgame_app)

add_test(NAME smoke_runtime_ai_modes COMMAND smoke_runtime_ai_modes)
set_tests_properties(smoke_runtime_ai_modes PROPERTIES LABELS "smoke;phase3")

add_executable(smoke_benchmark_ai_contract
  tests/smoke/benchmark_ai_contract_smoke.cpp
)

target_include_directories(smoke_benchmark_ai_contract PRIVATE src)
target_compile_definitions(smoke_benchmark_ai_contract PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
add_dependencies(smoke_benchmark_ai_contract defgame_benchmark)

add_test(NAME smoke_benchmark_ai_contract COMMAND smoke_benchmark_ai_contract)
set_tests_properties(smoke_benchmark_ai_contract PROPERTIES LABELS "smoke;phase3")

add_executable(smoke_diagnostic_remaster_contract
  tests/smoke/diagnostic_remaster_contract_smoke.cpp
  src/runtime/diagnostic_remaster.cpp
)

target_include_directories(smoke_diagnostic_remaster_contract PRIVATE src)
target_compile_definitions(
  smoke_diagnostic_remaster_contract
  PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    UNICODE
    _UNICODE)

add_test(NAME smoke_diagnostic_remaster_contract COMMAND smoke_diagnostic_remaster_contract)
set_tests_properties(smoke_diagnostic_remaster_contract PROPERTIES LABELS "smoke;phase5")

add_executable(smoke_window_capture_compare
  tests/smoke/window_capture_compare_smoke.cpp
)

target_include_directories(smoke_window_capture_compare PRIVATE src)
target_compile_definitions(smoke_window_capture_compare PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
add_dependencies(smoke_window_capture_compare defgame_benchmark fake_window_game_fixture)

add_test(NAME smoke_window_capture_compare COMMAND smoke_window_capture_compare)
set_tests_properties(smoke_window_capture_compare PROPERTIES LABELS "smoke;phase5;phase05.1")

add_executable(smoke_adaptive_profile_resolver
  tests/smoke/adaptive_profile_resolver_smoke.cpp
  src/adaptive/profile_resolver.cpp
  src/config/game_catalog.cpp
)

target_include_directories(smoke_adaptive_profile_resolver PRIVATE src)
target_compile_definitions(smoke_adaptive_profile_resolver PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)

add_test(NAME smoke_adaptive_profile_resolver COMMAND smoke_adaptive_profile_resolver)
set_tests_properties(smoke_adaptive_profile_resolver PROPERTIES LABELS "smoke;phase4")

add_executable(smoke_adaptive_session_policy
  tests/smoke/adaptive_session_policy_smoke.cpp
)

target_include_directories(smoke_adaptive_session_policy PRIVATE src)
target_compile_definitions(smoke_adaptive_session_policy PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
add_dependencies(smoke_adaptive_session_policy defgame_launcher defgame_benchmark fake_game_fixture)

add_test(NAME smoke_adaptive_session_policy COMMAND smoke_adaptive_session_policy)
set_tests_properties(smoke_adaptive_session_policy PROPERTIES LABELS "smoke;phase4")

add_executable(defgame_compat_probe
  src/tools/compatibility_probe.cpp
  src/adaptive/profile_resolver.cpp
  src/compatibility/compatibility_catalog.cpp
  src/config/game_catalog.cpp
  src/gpu/adapter_catalog.cpp
  src/session/session_request.cpp
  src/session/session_orchestrator.cpp
)

target_include_directories(defgame_compat_probe PRIVATE src)
target_compile_definitions(defgame_compat_probe PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_link_libraries(defgame_compat_probe PRIVATE dxgi windowsapp)
add_dependencies(defgame_compat_probe defgame_app)

add_executable(smoke_compatibility_probe
  tests/smoke/compatibility_probe_smoke.cpp
)

target_include_directories(smoke_compatibility_probe PRIVATE src)
target_compile_definitions(smoke_compatibility_probe PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
add_dependencies(smoke_compatibility_probe defgame_compat_probe defgame_app fake_game_fixture)

add_test(NAME smoke_compatibility_probe COMMAND smoke_compatibility_probe)
set_tests_properties(smoke_compatibility_probe PROPERTIES LABELS "smoke;phase5")

add_executable(defgame_support_matrix
  src/tools/support_matrix_cli.cpp
  src/compatibility/compatibility_catalog.cpp
  src/config/game_catalog.cpp
)

target_include_directories(defgame_support_matrix PRIVATE src)
target_compile_definitions(defgame_support_matrix PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)

add_executable(smoke_support_matrix_contract
  tests/smoke/support_matrix_contract_smoke.cpp
)

target_include_directories(smoke_support_matrix_contract PRIVATE src)
target_compile_definitions(smoke_support_matrix_contract PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
add_dependencies(smoke_support_matrix_contract defgame_support_matrix)

add_test(NAME smoke_support_matrix_contract COMMAND smoke_support_matrix_contract)
set_tests_properties(smoke_support_matrix_contract PROPERTIES LABELS "smoke;phase5")
