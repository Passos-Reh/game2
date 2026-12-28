cmake_minimum_required(VERSION 3.24)
project(VilaAconchegante LANGUAGES CXX)

# Permite bibliotecas antigas com CMake novo
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# Raylib
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(raylib
  GIT_REPOSITORY https://github.com/raysan5/raylib.git
  GIT_TAG 5.5)
FetchContent_MakeAvailable(raylib)

# FastNoiseLite (somente cabeçalho)
FetchContent_Declare(fastnoiselite
  GIT_REPOSITORY https://github.com/Auburn/FastNoiseLite.git
  GIT_TAG v1.1.1)
FetchContent_GetProperties(fastnoiselite)
if(NOT fastnoiselite_POPULATED)
  FetchContent_Populate(fastnoiselite)
endif()
add_library(fastnoiselite INTERFACE)
target_include_directories(fastnoiselite INTERFACE ${fastnoiselite_SOURCE_DIR}/Cpp)

# Jolt Physics
set(USE_STATIC_MSVC_RUNTIME_LIBRARY OFF CACHE BOOL "" FORCE)
set(TARGET_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(TARGET_HELLO_WORLD OFF CACHE BOOL "" FORCE)
set(TARGET_PERFORMANCE_TEST OFF CACHE BOOL "" FORCE)
set(TARGET_SAMPLES OFF CACHE BOOL "" FORCE)
set(TARGET_VIEWER OFF CACHE BOOL "" FORCE)
FetchContent_Declare(JoltPhysics
  GIT_REPOSITORY https://github.com/jrouwe/JoltPhysics.git
  GIT_TAG v5.2.0
  SOURCE_SUBDIR Build)
FetchContent_MakeAvailable(JoltPhysics)

# ozz-animation (somente a biblioteca)
set(ozz_build_tools OFF CACHE BOOL "" FORCE)
set(ozz_build_fbx OFF CACHE BOOL "" FORCE)
set(ozz_build_gltf OFF CACHE BOOL "" FORCE)
set(ozz_build_samples OFF CACHE BOOL "" FORCE)
set(ozz_build_howtos OFF CACHE BOOL "" FORCE)
set(ozz_build_tests OFF CACHE BOOL "" FORCE)
set(ozz_build_data OFF CACHE BOOL "" FORCE)
FetchContent_Declare(ozz
  GIT_REPOSITORY https://github.com/guillaumeblanc/ozz-animation.git
  GIT_TAG 0.17.0)
FetchContent_MakeAvailable(ozz)
if(NOT MSVC)
  foreach(alvo ozz_base ozz_animation ozz_animation_offline)
    if(TARGET ${alvo})
      target_compile_options(${alvo} PRIVATE -Wno-error)
    endif()
  endforeach()
endif()

# nlohmann/json (catálogos de materiais, peças e lojas)
set(JSON_BuildTests OFF CACHE INTERNAL "")
FetchContent_Declare(json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG v3.11.3)
FetchContent_MakeAvailable(json)

add_executable(vila
  src/main.cpp
  src/anim/Personagem.cpp
  src/build/Catalogo.cpp
  src/build/Obra.cpp
  src/build/Planejador.cpp
  src/build/Projeto.cpp
  src/build/TesteQueda.cpp
  src/physics/Fisica.cpp
  src/render/Ceu.cpp
  src/render/Fumaca.cpp
  src/render/Malha.cpp
  src/render/PosProcesso.cpp
  src/world/Construtor.cpp
  src/world/Terreno.cpp
  src/build/Macros.cpp
  src/build/Persistencia.cpp
  src/world/Vila.cpp)
  
target_include_directories(vila PRIVATE src)
target_link_libraries(vila PRIVATE raylib fastnoiselite Jolt
  ozz_animation_offline ozz_animation ozz_base nlohmann_json::nlohmann_json)
set_target_properties(vila PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
if(MSVC)
  target_compile_options(vila PRIVATE /W4 /permissive-)
else()
  target_compile_options(vila PRIVATE -Wall -Wextra)
endif()

add_custom_command(TARGET vila POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:vila>/assets)