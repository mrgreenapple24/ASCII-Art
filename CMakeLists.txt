cmake_minimum_required(VERSION 3.16)
project(ascii_art_engine VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Build type default
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")
set(CMAKE_CXX_FLAGS_DEBUG   "-g -O0 -DDEBUG")

# ── OpenCV ────────────────────────────────────────────────────────────────────
find_package(OpenCV REQUIRED COMPONENTS core imgproc videoio highgui imgcodecs)
message(STATUS "OpenCV ${OpenCV_VERSION} found at ${OpenCV_DIR}")

# ── Threads ───────────────────────────────────────────────────────────────────
find_package(Threads REQUIRED)

# ── Sources ───────────────────────────────────────────────────────────────────
set(SOURCES
    src/main.cpp
    src/ascii_converter.cpp
    src/edge_detector.cpp
    src/char_matcher.cpp
    src/video_capture.cpp
    src/image_processor.cpp
    src/renderer.cpp
    src/cli_args.cpp
)

add_executable(ascii_art_engine ${SOURCES})

target_include_directories(ascii_art_engine PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${OpenCV_INCLUDE_DIRS}
)

target_link_libraries(ascii_art_engine PRIVATE
    ${OpenCV_LIBS}
    Threads::Threads
)

# Compiler warnings
target_compile_options(ascii_art_engine PRIVATE
    -Wall -Wextra -Wpedantic
    $<$<CONFIG:Debug>:-fsanitize=address>
    $<$<CONFIG:Debug>:-fno-omit-frame-pointer>
)
target_link_options(ascii_art_engine PRIVATE
    $<$<CONFIG:Debug>:-fsanitize=address>
)

# ── Install ───────────────────────────────────────────────────────────────────
install(TARGETS ascii_art_engine RUNTIME DESTINATION bin)

message(STATUS "")
message(STATUS "═══════════════════════════════════════════")
message(STATUS "  ASCII Art Engine  v${PROJECT_VERSION}")
message(STATUS "  Build type : ${CMAKE_BUILD_TYPE}")
message(STATUS "  OpenCV     : ${OpenCV_VERSION}")
message(STATUS "═══════════════════════════════════════════")
message(STATUS "")
