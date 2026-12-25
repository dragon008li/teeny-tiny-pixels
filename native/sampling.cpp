#include "strokes.hpp"
#include <utility>

namespace ttp {
namespace {
Grid coarse_estimate(const Field &field, int columns, int rows) {
    constexpr float axis[] = {0.68f, 1, 1, 0.68f};
    Grid result(columns * rows);
    Plane tones(result.size());
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            const int cell = y * columns + x;
            Lab center{}, average{};
            for (int sy = 0; sy < 4; ++sy)
                for (int sx = 0; sx < 4; ++sx) {
                    const Lab p = field.colors[field.index(x, y, sx, sy)];
                    average = average + p * (axis[sy] * axis[sx]);
                    if (sx > 0 && sx < 3 && sy > 0 && sy < 3)
                        center = center + p;
                }
            average = average / (3.36f * 3.36f);
            tones[cell] = average.l;
            Lab seed = average * 0.55f + center * (0.45f / 4);
            Lab body{}, ridge{};
            float weight = 0, mass = 0;
            for (int sy = 0; sy < 4; ++sy) {
                for (int sx = 0; sx < 4; ++sx) {
                    const Lab p = field.colors[field.index(x, y, sx, sy)];
                    const float spatial = axis[sx] * axis[sy];
                    float local = spatial / (1 + squared(p - seed) / 0.012f);
                    body = body + p * local;
                    weight += local;
                    const auto edges = field.ridges(x * 4 + sx, y * 4 + sy);
                    float support = spatial * unit((std::max(edges[0], edges[1]) - 0.045) / 0.18);
                    ridge = ridge + p * support;
                    mass += support;
                }
            }
            result[cell] = mix(body / weight, ridge / std::max(mass, 1e-6f),
                               std::clamp((mass - 0.48f) * 0.24f, 0.0f, 0.57f));
        }
    }
    auto low = blur(tones, columns, rows, 1, 0.85, true);
    for (size_t i = 0; i < result.size(); ++i)
        result[i].l = unit(result[i].l + std::clamp(0.22f * (tones[i] - low[i]), -0.045f, 0.045f));
    return result;
}

struct Range {
    float lo, hi;
};

std::vector<Range> disk(const std::vector<Range> &input, int w, int h) {
    std::vector<Range> inner(input.size()), outer(input.size()), result(input.size());
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int i = y * w + x;
            Range r{1, 0};
            for (int k = std::max(0, x - 3); k <= std::min(w - 1, x + 3); ++k) {
                const auto v = input[y * w + k];
                r.lo = std::min(r.lo, v.hi);
                r.hi = std::max(r.hi, v.lo);
            }
            inner[i] = r;
            const auto left = input[y * w + bound(x - 4, w)];
            const auto right = input[y * w + bound(x + 4, w)];
            outer[i] = {std::min({r.lo, left.hi, right.hi}), std::max({r.hi, left.lo, right.lo})};
        }
    }
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const auto top = input[bound(y - 4, h) * w + x];
            const auto bottom = input[bound(y + 4, h) * w + x];
            Range r{std::min(top.hi, bottom.hi), std::max(top.lo, bottom.lo)};
            for (int k = std::max(-y, -3); k <= std::min(h - 1 - y, 3); ++k) {
                const int i = (y + k) * w + x;
                const auto v = std::abs(k) <= 1 ? outer[i] : inner[i];
                r.lo = std::min(r.lo, v.lo);
                r.hi = std::max(r.hi, v.hi);
            }
            result[y * w + x] = r;
        }
    }
    return result;
}

void anchors(const Field &micro, const Grid &mean, const uint8_t *visible, float *peaks) {
    int w = micro.width, h = micro.height;
    auto light = blur(micro.light, w, h, 2, 0.85);
    std::vector<Range> range(light.size());
    for (size_t i = 0; i < light.size(); ++i)
        range[i] = {light[i], light[i]};
    range = disk(disk(range, w, h), w, h);
    Plane response(light.size());
    for (size_t i = 0; i < light.size(); ++i)
        response[i] = std::max(range[i].lo - light[i], light[i] - range[i].hi);
    auto smooth = blur(response, w, h, 1, 0);
    for (size_t i = 0; i < response.size(); ++i)
        response[i] = 0.55f * response[i] + 0.45f * smooth[i];
    std::vector<int> maxima;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int i = y * w + x;
            if (response[i] <= 0.107f)
                continue;
            bool maximum = true;
            for (int j = std::max(0, y - 5); maximum && j <= std::min(h - 1, y + 5); ++j)
                for (int k = std::max(0, x - 5); k <= std::min(w - 1, x + 5); ++k)
                    if (response[j * w + k] > response[i]) {
                        maximum = false;
                        break;
                    }
            if (maximum)
                maxima.push_back(i);
        }
    }
    const auto count = std::min(maxima.size(), std::max<size_t>(1, std::lround(28.0 * mean.size() / 900)));
    std::partial_sort(maxima.begin(), maxima.begin() + count, maxima.end(), [&](int a, int b) {
        return response[a] == response[b] ? a < b : response[a] > response[b];
    });
    std::vector<bool> taken(mean.size());
    for (size_t k = 0; k < count; ++k) {
        const auto i = maxima[k];
        const int cell = (i / w / 6) * (w / 6) + i % w / 6;
        if (!visible[cell] || taken[cell])
            continue;
        taken[cell] = true;
        float sign = range[i].lo - light[i] >= light[i] - range[i].hi ? -1.0f : 1.0f;
        float change = sign * (light[i] + sign * 0.045f - mean[cell].l);
        peaks[cell] = sign * unit((response[i] - 0.10) / 0.125) * std::clamp(change, 0.0f, 0.32f);
    }
}

