#include "math.hpp"
#include <limits>

namespace ttp {
namespace {
struct Ink {
    Lab lab;
    double chroma;
    explicit Ink(Lab value) : lab(value), chroma(std::sqrt(value.a * value.a + value.b * value.b)) {}
};

double cost(const Ink &pixel, const Ink &ink, bool protect_violet) {
    const auto delta = ink.lab - pixel.lab;
    const double chroma_delta = ink.chroma - pixel.chroma;
    const double ab = double(delta.a) * delta.a + double(delta.b) * delta.b;
    const double neutral = 4.0 * unit(1.0 - pixel.chroma / 0.024);
    double score = double(delta.l) * delta.l + 1.3 * ab +
                   profile.hue * std::max(0.0, ab - chroma_delta * chroma_delta) +
                   neutral * ink.chroma * ink.chroma;
    if (protect_violet && pixel.lab.a > 0.06 && pixel.lab.b < -0.035 && ink.lab.b > 0)
        score -= 2.0 * ink.lab.b * pixel.lab.b;
    return score;
}

int closest(const Ink &pixel, const std::vector<Ink> &colors, const std::vector<int> &order,
            bool protect_violet) {
    int split = int(std::lower_bound(order.begin(), order.end(), pixel.lab.l,
                                     [&](int id, float light) { return colors[id].lab.l < light; }) -
                    order.begin());
    int choice = -1;
    double best = std::numeric_limits<double>::infinity();
    for (int step : {1, -1}) {
        for (int j = step > 0 ? split : split - 1; j >= 0 && j < int(order.size()); j += step) {
            int id = order[j];
            double d = colors[id].lab.l - pixel.lab.l;
            if (d * d > best)
                break;
            double value = cost(pixel, colors[id], protect_violet);
            if (value < best || (value == best && id < choice)) {
                best = value;
                choice = id;
            }
        }
    }
    return choice;
}

void refine(const TtpLab *targets, int w, int h, const std::vector<Ink> &colors, double strength,
            bool protect_violet, int32_t *labels) {
    const std::vector<int32_t> initial(labels, labels + w * h);
    struct Neighbors {
        int count = 0;
        std::array<int, 4> positions{};
        std::array<double, 4> weights{};
    };
    std::vector<Neighbors> neighbors(w * h);
    for (int i = 0; i < w * h; ++i) {
        if (initial[i] < 0)
            continue;
        auto &adjacent = neighbors[i];
        const auto include = [&](int j) {
            if (initial[j] < 0)
                return;
            auto slot = adjacent.count++;
            adjacent.positions[slot] = j;
            adjacent.weights[slot] = strength / (1.0 + squared(targets[i] - targets[j]) / 0.0034);
        };
        if (i >= w)
            include(i - w);
        if (i < w * (h - 1))
            include(i + w);
        if (i % w > 0)
            include(i - 1);
        if (i % w + 1 < w)
            include(i + 1);
    }
    for (int pass = 0; pass < 3; ++pass) {
        bool changed = false;
        for (int parity : {0, 1}) {
            for (int y = 0; y < h; ++y) {
                for (int x = (y + parity) % 2; x < w; x += 2) {
                    int i = y * w + x;
                    if (initial[i] < 0)
                        continue;
                    const auto &n = neighbors[i];
                    int ids[5] = {initial[i]};
                    double votes[5] = {};
                    int count = 1;
                    for (int j = 0; j < n.count; ++j) {
                        int id = labels[n.positions[j]];
                        int k = 0;
                        while (k < count && ids[k] != id)
                            ++k;
                        if (k == count)
                            ids[count++] = id;
                        votes[k] += n.weights[j];
                    }
                    int choice = ids[0];
                    double best = std::numeric_limits<double>::infinity();
                    const Ink pixel(targets[i]);
                    for (int k = 0; k < count; ++k) {
                        double value = cost(pixel, colors[ids[k]], protect_violet) - votes[k];
                        if (value < best) {
                            best = value;
                            choice = ids[k];
                        }
                    }
                    changed |= labels[i] != choice;
                    labels[i] = choice;
                }
            }
        }
        if (!changed)
            break;
    }
}

void reduce(int32_t *labels, int size, const TtpLab *palette, int palette_size, int limit) {
    std::vector<int> frequency(palette_size);
    for (int i = 0; i < size; ++i)
        if (labels[i] >= 0)
            ++frequency[labels[i]];
    std::vector<int> ids;
    for (int j = 0; j < palette_size; ++j)
        if (frequency[j])
            ids.push_back(j);
    const int count = int(ids.size());
    if (count <= limit)
        return;
    Plane distance(count * count);
    for (int i = 0; i < count; ++i)
        for (int j = i + 1; j < count; ++j)
            distance[i * count + j] = distance[j * count + i] = squared(palette[ids[i]] - palette[ids[j]]);
    std::vector<bool> active(count, true);
    std::vector<int> nearest(count, -1), alternate(count, -1);
    std::vector<double> penalty(count);
    int removed = -1;
    for (int remaining = count; remaining > limit; --remaining) {
        std::fill(penalty.begin(), penalty.end(), 0.0);
        for (int i = 0; i < count; ++i) {
            const auto *row = distance.data() + i * count;
            if (nearest[i] == removed || alternate[i] == removed) {
                int first = -1, second = -1;
                for (int j = 0; j < count; ++j) {
                    if (!active[j])
                        continue;
                    if (first < 0 || row[j] < row[first]) {
                        second = first;
                        first = j;
                    } else if (second < 0 || row[j] < row[second]) {
                        second = j;
                    }
                }
                nearest[i] = first;
                alternate[i] = second;
            }
            penalty[nearest[i]] +=
                frequency[ids[i]] * (double(row[alternate[i]]) - double(row[nearest[i]]));
        }
        removed = -1;
        for (int j = 0; j < count; ++j)
            if (active[j] && (removed < 0 || penalty[j] < penalty[removed]))
                removed = j;
        active[removed] = false;
    }
    for (int j = 0; j < count; ++j)
        frequency[ids[j]] = ids[nearest[j] == removed ? alternate[j] : nearest[j]];
    for (int i = 0; i < size; ++i)
        if (labels[i] >= 0)
            labels[i] = frequency[labels[i]];
}
}
}

