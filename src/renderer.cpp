#include "renderer.hpp"
#include <cstdio>
#include <cstring>
#include <sstream>

namespace ascii {

Renderer::Renderer(const Config& cfg) : cfg_(cfg) {}

void Renderer::clear() {
    // ANSI clear screen and home
    fputs("\033[2J\033[H", stdout);
    fflush(stdout);
}

void Renderer::home() {
    fputs("\033[H", stdout);
    fflush(stdout);
}

void Renderer::hide_cursor() {
    fputs("\033[?25l", stdout);
    fflush(stdout);
}

void Renderer::show_cursor() {
    fputs("\033[?25h", stdout);
    fflush(stdout);
}

// ─── Build buffers ────────────────────────────────────────────────────────────

std::string Renderer::build_ansi_buffer(const AsciiFrame& frame, double fps) const {
    std::string buf;
    buf.reserve(frame.size() * (frame.empty() ? 0 : frame[0].size()) * 22);

    // Cursor to top-left (reuse terminal real-estate)
    buf += "\033[H";

    uint8_t last_r = 255, last_g = 255, last_b = 255;
    bool first_color = true;

    if (cfg_.bold) buf += "\033[1m";

    for (const auto& row : frame) {
        for (const auto& cell : row) {
            if (cfg_.color_output) {
                if (first_color ||
                    cell.r != last_r || cell.g != last_g || cell.b != last_b) {
                    char tmp[32];
                    snprintf(tmp, sizeof(tmp), "\033[38;2;%u;%u;%um",
                             (unsigned)cell.r, (unsigned)cell.g, (unsigned)cell.b);
                    buf += tmp;
                    last_r = cell.r; last_g = cell.g; last_b = cell.b;
                    first_color = false;
                }
            }
            buf += cell.ch;
        }
        buf += "\033[K\n";  // clear to end of line before newline
    }

    buf += "\033[0m";  // reset attributes

    if (cfg_.show_fps && fps > 0) {
        char tmp[64];
        snprintf(tmp, sizeof(tmp), "\033[37m FPS: %.1f \033[0m", fps);
        buf += tmp;
    }

    buf += "\033[J";  // clear from cursor to end of screen (removes old content)

    return buf;
}

std::string Renderer::build_plain_buffer(const AsciiFrame& frame) const {
    std::string buf;
    buf.reserve(frame.size() * (frame.empty() ? 0 : frame[0].size() + 1));
    for (const auto& row : frame) {
        for (const auto& cell : row) buf += cell.ch;
        buf += '\n';
    }
    return buf;
}

// ─── Public render calls ──────────────────────────────────────────────────────

void Renderer::render_terminal(const AsciiFrame& frame, double fps) {
    std::string buf = build_ansi_buffer(frame, fps);

    // Write in one shot to minimise flicker
    fwrite(buf.data(), 1, buf.size(), stdout);
    fflush(stdout);
}

void Renderer::render_terminal_plain(const AsciiFrame& frame) {
    std::string buf = build_plain_buffer(frame);
    fwrite(buf.data(), 1, buf.size(), stdout);
    fflush(stdout);
}

} // namespace ascii
