#include "pigment.hpp"
#include <numeric>
#include <utility>

namespace ttp {
namespace {
struct Rectangle {
    int left, top, right, bottom;
};

Rectangle bounds(const Source &source) {
    Rectangle b{side, side, 0, 0};
    for (int i = 0; i < side * side; ++i) {
        if (source.pixels[i][3] < 40)
            continue;
        const int x = i % side, y = i / side;
        b.left = std::min(b.left, x);
        b.top = std::min(b.top, y);
        b.right = std::max(b.right, x + 1);
        b.bottom = std::max(b.bottom, y + 1);
    }
    return b;
}

float affinity(Lab value, Lab ink, float scale) {
    return float(std::exp(-double(squared(value - ink)) / (scale * scale)));
}

using Total = std::array<float, 4>;

std::vector<Total> surround(const std::vector<Total> &data, int cols, int rows) {
    static const auto kernel = [] {
        std::array<float, 5> g{};
        double sum = 0;
        for (int k = -2; k <= 2; ++k)
            sum += std::exp(-.5 * k * k / .81);
        for (int k = -2; k <= 2; ++k)
            g[k + 2] = float(std::exp(-.5 * k * k / .81) / sum);
        return g;
    }();
    std::vector<Total> horizontal(cols * rows), out(cols * rows);
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < cols; ++x)
            for (int k = std::max(-x, -2); k <= std::min(cols - 1 - x, 2); ++k)
                for (int ch = 0; ch < 4; ++ch)
                    horizontal[y * cols + x][ch] += kernel[k + 2] * data[y * cols + x + k][ch];
    for (int y = 0; y < rows; ++y)
        for (int k = std::max(-y, -2); k <= std::min(rows - 1 - y, 2); ++k)
            for (int x = 0; x < cols; ++x)
                for (int ch = 0; ch < 4; ++ch)
                    out[y * cols + x][ch] += kernel[k + 2] * horizontal[(y + k) * cols + x][ch];
    return out;
}

Lab mean(const Total &sum) { return Lab{sum[0], sum[1], sum[2]} / std::max(1.e-6f, sum[3]); }

Lab limited(Lab value) {
    return {std::clamp(value.l, -.13f, .13f), std::clamp(value.a, -.13f, .13f),
            std::clamp(value.b, -.13f, .13f)};
}
}

Plane Pigment::guide_fields(const Source &source, const Guide &guide) {
    Plane boost(side * side);
    auto inks = guide.cells;
    std::sort(inks.begin(), inks.end());
    auto end = std::unique(inks.begin(), inks.end());
    const auto box = bounds(source);
    const int width = box.right - box.left, height = box.bottom - box.top;
    const double area = std::accumulate(source.alpha.begin(), source.alpha.end(), 0.);
    for (auto it = inks.begin(); it != end; ++it) {
        const auto ink = *it;
        if (!ink[3])
            continue;
        std::vector<uint8_t> active(15);
        for (int i = 0; i < 15; ++i)
            active[i] = guide.cells[i] == ink;
        std::vector<int> labels;
        const int count = components(active, 3, 5, labels);
        const Lab tone = color(ink);
        for (int k = 1; k <= count; ++k) {
            std::vector<Rectangle> zones;
            Plane field(side * side), shifted;
            double support = 0;
            for (int j = 0; j < 15; ++j) {
                if (labels[j] != k)
                    continue;
                const int x = j % 3, y = j / 3;
                const Rectangle r{box.left + x * width / 3, box.top + y * height / 5,
                                  box.left + (x + 1) * width / 3, box.top + (y + 1) * height / 5};
                zones.push_back(r);
                const float emphasis = guide.strip[y] == ink ? 1.45f : 1.f;
                for (int v = r.top; v < r.bottom; ++v)
                    for (int u = r.left; u < r.right; ++u) {
                        const int i = v * side + u;
                        const float a = affinity(source.values[i], tone, .086f);
                        field[i] = a * source.alpha[i];
                        boost[i] = emphasis * a;
                        support += field[i];
                    }
            }
            if (support < .001 * area &&
                std::find(guide.strip.begin(), guide.strip.end(), ink) != guide.strip.end()) {
                shifted.resize(side * side);
                for (const auto &r : zones)
                    for (int v = std::max(0, r.top - height / 5); v < std::min(side, r.bottom + height / 5);
                         ++v)
                        for (int u = r.left; u < r.right; ++u) {
                            const int i = v * side + u;
                            field[i] = source.alpha[i] * affinity(source.values[i], tone, .09f);
                            if (v >= r.top && v < r.bottom)
                                shifted[i] = 1.f;
                        }
                support = std::accumulate(field.begin(), field.end(), 0.);
            }
            if (support < .0006 * area)
                continue;
            double x = 0, y = 0, total = 0;
            for (int i = 0; i < side * side; ++i) {
                if (field[i] <= .24f)
                    continue;
                x += field[i] * (i % side + .5);
                y += field[i] * (i / side + .5);
                total += field[i];
            }
            if (total > 0)
                cues.push_back(
                    {ink, std::move(field), std::move(shifted), x / total / side, y / total / side});
        }
    }
    return boost;
}

