#pragma once
#include "math.hpp"

namespace ttp {
struct Source {
    const Lab *pixels;
    const uint8_t *alpha;
    int width, height;
    double x, y, span_x, span_y;

    double coverage(int index) const { return alpha ? alpha[index] / 255.0 : 1.0; }
    bool center(double cx, double cy) const {
        if (cx < 0 || cy < 0 || cx >= width || cy >= height)
            return false;
        return coverage(int(cy) * width + int(cx)) >= 0.5;
    }
};

struct Field {
    int width, height, scale;
    Grid colors;
    Plane light;

    Field(const Source &source, int columns, int rows, int factor, Grid *mean, uint8_t *visible)
        : width(columns * factor), height(rows * factor), scale(factor), colors(width * height),
          light(width * height) {
        Plane mass(width * height);
        const double dx = source.span_x / width, dy = source.span_y / height;
        for (int row = 0; row < height; ++row) {
            const double y = source.y + row * dy;
            const auto top = std::max(0, int(std::floor(y)));
            const auto bottom = std::min(source.height, int(std::ceil(y + dy)));
            for (int col = 0; col < width; ++col) {
                const double x = source.x + col * dx;
                const auto left = std::max(0, int(std::floor(x)));
                const auto right = std::min(source.width, int(std::ceil(x + dx)));
                double total = 0.0, l = 0.0, a = 0.0, b = 0.0;
                for (int py = top; py < bottom; ++py) {
                    double wy = std::min(py + 1.0, y + dy) - std::max(double(py), y);
                    for (int px = left; px < right; ++px) {
                        const int pos = py * source.width + px;
                        const double w = wy * (std::min(px + 1.0, x + dx) - std::max(double(px), x)) *
                                         source.coverage(pos);
                        if (w <= 0)
                            continue;
                        total += w;
                        l += source.pixels[pos].l * w;
                        a += source.pixels[pos].a * w;
                        b += source.pixels[pos].b * w;
                    }
                }
                int i = row * width + col;
                if (total > 0) {
                    mass[i] = unit(total / (dx * dy));
                    colors[i] = {float(l / total), float(a / total), float(b / total)};
                }
            }
        }
        bool gaps = false;
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < columns; ++x) {
                const int i = y * columns + x;
                double weight = 0;
                Lab value{};
                for (int sy = 0; sy < scale; ++sy) {
                    for (int sx = 0; sx < scale; ++sx) {
                        const auto j = index(x, y, sx, sy);
                        value = value + colors[j] * mass[j];
                        weight += mass[j];
                    }
                }
                const double fraction = weight / (scale * scale);
                if (weight > 0)
                    value = value / float(weight);
                if (mean) {
                    (*mean)[i] = value;
                    visible[i] = std::abs(fraction - 0.5) < 0.000003
                                     ? source.center(source.x + (x + 0.5) * scale * dx,
                                                     source.y + (y + 0.5) * scale * dy)
                                     : fraction > 0.5;
                }
                if (weight == 0)
                    gaps = true;
                else if (fraction < 1) {
                    for (int sy = 0; sy < scale; ++sy) {
                        for (int sx = 0; sx < scale; ++sx) {
                            const int j = index(x, y, sx, sy);
                            if (mass[j] == 0)
                                colors[j] = value;
                            mass[j] = 1;
                        }
                    }
                }
            }
        }
        if (gaps) {
            const int count = width * height;
            for (int step : {1, -1}) {
                for (int i = step > 0 ? 0 : count - 1; i >= 0 && i < count; i += step) {
                    if (mass[i])
                        continue;
                    int j = i - step;
                    if (i % width == (step > 0 ? 0 : width - 1) || !mass[j])
                        j = i - step * width;
                    if (j < 0 || j >= count || !mass[j])
                        continue;
                    colors[i] = colors[j];
                    mass[i] = 1;
                }
            }
        }
        for (int i = 0; i < width * height; ++i)
            light[i] = colors[i].l;
    }

    int index(int x, int y, int sx, int sy) const { return (y * scale + sy) * width + x * scale + sx; }

    float at(int x, int y) const { return light[bound(y, height) * width + bound(x, width)]; }

    std::array<float, 2> ridges(int x, int y) const {
        float positive = 0, negative = 0;
        const auto center = light[y * width + x];
        constexpr int directions[4][2] = {{1, 0}, {0, 1}, {1, 1}, {-1, 1}};
        for (const auto &axis : directions) {
            const int dx = axis[0], dy = axis[1];
            const int distance = scale == 4 ? 2 : (dx && dy ? 3 : 4);
            const float a = at(x + dx * distance, y + dy * distance);
            const float b = at(x - dx * distance, y - dy * distance);
            const float slope = (scale == 4 ? 0.625f : 0.5f) * (std::abs(center - at(x + dy, y - dx)) +
                                                                std::abs(center - at(x - dy, y + dx)));
            positive = std::max(positive, center - std::max(a, b) - slope);
            negative = std::max(negative, std::min(a, b) - center - slope);
        }
        return {positive, negative};
    }
};

inline Plane blur(const Plane &input, int width, int height, int radius, double sigma, bool clamp = false) {
    Plane kernel(2 * radius + 1);
    double mass = 0;
    for (int k = -radius; k <= radius; ++k) {
        double weight = sigma > 0 ? std::exp(-0.5 * k * k / (sigma * sigma)) : 1;
        mass += weight;
        kernel[k + radius] = float(weight);
    }
    for (auto &weight : kernel)
        weight = float(weight / mass);
    auto pass = [&](const Plane &in, int w, int h) {
        Plane result(w * h);
        std::vector<int> padded(w + 2 * radius);
        for (int i = -radius; i < w + radius; ++i) {
            if (clamp || w == 1)
                padded[i + radius] = bound(i, w);
            else {
                const int period = 2 * (w - 1);
                int p = std::abs(i) % period;
                padded[i + radius] = std::min(p, period - p);
            }
        }
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                double total = 0;
                for (int k = 0; k <= 2 * radius; ++k)
                    total += double(in[y * w + padded[x + k]]) * kernel[k];
                result[x * h + y] = float(total);
            }
        return result;
    };
    return pass(pass(input, width, height), height, width);
}
}
