#pragma once

#include "teeny_tiny_pixels.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

static_assert(sizeof(TtpLab) == sizeof(float) * 3);

namespace ttp {
using Lab = TtpLab;
using Plane = std::vector<float>;
using Grid = std::vector<Lab>;

inline constexpr TtpProfile profile{0.29130536404163815, 0.3088522334202586, 0.07895044578163433,
                                    0.22109838068015228, 0.6234953477177868, 0.021894543451715147,
                                    1.0963382604282097,  0.7240286764192263, 0.0024668854920575135};

inline bool valid_grid(int width, int height) {
    return width > 0 && height > 0 && int64_t(width) * height <= 65536;
}

inline Lab operator+(Lab p, Lab q) {
    return {p.l + q.l, p.a + q.a, p.b + q.b};
}
inline Lab operator-(Lab p, Lab q) {
    return {p.l - q.l, p.a - q.a, p.b - q.b};
}
inline Lab operator*(Lab p, float k) {
    return {p.l * k, p.a * k, p.b * k};
}
inline Lab operator/(Lab p, float k) {
    return {p.l / k, p.a / k, p.b / k};
}
inline float squared(Lab p) {
    return p.l * p.l + p.a * p.a + p.b * p.b;
}
inline float unit(double v) {
    return float(std::clamp(v, 0.0, 1.0));
}
inline Lab mix(Lab a, Lab b, float w) {
    return a + (b - a) * w;
}
inline int bound(int i, int n) {
    return std::clamp(i, 0, n - 1);
}
}
