#include "char_matcher.hpp"
#include <cmath>
#include <algorithm>
#include <limits>

namespace ascii {

CharMatcher::CharMatcher(const std::vector<CharDescriptor>& table,
                         float lum_weight, float edge_weight)
    : table_(table), lum_w_(lum_weight), edge_w_(edge_weight) {}

int CharMatcher::angle_to_bin(float angle_deg) {
    // 8 bins covering 0..180° with 22.5° each
    // Bin centres: 0, 22.5, 45, 67.5, 90, 112.5, 135, 157.5
    int bin = static_cast<int>((angle_deg + 11.25f) / 22.5f) % 8;
    return std::clamp(bin, 0, 7);
}

char CharMatcher::match(float luminance, const EdgeCell& edge) const {
    if (table_.empty()) return luminance > 0.5f ? '#' : ' ';

    // Clamp inputs
    luminance = std::clamp(luminance, 0.f, 1.f);

    // ── Fast path: no strong edge → pick purely by luminance density ─────────
    if (!edge.is_edge || edge.magnitude < 0.15f) {
        // Binary search on density (table sorted by density ascending)
        // We want the char whose density is closest to luminance
        float best_dist = std::numeric_limits<float>::max();
        const CharDescriptor* best = nullptr;
        for (const auto& cd : table_) {
            float d = std::abs(cd.density - luminance);
            if (d < best_dist) { best_dist = d; best = &cd; }
        }
        return best ? best->ch : ' ';
    }

    // ── Edge path: score = lum_w * (1 - |density - lum|) + edge_w * dir_score
    int bin = angle_to_bin(edge.angle);

    float best_score = -1.f;
    const CharDescriptor* best = nullptr;

    for (const auto& cd : table_) {
        float lum_score = 1.f - std::abs(cd.density - luminance);
        float dir_score = cd.dir_scores[bin];

        // Edge-presence bonus: chars with higher dir_score rewarded more
        // when the cell has a strong edge, less so for weak edges.
        float edge_strength = std::clamp(edge.magnitude, 0.f, 1.f);
        float score = lum_w_ * lum_score
                    + edge_w_ * edge_strength * dir_score
                    + edge_w_ * (1.f - edge_strength) * lum_score;

        if (score > best_score) {
            best_score = score;
            best = &cd;
        }
    }

    return best ? best->ch : ' ';
}

} // namespace ascii
