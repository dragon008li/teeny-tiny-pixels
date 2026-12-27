#include "silhouette.hpp"
#include <functional>
#include <limits>
#include <queue>
#include <tuple>
#include <utility>

namespace ttp {
namespace {
using Mask = std::vector<uint8_t>;

constexpr int north = 1, ne = 2, east = 4, se = 8, south = 16, sw = 32, west = 64, nw = 128;

constexpr uint8_t thinning_pass(int ring) {
    switch (ring) {
    case north | east:
    case east | south:
    case south | west:
    case west | north:
        return 3;
    case north | ne:
    case ne | east:
    case nw | north:
    case north | ne | west:
    case north | sw | west:
    case north | east | nw:
    case south | west | nw:
    case north | ne | sw | west:
        return 1;
    case east | se:
    case south | sw:
    case sw | west:
    case north | east | se:
    case east | south | sw:
    case se | south | west:
    case ne | east | south | sw:
        return 2;
    }
    int neighbors = 0, runs = 0;
    for (int i = 0; i < 8; ++i) {
        if (ring & (1 << i)) {
            ++neighbors;
            if (!(ring & (1 << ((i + 1) % 8))))
                ++runs;
        }
    }
    if (runs != 1 || neighbors < 3 || neighbors > 6)
        return 0;
    const bool n = ring & north, e = ring & east, s = ring & south, w = ring & west;
    if (neighbors == 3 && (n || s) && (w || e))
        return n ? 1 : 2;
    if (e && s && (n || w))
        return 2;
    if (n && w && (e || s))
        return 1;
    return 3;
}

constexpr auto thinning = [] {
    std::array<uint8_t, 256> table{};
    for (int ring = 0; ring < 256; ++ring)
        table[ring] = thinning_pass(ring);
    return table;
}();

Plane skeleton(const Mask &solid) {
    constexpr int stride = side + 2;
    constexpr int offsets[] = {-stride, 1 - stride, 1, 1 + stride, stride, stride - 1, -1, -1 - stride};
    Mask ink(stride * stride), queued(ink.size());
    for (int y = 0; y < side; ++y)
        std::copy_n(solid.data() + y * side, side, ink.data() + (y + 1) * stride + 1);
    auto passes = [&](int p) {
        const int ring = ink[p - stride] | (ink[p - stride + 1] << 1) | (ink[p + 1] << 2) |
                         (ink[p + stride + 1] << 3) | (ink[p + stride] << 4) | (ink[p + stride - 1] << 5) |
                         (ink[p - 1] << 6) | (ink[p - stride - 1] << 7);
        return thinning[ring];
    };
    std::vector<int> frontier, erased, next;
    for (int p = 0; p < int(ink.size()); ++p)
        if (ink[p] && passes(p))
            frontier.push_back(p);
    for (int pass = 1; !frontier.empty(); pass = 3 - pass) {
        erased.clear();
        next.clear();
        for (int p : frontier) {
            const int rule = passes(p);
            queued[p] = 0;
            if (rule & pass)
                erased.push_back(p);
            else if (rule) {
                next.push_back(p);
                queued[p] = 1;
            }
        }
        for (int p : erased)
            ink[p] = 0;
        for (int p : erased) {
            for (int delta : offsets) {
                const int q = p + delta;
                if (ink[q] && !queued[q]) {
                    queued[q] = 1;
                    next.push_back(q);
                }
            }
        }
        frontier.swap(next);
    }
    Plane result(side * side);
    for (int y = 0; y < side; ++y)
        std::copy_n(ink.data() + (y + 1) * stride + 1, side, result.data() + y * side);
    return result;
}

void straighten(Mask &active, const Plane &coverage, int cols, int rows) {
    for (int pass = 0; pass < 2; ++pass) {
        const Mask before = active;
        for (int y = 0; y + 1 < rows; ++y) {
            for (int x = 0; x + 1 < cols; ++x) {
                const int i = y * cols + x, j = i + cols;
                if (before[i] == before[j] || active[i] != active[j + 1] || active[i + 1] != active[j] ||
                    active[i] == active[i + 1])
                    continue;
                const int a = active[i] ? i + 1 : i, b = active[i] ? j : j + 1;
                const int fill = coverage[a] >= coverage[b] ? a : b;
                if (coverage[fill] > .10f)
                    active[fill] = 1;
            }
        }
    }
}

bool split_stroke(const std::vector<int> &pixels, const std::vector<int> &labels, int cols, int rows) {
    int first = 0;
    for (int p : pixels) {
        const int x = p % side * cols, y = p / side * rows;
        for (int v = y / side; v * side < y + rows; ++v)
            for (int u = x / side; u * side < x + cols; ++u) {
                const int label = labels[v * cols + u];
                if (!label)
                    continue;
                if (first && first != label)
                    return true;
                first = label;
            }
    }
    return false;
}

bool label_pieces(const Mask &active, int cols, int rows, std::vector<int> &labels) {
    const int count = components(active, cols, rows, labels);
    if (count <= 1)
        return false;
    std::vector<int> first_block(count + 1, cols * rows);
    for (int i = 0; i < cols * rows; ++i)
        if (labels[i]) {
            const int block = (i / cols / 2) * cols + i % cols / 2;
            first_block[labels[i]] = std::min(first_block[labels[i]], block);
        }
    for (int &label : labels)
        if (label)
            label = first_block[label] + 1;
    return true;
}

bool bridge(Mask &active, const std::vector<int> &labels, const Mask &touch, const Plane &cost, int first,
            int cols, int rows) {
    using Step = std::tuple<double, size_t, int>;
    std::vector<int> open;
    std::priority_queue<Step, std::vector<Step>, std::greater<Step>> queue;
    std::vector<double> distances(active.size(), std::numeric_limits<double>::infinity());
    std::vector<int> previous(active.size(), -1);
    for (int i = 0; i < cols * rows; ++i)
        if (touch[i] && labels[i] == first) {
            distances[i] = 0;
            queue.emplace(0, open.size(), i);
            open.push_back(i);
        }
    while (!queue.empty()) {
        const auto [distance, slot, p] = queue.top();
        queue.pop();
        if (slot >= open.size() || open[slot] != p)
            continue;
        const int moved = open.back();
        open.pop_back();
        if (slot < open.size()) {
            open[slot] = moved;
            queue.emplace(distances[moved], slot, moved);
        }
        if (touch[p] && labels[p] != first) {
            for (int i = p; i >= 0; i = previous[i])
                active[i] = 1;
            return true;
        }
        const int y = p / cols, x = p % cols;
        for (int v = std::max(0, y - 1); v <= std::min(rows - 1, y + 1); ++v) {
            for (int u = std::max(0, x - 1); u <= std::min(cols - 1, x + 1); ++u) {
                const int q = v * cols + u;
                const double next = distance + (active[q] ? 0.f : cost[q]);
                if (next < distances[q]) {
                    distances[q] = next;
                    previous[q] = p;
                    queue.emplace(next, open.size(), q);
                    open.push_back(q);
                }
            }
        }
    }
    return false;
}
}

Silhouette::Silhouette(const Source &source) : overlap(0) {
    if (source.alpha.size() != side * side)
        return;
    common.resize(side * side);
    Mask solid(side * side);
    double intersection = 0, total = 0;
    for (int i = 0; i < side * side; ++i) {
        const float a = source.alpha[i], b = source.alpha[i + side - 1 - 2 * (i % side)];
        solid[i] = a >= .5f;
        common[i] = std::min(a, b);
        intersection += common[i];
        total += std::max(a, b);
    }
    if (total > 0)
        overlap = intersection / total;
    spine = skeleton(solid);
    std::vector<int> labels;
    strokes.resize(components(solid, side, side, labels));
    for (int i = 0; i < side * side; ++i)
        if (labels[i])
            strokes[labels[i] - 1].pixels.push_back(i);
    for (auto &stroke : strokes) {
        const auto &pixels = stroke.pixels;
        int left = side, right = 0;
        for (int p : pixels) {
            left = std::min(left, p % side);
            right = std::max(right, p % side);
        }
        stroke.span = 1 + std::max(right - left, pixels.back() / side - pixels.front() / side);
    }
    std::stable_sort(strokes.begin(), strokes.end(),
                     [](const Stroke &a, const Stroke &b) { return a.pixels.size() > b.pixels.size(); });
}

void Silhouette::connect_strokes(Mask &active, int cols, int rows, float edge) const {
    std::vector<int> labels;
    if (strokes.empty() || !label_pieces(active, cols, rows, labels))
        return;
    const int size = cols * rows;
    Plane part, cost(size);
    Mask touch(size);
    for (const auto &stroke : strokes) {
        if (stroke.pixels.size() < 2)
            break;
        if (stroke.span * edge < side || !split_stroke(stroke.pixels, labels, cols, rows))
            continue;
        if (part.empty())
            part.resize(side * side);
        for (int p : stroke.pixels)
            part[p] = 1;
        const auto support = reduce(part, side, side, cols, rows);
        for (int p : stroke.pixels)
            part[p] = spine[p];
        const auto center = reduce(part, side, side, cols, rows);
        for (int p : stroke.pixels)
            part[p] = 0;
        for (int i = 0; i < size; ++i) {
            const float area = support[i];
            const float line = center[i] * side / edge;
            touch[i] = active[i] && area > .01f;
            cost[i] = area > 0 ? 1.f / (.32f + area + .45f * line) : std::numeric_limits<float>::infinity();
        }
        while (true) {
            int first = size + 1, last = 0;
            for (int i = 0; i < size; ++i)
                if (touch[i]) {
                    first = std::min(first, labels[i]);
                    last = std::max(last, labels[i]);
                }
            if (last <= first || !bridge(active, labels, touch, cost, first, cols, rows))
                break;
            if (!label_pieces(active, cols, rows, labels))
                return;
        }
    }
}

Mask Silhouette::render(const Plane &coverage, int cols, int rows) const {
    if (!valid_grid(cols, rows) || coverage.size() != size_t(cols) * rows || spine.empty())
        return {};
    const int size = cols * rows;
    const float edge = std::sqrt(float(size));
    const Plane line = reduce(spine, side, side, cols, rows);
    Mask active(size);
    for (int i = 0; i < size; ++i)
        active[i] = coverage[i] > .423f || (line[i] * side / edge > .34f && coverage[i] > .09f);
    if (std::none_of(active.begin(), active.end(), [](uint8_t bit) { return bit != 0; })) {
        const float peak = *std::max_element(coverage.begin(), coverage.end());
        for (int i = 0; i < size; ++i)
            active[i] = coverage[i] > 0 && coverage[i] >= peak - 1.e-6f;
    }
    straighten(active, coverage, cols, rows);
    const Plane shared = reduce(common, side, side, cols, rows);
    Plane bands(rows), match(size);
    for (int y = 0; y < rows; ++y) {
        float shared_sum = 0, union_sum = 0;
        for (int x = 0; x < cols; ++x) {
            const int i = y * cols + x, j = y * cols + cols - 1 - x;
            const float joined = std::max(1.e-6f, coverage[i] + coverage[j] - shared[i]);
            match[i] = shared[i] / joined;
            shared_sum += shared[i];
            union_sum += joined;
        }
        bands[y] = shared_sum / union_sum;
    }
    std::vector<std::pair<int, int>> pairs;
    for (int y = 0; y < rows; ++y) {
        const float band = bands[y];
        const double context =
            .25 * bands[std::max(0, y - 1)] + .5 * band + .25 * bands[std::min(rows - 1, y + 1)];
        const bool allow = (overlap >= .82 && band >= .72f) || (band >= .89f && context >= .76) ||
                           (band >= .80f && context >= .84 && overlap >= .68);
        for (int x = 0; x < cols / 2; ++x) {
            const int i = y * cols + x, j = y * cols + cols - 1 - x;
            const float both = std::min(coverage[i], coverage[j]);
            if (both <= .11f)
                continue;
            const float agreement = std::min(match[i], match[j]);
            const bool section = allow && agreement >= .55f && std::min(shared[i], shared[j]) >= .08f;
            const bool paired =
                agreement > .53f && both > .22f && band > .70f && std::abs(coverage[i] - coverage[j]) < .24f;
            const bool aligned = overlap > .95 && band > .82f && both >= .14f && agreement >= .25f;
            if (section || paired || aligned)
                pairs.emplace_back(i, j);
        }
    }
    auto mirror = [&] {
        for (auto [i, j] : pairs)
            active[i] = active[j] = active[i] | active[j];
    };
    mirror();
    connect_strokes(active, cols, rows, edge);
    mirror();
    return active;
}
}
