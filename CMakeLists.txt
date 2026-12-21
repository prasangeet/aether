
cmake_minimum_required(VERSION 3.25)

project(Aether
    VERSION 0.1.0
    DESCRIPTION "Aether 3D Game Engine"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(AETHER_BUILD_SANDBOX "Build the sandbox application" ON)
option(AETHER_BUILD_EDITOR "Build the Aether Editor" ON)
option(AETHER_ENABLE_VALIDATION "Enable Vulkan validation layers" ON)

include(CTest)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Vulkan REQUIRED)
find_package(SDL3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)

# EnTT provides the entity-component system used by Aether's scene architecture.
# It is included as a Git submodule so the dependency version is reproducible.
add_subdirectory(engine/third_party/entt EXCLUDE_FROM_ALL)

add_subdirectory(engine)

if(AETHER_BUILD_SANDBOX)
  add_subdirectory(sandbox)
endif()

if(AETHER_BUILD_EDITOR)
  add_subdirectory(editor)
endif()

if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
