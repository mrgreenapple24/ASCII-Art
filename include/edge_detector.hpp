#pragma once

#include "ascii_converter.hpp"
#include <opencv2/core.hpp>
#include <vector>

namespace ascii {

class EdgeDetector {
public:
    struct Params {
        float low_thresh;
        float high_thresh;
        float blur_sigma;
        int   blur_ksize;
        Params()
            : low_thresh(30.f), high_thresh(90.f),
              blur_sigma(1.f), blur_ksize(3) {}
    };

    explicit EdgeDetector(Params p = Params());

    void compute_gradients(const cv::Mat& gray,
                           cv::Mat& out_magnitude,
                           cv::Mat& out_angle) const;

    std::vector<std::vector<EdgeCell>>
    build_edge_grid(const cv::Mat& gradient_mag,
                    const cv::Mat& gradient_angle,
                    int cols, int rows) const;

private:
    Params params_;
};

} // namespace ascii