struct Evidence {
    Lab sum{};
    float mass = 0, strongest = 0;
    void add(Lab value, float v) {
        if (v <= 0)
            return;
        sum = sum + value * v;
        mass += v;
        strongest = std::max(strongest, v);
    }
    float support() const { return unit((mass - 0.09) * 0.7) * unit(strongest * 3.5); }
};

void enhance(const Field &micro, const Grid &mean, const Grid &base, int columns, int rows, Lab *target) {
    constexpr float weights[] = {0.22f, 0.62f, 1, 1, 0.62f, 0.22f};
    auto fine = blur(micro.light, micro.width, micro.height, 1, 0.75);
    auto broad = blur(micro.light, micro.width, micro.height, 7, 3.5);
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            std::array<Evidence, 4> features{};
            for (int sy = 0; sy < 6; ++sy) {
                for (int sx = 0; sx < 6; ++sx) {
                    int i = micro.index(x, y, sx, sy);
                    const auto ridge = micro.ridges(x * 6 + sx, y * 6 + sy);
                    float spot = fine[i] - broad[i];
                    const float strength[] = {ridge[0], ridge[1], spot, -spot};
                    for (int k = 0; k < 4; ++k)
                        features[k].add(micro.colors[i],
                                        (strength[k] - 0.075f) * weights[sx] * weights[sy]);
                }
            }
            const int i = y * columns + x;
            Lab delta{};
            for (int k : {0, 2}) {
                const auto &f =
                    features[k].support() > features[k + 1].support() ? features[k] : features[k + 1];
                if (f.mass > 0)
                    delta = delta + (f.sum / f.mass - mean[i]) *
                                        float(f.support() * (k == 0 ? profile.ridge : profile.spot));
            }
            delta.l = std::clamp(delta.l, -0.21f, 0.21f);
            delta.a = std::clamp(delta.a, -0.048f, 0.048f);
            delta.b = std::clamp(delta.b, -0.048f, 0.048f);
            target[i] = mix(mean[i], base[i], float(profile.shade)) + delta;
        }
    }
}
}
}

int ttp_abi_version() {
    return 1;
}
const TtpProfile *ttp_profile() {
    return &ttp::profile;
}

int ttp_sample(const TtpLab *image, const uint8_t *alpha, int width, int height, double x, double y,
               double frame_width, double frame_height, int columns, int rows, float detail,
               float micro_detail, int lines, TtpLab *output, uint8_t *visible, float *peaks) {
    using namespace ttp;
    if (!image || !output || !visible || !peaks || !valid_grid(columns, rows) || width <= 0 ||
        height <= 0 || int64_t(width) * height > INT32_MAX ||
        !(std::abs(x) <= 1e8 && std::abs(y) <= 1e8 && frame_width > 0 && frame_height > 0 &&
          frame_width <= 1e8 && frame_height <= 1e8 && detail >= 0 && detail <= 1 && micro_detail >= 0 &&
          micro_detail <= 1))
        return 0;
    const int count = columns * rows;
    Source source{image, alpha, width, height, x, y, frame_width, frame_height};
    Grid mean(count);
    std::fill(peaks, peaks + count, 0.0f);
    const bool fine = detail > 0 && micro_detail > 0;
    Field micro(source, columns, rows, fine ? 6 : 1, &mean, visible);
    if (fine) {
        Field coarse(source, columns, rows, 4, nullptr, nullptr);
        auto base = coarse_estimate(coarse, columns, rows);
        enhance(micro, mean, base, columns, rows, output);
        anchors(micro, mean, visible, peaks);
    }
    Plane light(count);
    for (int i = 0; i < count; ++i)
        light[i] = mean[i].l;
    const auto low = blur(light, columns, rows, 2, 1.1, true);
    for (int i = 0; i < count; ++i) {
        Lab value = fine ? mix(mean[i], output[i], micro_detail) : mean[i];
        value.l += float(profile.sharpen * std::clamp(light[i] - low[i], -0.18f, 0.18f));
        const auto peak = float(light[i] + profile.peak * peaks[i] * micro_detail);
        if (peaks[i] * (peak - value.l) > 0)
            value.l = peak;
        const double l = unit(value.l);
        value.l = unit(l + profile.shadow * std::max(0.0, 1 - std::abs(l - 0.3) / 0.3));
        value.a *= float(profile.saturation);
        value.b *= float(profile.saturation);
        output[i] = value;
    }
    if (lines && fine)
        protect_strokes(micro, columns, rows, output);
    for (int i = 0; i < count; ++i)
        output[i] = visible[i] ? mix(mean[i], output[i], detail) : Lab{-1, 0, 0};
    return 1;
}
