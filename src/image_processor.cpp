#include "image_processor.hpp"
#include <opencv2/imgcodecs.hpp>
#include <fstream>
#include <stdexcept>

namespace ascii {

ImageProcessor::ImageProcessor(Config cfg)
    : cfg_(cfg), converter_(cfg) {}

AsciiFrame ImageProcessor::process_file(const std::string& path) const {
    cv::Mat img = cv::imread(path, cv::IMREAD_COLOR);
    if (img.empty()) {
        throw std::runtime_error("Could not load image: " + path);
    }
    return process_frame(img);
}

AsciiFrame ImageProcessor::process_frame(const cv::Mat& bgr) const {
    return converter_.convert(bgr);
}

void ImageProcessor::save_image(const AsciiFrame& frame,
                                const std::string& out_path,
                                int char_w,
                                int char_h) const {
    cv::Mat img = converter_.render_image(frame, char_w, char_h);
    if (img.empty()) return;
    if (!cv::imwrite(out_path, img)) {
        throw std::runtime_error("Failed to write image: " + out_path);
    }
}

void ImageProcessor::save_text(const AsciiFrame& frame,
                               const std::string& out_path) const {
    std::ofstream f(out_path);
    if (!f) throw std::runtime_error("Cannot open for writing: " + out_path);
    f << converter_.render_plain(frame);
}

} // namespace ascii
