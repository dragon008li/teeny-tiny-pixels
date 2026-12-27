#pragma once

#include "guide.hpp"
#include <limits>
#include <numeric>

namespace ttp::guidance {
inline constexpr int max_inks = 15;
using Path = std::array<int, 5>;
using Frame = std::array<Pixel, 15>;
using Weights = std::array<float, max_inks>;

struct Model {
    int width = 0, height = 0;
    Plane alpha;
    std::vector<int> labels;
    Grid colors;
    Pixels palette;

    int size() const { return int(colors.size()); }

    Plane coverage(int j, int cols, int rows) const {
        Plane mask(alpha.size());
        for (int k = 0; k < int(alpha.size()); ++k)
            if (labels[k] == j)
                mask[k] = alpha[k];
        return reduce(mask, width, height, cols, rows);
    }
};

inline int occupied(const Frame &grid) {
    int mask = 0;
    for (int k = 0; k < 15; ++k)
        if (grid[k][3])
            mask |= 1 << k;
    return mask;
}

inline int neighbors(int k) {
    int col = k % 3, row = k / 3;
    int span = col == 0 ? 3 : col == 1 ? 7 : 6;
    int band = span << (3 * row);
    return band | (band >> 3) | ((band << 3) & 0x7fff);
}

inline bool connected(int mask) {
    int seen = mask & -mask;
    for (;;) {
        int expanded = seen;
        for (int k = 0; k < 15; ++k)
            if (seen & (1 << k))
                expanded |= neighbors(k) & mask;
        if (expanded == seen)
            return seen == mask;
        seen = expanded;
    }
}

struct Contour {
    const Model &model;
    Plane mass;
    std::array<Weights, 15> parts{};
    std::array<bool, 5> solid{}, paired{}, tips{};
    Path ink{};

    explicit Contour(const Model &m) : model(m), mass(reduce(m.alpha, m.width, m.height, 3, 5)) {
        for (int j = 0; j < m.size(); ++j) {
            auto area = m.coverage(j, 3, 5);
            for (int k = 0; k < 15; ++k)
                parts[k][j] = area[k];
        }
        auto axis = reduce(m.alpha, m.width, m.height, 15, 5);
        auto fine = reduce(m.alpha, m.width, m.height, 48, 80);
        Plane shared(fine.size()), full(fine.size());
        for (int i = 0; i < int(fine.size()); ++i) {
            float mirror = fine[i + 47 - 2 * (i % 48)];
            shared[i] = std::min(fine[i], mirror);
            full[i] = std::max(fine[i], mirror);
        }
        constexpr int band = 48 * 16;
        std::array<float, 5> overlap{};
        double intersection = 0, total = 0;
        for (int y = 0; y < 5; ++y) {
            auto a = shared.begin() + y * band;
            auto b = full.begin() + y * band;
            double common = std::accumulate(a, a + band, 0.);
            double both = std::accumulate(b, b + band, 0.);
            overlap[y] = float(common / std::max(1.e-8, both));
            intersection += common;
            total += both;
        }
        double overall = intersection / std::max(1.e-8, total);
        auto agree = reduce(shared, 48, 80, 3, 5);
        auto occupied = reduce(full, 48, 80, 3, 5);
        std::array<bool, 5> matched{};
        for (int y = 0; y < 5; ++y) {
            const int k = 3 * y;
            auto mid = axis.begin() + 15 * y + 5;
            solid[y] = mass[k + 1] > .60f && mid[2] > .60f && *std::min_element(mid, mid + 5) > .12f;
            double context =
                .25 * overlap[bound(y - 1, 5)] + .5 * overlap[y] + .25 * overlap[bound(y + 1, 5)];
            bool whole = overall >= .82 && overlap[y] >= .72f;
            bool section = overlap[y] >= .89f && context >= .76;
            bool part = overlap[y] >= .80f && context >= .84 && overall >= .68;
            auto local = [&](int p) { return agree[p] / std::max(1.e-8f, occupied[p]); };
            paired[y] = (whole || section || part) && local(k) >= .55f && local(k + 2) >= .55f &&
                        agree[k] >= .08f && agree[k + 2] >= .08f;
            float outer = std::min(mass[k], mass[k + 2]);
            float common = -1;
            for (int j = 0; j < model.size(); ++j) {
                float share = std::min(portion(k, j), portion(k + 2, j));
                if (share > common) {
                    common = share;
                    ink[y] = j;
                }
            }
            bool dominant = top(k) == ink[y] && top(k + 2) == ink[y] && common >= .45f;
            matched[y] = outer >= .23f && local(k) >= .55f && overlap[y] >= .72f && dominant;
            bool split = mass[k + 1] <= .40f * outer && mid[2] < .26f;
            tips[y] = outer >= .13f && local(k) >= .36f && split && dominant;
        }
        for (int y = 0; y < 5; ++y) {
            bool neighbor = (y && matched[y - 1]) || (y < 4 && matched[y + 1]);
            paired[y] = paired[y] || tips[y] || (matched[y] && neighbor);
        }
    }

    float portion(int k, int j) const { return parts[k][j] / std::max(.001f, mass[k]); }

    int top(int k) const {
        return int(std::max_element(parts[k].begin(), parts[k].end()) - parts[k].begin());
    }

    Pixel fill(int k, const Frame &last) const { return last[k][3] ? last[k] : model.palette[top(k)]; }

    void flanks(Frame &grid, int k) const {
        if (!grid[k][3])
            return;
        float same = 0;
        for (int j = 0; j < model.size(); ++j)
            if (grid[k] == model.palette[j])
                same += parts[k][j];
        int j = top(k);
        if (same < 1.e-5f && parts[k][j] > .01f)
            grid[k] = model.palette[j];
    }

