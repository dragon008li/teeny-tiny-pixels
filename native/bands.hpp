#pragma once

#include "contour.hpp"

namespace ttp::guidance {
inline constexpr int bins = 80;
using Bands = std::array<std::array<float, bins>, max_inks>;

struct Schedule {
    double score = -std::numeric_limits<double>::infinity();
    int slot = -1;
    Path path{};
    std::array<int, 6> edges{};
    std::array<float, 5> means{};
};

inline Schedule partition(const Path &path, int slot, const Bands &shares) {
    using Costs = std::array<double, bins + 1>;
    constexpr double missing = -std::numeric_limits<double>::infinity();
    Costs prior{};
    prior.fill(missing);
    prior[0] = 0;
    std::array<std::array<int, bins + 1>, 5> links{};
    for (int y = 0; y < 5; ++y) {
        std::array<float, bins + 1> prefix{};
        for (int i = 0; i < bins; ++i)
            prefix[i + 1] = prefix[i] + shares[path[y]][i];
        Costs next{};
        next.fill(missing);
        for (int end = 5; end <= bins; ++end) {
            double shift = end - 16 * (y + 1);
            double drift = .15 * (shift * shift) / 16.;
            for (int begin = std::max(0, end - 31); begin <= end - 5; ++begin) {
                if (prior[begin] == missing)
                    continue;
                int span = end - begin;
                double coverage = (double(prefix[end]) - prefix[begin]) / span;
                double penalty = .40 * ((span - 16) * (span - 16)) / 16.;
                double score = prior[begin] + 16. * coverage - penalty - drift;
                if (score > next[end]) {
                    next[end] = score;
                    links[y][end] = begin;
                }
            }
        }
        prior = next;
    }
    Schedule result;
    result.score = prior[bins];
    result.path = path;
    result.slot = slot;
    result.edges[5] = bins;
    for (int y = 4; y >= 0; --y) {
        int end = result.edges[y + 1];
        int begin = links[y][end];
        result.edges[y] = begin;
        auto start = shares[path[y]].begin();
        result.means[y] = std::accumulate(start + begin, start + end, 0.f) / (end - begin);
    }
    return result;
}

inline Schedule schedule(const Model &model, const Guide &guide) {
    const auto &strip = guide.strip;
    if (std::adjacent_find(strip.begin(), strip.end()) == strip.end())
        return {};
    auto density = reduce(model.alpha, model.width, model.height, 1, bins);
    float total = std::accumulate(density.begin(), density.end(), 0.f);
    Bands hist{}, shares{};
    std::array<float, bins> peak{};
    Path old{};
    Weights delta{};
    delta.fill(std::numeric_limits<float>::infinity());
    for (int y = 0; y < 5; ++y) {
        Lab prior = color(strip[y]);
        float best = std::numeric_limits<float>::infinity();
        for (int j = 0; j < model.size(); ++j) {
            float d = std::sqrt(squared(prior - model.colors[j]));
            delta[j] = std::min(delta[j], d);
            if (d < best) {
                best = d;
                old[y] = j;
            }
        }
    }
    for (int j = 0; j < model.size(); ++j) {
        auto column = model.coverage(j, 1, bins);
        std::array<float, bins> fraction{};
        for (int i = 0; i < bins; ++i) {
            hist[j][i] = column[i];
            fraction[i] = column[i] / std::max(.12f, density[i]);
        }
        for (int i = 0; i < bins; ++i) {
            float value =
                .25f * (fraction[bound(i - 1, bins)] + 2 * fraction[i] + fraction[bound(i + 1, bins)]);
            shares[j][i] = value;
            peak[i] = std::max(peak[i], value);
        }
    }
    int fresh = -1, rank = 0;
    float best = -1;
    for (int j = 0; j < model.size(); ++j) {
        const auto &h = hist[j], &s = shares[j];
        if (delta[j] < .155f || std::accumulate(h.begin(), h.end(), 0.f) < .01f * total ||
            *std::max_element(s.begin(), s.end()) <= .36f)
            continue;
        int begin = 0;
        for (int i = 0; i <= bins; ++i) {
            if (i < bins && s[i] >= .28f && s[i] >= .88f * peak[i])
                continue;
            int span = i - begin;
            if (span >= 4) {
                float mass = std::accumulate(h.begin() + begin, h.begin() + i, 0.f);
                float share = std::accumulate(s.begin() + begin, s.begin() + i, 0.f) / span;
                float score = std::sqrt(mass) * share * delta[j];
                if (mass / span >= .10f && score > best) {
                    best = score;
                    fresh = j;
                    rank = (begin + i) / 32;
                }
            }
            begin = i + 1;
        }
    }
    if (fresh < 0 || model.colors[fresh].l > .85f)
        return {};
    Schedule result;
    for (int i = 0; i < 4; ++i) {
        if (strip[i] != strip[i + 1])
            continue;
        for (int slot = std::max(0, rank - 1); slot < std::min(5, rank + 2); ++slot) {
            Path path{};
            for (int y = 0, k = 0; y < 5; ++y) {
                if (k == i)
                    ++k;
                path[y] = y == slot ? fresh : old[k++];
            }
            auto plan = partition(path, slot, shares);
            if (plan.means[slot] >= .30f && plan.score > result.score)
                result = plan;
        }
    }
    return result;
}

inline bool thick(const Model &model, int j, int x, int y, double radius) {
    int span = int(std::ceil(radius)) - 1;
    for (int dy = -span; dy <= span; ++dy) {
        for (int dx = -span; dx <= span; ++dx) {
            int a = std::min(std::abs(dx), std::abs(dy));
            int b = std::max(std::abs(dx), std::abs(dy));
            int knight = std::min(a, b - a);
            float distance = 2.1969f * knight + 1.4f * (a - knight) + (b - a - knight);
            if (distance >= radius)
                continue;
            int u = x + dx, v = y + dy;
            if (u < 0 || v < 0 || u >= model.width || v >= model.height)
                return false;
            int p = v * model.width + u;
            if (model.alpha[p] <= .80f || model.labels[p] != j)
                return false;
        }
    }
    return true;
}

inline bool enough(const Model &model, int j, int x, int first, int last, bool strong) {
    int lo = int(std::nearbyint(double(first * model.height) / bins));
    int hi = int(std::nearbyint(double(last * model.height) / bins));
    int left = int(std::nearbyint(double(x * model.width) / 3));
    int right = int(std::nearbyint(double((x + 1) * model.width) / 3));
    if (lo >= hi || left >= right)
        return false;
    double radius = .05 * std::min(model.height / 5., model.width / 3.);
    double sum = 0;
    int solid = 0, size = (hi - lo) * (right - left);
    bool core = false;
    for (int y = lo; y < hi; ++y) {
        for (int u = left; u < right; ++u) {
            int k = y * model.width + u;
            if (model.labels[k] != j)
                continue;
            sum += model.alpha[k];
            if (strong && model.alpha[k] > .80f) {
                ++solid;
                core = core || thick(model, j, u, y, radius);
            }
        }
    }
    return sum >= .11 * size && (!strong || (solid >= .18 * size && core));
}

inline void restore(const Model &model, const Frame &initial, Guide &guide) {
    auto plan = schedule(model, guide);
    if (plan.slot < 0 || plan.means[plan.slot] < .35f ||
        *std::min_element(plan.means.begin(), plan.means.end()) < .18f)
        return;
    const auto &cells = guide.cells;
    Pixel candidate = model.palette[plan.path[plan.slot]];
    if (std::find(cells.begin(), cells.end(), candidate) != cells.end())
        return;
    Guide next = guide;
    for (int y = 0; y < 5; ++y) {
        int j = plan.path[y];
        if (guide.strip[y] == model.palette[j])
            continue;
        int anchor = -1;
        for (int x = 0; x < 3; ++x) {
            int k = y * 3 + x;
            if (cells[k][3] && cells[k] != guide.strip[y])
                return;
            if (initial[k][3]) {
                if (anchor >= 0)
                    return;
                anchor = x;
            }
        }
        if (anchor < 0 || !enough(model, j, anchor, plan.edges[y], plan.edges[y + 1], y == plan.slot))
            return;
        next.strip[y] = model.palette[j];
        next.cells[3 * y + anchor] = model.palette[j];
    }
    guide = next;
}
}
