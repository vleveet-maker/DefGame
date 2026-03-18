function(defgame_prepare_onnxruntime)
  if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(DEFGAME_HAS_ONNXRUNTIME OFF PARENT_SCOPE)
    return()
  endif()

  set(ONNXRUNTIME_VERSION "1.20.0")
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
  set(OPENVINO_ARCHIVE "${CMAKE_BINARY_DIR}/_deps/intel.ml.onnxruntime.openvino.${ONNXRUNTIME_VERSION}.nupkg")
  set(OPENVINO_ROOT "${CMAKE_BINARY_DIR}/_deps/onnxruntime-openvino-${ONNXRUNTIME_VERSION}")
  set(OPENVINO_URL
      "https://api.nuget.org/v3-flatcontainer/intel.ml.onnxruntime.openvino/${ONNXRUNTIME_VERSION}/intel.ml.onnxruntime.openvino.${ONNXRUNTIME_VERSION}.nupkg")
  set(OPENVINO_NATIVE_DIR "${OPENVINO_ROOT}/runtimes/win-x64/native")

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

  if(NOT EXISTS "${OPENVINO_NATIVE_DIR}/onnxruntime_providers_openvino.dll")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/_deps")
    message(STATUS "Downloading ONNX Runtime OpenVINO Windows ${ONNXRUNTIME_VERSION} package")
    file(DOWNLOAD "${OPENVINO_URL}" "${OPENVINO_ARCHIVE}" SHOW_PROGRESS STATUS DOWNLOAD_STATUS)
    list(GET DOWNLOAD_STATUS 0 DOWNLOAD_CODE)
    list(GET DOWNLOAD_STATUS 1 DOWNLOAD_MESSAGE)
    if(NOT DOWNLOAD_CODE EQUAL 0)
      message(WARNING "Failed to download ONNX Runtime OpenVINO package: ${DOWNLOAD_MESSAGE}")
    else()
      file(MAKE_DIRECTORY "${OPENVINO_ROOT}")
      execute_process(
        COMMAND "${CMAKE_COMMAND}" -E tar xf "${OPENVINO_ARCHIVE}"
        WORKING_DIRECTORY "${OPENVINO_ROOT}"
        RESULT_VARIABLE EXTRACT_RESULT
        OUTPUT_QUIET
        ERROR_QUIET)
      if(NOT EXTRACT_RESULT EQUAL 0)
        message(WARNING "Failed to extract ONNX Runtime OpenVINO package")
      endif()
    endif()
  endif()

  set(ONNXRUNTIME_EXTRA_DLLS "")
  if(EXISTS "${OPENVINO_NATIVE_DIR}")
    file(GLOB OPENVINO_DLLS "${OPENVINO_NATIVE_DIR}/*.dll")
    foreach(OPENVINO_DLL IN LISTS OPENVINO_DLLS)
      get_filename_component(OPENVINO_DLL_NAME "${OPENVINO_DLL}" NAME)
      if(NOT OPENVINO_DLL_NAME STREQUAL "onnxruntime.dll")
        list(APPEND ONNXRUNTIME_EXTRA_DLLS "${OPENVINO_DLL}")
      endif()
    endforeach()
  endif()

  set(DEFGAME_ONNXRUNTIME_DLL "${ONNXRUNTIME_DLL}" PARENT_SCOPE)
  set(DEFGAME_ONNXRUNTIME_PROVIDERS_DLL "${ONNXRUNTIME_PROVIDERS_DLL}" PARENT_SCOPE)
  set(DEFGAME_ONNXRUNTIME_CUDA_DLL "${ONNXRUNTIME_CUDA_DLL}" PARENT_SCOPE)
  set(DEFGAME_ONNXRUNTIME_TENSORRT_DLL "${ONNXRUNTIME_TENSORRT_DLL}" PARENT_SCOPE)
  set(DEFGAME_ONNXRUNTIME_EXTRA_DLLS "${ONNXRUNTIME_EXTRA_DLLS}" PARENT_SCOPE)
  set(DEFGAME_HAS_ONNXRUNTIME ON PARENT_SCOPE)
endfunction()
