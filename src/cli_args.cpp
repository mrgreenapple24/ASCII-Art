#include "cli_args.hpp"
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace ascii {

void print_usage(const char* prog) {
    std::cout <<
R"(
╔══════════════════════════════════════════════════════════════════╗
║            ASCII ART ENGINE  –  Edge-Aware Shader               ║
╚══════════════════════════════════════════════════════════════════╝

Usage:
  )" << prog << R"( [options]

Modes:
  (no -i/-v)          Live camera capture (default)
  -i <file>           Convert a single image file
  -v <file>           Play / convert a video file

Output:
  -o <file>           Save output (PNG/JPG for images, TXT for text)
  -t                  Save text (.txt) instead of rendered image
  -w                  Also show an OpenCV preview window

Dimensions:
  -c <cols>           Width in characters (default: 120)
  -r <rows>           Height in characters (0 = auto, default: 0)

Rendering:
  --lw <float>        Luminance weight  0..1  (default: 0.55)
  --ew <float>        Edge weight       0..1  (default: 0.45)
  --el <float>        Edge low threshold  px  (default: 30)
  --eh <float>        Edge high threshold px  (default: 90)
  --invert            Invert luminance mapping
  --no-color          Disable ANSI colour output
  --bold              ANSI bold text

Character sets:
  --charset standard  Default rich set (default)
  --charset dense     Denser character set
  --charset minimal   Minimal " .:-=+*#%@"
  --charset blocks    Unicode block chars
  --chars "..."       Custom character string (sorted dark→light)

Camera:
  --cam <index>       Camera index (default: 0)
  --fps <n>           FPS cap for live mode (default: 30)

Debug:
  --edge-debug        Show edge magnitude instead of colour

Examples:
  )" << prog << R"( -i photo.jpg -o output.png -c 160
  )" << prog << R"( -v clip.mp4 --charset dense --invert
  )" << prog << R"( --cam 1 -c 80 --no-color
  )" << prog << R"( -i portrait.jpg -t -o art.txt

Keys during live/video playback:
  q / ESC             Quit
  +/-                 Increase/decrease columns
  e                   Toggle edge weight boost
  i                   Toggle invert
  c                   Cycle character sets
  s                   Save current frame as PNG

)";
}

static bool str_eq(const char* a, const char* b) {
    return std::strcmp(a, b) == 0;
}

AppConfig parse_args(int argc, char** argv) {
    AppConfig app;

    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];

        auto next = [&]() -> const char* {
            if (i + 1 >= argc) {
                std::cerr << "Error: " << arg << " requires an argument\n";
                std::exit(1);
            }
            return argv[++i];
        };

        if (str_eq(arg, "-h") || str_eq(arg, "--help")) {
            app.help = true;
            return app;
        }
        else if (str_eq(arg, "-i")) {
            app.ascii.input_file = next();
            app.mode = Mode::IMAGE_FILE;
        }
        else if (str_eq(arg, "-v")) {
            app.ascii.input_file = next();
            app.mode = Mode::VIDEO_FILE;
        }
        else if (str_eq(arg, "-o")) {
            app.ascii.output_file = next();
        }
        else if (str_eq(arg, "-t")) {
            // save text – signalled by output file with .txt extension
            // handled in main
            app.save_video = false;  // re-use flag
        }
        else if (str_eq(arg, "-w")) {
            app.show_window = true;
        }
        else if (str_eq(arg, "-c")) {
            app.ascii.cols = std::atoi(next());
        }
        else if (str_eq(arg, "-r")) {
            app.ascii.rows = std::atoi(next());
        }
        else if (str_eq(arg, "--lw")) {
            app.ascii.luminance_weight = std::atof(next());
        }
        else if (str_eq(arg, "--ew")) {
            app.ascii.edge_weight = std::atof(next());
        }
        else if (str_eq(arg, "--el")) {
            app.ascii.edge_low_thresh = std::atof(next());
        }
        else if (str_eq(arg, "--eh")) {
            app.ascii.edge_high_thresh = std::atof(next());
        }
        else if (str_eq(arg, "--invert")) {
            app.ascii.invert = true;
        }
        else if (str_eq(arg, "--no-color")) {
            app.ascii.color_output = false;
        }
        else if (str_eq(arg, "--bold")) {
            app.ascii.bold = true;
        }
        else if (str_eq(arg, "--charset")) {
            const char* cs = next();
            if      (str_eq(cs, "dense"))   app.ascii.charset = Config::CharSet::DENSE;
            else if (str_eq(cs, "minimal")) app.ascii.charset = Config::CharSet::MINIMAL;
            else if (str_eq(cs, "blocks"))  app.ascii.charset = Config::CharSet::BLOCKS;
            else if (str_eq(cs, "standard")) app.ascii.charset = Config::CharSet::STANDARD;
            else {
                std::cerr << "Unknown charset: " << cs << "\n";
                std::exit(1);
            }
        }
        else if (str_eq(arg, "--chars")) {
            app.ascii.custom_chars = next();
            app.ascii.charset = Config::CharSet::CUSTOM;
        }
        else if (str_eq(arg, "--cam")) {
            app.ascii.camera_index = std::atoi(next());
        }
        else if (str_eq(arg, "--fps")) {
            app.ascii.fps_cap = std::atoi(next());
        }
        else if (str_eq(arg, "--edge-debug")) {
            app.ascii.show_edge_debug = true;
        }
        else {
            std::cerr << "Unknown argument: " << arg << "\n";
            print_usage(argv[0]);
            std::exit(1);
        }
    }

    return app;
}

} // namespace ascii
