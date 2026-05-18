#pragma once

#include "ascii_converter.hpp"
#include <opencv2/core.hpp>
#include <string>

namespace ascii {

// Static image processing pipeline
class ImageProcessor {
public:
    explicit ImageProcessor(Config cfg);

    // Load image from path and convert to AsciiFrame
    AsciiFrame process_file(const std::string& path) const;

    // Convert in-memory cv::Mat (BGR)
    AsciiFrame process_frame(const cv::Mat& bgr) const;

    // Save rendered ASCII art as PNG/JPG
    void save_image(const AsciiFrame& frame,
                    const std::string& out_path,
                    int char_w = 7,
                    int char_h = 14) const;

    // Save plain text output
    void save_text(const AsciiFrame& frame,
                   const std::string& out_path) const;

    const AsciiConverter& converter() const { return converter_; }

private:
    Config cfg_;
    AsciiConverter converter_;
};

} // namespace ascii
