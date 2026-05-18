#include "ascii_converter.hpp"
#include "edge_detector.hpp"
#include "char_matcher.hpp"

#include <opencv2/imgproc.hpp>
#include <opencv2/freetype.hpp>

#include <cmath>
#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <numeric>

namespace ascii {

// ─── Character directional descriptors ───────────────────────────────────────
//
// For each printable ASCII character we store:
//   density     – normalised fill fraction (0 = space, 1 = █)
//   dir_scores  – 8-element array encoding how well the character's strokes
//                 align with each of the 8 direction bins (0°..157.5°, step 22.5°)
//
// These are hand-crafted heuristics tuned to monospace font appearance.
// Directions: 0=H  1=NE/SW  2=V  3=NW/SE  4=H  5=NE/SW  6=V  7=NW/SE
// (0 and 4 are both horizontal, etc. because we use 8 bins for 0..180°)

struct StaticCharInfo {
    char    ch;
    float   density;
    float   dir[8];   // horizontal, NE, vertical, NW, H, NE, V, NW
};

// Horizontal=0°/180°, Diagonal NE=22.5°/45°, Vertical=90°, Diagonal NW=135°/157.5°
// dir index mapping:  0   1     2    3    4   5     6    7
//                     H  DNE    V   DNW   H  DNE    V   DNW  (wraparound)

static const StaticCharInfo kCharData[] = {
//   ch    dens   H     NE    V     NW    H     NE    V     NW
    {' ',  0.00f, {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}},
    {'.',  0.04f, {0.0f, 0.0f, 0.1f, 0.0f, 0.0f, 0.0f, 0.1f, 0.0f}},
    {',',  0.04f, {0.0f, 0.2f, 0.1f, 0.2f, 0.0f, 0.2f, 0.1f, 0.2f}},
    {'\'', 0.05f, {0.0f, 0.0f, 0.8f, 0.0f, 0.0f, 0.0f, 0.8f, 0.0f}},
    {'`',  0.05f, {0.0f, 0.5f, 0.3f, 0.0f, 0.0f, 0.5f, 0.3f, 0.0f}},
    {'-',  0.07f, {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f}},
    {'_',  0.07f, {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f}},
    {':',  0.08f, {0.0f, 0.0f, 0.7f, 0.0f, 0.0f, 0.0f, 0.7f, 0.0f}},
    {';',  0.08f, {0.0f, 0.2f, 0.6f, 0.2f, 0.0f, 0.2f, 0.6f, 0.2f}},
    {'!',  0.09f, {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f}},
    {'i',  0.10f, {0.0f, 0.0f, 0.9f, 0.0f, 0.0f, 0.0f, 0.9f, 0.0f}},
    {'l',  0.12f, {0.1f, 0.0f, 0.9f, 0.0f, 0.1f, 0.0f, 0.9f, 0.0f}},
    {'|',  0.12f, {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f}},
    {'1',  0.13f, {0.2f, 0.0f, 0.9f, 0.0f, 0.2f, 0.0f, 0.9f, 0.0f}},
    {'/',  0.14f, {0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f}},
    {'\\', 0.14f, {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f}},
    {'(',  0.15f, {0.1f, 0.0f, 0.7f, 0.4f, 0.1f, 0.0f, 0.7f, 0.4f}},
    {')',  0.15f, {0.1f, 0.4f, 0.7f, 0.0f, 0.1f, 0.4f, 0.7f, 0.0f}},
    {'[',  0.17f, {0.6f, 0.0f, 0.8f, 0.0f, 0.6f, 0.0f, 0.8f, 0.0f}},
    {']',  0.17f, {0.6f, 0.0f, 0.8f, 0.0f, 0.6f, 0.0f, 0.8f, 0.0f}},
    {'{',  0.18f, {0.5f, 0.0f, 0.8f, 0.2f, 0.5f, 0.0f, 0.8f, 0.2f}},
    {'}',  0.18f, {0.5f, 0.2f, 0.8f, 0.0f, 0.5f, 0.2f, 0.8f, 0.0f}},
    {'r',  0.18f, {0.3f, 0.5f, 0.6f, 0.0f, 0.3f, 0.5f, 0.6f, 0.0f}},
    {'t',  0.20f, {0.6f, 0.0f, 0.8f, 0.0f, 0.6f, 0.0f, 0.8f, 0.0f}},
    {'f',  0.21f, {0.5f, 0.0f, 0.8f, 0.0f, 0.5f, 0.0f, 0.8f, 0.0f}},
    {'j',  0.20f, {0.2f, 0.0f, 0.8f, 0.2f, 0.2f, 0.0f, 0.8f, 0.2f}},
    {'+',  0.22f, {0.8f, 0.0f, 0.8f, 0.0f, 0.8f, 0.0f, 0.8f, 0.0f}},
    {'=',  0.22f, {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f}},
    {'~',  0.18f, {0.7f, 0.3f, 0.0f, 0.3f, 0.7f, 0.3f, 0.0f, 0.3f}},
    {'s',  0.25f, {0.5f, 0.5f, 0.2f, 0.5f, 0.5f, 0.5f, 0.2f, 0.5f}},
    {'z',  0.25f, {0.7f, 0.6f, 0.1f, 0.0f, 0.7f, 0.6f, 0.1f, 0.0f}},
    {'7',  0.25f, {0.6f, 0.4f, 0.5f, 0.0f, 0.6f, 0.4f, 0.5f, 0.0f}},
    {'c',  0.26f, {0.5f, 0.0f, 0.5f, 0.5f, 0.5f, 0.0f, 0.5f, 0.5f}},
    {'v',  0.28f, {0.0f, 0.7f, 0.3f, 0.7f, 0.0f, 0.7f, 0.3f, 0.7f}},
    {'x',  0.28f, {0.0f, 0.9f, 0.0f, 0.9f, 0.0f, 0.9f, 0.0f, 0.9f}},
    {'*',  0.30f, {0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f}},
    {'o',  0.30f, {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f}},
    {'u',  0.32f, {0.2f, 0.0f, 0.8f, 0.0f, 0.2f, 0.0f, 0.8f, 0.0f}},
    {'n',  0.33f, {0.3f, 0.5f, 0.8f, 0.0f, 0.3f, 0.5f, 0.8f, 0.0f}},
    {'e',  0.34f, {0.7f, 0.0f, 0.4f, 0.0f, 0.7f, 0.0f, 0.4f, 0.0f}},
    {'a',  0.35f, {0.5f, 0.3f, 0.6f, 0.3f, 0.5f, 0.3f, 0.6f, 0.3f}},
    {'y',  0.35f, {0.2f, 0.7f, 0.5f, 0.7f, 0.2f, 0.7f, 0.5f, 0.7f}},
    {'w',  0.38f, {0.3f, 0.6f, 0.5f, 0.6f, 0.3f, 0.6f, 0.5f, 0.6f}},
    {'k',  0.38f, {0.0f, 0.6f, 0.7f, 0.6f, 0.0f, 0.6f, 0.7f, 0.6f}},
    {'d',  0.38f, {0.4f, 0.4f, 0.8f, 0.4f, 0.4f, 0.4f, 0.8f, 0.4f}},
    {'b',  0.38f, {0.4f, 0.0f, 0.8f, 0.4f, 0.4f, 0.0f, 0.8f, 0.4f}},
    {'p',  0.38f, {0.4f, 0.4f, 0.8f, 0.0f, 0.4f, 0.4f, 0.8f, 0.0f}},
    {'q',  0.38f, {0.4f, 0.0f, 0.8f, 0.4f, 0.4f, 0.0f, 0.8f, 0.4f}},
    {'g',  0.40f, {0.5f, 0.0f, 0.8f, 0.4f, 0.5f, 0.0f, 0.8f, 0.4f}},
    {'h',  0.40f, {0.4f, 0.0f, 0.9f, 0.0f, 0.4f, 0.0f, 0.9f, 0.0f}},
    {'m',  0.44f, {0.3f, 0.5f, 0.9f, 0.5f, 0.3f, 0.5f, 0.9f, 0.5f}},
    {'L',  0.40f, {0.6f, 0.0f, 0.9f, 0.0f, 0.6f, 0.0f, 0.9f, 0.0f}},
    {'T',  0.40f, {0.7f, 0.0f, 0.7f, 0.0f, 0.7f, 0.0f, 0.7f, 0.0f}},
    {'I',  0.38f, {0.6f, 0.0f, 0.9f, 0.0f, 0.6f, 0.0f, 0.9f, 0.0f}},
    {'Y',  0.40f, {0.3f, 0.7f, 0.7f, 0.7f, 0.3f, 0.7f, 0.7f, 0.7f}},
    {'V',  0.42f, {0.0f, 0.8f, 0.3f, 0.8f, 0.0f, 0.8f, 0.3f, 0.8f}},
    {'F',  0.42f, {0.8f, 0.0f, 0.7f, 0.0f, 0.8f, 0.0f, 0.7f, 0.0f}},
    {'E',  0.45f, {0.9f, 0.0f, 0.6f, 0.0f, 0.9f, 0.0f, 0.6f, 0.0f}},
    {'C',  0.44f, {0.5f, 0.0f, 0.5f, 0.5f, 0.5f, 0.0f, 0.5f, 0.5f}},
    {'J',  0.42f, {0.3f, 0.0f, 0.8f, 0.3f, 0.3f, 0.0f, 0.8f, 0.3f}},
    {'U',  0.45f, {0.2f, 0.0f, 0.9f, 0.0f, 0.2f, 0.0f, 0.9f, 0.0f}},
    {'K',  0.46f, {0.0f, 0.6f, 0.8f, 0.6f, 0.0f, 0.6f, 0.8f, 0.6f}},
    {'X',  0.46f, {0.0f, 0.9f, 0.0f, 0.9f, 0.0f, 0.9f, 0.0f, 0.9f}},
    {'Z',  0.46f, {0.8f, 0.7f, 0.1f, 0.0f, 0.8f, 0.7f, 0.1f, 0.0f}},
    {'A',  0.48f, {0.4f, 0.7f, 0.6f, 0.7f, 0.4f, 0.7f, 0.6f, 0.7f}},
    {'S',  0.48f, {0.6f, 0.5f, 0.3f, 0.5f, 0.6f, 0.5f, 0.3f, 0.5f}},
    {'G',  0.50f, {0.6f, 0.0f, 0.7f, 0.4f, 0.6f, 0.0f, 0.7f, 0.4f}},
    {'N',  0.52f, {0.2f, 0.5f, 0.9f, 0.5f, 0.2f, 0.5f, 0.9f, 0.5f}},
    {'H',  0.54f, {0.5f, 0.0f, 1.0f, 0.0f, 0.5f, 0.0f, 1.0f, 0.0f}},
    {'P',  0.50f, {0.5f, 0.4f, 0.8f, 0.0f, 0.5f, 0.4f, 0.8f, 0.0f}},
    {'D',  0.52f, {0.4f, 0.4f, 0.8f, 0.4f, 0.4f, 0.4f, 0.8f, 0.4f}},
    {'R',  0.54f, {0.4f, 0.5f, 0.8f, 0.4f, 0.4f, 0.5f, 0.8f, 0.4f}},
    {'B',  0.56f, {0.5f, 0.2f, 0.9f, 0.3f, 0.5f, 0.2f, 0.9f, 0.3f}},
    {'O',  0.54f, {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f}},
    {'Q',  0.55f, {0.5f, 0.5f, 0.5f, 0.6f, 0.5f, 0.5f, 0.5f, 0.6f}},
    {'W',  0.60f, {0.3f, 0.6f, 0.6f, 0.6f, 0.3f, 0.6f, 0.6f, 0.6f}},
    {'M',  0.62f, {0.3f, 0.6f, 0.9f, 0.6f, 0.3f, 0.6f, 0.9f, 0.6f}},
    {'%',  0.58f, {0.5f, 0.8f, 0.3f, 0.5f, 0.5f, 0.8f, 0.3f, 0.5f}},
    {'&',  0.60f, {0.5f, 0.5f, 0.6f, 0.5f, 0.5f, 0.5f, 0.6f, 0.5f}},
    {'@',  0.72f, {0.6f, 0.5f, 0.6f, 0.5f, 0.6f, 0.5f, 0.6f, 0.5f}},
    {'#',  0.75f, {0.8f, 0.0f, 0.8f, 0.0f, 0.8f, 0.0f, 0.8f, 0.0f}},
    {'$',  0.65f, {0.5f, 0.0f, 0.9f, 0.0f, 0.5f, 0.0f, 0.9f, 0.0f}},
    {'0',  0.55f, {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f}},
    {'8',  0.65f, {0.5f, 0.4f, 0.6f, 0.4f, 0.5f, 0.4f, 0.6f, 0.4f}},
    // Unicode block char omitted here; handled via string literal in charset selection
};

// ─── AsciiConverter ──────────────────────────────────────────────────────────

AsciiConverter::AsciiConverter(Config cfg) : cfg_(std::move(cfg)) {
    build_char_table();
}

std::string AsciiConverter::chars_for_config() const {
    switch (cfg_.charset) {
        case Config::CharSet::DENSE:
            return " .'`-_:;!il|1/\\()[]{}rtfjt+~szc7vxo*uneaywhkdbpqghm"
                   "LTIYVFECJUKXZASGNHPDRBOQWMm%&@#$08█";
        case Config::CharSet::MINIMAL:
            return " .:-=+*#%@";
        case Config::CharSet::BLOCKS:
            return " ░▒▓█";
        case Config::CharSet::CUSTOM:
            return cfg_.custom_chars.empty() ? " .:-=+*#%@" : cfg_.custom_chars;
        default: // STANDARD
            return " .'`-:;!|/\\()+=~socuvxaynwkdbpqhgmLTIYVECJKXZASGNHPDRBOQWM%&@#08";
    }
}

void AsciiConverter::build_char_table() {
    char_table_.clear();
    std::string chars = chars_for_config();

    for (char c : chars) {
        // Look up in static table
        const StaticCharInfo* info = nullptr;
        for (const auto& cd : kCharData) {
            if (cd.ch == c) { info = &cd; break; }
        }

        CharDescriptor desc;
        desc.ch = c;
        if (info) {
            desc.density = info->density;
            for (int i = 0; i < 8; ++i) desc.dir_scores[i] = info->dir[i];
        } else {
            // Unknown char: use mid density, neutral directions
            desc.density = 0.5f;
            desc.dir_scores.fill(0.25f);
        }
        char_table_.push_back(desc);
    }

    // Sort by density ascending for fast lookup
    std::sort(char_table_.begin(), char_table_.end(),
              [](const CharDescriptor& a, const CharDescriptor& b) {
                  return a.density < b.density;
              });
}

// ─── Main conversion ──────────────────────────────────────────────────────────

AsciiFrame AsciiConverter::convert(const cv::Mat& bgr_frame) const {
    CV_Assert(!bgr_frame.empty());

    // Determine output dimensions
    int cols = cfg_.cols;
    int rows = cfg_.rows;
    if (rows <= 0) {
        // Monospace chars are roughly 2x taller than wide → divide by 2
        double aspect = static_cast<double>(bgr_frame.rows) / bgr_frame.cols;
        rows = std::max(1, static_cast<int>(cols * aspect * 0.45));
    }

    // ── Resize frame to output grid size ─────────────────────────────────────
    cv::Mat small;
    cv::resize(bgr_frame, small, cv::Size(cols, rows), 0, 0, cv::INTER_AREA);

    // ── Grayscale for luminance ───────────────────────────────────────────────
    cv::Mat gray;
    cv::cvtColor(small, gray, cv::COLOR_BGR2GRAY);

    // ── Full-resolution edge detection (then downsample to grid) ─────────────
    cv::Mat gray_full;
    cv::cvtColor(bgr_frame, gray_full, cv::COLOR_BGR2GRAY);

    EdgeDetector::Params ep;
    ep.low_thresh  = cfg_.edge_low_thresh;
    ep.high_thresh = cfg_.edge_high_thresh;
    ep.blur_sigma  = cfg_.edge_blur_sigma;
    EdgeDetector ed(ep);

    cv::Mat mag, ang;
    ed.compute_gradients(gray_full, mag, ang);
    auto edge_grid = ed.build_edge_grid(mag, ang, cols, rows);

    // ── Character matcher ─────────────────────────────────────────────────────
    CharMatcher matcher(char_table_, cfg_.luminance_weight, cfg_.edge_weight);

    // ── Build output frame ────────────────────────────────────────────────────
    AsciiFrame frame(rows, std::vector<AsciiCell>(cols));

    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < cols; ++col) {
            AsciiCell& cell = frame[row][col];
            const EdgeCell& ec = edge_grid[row][col];

            // Luminance (0..1)
            float lum = gray.at<uint8_t>(row, col) / 255.f;
            if (cfg_.invert) lum = 1.f - lum;
            cell.luminance = lum;
            cell.edge = ec;

            // Colour from resized frame
            auto& px = small.at<cv::Vec3b>(row, col);
            cell.b = px[0]; cell.g = px[1]; cell.r = px[2];

            // Character
            cell.ch = matcher.match(lum, ec);
        }
    }

    return frame;
}

