function(defgame_prepare_onnxruntime)
  if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(DEFGAME_HAS_ONNXRUNTIME OFF PARENT_SCOPE)
    return()
  endif()

  set(ONNXRUNTIME_VERSION "1.20.1")
  set(ONNXRUNTIME_ROOT "${CMAKE_BINARY_DIR}/_deps/onnxruntime-gpu-windows-${ONNXRUNTIME_VERSION}")
  set(ONNXRUNTIME_ARCHIVE "${CMAKE_BINARY_DIR}/_deps/onnxruntime-gpu-windows-${ONNXRUNTIME_VERSION}.nupkg")
  set(ONNXRUNTIME_URL
      "https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime.gpu.windows/${ONNXRUNTIME_VERSION}/microsoft.ml.onnxruntime.gpu.windows.${ONNXRUNTIME_VERSION}.nupkg")
  set(ONNXRUNTIME_INCLUDE_DIR "${ONNXRUNTIME_ROOT}/buildTransitive/native/include")
  set(ONNXRUNTIME_LIB_DIR "${ONNXRUNTIME_ROOT}/runtimes/win-x64/native")
  set(ONNXRUNTIME_LIB "${ONNXRUNTIME_LIB_DIR}/onnxruntime.lib")
  set(ONNXRUNTIME_DLL "${ONNXRUNTIME_LIB_DIR}/onnxruntime.dll")
  set(ONNXRUNTIME_PROVIDERS_DLL "${ONNXRUNTIME_LIB_DIR}/onnxruntime_providers_shared.dll")
  set(ONNXRUNTIME_CUDA_DLL "${ONNXRUNTIME_LIB_DIR}/onnxruntime_providers_cuda.dll")
  set(ONNXRUNTIME_TENSORRT_DLL "${ONNXRUNTIME_LIB_DIR}/onnxruntime_providers_tensorrt.dll")

  if(NOT EXISTS "${ONNXRUNTIME_LIB}")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/_deps")
    message(STATUS "Downloading ONNX Runtime GPU Windows ${ONNXRUNTIME_VERSION} package")
    file(DOWNLOAD "${ONNXRUNTIME_URL}" "${ONNXRUNTIME_ARCHIVE}" SHOW_PROGRESS STATUS DOWNLOAD_STATUS)
    list(GET DOWNLOAD_STATUS 0 DOWNLOAD_CODE)
    list(GET DOWNLOAD_STATUS 1 DOWNLOAD_MESSAGE)
    if(NOT DOWNLOAD_CODE EQUAL 0)
      message(WARNING "Failed to download ONNX Runtime: ${DOWNLOAD_MESSAGE}")
      set(DEFGAME_HAS_ONNXRUNTIME OFF PARENT_SCOPE)
      return()
    endif()

    file(MAKE_DIRECTORY "${ONNXRUNTIME_ROOT}")
    execute_process(
      COMMAND "${CMAKE_COMMAND}" -E tar xf "${ONNXRUNTIME_ARCHIVE}"
      WORKING_DIRECTORY "${ONNXRUNTIME_ROOT}"
      RESULT_VARIABLE EXTRACT_RESULT
      OUTPUT_QUIET
      ERROR_QUIET)
    if(NOT EXTRACT_RESULT EQUAL 0 OR NOT EXISTS "${ONNXRUNTIME_LIB}")
      message(WARNING "Failed to extract ONNX Runtime package")
      set(DEFGAME_HAS_ONNXRUNTIME OFF PARENT_SCOPE)
      return()
    endif()
  endif()

  if(NOT TARGET onnxruntime::onnxruntime)
    add_library(onnxruntime::onnxruntime SHARED IMPORTED GLOBAL)
    set_target_properties(onnxruntime::onnxruntime PROPERTIES
      IMPORTED_IMPLIB "${ONNXRUNTIME_LIB}"
      IMPORTED_LOCATION "${ONNXRUNTIME_DLL}"
      INTERFACE_INCLUDE_DIRECTORIES "${ONNXRUNTIME_INCLUDE_DIR}")
  endif()

  set(DEFGAME_ONNXRUNTIME_DLL "${ONNXRUNTIME_DLL}" PARENT_SCOPE)
  set(DEFGAME_ONNXRUNTIME_PROVIDERS_DLL "${ONNXRUNTIME_PROVIDERS_DLL}" PARENT_SCOPE)
  set(DEFGAME_ONNXRUNTIME_CUDA_DLL "${ONNXRUNTIME_CUDA_DLL}" PARENT_SCOPE)
  set(DEFGAME_ONNXRUNTIME_TENSORRT_DLL "${ONNXRUNTIME_TENSORRT_DLL}" PARENT_SCOPE)
  set(DEFGAME_HAS_ONNXRUNTIME ON PARENT_SCOPE)
endfunction()
