#include "edge_detector.hpp"
#include <opencv2/imgproc.hpp>
#include <cmath>
#include <algorithm>

namespace ascii {

EdgeDetector::EdgeDetector(Params p) : params_(p) {
    // Ensure blur kernel is odd and >= 3
    if (params_.blur_ksize < 3) params_.blur_ksize = 3;
    if (params_.blur_ksize % 2 == 0) params_.blur_ksize++;
}

void EdgeDetector::compute_gradients(const cv::Mat& gray,
                                     cv::Mat& out_magnitude,
                                     cv::Mat& out_angle) const {
    CV_Assert(gray.type() == CV_8UC1);

    // ── Gaussian blur to reduce noise ────────────────────────────────────────
    cv::Mat blurred;
    cv::GaussianBlur(gray, blurred,
                     cv::Size(params_.blur_ksize, params_.blur_ksize),
                     params_.blur_sigma);

    // ── Scharr (better than Sobel 3×3 for accuracy) ──────────────────────────
    cv::Mat gx, gy;
    cv::Scharr(blurred, gx, CV_32F, 1, 0);
    cv::Scharr(blurred, gy, CV_32F, 0, 1);

    // ── Magnitude ────────────────────────────────────────────────────────────
    cv::magnitude(gx, gy, out_magnitude);   // CV_32F, range 0..~1500

    // ── Angle in degrees, 0..180 (treat 0 == 180, signed doesn't matter) ─────
    // cv::phase returns 0..360 by default
    cv::Mat angle_full;
    cv::phase(gx, gy, angle_full, true);  // true = degrees

    // Fold 180..360 back onto 0..180
    out_angle = cv::Mat(angle_full.size(), CV_32F);
    for (int y = 0; y < angle_full.rows; ++y) {
        const float* src = angle_full.ptr<float>(y);
        float*       dst = out_angle.ptr<float>(y);
        for (int x = 0; x < angle_full.cols; ++x) {
            float a = src[x];
            if (a >= 180.f) a -= 180.f;
            dst[x] = a;
        }
    }
}

std::vector<std::vector<EdgeCell>>
EdgeDetector::build_edge_grid(const cv::Mat& gradient_mag,
                              const cv::Mat& gradient_angle,
                              int cols, int rows) const {
    CV_Assert(gradient_mag.size() == gradient_angle.size());

    const int frame_w = gradient_mag.cols;
    const int frame_h = gradient_mag.rows;

    // Find global max for normalisation
    double max_mag = 0;
    cv::minMaxLoc(gradient_mag, nullptr, &max_mag);
    if (max_mag < 1e-6) max_mag = 1.0;

    const float cell_w = static_cast<float>(frame_w) / cols;
    const float cell_h = static_cast<float>(frame_h) / rows;

    std::vector<std::vector<EdgeCell>> grid(rows, std::vector<EdgeCell>(cols));

    for (int row = 0; row < rows; ++row) {
        int y0 = static_cast<int>(row * cell_h);
        int y1 = std::min(static_cast<int>((row + 1) * cell_h), frame_h);

        for (int col = 0; col < cols; ++col) {
            int x0 = static_cast<int>(col * cell_w);
            int x1 = std::min(static_cast<int>((col + 1) * cell_w), frame_w);

            // Accumulate weighted angle (circular mean) over the cell
            float sum_sin = 0.f, sum_cos = 0.f;
            float max_cell_mag = 0.f;

            for (int y = y0; y < y1; ++y) {
                const float* mag_row   = gradient_mag.ptr<float>(y);
                const float* ang_row   = gradient_angle.ptr<float>(y);
                for (int x = x0; x < x1; ++x) {
                    float m = mag_row[x];
                    float a_rad = ang_row[x] * static_cast<float>(M_PI) / 180.f;
                    // Weight angle contribution by magnitude
                    sum_sin += m * std::sin(2.f * a_rad);
                    sum_cos += m * std::cos(2.f * a_rad);
                    if (m > max_cell_mag) max_cell_mag = m;
                }
            }

            EdgeCell& ec = grid[row][col];
            ec.magnitude = std::min(1.f, max_cell_mag / static_cast<float>(max_mag));
            ec.is_edge   = (max_cell_mag >= params_.low_thresh);

            // Circular mean angle (use atan2 of summed sin/cos)
            float mean_angle = std::atan2(sum_sin, sum_cos) * 90.f /
                               static_cast<float>(M_PI);  // 0..180
            if (mean_angle < 0.f) mean_angle += 180.f;
            ec.angle = mean_angle;
        }
    }

    return grid;
}

} // namespace ascii
