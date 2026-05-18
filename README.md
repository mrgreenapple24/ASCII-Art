# ASCII Art Engine

**Edge-aware ASCII shader in C++ — real-time webcam & static image conversion**

Unlike standard ASCII shaders that map brightness to character density alone, this engine runs a **Scharr gradient operator** over the full-resolution input, then uses each cell's edge magnitude and dominant orientation angle to pick characters whose visual strokes *align with the edge direction*. Diagonal lines in the image produce `/` `\` `y` `v` characters; verticals produce `|` `l` `I`; horizontals produce `-` `=` `_`; and complex curves blend from the best-scoring candidates.

---

## Features

| Feature | Details |
|---------|---------|
| **Edge-aware matching** | Scharr gradients → 8-bin circular mean angle → directional character scoring |
| **Colour output** | 24-bit ANSI true-colour codes, one per cell, colour-change-diffed |
| **Live camera** | OpenCV VideoCapture, configurable FPS cap, interactive hotkeys |
| **Video files** | MP4, AVI, MKV, MOV — any format OpenCV can open |
| **Static images** | PNG, JPG, BMP, WebP, TIFF |
| **Multiple outputs** | Terminal (ANSI), plain `.txt`, rendered `.png`/`.jpg` |
| **Character sets** | `standard` / `dense` / `minimal` / `blocks` / custom string |
| **Tunable weights** | Separate luminance vs. edge influence sliders |

---

## Building

### Prerequisites

| Dependency | Version | Notes |
|-----------|---------|-------|
| CMake | ≥ 3.16 | |
| GCC / Clang | C++17 | GCC 13+ recommended |
| OpenCV | ≥ 4.x | `libopencv-dev` on Debian/Ubuntu |

```bash
# Ubuntu / Debian
sudo apt-get install cmake libopencv-dev
```

### Compile

```bash
git clone <repo>
cd ascii_art_engine

mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
# Binary: build/ascii_art_engine
```

---

## Usage

### Image file
```bash
# Print coloured ASCII to terminal
./ascii_art_engine -i photo.jpg -c 120

# Save rendered PNG (ASCII drawn on black canvas)
./ascii_art_engine -i photo.jpg -o ascii.png -c 160

# Save plain text file
./ascii_art_engine -i photo.jpg -o ascii.txt -c 100 --no-color

# Dense charset, inverted, wider columns
./ascii_art_engine -i portrait.jpg --charset dense --invert -c 200
```

### Live camera
```bash
# Default camera (index 0)
./ascii_art_engine

# Second camera, 80 columns, bold
./ascii_art_engine --cam 1 -c 80 --bold

# Edge-heavy, no colour
./ascii_art_engine --ew 0.8 --lw 0.2 --no-color
```

### Video file
```bash
./ascii_art_engine -v clip.mp4 -c 120
./ascii_art_engine -v clip.mp4 --charset blocks --invert
```

---

## Options

```
Modes:
  -i <file>           Convert a single image file
  -v <file>           Play a video file
  (default)           Live camera

Output:
  -o <file>           PNG/JPG for rendered image, .txt for plain text
  -w                  Also open an OpenCV preview window

Dimensions:
  -c <cols>           Width in characters  (default: 120)
  -r <rows>           Height in characters (default: auto, corrects aspect ratio)

Rendering weights:
  --lw <0..1>         Luminance weight  (default: 0.55)
  --ew <0..1>         Edge weight       (default: 0.45)

Edge detection:
  --el <px>           Low  threshold (default: 30)
  --eh <px>           High threshold (default: 90)

Style:
  --invert            Invert luminance mapping (light background)
  --no-color          Plain text, no ANSI colour codes
  --bold              ANSI bold attribute
  --charset <name>    standard | dense | minimal | blocks
  --chars "..."       Custom character string (darkest to lightest)

Camera:
  --cam <index>       Camera index (default: 0)
  --fps <n>           FPS cap (default: 30)
```

---

## Live Hotkeys

| Key | Action |
|-----|--------|
| `q` / `Esc` | Quit |
| `+` / `-` | Increase / decrease column count |
| `e` | Toggle edge-weight boost |
| `i` | Toggle luminance invert |
| `c` | Cycle character sets |
| `s` | Save current frame as `ascii_capture_N.png` |

---

## How the Edge-Aware Shader Works

```
BGR frame
   │
   ├─► resize to cols×rows ──────────────────► luminance map (0..1 per cell)
   │
   └─► full-res grayscale
            │
            ▼
       GaussianBlur (σ configurable)
            │
            ▼
       Scharr Gx, Gy                    ← more accurate than Sobel 3×3
            │
            ▼
       magnitude = √(Gx²+Gy²)
       angle     = atan2(Gy,Gx) folded to 0..180°
            │
            ▼
       downsample to cols×rows grid
       (max magnitude + circular-mean angle per cell)
            │
            ▼
   per cell: is_edge? angle_bin (one of 8)
            │
            ▼
   CharMatcher
     ┌───────────────────────────────────┐
     │  score = lum_w × |density−lum|    │
     │        + edge_w × edge_strength   │
     │              × dir_score[bin]     │
     └───────────────────────────────────┘
            │
            ▼
        best matching character
```

Each character in the table carries a pre-computed 8-element `dir_scores` array encoding how strongly that character's visual stroke aligns with each of the 8 direction bins (0° horizontal, 22.5°, 45°, … 157.5°). This is what makes diagonals look like diagonals and verticals look like verticals.

---

## Project Structure

```
ascii_art_engine/
├── CMakeLists.txt
├── README.md
├── include/
│   ├── ascii_converter.hpp   Core types, Config, AsciiConverter
│   ├── edge_detector.hpp     Scharr gradient + grid builder
│   ├── char_matcher.hpp      Luminance + directional scoring
│   ├── video_capture.hpp     Camera / video file wrapper
│   ├── image_processor.hpp   Static image pipeline
│   ├── renderer.hpp          ANSI terminal renderer
│   └── cli_args.hpp          CLI argument parser
└── src/
    ├── main.cpp              Entry point + mode dispatch
    ├── ascii_converter.cpp   Char table, convert(), render_*()
    ├── edge_detector.cpp     Scharr, gradient grid
    ├── char_matcher.cpp      Score function + bin lookup
    ├── video_capture.cpp     OpenCV VideoCapture wrapper
    ├── image_processor.cpp   imread, save PNG/TXT
    ├── renderer.cpp          ANSI buffer, cursor control
    └── cli_args.cpp          Argument parsing + help text
```
