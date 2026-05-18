#pragma once

#include <opencv2/core.hpp>
#include <string>
#include <vector>
#include <array>
#include <cstdint>

namespace ascii {

// ─── Configuration ────────────────────────────────────────────────────────────

struct Config {
    // Output dimensions (in characters)
    int cols = 120;
    int rows = 0;           // 0 = auto from aspect ratio

    // Rendering weights
    float luminance_weight = 0.55f;
    float edge_weight      = 0.45f;

    // Edge detection
    float edge_low_thresh  = 30.0f;
    float edge_high_thresh = 90.0f;
    float edge_blur_sigma  = 1.0f;

    // Character set
    enum class CharSet { STANDARD, DENSE, MINIMAL, BLOCKS, CUSTOM } charset = CharSet::STANDARD;
    std::string custom_chars;

    // Output
    bool color_output    = true;   // ANSI color codes
    bool invert          = false;  // invert luminance mapping
    bool bold            = false;  // ANSI bold
    int  fps_cap         = 30;

    // Video
    int  camera_index    = 0;
    std::string input_file;        // empty = live camera
    std::string output_file;       // empty = stdout

    bool show_fps        = true;
    bool show_edge_debug = false;
};

// ─── Edge information per cell ────────────────────────────────────────────────

struct EdgeCell {
    float magnitude = 0.0f;   // 0..1 normalised
    float angle     = 0.0f;   // degrees, 0..180
    bool  is_edge   = false;
};

// ─── Per-cell data ────────────────────────────────────────────────────────────

struct AsciiCell {
    char    ch        = ' ';
    uint8_t r = 255, g = 255, b = 255;
    float   luminance = 0.0f;
    EdgeCell edge;
};

using AsciiFrame = std::vector<std::vector<AsciiCell>>;

// ─── Character descriptors ────────────────────────────────────────────────────

// For edge-aware matching we pre-compute each candidate character's
// "directional score" along 8 orientations (0°,22.5°,...,157.5°).
struct CharDescriptor {
    char    ch;
    float   density;                  // average filled fraction  0..1
    std::array<float, 8> dir_scores; // how well this char lines up with each direction
};

// ─── Main converter ──────────────────────────────────────────────────────────

class AsciiConverter {
public:
    explicit AsciiConverter(Config cfg);

    // Convert a BGR OpenCV frame to an AsciiFrame
    AsciiFrame convert(const cv::Mat& bgr_frame) const;

    // Render AsciiFrame to an ANSI string (stdout-ready)
    std::string render_ansi(const AsciiFrame& frame) const;

    // Render AsciiFrame to a plain text string (no colour codes)
    std::string render_plain(const AsciiFrame& frame) const;

    // Render AsciiFrame back to a cv::Mat image (for file/window output)
    cv::Mat render_image(const AsciiFrame& frame,
                         int char_w = 7, int char_h = 14) const;

    const Config& config() const { return cfg_; }
    Config&       config()       { return cfg_; }

private:
    Config cfg_;

    std::vector<CharDescriptor> char_table_;

    void build_char_table();

    // Choose best character for a cell given luminance + edge info
    char pick_char(float luminance, const EdgeCell& edge) const;

    std::string chars_for_config() const;
};

} // namespace ascii
