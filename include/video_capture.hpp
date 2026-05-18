#pragma once

#include "ascii_converter.hpp"
#include <opencv2/videoio.hpp>
#include <string>
#include <functional>
#include <atomic>

namespace ascii {

// Wraps OpenCV VideoCapture for both live camera and video file input.
class VideoCaptureSource {
public:
    struct Stats {
        double fps        = 0.0;
        int    frame_num  = 0;
        int    width      = 0;
        int    height     = 0;
    };

    // Opens camera by index
    explicit VideoCaptureSource(int camera_index = 0);

    // Opens a video file
    explicit VideoCaptureSource(const std::string& path);

    ~VideoCaptureSource();

    bool is_open() const;

    // Read next frame (BGR). Returns false on end-of-stream / error.
    bool next_frame(cv::Mat& out);

    Stats stats() const { return stats_; }

    // Set frame size hint (best-effort for cameras)
    void set_resolution(int w, int h);

    void stop() { running_ = false; }

private:
    cv::VideoCapture cap_;
    Stats stats_;
    std::atomic<bool> running_{true};

    void init_stats();
};

} // namespace ascii
