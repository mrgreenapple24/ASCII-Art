#pragma once

#include "ascii_converter.hpp"
#include <vector>

namespace ascii {

// Selects the best ASCII character for a cell given luminance + edge data.
// Implements a two-phase lookup:
//   1. Narrow candidates by luminance bucket.
//   2. Among candidates, score by directional edge alignment and pick best.
class CharMatcher {
public:
    CharMatcher(const std::vector<CharDescriptor>& table,
                float lum_weight, float edge_weight);

    char match(float luminance, const EdgeCell& edge) const;

private:
    const std::vector<CharDescriptor>& table_;
    float lum_w_;
    float edge_w_;

    // Map angle (0-180°) to one of 8 direction bins
    static int angle_to_bin(float angle_deg);
};

} // namespace ascii