Pigment::Pigment(const Source &source) : integral((side + 1) * (side + 1)) {
    auto boost = guide_fields(source, five_rows(source));
    for (int y = 0; y < side; ++y) {
        Sums line{};
        for (int x = 0; x < side; ++x) {
            const int i = y * side + x;
            const float a = source.alpha[i], ink = a * boost[i];
            const Lab v = source.values[i], w = v * a, t = v * ink;
            const Sums sample{w.l, w.a, w.b, a,  w.l * v.l, w.a * v.l, w.b * v.l, a * (v.l * v.l * v.l),
                              t.l, t.a, t.b, ink};
            const auto &above = integral[y * (side + 1) + x + 1];
            auto &dst = integral[(y + 1) * (side + 1) + x + 1];
            for (int ch = 0; ch < 12; ++ch) {
                line[ch] += sample[ch];
                dst[ch] = above[ch] + line[ch];
            }
        }
    }
}

template <int N> std::array<float, N> Pigment::sample(double x, double y, double w, double h) const {
    std::array<double, N> total{};
    auto corner = [&](double u, double v, double sign) {
        const int col = std::min(int(u), side - 1), row = std::min(int(v), side - 1);
        const double tx = u - col, ty = v - row;
        const Sums *p = &integral[row * (side + 1) + col];
        for (int i = 0; i < N; ++i) {
            const double upper = p[0][i] + (p[1][i] - p[0][i]) * tx;
            const double lower = p[side + 1][i] + (p[side + 2][i] - p[side + 1][i]) * tx;
            total[i] += sign * (upper + (lower - upper) * ty);
        }
    };
    corner(x, y, 1.);
    corner(x + w, y, -1.);
    corner(x, y + h, -1.);
    corner(x + w, y + h, 1.);
    std::array<float, N> out;
    for (int i = 0; i < N; ++i)
        out[i] = float(total[i] / (w * h));
    return out;
}

Pixels Pigment::paint(const Plane &coverage, const std::vector<uint8_t> &visible, int cols, int rows) const {
    const int count = cols * rows;
    const double w = double(side) / cols, h = double(side) / rows;
    std::vector<std::array<float, 12>> means(count);
    std::vector<Total> totals(count);
    for (int i = 0; i < count; ++i) {
        const auto s = sample<12>(i % cols * w, i / cols * h, w, h);
        means[i] = s;
        totals[i] = {s[0], s[1], s[2], s[3]};
    }
    const auto around = surround(totals, cols, rows);
    const double area = std::accumulate(coverage.begin(), coverage.end(), 0.);
    const float pressure = float(1. / (1. + std::pow(area / 48., 1.65)));
    Pixels view(count);
    for (int i = 0; i < count; ++i) {
        if (!visible[i])
            continue;
        const auto &s = means[i];
        const float a = std::max(1.e-6f, s[3]);
        const Lab m = mean(totals[i]);
        const Lab covariance = Lab{s[4], s[5], s[6]} / a - m * m.l;
        const float variance = std::max(covariance.l, 0.f);
        const float sigma = std::sqrt(variance);
        const float third = s[7] / a - m.l * m.l * m.l - 3 * m.l * variance;
        const float skew = std::clamp(third / (sigma * sigma * sigma + .00035f), -1.f, .45f);
        const Lab detail = covariance * (skew / (sigma + .036f));
        const Lab nearby = mean(around[i]);
        const Lab contrast = limited(m - nearby);
        const auto center = sample<4>((i % cols + 1. / 3) * w, (i / cols + 1. / 3) * h, w / 3, h / 3);
        const Lab inside = (mean(center) - m) * unit(center[3] / .6f);
        const Lab guide = Lab{s[8], s[9], s[10]} / std::max(s[11], .001f);
        const float support = s[11] / std::max(.001f, a);
        const float weight = unit(1.12f * pressure * unit(support / .37f));
        const float strength = variance > 1.e-6f ? sigma / (sigma + .022f) : 0.f;
        const Lab correction = contrast * (.36f * strength) + inside * .15f + detail * .20f;
        Lab result = mix(m, guide, weight) + correction * (1.f - weight);
        const float fringe = .74f * float(std::pow(std::max(0., 1. - a), 1.6));
        view[i] = pixel(mix(result, nearby, fringe * (1.f - weight)));
    }
    return view;
}

