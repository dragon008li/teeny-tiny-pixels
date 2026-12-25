#include "image.h"
#include "math.hpp"
#include <limits>

namespace ttp {
namespace {
using RGB = std::array<uint8_t, 3>;
using Colors = std::vector<RGB>;

const auto channel_lut = [] {
    std::array<float, 256> lut{};
    for (int i = 0; i < 256; ++i) {
        const double s = i / 255.0;
        lut[i] = float(s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4));
    }
    return lut;
}();

Lab from_rgb(RGB rgb) {
    const double r = channel_lut[rgb[0]], g = channel_lut[rgb[1]], b = channel_lut[rgb[2]];
    const double l = std::cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
    const double m = std::cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
    const double s = std::cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    return {float(0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s),
            float(1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s),
            float(0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s)};
}

uint8_t channel(double value) {
    value = std::clamp(value, 0.0, 1.0);
    double srgb = value <= 0.0031308 ? value * 12.92 : 1.055 * std::pow(value, 1 / 2.4) - 0.055;
    return uint8_t(std::lround(srgb * 255));
}

RGB to_rgb(Lab v) {
    const auto cube = [](double x) { return x * x * x; };
    const double l = cube(v.l + 0.3963377774 * v.a + 0.2158037573 * v.b);
    const double m = cube(v.l - 0.1055613458 * v.a - 0.0638541728 * v.b);
    const double s = cube(v.l - 0.0894841775 * v.a - 1.2914855480 * v.b);
    return {channel(4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s),
            channel(-1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s),
            channel(-0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s)};
}

void unique_colors(Colors &colors) {
    std::sort(colors.begin(), colors.end());
    colors.erase(std::unique(colors.begin(), colors.end()), colors.end());
}

Grid to_lab(const Colors &colors) {
    Grid lab;
    lab.reserve(colors.size());
    for (auto color : colors)
        lab.push_back(from_rgb(color));
    return lab;
}

struct Centroid {
    double l = 0, a = 0, b = 0;
    int n = 0;
    void add(Lab v) {
        l += v.l;
        a += v.a;
        b += v.b;
        ++n;
    }
    Lab mean() const { return {float(l / n), float(a / n), float(b / n)}; }
};

Colors adaptive(const Grid &target, const std::vector<uint8_t> &visible, int limit) {
    const bool automatic = limit == TTP_AUTO_COLORS;
    Colors choices;
    Centroid average;
    for (size_t i = 0; i < target.size(); ++i) {
        if (!visible[i])
            continue;
        choices.push_back(to_rgb(target[i]));
        average.add(target[i]);
    }
    std::vector<int> frequency;
    double tolerance = 0;
    if (automatic) {
        const double side = std::sqrt(double(average.n));
        limit = std::clamp(int(std::lround(1.25 * side)), 8, 64);
        tolerance = std::min(0.055, 0.027 + 0.30 / side);
        std::sort(choices.begin(), choices.end());
        for (RGB value : choices) {
            if (frequency.empty() || choices[frequency.size() - 1] != value) {
                choices[frequency.size()] = value;
                frequency.push_back(1);
            } else {
                ++frequency.back();
            }
        }
        choices.resize(frequency.size());
    } else {
        unique_colors(choices);
    }
    if (int(choices.size()) <= (automatic ? 4 : limit))
        return choices;
    if (limit == 1)
        return {to_rgb(average.mean())};
    const auto candidates = to_lab(choices);
    Plane distance(choices.size(), std::numeric_limits<float>::max());
    Grid centers;
    Lab pivot = average.mean();
    const int max_centers = std::min(limit, int(candidates.size()));
    for (int i = 0; i < max_centers; ++i) {
        int next = 0;
        double remaining = 0;
        for (size_t j = 0; j < candidates.size(); ++j) {
            const float d = squared(candidates[j] - pivot);
            distance[j] = i == 1 ? d : std::min(d, distance[j]);
            if (automatic)
                remaining += double(distance[j]) * frequency[j];
            if (distance[j] > distance[next])
                next = int(j);
        }
        if (automatic && i >= 2 && remaining <= tolerance * tolerance * average.n &&
            distance[next] <= 0.10f * 0.10f)
            break;
        pivot = candidates[next];
        centers.push_back(pivot);
    }
    if (centers.size() == choices.size())
        return choices;
    for (int pass = 0; pass < 5; ++pass) {
        std::vector<Centroid> groups(centers.size());
        for (size_t i = 0; i < target.size(); ++i) {
            if (!visible[i])
                continue;
            float best = std::numeric_limits<float>::max();
            size_t closest = 0;
            for (size_t k = 0; k < centers.size(); ++k) {
                const float d = squared(target[i] - centers[k]);
                if (d < best) {
                    best = d;
                    closest = k;
                }
            }
            groups[closest].add(target[i]);
        }
        centers.clear();
        for (const auto &group : groups)
            if (group.n)
                centers.push_back(group.mean());
    }
    Colors result;
    for (Lab center : centers)
        result.push_back(to_rgb(center));
    unique_colors(result);
    return result;
}

int sample_edge(int position, int input, int output) {
    return int((int64_t(position) * input + output / 2) / output);
}

bool read_image(const uint8_t *rgba, int width, int height, int w, int h, Grid &lab,
                std::vector<uint8_t> &alpha) {
    bool uniform = true;
    int first = -1;
    for (int y = 0; y < h; ++y) {
        const int y0 = sample_edge(y, height, h), y1 = sample_edge(y + 1, height, h);
        for (int x = 0; x < w; ++x) {
            const int x0 = sample_edge(x, width, w), x1 = sample_edge(x + 1, width, w);
            const int i = y * w + x;
            uint64_t mass = 0, sum[3] = {};
            for (int sy = y0; sy < y1; ++sy) {
                for (int sx = x0; sx < x1; ++sx) {
                    const auto *p = rgba + 4 * (sy * width + sx);
                    mass += p[3];
                    for (int c = 0; c < 3; ++c)
                        sum[c] += p[c] * p[3];
                }
            }
            if (!mass)
                continue;
            const int count = (x1 - x0) * (y1 - y0);
            alpha[i] = uint8_t((mass + count / 2) / count);
            RGB color{};
            for (int c = 0; c < 3; ++c)
                color[c] = uint8_t((sum[c] + mass / 2) / mass);
            lab[i] = from_rgb(color);
            if (first == -1)
                first = i;
            if (uniform && squared(lab[i] - lab[first]) != 0)
                uniform = false;
        }
    }
    return uniform;
}

int encode_free(const Grid &target, const std::vector<uint8_t> &visible, uint8_t *out_rgb,
                int32_t *indices) {
    Colors unique, pixels(target.size());
    for (size_t i = 0; i < target.size(); ++i) {
        if (!visible[i])
            continue;
        pixels[i] = to_rgb(target[i]);
        unique.push_back(pixels[i]);
    }
    unique_colors(unique);
    for (size_t i = 0; i < unique.size(); ++i)
        std::copy_n(unique[i].data(), 3, out_rgb + i * 3);
    for (size_t i = 0; i < target.size(); ++i)
        if (visible[i])
            indices[i] = int(std::lower_bound(unique.begin(), unique.end(), pixels[i]) - unique.begin());
    return int(unique.size());
}
}
}

