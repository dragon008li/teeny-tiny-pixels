#include "raster.hpp"
#include <utility>

namespace ttp {
namespace {
const auto channel_lut = [] {
    std::array<float, 256> lut{};
    for (int i = 0; i < 256; ++i) {
        const double s = i / 255.0;
        lut[i] = float(s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4));
    }
    return lut;
}();

uint8_t channel(double value) {
    value = std::clamp(value, 0.0, 1.0);
    double srgb = value <= 0.0031308 ? value * 12.92 : 1.055 * std::pow(value, 1 / 2.4) - 0.055;
    return uint8_t(std::lround(srgb * 255));
}

struct Tap {
    int index;
    float weight;
};

using Filter = std::vector<std::vector<Tap>>;

Filter weights(int length, int size) {
    Filter result(size);
    for (int i = 0; i < size; ++i) {
        const int start = i * length, end = start + length;
        for (int j = start / size; j * size < end; ++j) {
            int span = std::min(end, (j + 1) * size) - std::max(start, j * size);
            result[i].push_back({j, float(span) / length});
        }
    }
    return result;
}
}

Lab from_rgb(RGB rgb) {
    const double r = channel_lut[rgb[0]], g = channel_lut[rgb[1]], b = channel_lut[rgb[2]];
    const double l = std::cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
    const double m = std::cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
    const double s = std::cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    return {float(0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s),
            float(1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s),
            float(0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s)};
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

Source make_source(Pixels pixels) {
    Source data{std::move(pixels), {}, {}};
    data.alpha.resize(data.pixels.size());
    data.values.resize(data.pixels.size());
    for (size_t i = 0; i < data.pixels.size(); ++i) {
        data.alpha[i] = data.pixels[i][3] / 255.f;
        data.values[i] = color(data.pixels[i]);
    }
    return data;
}

Plane reduce(const Plane &data, int width, int height, int cols, int rows) {
    if (width <= 0 || height <= 0 || cols <= 0 || rows <= 0 || data.size() != size_t(width) * height)
        return {};
    if (width == cols && height == rows)
        return data;
    if (width % cols == 0 && height % rows == 0) {
        const int dx = width / cols, dy = height / rows;
        const float scale = 1.f / (dx * dy);
        Plane result(cols * rows);
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < cols; ++x) {
                float total = 0, quartet = 0;
                int count = 0;
                for (int v = 0; v < dy; ++v) {
                    const float *p = data.data() + (y * dy + v) * width + x * dx;
                    for (int u = 0; u < dx; ++u) {
                        if (v * dx + u >= dx * dy - dx * dy % 4) {
                            total += p[u];
                            continue;
                        }
                        quartet += p[u];
                        if (++count == 4) {
                            total += quartet;
                            quartet = 0;
                            count = 0;
                        }
                    }
                }
                result[y * cols + x] = total * scale;
            }
        return result;
    }
    const auto horizontal = weights(width, cols);
    const auto vertical = weights(height, rows);
    Plane result(cols * rows);
    Plane line(cols);
    int last = -1;
    for (int y = 0; y < rows; ++y) {
        auto *dst = result.data() + cols * y;
        for (auto v : vertical[y]) {
            if (v.index != last) {
                const float *src = data.data() + v.index * width;
                for (int x = 0; x < cols; ++x) {
                    float value = 0;
                    for (auto u : horizontal[x])
                        value += src[u.index] * u.weight;
                    line[x] = value;
                }
                last = v.index;
            }
            for (int x = 0; x < cols; ++x)
                dst[x] += line[x] * v.weight;
        }
    }
    return result;
}

int components(const std::vector<uint8_t> &mask, int width, int height, std::vector<int> &labels) {
    labels.assign(mask.size(), 0);
    if (width <= 0 || height <= 0 || size_t(width) * height != mask.size())
        return 0;
    int count = 0;
    std::vector<int> queue;
    for (int k = 0; k < width * height; ++k) {
        if (!mask[k] || labels[k])
            continue;
        labels[k] = ++count;
        queue.clear();
        queue.push_back(k);
        for (size_t j = 0; j < queue.size(); ++j) {
            const int y = queue[j] / width, x = queue[j] % width;
            for (int v = std::max(0, y - 1); v <= std::min(height - 1, y + 1); ++v)
                for (int u = std::max(0, x - 1); u <= std::min(width - 1, x + 1); ++u) {
                    int a = v * width + u;
                    if (mask[a] && !labels[a]) {
                        labels[a] = count;
                        queue.push_back(a);
                    }
                }
        }
    }
    return count;
}
}
