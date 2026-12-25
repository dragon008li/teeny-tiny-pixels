#pragma once
#include "field.hpp"

namespace ttp {
inline void protect_strokes(const Field &micro, int cols, int rows, Lab *target) {
    Plane strength(cols * rows);
    Grid selected(cols * rows);
    for (const bool vertical : {false, true}) {
        const int width = vertical ? micro.height : micro.width;
        const int height = vertical ? micro.width : micro.height;
        const int strips = width / 6;
        auto position = [&](int x, int y) { return vertical ? x * micro.width + y : y * micro.width + x; };
        for (const int polarity : {-1, 1}) {
            Plane signal(width * height), score(strips * height);
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    auto light = [&](int row) {
                        return float(polarity) * micro.light[position(x, bound(row, height))];
                    };
                    signal[y * width + x] = std::max(0.0f, light(y) - std::max(light(y - 3), light(y + 3)));
                }
            }
            for (int y = 0; y < height; ++y) {
                for (int strip = 0; strip < strips; ++strip) {
                    float smallest = 1, second = 1, total = 0;
                    for (int x = 6 * strip; x < 6 * strip + 6; ++x) {
                        float peak = 0;
                        for (int j = std::max(0, y - 2); j <= std::min(height - 1, y + 2); ++j)
                            peak = std::max(peak, signal[j * width + x]);
                        second = std::min(second, std::max(peak, smallest));
                        smallest = std::min(smallest, peak);
                        total += signal[y * width + x];
                    }
                    score[y * strips + strip] = std::sqrt(second * total / 6);
                }
            }
            for (int y = 0; y < height; ++y) {
                for (int strip = 0; strip < strips; ++strip) {
                    const int cell = vertical ? strip * cols + y / 6 : (y / 6) * cols + strip;
                    const float gain = score[y * strips + strip];
                    if (gain <= std::max(0.12f, strength[cell]))
                        continue;
                    bool maximum = true;
                    for (int j = std::max(0, y - 6); j <= std::min(height - 1, y + 6); ++j) {
                        float other = score[j * strips + strip];
                        if (other > gain || (j < y && other == gain)) {
                            maximum = false;
                            break;
                        }
                    }
                    if (!maximum)
                        continue;
                    Lab sum{};
                    float mass = 0;
                    for (int dy = -2; dy <= 2; ++dy) {
                        const int j = bound(y + dy, height);
                        for (int x = 6 * strip; x < 6 * strip + 6; ++x) {
                            const float v = signal[j * width + x];
                            const float weight = v * v * v * v;
                            sum = sum + micro.colors[position(x, j)] * weight;
                            mass += weight;
                        }
                    }
                    strength[cell] = gain;
                    selected[cell] = sum / mass;
                }
            }
        }
    }
    for (int i = 0; i < cols * rows; ++i)
        if (strength[i] > 0)
            target[i] = mix(target[i], selected[i], std::min(0.96f, (strength[i] - 0.12f) / 0.095f));
}
}
