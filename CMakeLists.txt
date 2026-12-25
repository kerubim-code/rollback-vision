cmake_minimum_required(VERSION 3.20)
project(rollback-vision VERSION 1.0.0 LANGUAGES CXX)
enable_language(RC)

if(NOT WIN32)
  message(FATAL_ERROR "Rollback Vision prend uniquement en charge Windows.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Type de compilation" FORCE)
endif()

set(OBS_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/obs-studio" CACHE PATH "Headers OBS (libobs + frontend/api)")
set(OBS_IMPORT_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/build/importlibs" CACHE PATH "Dossier contenant obs.lib et obs-frontend-api.lib")
set(OBS_CPPWINRT_INCLUDE_DIR "" CACHE PATH "Dossier cppwinrt du Windows SDK (detecte automatiquement si vide)")

if(NOT OBS_CPPWINRT_INCLUDE_DIR)
  file(GLOB _cppwinrt_candidates LIST_DIRECTORIES true
    "C:/Program Files (x86)/Windows Kits/10/Include/*/cppwinrt")
  if(NOT _cppwinrt_candidates)
    message(FATAL_ERROR "Headers C++/WinRT (cppwinrt) introuvables dans le Windows SDK.")
  endif()
  list(SORT _cppwinrt_candidates)
  list(GET _cppwinrt_candidates -1 _cppwinrt_latest)
  set(OBS_CPPWINRT_INCLUDE_DIR "${_cppwinrt_latest}" CACHE PATH "Dossier cppwinrt du Windows SDK" FORCE)
endif()

get_filename_component(OBS_SDK_INCLUDE_DIR "${OBS_CPPWINRT_INCLUDE_DIR}" DIRECTORY)

set(OBS_LIB "${OBS_IMPORT_LIB_DIR}/obs.lib")
set(OBS_FRONTEND_LIB "${OBS_IMPORT_LIB_DIR}/obs-frontend-api.lib")
if(NOT EXISTS "${OBS_LIB}" OR NOT EXISTS "${OBS_FRONTEND_LIB}")
  message(FATAL_ERROR
    "Bibliotheques d'importation OBS introuvables dans ${OBS_IMPORT_LIB_DIR}.\n"
    "Executez d'abord : powershell -ExecutionPolicy Bypass -File scripts/gen_import_libs.ps1")
endif()

add_library(rollback-vision MODULE
  src/app/plugin_main.cpp
  src/app/hotkeys.cpp
  src/app/tools_menu.cpp
  src/app/rollback_vision.rc
  src/core/util.cpp
  src/core/defaults.cpp
  src/core/delay_buffer.cpp
  src/capture/capture.cpp
  src/capture/capture_worker.cpp
  src/capture/capture_gdi.cpp
  src/capture/capture_wgc.cpp
  src/source/source_config.cpp
  src/source/source_core.cpp
  src/source/source_properties.cpp
  src/source/source_registration.cpp
  src/overlay/overlay_geometry.cpp
  src/overlay/overlay_strings.cpp
  src/overlay/overlay_settings.cpp
  src/overlay/overlay_window.cpp
  src/overlay/overlay_render.cpp
  src/overlay/overlay_actions.cpp
  src/overlay/overlay_input.cpp
  src/overlay/overlay_manager.cpp
)

target_include_directories(rollback-vision PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets"
  "${OBS_SOURCE_DIR}/libobs"
  "${OBS_SOURCE_DIR}/frontend"
  "${OBS_CPPWINRT_INCLUDE_DIR}"
  "${OBS_SDK_INCLUDE_DIR}/um"
  "${OBS_SDK_INCLUDE_DIR}/shared"
)

target_compile_definitions(rollback-vision PRIVATE
  UNICODE
  _UNICODE
  NOMINMAX
  WIN32_LEAN_AND_MEAN
  _CRT_SECURE_NO_WARNINGS
  PLUGIN_VERSION="${PROJECT_VERSION}"
)

target_compile_options(rollback-vision PRIVATE
  /utf-8
  /W3
  /MP
  /EHsc
  /Zc:__cplusplus
)

target_link_libraries(rollback-vision PRIVATE
  "${OBS_LIB}"
  "${OBS_FRONTEND_LIB}"
  d3d11
  dxgi
  dxguid
  dwmapi
  user32
  gdi32
  ole32
  oleaut32
  shell32
  windowsapp
  runtimeobject
)

set_target_properties(rollback-vision PROPERTIES
  PREFIX ""
  OUTPUT_NAME "rollback-vision"
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
