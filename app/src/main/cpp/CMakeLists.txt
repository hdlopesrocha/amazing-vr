cmake_minimum_required(VERSION 3.22.1)
project(microdose_vulkanlab LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(microdose SHARED
        native_bridge.cpp
        vulkan_renderer.cpp
        effects.cpp
)

target_compile_options(microdose PRIVATE -O2 -fno-exceptions -fno-rtti -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
target_link_libraries(microdose PRIVATE android log vulkan)
