#include "ascii_converter.hpp"
#include "video_capture.hpp"
#include "image_processor.hpp"
#include "renderer.hpp"
#include "cli_args.hpp"

#include <opencv2/highgui.hpp>
#include <opencv2/imgcodecs.hpp>

#include <iostream>
#include <csignal>
#include <atomic>
#include <chrono>
#include <thread>
#include <string>
#include <algorithm>
#include <filesystem>

using namespace ascii;
namespace fs = std::filesystem;

// ─── Signal handling ──────────────────────────────────────────────────────────
static std::atomic<bool> g_running{true};
static void on_signal(int) { g_running = false; }

// ─── Helpers ──────────────────────────────────────────────────────────────────
static bool ends_with(const std::string& s, const std::string& suf) {
    return s.size() >= suf.size() &&
           s.compare(s.size() - suf.size(), suf.size(), suf) == 0;
}

// ─── Image mode ──────────────────────────────────────────────────────────────
static int run_image_mode(AppConfig& app) {
    std::cout << "Loading image: " << app.ascii.input_file << "\n";

    ImageProcessor proc(app.ascii);

    AsciiFrame frame;
    try {
        frame = proc.process_file(app.ascii.input_file);
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }

    // ── Terminal output ───────────────────────────────────────────────────────
    AsciiConverter conv(app.ascii);
    if (app.ascii.color_output) {
        std::cout << conv.render_ansi(frame);
    } else {
        std::cout << conv.render_plain(frame);
    }

    // ── Save output ───────────────────────────────────────────────────────────
    if (!app.ascii.output_file.empty()) {
        const std::string& out = app.ascii.output_file;
        try {
            if (ends_with(out, ".txt")) {
                proc.save_text(frame, out);
                std::cout << "Text saved to: " << out << "\n";
            } else {
                // Render to image
                proc.save_image(frame, out, 8, 16);
                std::cout << "Image saved to: " << out << "\n";
            }
        } catch (const std::exception& ex) {
            std::cerr << "Save error: " << ex.what() << "\n";
            return 1;
        }
    }

    // ── Preview window ────────────────────────────────────────────────────────
    if (app.show_window) {
        cv::Mat preview = conv.render_image(frame, 8, 16);
        if (!preview.empty()) {
            cv::namedWindow("ASCII Preview", cv::WINDOW_NORMAL);
            cv::imshow("ASCII Preview", preview);
            std::cout << "Press any key in the preview window to close.\n";
            cv::waitKey(0);
        }
    }

    return 0;
}