int ttp_pixelate_rgba(const uint8_t *rgba, int width, int height, int columns, int rows,
                      const uint8_t *palette_rgb, int palette_size, int limit, float detail, int lines,
                      uint8_t *out_rgb, int32_t *out_indices) {
    using namespace ttp;
    if (!rgba || !out_rgb || !out_indices || width <= 0 || height <= 0 ||
        int64_t(width) * height > INT32_MAX / 4 || !valid_grid(columns, rows) || palette_size < 0 ||
        palette_size > 1024 || (palette_size && !palette_rgb) || limit < TTP_AUTO_COLORS ||
        (palette_size && limit == TTP_AUTO_COLORS) ||
        (!palette_size && limit > 256) || !(detail >= 0 && detail <= 1))
        return -1;
    int w = std::min(width, std::max(768, columns * 12));
    int h = std::min(height, std::max(768, rows * 12));
    if (int64_t(w) * h > 16777216)
        return -1;
    const int count = columns * rows;
    Grid target(count);
    std::vector<uint8_t> visible(count);
    std::fill(out_indices, out_indices + count, -1);
    {
        Grid lab(w * h);
        std::vector<uint8_t> alpha(w * h);
        bool uniform = read_image(rgba, width, height, w, h, lab, alpha);
        if (uniform || (w <= columns && h <= rows))
            detail = 0;
        Plane peaks(count);
        if (!ttp_sample(lab.data(), alpha.data(), w, h, 0, 0, w, h, columns, rows, detail, 1, lines,
                        target.data(), visible.data(), peaks.data()))
            return -1;
    }
    if (std::none_of(visible.begin(), visible.end(), [](uint8_t v) { return v != 0; }))
        return 0;
    if (!palette_size && !limit)
        return encode_free(target, visible, out_rgb, out_indices);
    Colors choices;
    if (palette_size) {
        for (int i = 0; i < palette_size; ++i) {
            const auto *p = palette_rgb + 3 * i;
            choices.push_back({p[0], p[1], p[2]});
        }
    } else {
        choices = adaptive(target, visible, limit);
    }
    auto palette = to_lab(choices);
    if (!ttp_map(target.data(), visible.data(), columns, rows, palette.data(), int(palette.size()), nullptr,
                 limit > 0 ? limit : int(choices.size()), 1.0f, false, out_indices))
        return -1;
    std::vector<int> remap(choices.size(), -1);
    for (int i = 0; i < count; ++i)
        if (out_indices[i] >= 0)
            remap[out_indices[i]] = 0;
    int used = 0;
    for (size_t j = 0; j < choices.size(); ++j) {
        if (remap[j] < 0)
            continue;
        remap[j] = used;
        std::copy_n(choices[j].data(), 3, out_rgb + 3 * used++);
    }
    for (int i = 0; i < count; ++i)
        if (out_indices[i] >= 0)
            out_indices[i] = remap[out_indices[i]];
    return used;
}
