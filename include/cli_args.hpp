#pragma once

#include "ascii_converter.hpp"
#include <string>
#include <vector>

namespace ascii {

enum class Mode { LIVE_CAMERA, VIDEO_FILE, IMAGE_FILE };

struct AppConfig {
    Config   ascii;
    Mode     mode = Mode::LIVE_CAMERA;

    // Extra app-level flags
    bool     show_window    = false;   // OpenCV window alongside terminal
    bool     save_video     = false;
    bool     help           = false;
};

// Parse argc/argv, print usage on error.
AppConfig parse_args(int argc, char** argv);

void print_usage(const char* prog);

} // namespace ascii
