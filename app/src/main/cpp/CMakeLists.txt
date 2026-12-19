cmake_minimum_required(VERSION 3.22.1)
project(amazing LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(amazing SHARED
        native_bridge.cpp
        vulkan_renderer.cpp
        effects.cpp
)

find_library(jnigraphics-lib jnigraphics)
target_compile_options(amazing PRIVATE -O2 -fno-exceptions -fno-rtti -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
target_link_libraries(amazing PRIVATE android log vulkan ${jnigraphics-lib})