// ─── Live / Video mode ────────────────────────────────────────────────────────
static int run_video_mode(AppConfig& app) {
    // Open source
    std::unique_ptr<VideoCaptureSource> src;
    bool is_camera = (app.mode == Mode::LIVE_CAMERA);

    try {
        if (is_camera) {
            src = std::make_unique<VideoCaptureSource>(app.ascii.camera_index);
        } else {
            src = std::make_unique<VideoCaptureSource>(app.ascii.input_file);
        }
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }

    if (!src->is_open()) {
        std::cerr << "Failed to open "
                  << (is_camera ? "camera" : app.ascii.input_file) << "\n";
        return 1;
    }

    AsciiConverter conv(app.ascii);
    Renderer rend(app.ascii);

    Renderer::hide_cursor();
    Renderer::clear();

    const int target_ms = app.ascii.fps_cap > 0
                        ? 1000 / app.ascii.fps_cap
                        : 33;

    auto t_last = std::chrono::steady_clock::now();
    double fps = 0.0;
    int frame_count = 0;
    auto t_fps = t_last;

    int  save_counter = 0;
    bool edge_boost = false;
    int  charset_idx = 0;
    const std::vector<Config::CharSet> charsets = {
        Config::CharSet::STANDARD,
        Config::CharSet::DENSE,
        Config::CharSet::MINIMAL,
        Config::CharSet::BLOCKS
    };

    std::string win_name = "ASCII Live";
    if (app.show_window) {
        cv::namedWindow(win_name, cv::WINDOW_NORMAL);
    }

    cv::Mat raw_frame;
    while (g_running) {
        auto t_start = std::chrono::steady_clock::now();

        // ── Grab frame ───────────────────────────────────────────────────────
        if (!src->next_frame(raw_frame)) {
            if (!is_camera) {
                // End of video file – loop or exit
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }

        // ── Convert ──────────────────────────────────────────────────────────
        Config cur_cfg = app.ascii;
        if (edge_boost) {
            cur_cfg.edge_weight      = std::min(1.0f, cur_cfg.edge_weight + 0.3f);
            cur_cfg.luminance_weight = 1.0f - cur_cfg.edge_weight;
        }

        AsciiConverter cur_conv(cur_cfg);
        AsciiFrame ascii_frame = cur_conv.convert(raw_frame);

        // ── Render terminal ───────────────────────────────────────────────────
        rend.render_terminal(ascii_frame, fps);

        // ── Optional window ───────────────────────────────────────────────────
        if (app.show_window) {
            cv::Mat preview = cur_conv.render_image(ascii_frame, 7, 14);
            if (!preview.empty()) {
                cv::imshow(win_name, preview);
            }
        }

        // ── FPS calculation ──────────────────────────────────────────────────
        ++frame_count;
        auto now = std::chrono::steady_clock::now();
        double elapsed_s = std::chrono::duration<double>(now - t_fps).count();
        if (elapsed_s >= 0.5) {
            fps = frame_count / elapsed_s;
            frame_count = 0;
            t_fps = now;
        }

        // ── Keyboard input ────────────────────────────────────────────────────
        int key = cv::waitKey(1) & 0xFF;
        if (key == 'q' || key == 27) {
            g_running = false;
        } else if (key == '+' || key == '=') {
            app.ascii.cols = std::min(300, app.ascii.cols + 5);
            app.ascii.rows = 0;
        } else if (key == '-') {
            app.ascii.cols = std::max(20, app.ascii.cols - 5);
            app.ascii.rows = 0;
        } else if (key == 'e') {
            edge_boost = !edge_boost;
        } else if (key == 'i') {
            app.ascii.invert = !app.ascii.invert;
        } else if (key == 'c') {
            charset_idx = (charset_idx + 1) % static_cast<int>(charsets.size());
            app.ascii.charset = charsets[charset_idx];
        } else if (key == 's') {
            std::string fname = "ascii_capture_" + std::to_string(save_counter++) + ".png";
            cv::Mat img = cur_conv.render_image(ascii_frame, 7, 14);
            if (!img.empty()) {
                cv::imwrite(fname, img);
                // Brief status message at bottom
                std::cout << "\033[s\033[999;0H\033[32m Saved: " << fname << " \033[0m\033[u";
                std::cout.flush();
            }
        }

        // ── FPS cap ───────────────────────────────────────────────────────────
        auto t_end = std::chrono::steady_clock::now();
        int elapsed_ms = static_cast<int>(
            std::chrono::duration_cast<std::chrono::milliseconds>(t_end - t_start).count());
        int wait_ms = target_ms - elapsed_ms;
        if (wait_ms > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(wait_ms));
        }
    }

    src->stop();
    Renderer::show_cursor();
    Renderer::clear();

    if (app.show_window) {
        cv::destroyAllWindows();
    }

    return 0;
}

// ─── main ─────────────────────────────────────────────────────────────────────
int main(int argc, char** argv) {
    std::signal(SIGINT,  on_signal);
    std::signal(SIGTERM, on_signal);

    AppConfig app = parse_args(argc, argv);

    if (app.help) {
        print_usage(argv[0]);
        return 0;
    }

    if (app.ascii.cols <= 0) app.ascii.cols = 120;

    switch (app.mode) {
        case Mode::IMAGE_FILE:
            return run_image_mode(app);

        case Mode::VIDEO_FILE:
            return run_video_mode(app);

        case Mode::LIVE_CAMERA:
        default:
            return run_video_mode(app);
    }
}
