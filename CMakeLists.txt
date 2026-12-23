cmake_minimum_required(VERSION 3.20)
project(BreachProtocol VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---------------------------------------------------------------------------
# raylib (vendored in third_party/raylib to keep CI offline-friendly and pinned)
# ---------------------------------------------------------------------------
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(PLATFORM Desktop CACHE STRING "" FORCE)
# OpenGL 2.1 backend: works on old Intel HD 2000/3000 drivers (OpenGL 3.1 max).
set(GRAPHICS GRAPHICS_API_OPENGL_21 CACHE STRING "" FORCE)
add_subdirectory(third_party/raylib EXCLUDE_FROM_ALL)

set(APP_SOURCES
  src/main.cpp
  src/match.cpp
  src/world.cpp
  src/audio.cpp
  src/render.cpp
  src/ui.cpp
)

add_executable(BreachProtocol ${APP_SOURCES})
set_target_properties(BreachProtocol PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  OUTPUT_NAME "BreachProtocol"
)

target_include_directories(BreachProtocol PRIVATE src)
target_link_libraries(BreachProtocol PRIVATE raylib)

if(MSVC)
  target_compile_options(BreachProtocol PRIVATE /utf-8 /O2 /W3 /EHsc)
  target_link_options(BreachProtocol PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
else()
  target_compile_options(BreachProtocol PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
  target_link_options(BreachProtocol PRIVATE -mwindows -static-libgcc -static-libstdc++)
endif()
