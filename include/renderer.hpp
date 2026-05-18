#pragma once

#include "ascii_converter.hpp"
#include <string>
#include <chrono>

namespace ascii {

// Terminal / ANSI renderer with FPS tracking
class Renderer {
public:
    explicit Renderer(const Config& cfg);

    // Print frame to stdout with ANSI codes (moves cursor to top)
    void render_terminal(const AsciiFrame& frame, double fps = -1.0);

    // Print frame to stdout plain (no colour)
    void render_terminal_plain(const AsciiFrame& frame);

    // Clear terminal
    static void clear();

    // Move cursor to top-left without clearing (flicker-free)
    static void home();

    // Hide/show cursor
    static void hide_cursor();
    static void show_cursor();

private:
    const Config& cfg_;
    std::string   prev_buf_;  // last rendered buffer (diff-based update)

    std::string build_ansi_buffer(const AsciiFrame& frame, double fps) const;
    std::string build_plain_buffer(const AsciiFrame& frame) const;
};

} // namespace ascii