// ─── Rendering ────────────────────────────────────────────────────────────────

std::string AsciiConverter::render_ansi(const AsciiFrame& frame) const {
    std::string out;
    out.reserve(frame.size() * (frame.empty() ? 0 : frame[0].size()) * 20);

    const char* bold_on  = cfg_.bold ? "\033[1m" : "";
    const char* bold_off = cfg_.bold ? "\033[22m" : "";
    (void)bold_off;

    if (cfg_.bold) out += bold_on;

    uint8_t last_r = 255, last_g = 255, last_b = 255;
    bool    first  = true;

    for (const auto& row : frame) {
        for (const auto& cell : row) {
            // Only emit colour code when colour changes
            if (cfg_.color_output) {
                if (first || cell.r != last_r || cell.g != last_g || cell.b != last_b) {
                    char buf[32];
                    snprintf(buf, sizeof(buf), "\033[38;2;%u;%u;%um",
                             (unsigned)cell.r, (unsigned)cell.g, (unsigned)cell.b);
                    out += buf;
                    last_r = cell.r; last_g = cell.g; last_b = cell.b;
                    first = false;
                }
            }
            out += cell.ch;
        }
        out += '\n';
    }

    if (cfg_.color_output) out += "\033[0m";  // reset
    return out;
}

std::string AsciiConverter::render_plain(const AsciiFrame& frame) const {
    std::string out;
    out.reserve(frame.size() * (frame.empty() ? 0 : frame[0].size() + 1));
    for (const auto& row : frame) {
        for (const auto& cell : row) out += cell.ch;
        out += '\n';
    }
    return out;
}

cv::Mat AsciiConverter::render_image(const AsciiFrame& frame,
                                      int char_w, int char_h) const {
    if (frame.empty() || frame[0].empty()) return {};

    const int rows = static_cast<int>(frame.size());
    const int cols = static_cast<int>(frame[0].size());
    const int img_w = cols * char_w;
    const int img_h = rows * char_h;

    cv::Mat img(img_h, img_w, CV_8UC3, cv::Scalar(0, 0, 0));

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            const AsciiCell& cell = frame[r][c];
            std::string s(1, cell.ch);
            cv::Scalar color(cell.b, cell.g, cell.r);
            int x = c * char_w;
            int y = r * char_h + char_h - 2;  // baseline
            cv::putText(img, s,
                        cv::Point(x, y),
                        cv::FONT_HERSHEY_PLAIN,
                        0.75,
                        color,
                        1,
                        cv::LINE_AA);
        }
    }
    return img;
}

} // namespace ascii