int ttp_map(const TtpLab *targets, const uint8_t *visible, int columns, int rows, const TtpLab *palette,
            int palette_size, const uint8_t *allowed, int limit, float smoothing, int protect_violet,
            int32_t *labels) {
    using namespace ttp;
    if (!targets || !palette || !labels || !valid_grid(columns, rows) || palette_size < 1 ||
        palette_size > 1024 || limit < 1 || !std::isfinite(smoothing) || smoothing < 0)
        return 0;
    std::vector<Ink> colors;
    std::vector<int> order;
    colors.reserve(palette_size);
    for (int i = 0; i < palette_size; ++i) {
        if (!std::isfinite(squared(palette[i])))
            return 0;
        colors.emplace_back(palette[i]);
        if (!allowed || allowed[i])
            order.push_back(i);
    }
    std::sort(order.begin(), order.end(), [&](int a, int b) { return palette[a].l < palette[b].l; });
    const int size = columns * rows;
    std::fill(labels, labels + size, -1);
    if (order.empty())
        return 1;
    for (int i = 0; i < size; ++i) {
        if (visible && !visible[i])
            continue;
        if (!std::isfinite(squared(targets[i])))
            return 0;
        labels[i] = closest(Ink(targets[i]), colors, order, protect_violet != 0);
    }
    if (smoothing > 0)
        refine(targets, columns, rows, colors, profile.smooth * smoothing, protect_violet != 0, labels);
    if (limit < int(order.size()))
        reduce(labels, size, palette, palette_size, limit);
    return 1;
}
