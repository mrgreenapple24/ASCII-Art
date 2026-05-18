#include "video_capture.hpp"
#include <stdexcept>
#include <iostream>

namespace ascii {

VideoCaptureSource::VideoCaptureSource(int camera_index) {
    cap_.open(camera_index);
    if (!cap_.isOpened()) {
        std::cerr << "[warn] Could not open camera " << camera_index << "\n";
    }
    init_stats();
}

VideoCaptureSource::VideoCaptureSource(const std::string& path) {
    cap_.open(path);
    if (!cap_.isOpened()) {
        throw std::runtime_error("Could not open video file: " + path);
    }
    init_stats();
}

VideoCaptureSource::~VideoCaptureSource() {
    cap_.release();
}

void VideoCaptureSource::init_stats() {
    if (!cap_.isOpened()) return;
    stats_.fps    = cap_.get(cv::CAP_PROP_FPS);
    stats_.width  = static_cast<int>(cap_.get(cv::CAP_PROP_FRAME_WIDTH));
    stats_.height = static_cast<int>(cap_.get(cv::CAP_PROP_FRAME_HEIGHT));
    if (stats_.fps <= 0) stats_.fps = 30.0;
}

bool VideoCaptureSource::is_open() const {
    return cap_.isOpened();
}

bool VideoCaptureSource::next_frame(cv::Mat& out) {
    if (!running_ || !cap_.isOpened()) return false;
    bool ok = cap_.read(out);
    if (ok) ++stats_.frame_num;
    return ok && !out.empty();
}

void VideoCaptureSource::set_resolution(int w, int h) {
    cap_.set(cv::CAP_PROP_FRAME_WIDTH,  w);
    cap_.set(cv::CAP_PROP_FRAME_HEIGHT, h);
    init_stats();
}

} // namespace ascii
