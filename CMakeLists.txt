cmake_minimum_required(VERSION 3.24)

project(Fc27Macro
  VERSION 1.0.0
  LANGUAGES CXX
)

if(NOT WIN32)
  message(FATAL_ERROR "FC27 Macro Studio targets Windows 10/11.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)
set(ViGEmClient_DLL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
  imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG docking
  GIT_SHALLOW TRUE
)

FetchContent_Declare(
  nlohmann_json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG v3.11.3
  GIT_SHALLOW TRUE
)

FetchContent_Declare(
  ViGEmClient
  GIT_REPOSITORY https://github.com/nefarius/ViGEmClient.git
  GIT_TAG master
  GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(imgui nlohmann_json ViGEmClient)

if(MSVC AND TARGET ViGEmClient)
  target_compile_options(ViGEmClient PRIVATE /W0)
  target_link_libraries(ViGEmClient PUBLIC setupapi)
endif()

add_library(imgui_lib STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)

target_include_directories(imgui_lib PUBLIC
  ${imgui_SOURCE_DIR}
  ${imgui_SOURCE_DIR}/backends
)

target_compile_definitions(imgui_lib PUBLIC IMGUI_IMPL_WIN32_DISABLE_GAMEPAD)

if(MSVC)
  target_compile_options(imgui_lib PRIVATE /W0)
endif()

target_link_libraries(imgui_lib PUBLIC d3d11 dxgi)

set(FC27_SOURCES
  src/main.cpp
  src/app/Application.cpp
  src/app/fc27.manifest
  src/input/DualSenseReader.cpp
  src/math/StickProcessor.cpp
  src/math/TriggerProcessor.cpp
  src/remap/RemapEngine.cpp
  src/macro/MacroEngine.cpp
  src/skills/SkillCatalog.cpp
  src/skills/SkillPlayer.cpp
  src/output/VirtualDs4.cpp
  src/profile/ProfileStore.cpp
  src/runtime/IoWorker.cpp
  src/ui/Studio.cpp
)

add_executable(Fc27Macro WIN32 ${FC27_SOURCES})

target_include_directories(Fc27Macro PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(Fc27Macro PRIVATE
  imgui_lib
  ViGEmClient
  nlohmann_json::nlohmann_json
  d3d11
  dxgi
  hid
  setupapi
  winmm
)

target_compile_features(Fc27Macro PRIVATE cxx_std_20)

if(MSVC)
  target_compile_options(Fc27Macro PRIVATE /W4 /permissive- /utf-8)
  target_compile_definitions(Fc27Macro PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    _CRT_SECURE_NO_WARNINGS
  )
endif()

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/src" PREFIX "src" FILES ${FC27_SOURCES})
set_property(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" PROPERTY VS_STARTUP_PROJECT Fc27Macro)