void Pigment::retain(Pixels &view, int cols, int rows) const {
    if (cues.empty())
        return;
    std::vector<int> coords;
    Grid tones;
    for (int i = 0; i < cols * rows; ++i)
        if (view[i][3]) {
            coords.push_back(i);
            tones.push_back(color(view[i]));
        }
    const int count = int(coords.size());
    if (count < 2)
        return;
    struct Offer {
        double strength;
        Pixel ink;
        std::vector<double> gain;
    };
    std::vector<uint8_t> taken(count);
    std::vector<Offer> offers;
    std::vector<double> distance(count), error(count);
    for (const auto &cue : cues) {
        const Lab tone = color(cue.ink);
        const auto cells = reduce(cue.coverage, side, side, cols, rows);
        double best = 0, local = 0, sum = 0, minimum = 2;
        int hit = -1;
        for (int i = 0; i < count; ++i) {
            const int pos = coords[i];
            const double mass = cells[pos];
            const double dx = pos % cols + .5 - cue.x * cols, dy = pos / cols + .5 - cue.y * rows;
            distance[i] = std::sqrt(dx * dx + dy * dy);
            error[i] = std::sqrt(squared(tones[i] - tone));
            local = std::max(local, mass);
            sum += mass;
            minimum = std::min(minimum, error[i]);
            if (error[i] < .115 && mass > .018) {
                const double score = mass / (1. + .4 * distance[i]);
                if (score > best) {
                    hit = i;
                    best = score;
                }
            }
        }
        if (hit >= 0) {
            taken[hit] = 1;
            continue;
        }
        if (local < .055 || (tone.l > .87f && local < .27) || sum < .085)
            continue;
        Plane intended;
        if (!cue.shifted.empty())
            intended = reduce(cue.shifted, side, side, cols, rows);
        std::vector<double> gain(count);
        for (int i = 0; i < count; ++i) {
            const int pos = coords[i];
            double mass = cells[pos];
            if (!intended.empty()) {
                const float nearby = std::max({cells[pos], cells[pos >= cols ? pos - cols : pos],
                                               cells[pos + cols < cols * rows ? pos + cols : pos]});
                mass = std::max(mass, .56 * nearby * intended[pos]);
            }
            gain[i] = mass * std::min(1., error[i] / .21) / (1. + .12 * distance[i]);
        }
        offers.push_back(
            {std::pow(local, .55) * std::clamp(minimum / .23, .3, 1.), cue.ink, std::move(gain)});
    }
    std::stable_sort(offers.begin(), offers.end(),
                     [](const Offer &a, const Offer &b) { return a.strength > b.strength; });
    const int limit = std::min(int(offers.size()), std::max(1, int(std::nearbyint(count * .22))));
    for (int j = 0; j < limit; ++j) {
        const auto &offer = offers[j];
        int winner = -1;
        for (int i = 0; i < count; ++i)
            if (!taken[i] && (winner < 0 || offer.gain[i] > offer.gain[winner]))
                winner = i;
        if (winner >= 0 && offer.gain[winner] >= .05) {
            view[coords[winner]] = offer.ink;
            taken[winner] = 1;
        }
    }
}
}