    void order(Frame &grid, const Frame &last) const {
        for (int y = 0; y < 5; ++y) {
            int k = 3 * y;
            bool single = !grid[k + 1][3] && bool(grid[k][3]) != bool(grid[k + 2][3]);
            if (paired[y] && bool(grid[k][3]) != bool(grid[k + 2][3])) {
                int dest = grid[k][3] ? k + 2 : k;
                int src = grid[k][3] ? k : k + 2;
                int j = top(dest);
                auto it = std::find(model.palette.begin(), model.palette.end(), grid[src]);
                if (it != model.palette.end()) {
                    int same = int(it - model.palette.begin());
                    if (parts[dest][same] >= .75f * parts[dest][j])
                        j = same;
                }
                grid[dest] = last[dest][3] ? last[dest] : model.palette[j];
            }
            if (solid[y] && grid[k][3] && !grid[k + 1][3] && grid[k + 2][3]) {
                if (single)
                    grid[k] = grid[k + 2] = {};
                grid[k + 1] = fill(k + 1, last);
            }
            if (paired[y]) {
                flanks(grid, k);
                flanks(grid, k + 2);
            }
            if (!tips[y] || !grid[k][3])
                continue;
            float shared = 0;
            bool unique = false;
            for (int j = 0; j < model.size(); ++j) {
                float a = portion(k, j), b = portion(k + 2, j);
                shared += std::min(a, b);
                if (model.palette[j] == grid[k] || model.palette[j] == grid[k + 2])
                    unique |= std::min(a, b) < .025f && std::max(a, b) > .06f;
            }
            if (shared >= .80f && !unique)
                grid[k] = grid[k + 2] = model.palette[ink[y]];
        }
    }

    bool allowed(int mask) const {
        for (int y = 0; y < 5; ++y) {
            int row = (mask >> (3 * y)) & 7;
            if ((paired[y] && bool(row & 1) != bool(row & 4)) || (solid[y] && row == 5))
                return false;
        }
        return connected(mask);
    }

    bool connect(Frame &grid, const Frame &future, const Frame &last) const {
        int used = occupied(grid);
        if (connected(used))
            return true;
        std::array<int, 15> options{};
        std::array<double, 15> cost{};
        int count = 0;
        for (int k = 0; k < 15; ++k) {
            if (grid[k][3] || mass[k] <= .003f || (k % 3 == 1 && tips[k / 3]))
                continue;
            options[count++] = k;
            cost[k] = (1.65f - mass[k]) - (future[k][3] ? .35 : 0.);
        }
        int chosen = 0;
        double best = std::numeric_limits<double>::infinity();
        auto visit = [&](auto &&self, int start, int left, int added, double sum) -> void {
            if (sum >= best)
                return;
            if (left == 0) {
                if (allowed(used | added)) {
                    chosen = added;
                    best = sum;
                }
                return;
            }
            for (int i = start; i <= count - left; ++i) {
                int k = options[i];
                self(self, i + 1, left - 1, added | (1 << k), sum + cost[k]);
            }
        };
        for (int n = 1; n <= count; ++n)
            visit(visit, 0, n, 0, 0.);
        for (int k = 0; k < 15; ++k)
            if (chosen & (1 << k))
                grid[k] = future[k][3] ? future[k] : fill(k, last);
        return chosen != 0;
    }

    void accent(std::vector<Frame> &frames) const {
        const auto &grid = frames.back();
        int pos = -1, pick = 0;
        float best = -1;
        for (int y = 0; y < 5; ++y) {
            int k = 3 * y + 1;
            if (!solid[y] || !paired[y] || !grid[k][3] || grid[k] != grid[k - 1] || grid[k] != grid[k + 1])
                continue;
            auto base = std::find(model.palette.begin(), model.palette.end(), grid[k]);
            if (base == model.palette.end())
                continue;
            Lab ref = model.colors[base - model.palette.begin()];
            for (int j = 0; j < model.size(); ++j) {
                float middle = parts[k][j], edge = std::max(parts[k - 1][j], parts[k + 1][j]);
                if (middle < .14f || edge > .40f * middle || (model.colors[j].l > .85f && middle < .40f))
                    continue;
                float delta = std::sqrt(squared(model.colors[j] - ref));
                if (delta < .20f || std::find(grid.begin(), grid.end(), model.palette[j]) != grid.end())
                    continue;
                float quality = (middle - edge) * delta;
                if (quality > best) {
                    best = quality;
                    pos = k;
                    pick = j;
                }
            }
        }
        if (pos >= 0)
            for (auto &q : frames)
                if (q[pos][3])
                    q[pos] = model.palette[pick];
    }

    bool compose(std::vector<Frame> &frames, Guide &guide) const {
        Frame initial = frames.front(), last = frames.back();
        for (auto &grid : frames)
            order(grid, last);
        const Frame *previous = nullptr;
        for (auto &grid : frames) {
            if (previous)
                for (int k = 0; k < 15; ++k)
                    if ((*previous)[k][3])
                        grid[k] = (*previous)[k];
            if (!connect(grid, frames.back(), last))
                return false;
            previous = &grid;
        }
        accent(frames);
        const auto &seed = frames.front();
        for (int y = 0; y < 5; ++y) {
            int pos = 3 * y;
            while (pos < 3 * y + 2 && !initial[pos][3])
                ++pos;
            auto row = seed.begin() + 3 * y;
            auto same = std::find(row, row + 3, initial[pos]);
            guide.strip[y] = same != row + 3 ? *same : seed[pos][3] ? seed[pos] : row[1];
        }
        guide.cells = frames.back();
        return true;
    }
};
}
