#include "features.hpp"
#include <utility>

namespace ttp {
namespace {
constexpr int area = side * side;
constexpr double pi = 3.14159265358979323846;
using Mask = std::vector<uint8_t>;

float chroma(Lab p) { return std::sqrt(p.a * p.a + p.b * p.b); }

void recolor(Pixel &slot, RGB ink) { std::copy(ink.begin(), ink.end(), slot.begin()); }

Plane interior_distance(const Mask &mask) {
    constexpr int stride = side + 4;
    Plane distance(stride * stride);
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x)
            if (mask[y * side + x])
                distance[(y + 2) * stride + x + 2] = side;
    for (int step : {1, -1}) {
        const int row = step * stride;
        for (int j = 0; j < side; ++j) {
            int y = step == 1 ? j + 2 : side + 1 - j;
            int i = y * stride + (step == 1 ? 2 : side + 1);
            for (int x = 0; x < side; ++x, i += step) {
                if (distance[i] <= 1)
                    continue;
                float axis = std::min(distance[i - step], distance[i - row]);
                float diagonal = std::min(distance[i - row - 1], distance[i - row + 1]);
                float knight = std::min(std::min(distance[i - row - 2], distance[i - row + 2]),
                                        std::min(distance[i - 2 * row - 1], distance[i - 2 * row + 1]));
                distance[i] = std::min({distance[i], axis + 1, diagonal + 1.4f, knight + 2.1969f});
            }
        }
    }
    Plane result(area);
    for (int y = 0; y < side; ++y)
        std::copy_n(distance.data() + (y + 2) * stride + 2, side, result.data() + y * side);
    return result;
}

Plane context(const Plane &field) {
    constexpr int n = 72, radius = 15;
    constexpr double sigma = 3.6;
    Plane small = reduce(field, side, side, n, n);
    std::array<double, 2 * radius + 1> kernel;
    double total = 0;
    for (int i = -radius; i <= radius; ++i) {
        kernel[i + radius] = std::exp(-.5 * i * i / (sigma * sigma));
        total += kernel[i + radius];
    }
    for (double &k : kernel)
        k /= total;
    Plane next(n * n);
    for (int pass = 0; pass < 2; ++pass) {
        for (int y = 0; y < n; ++y) {
            for (int x = 0; x < n; ++x) {
                double sum = 0;
                for (int k = std::max(0, x - radius); k <= std::min(n - 1, x + radius); ++k)
                    sum += small[y * n + k] * kernel[k - x + radius];
                next[x * n + y] = float(sum);
            }
        }
        small.swap(next);
    }
    Plane result(area);
    for (int y = 0; y < side; ++y) {
        float sy = (y + .5f) * n / side - .5f;
        int iy = int(std::floor(sy));
        const auto *a = small.data() + bound(iy, n) * n;
        const auto *b = small.data() + bound(iy + 1, n) * n;
        float fy = sy - iy;
        for (int x = 0; x < side; ++x) {
            float sx = (x + .5f) * n / side - .5f;
            int ix = int(std::floor(sx));
            int left = bound(ix, n), right = bound(ix + 1, n);
            float fx = sx - ix;
            float top = a[left] * (1 - fx) + a[right] * fx;
            float bottom = b[left] * (1 - fx) + b[right] * fx;
            result[y * side + x] = top * (1 - fy) + bottom * fy;
        }
    }
    return result;
}

struct Peak {
    int x, y;
    float radius;
    double score;
    RGB ink;
};

template <typename T, size_t N> float median(std::array<T, N> &values) {
    auto middle = values.begin() + N / 2;
    std::nth_element(values.begin(), middle, values.end());
    return .5f * (*middle + *std::max_element(values.begin(), middle));
}

bool measure(Peak &peak, const Source &source) {
    constexpr int count = 32;
    constexpr double scales[] = {.45, .85, 1.4, 1.9, 2.4, 3.1};
    static const auto ring = [] {
        std::array<std::array<double, 2>, count> directions;
        for (int i = 0; i < count; ++i) {
            double angle = i * pi / 16;
            directions[i] = {std::cos(angle), std::sin(angle)};
        }
        return directions;
    }();
    auto index = [&](int scale, int i) {
        double radius = peak.radius * scales[scale];
        int x = int(std::nearbyint(peak.x + radius * ring[i][0]));
        int y = int(std::nearbyint(peak.y + radius * ring[i][1]));
        return bound(y, side) * side + bound(x, side);
    };
    std::array<float, count * 2> inner;
    std::array<std::array<uint8_t, count>, 3> rgb;
    for (int i = 0; i < count; ++i) {
        int k = index(0, i);
        inner[i] = source.values[k].l;
        inner[i + count] = source.values[index(1, i)].l;
        for (int c = 0; c < 3; ++c)
            rgb[c][i] = source.pixels[k][c];
    }
    float base = median(inner);
    for (int s = 2; s < 6; ++s) {
        double weighted = 0, coverage = 0;
        int hits = 0;
        for (int i = 0; i < count; ++i) {
            int k = index(s, i);
            float alpha = source.alpha[k], contrast = source.values[k].l - base;
            hits += contrast > .2f && alpha > .7f;
            weighted += contrast * alpha;
            coverage += alpha;
        }
        if (coverage / count > .82)
            peak.score = std::max(peak.score, std::pow(double(hits) / count, 1.5) * float(weighted / count));
    }
    if (peak.score < .37)
        return false;
    for (int c = 0; c < 3; ++c)
        peak.ink[c] = uint8_t(std::nearbyint(median(rgb[c])));
    return true;
}

bool local_peak(const Plane &distance, int i) {
    if (distance[i] < side * .0063f)
        return false;
    int x = i % side, y = i / side;
    for (int j = std::max(0, y - 2); j <= std::min(side - 1, y + 2); ++j)
        for (int k = std::max(0, x - 2); k <= std::min(side - 1, x + 2); ++k)
            if (distance[j * side + k] > distance[i])
                return false;
    return true;
}

std::vector<Peak> dark_peaks(const Source &source) {
    Mask mask(area);
    for (int i = 0; i < area; ++i)
        mask[i] = source.alpha[i] > .78f && source.values[i].l < .46f;
    Plane distance = interior_distance(mask);
    for (int i = 0; i < area; ++i)
        mask[i] = local_peak(distance, i);
    std::vector<int> labels;
    int count = components(mask, side, side, labels);
    if (count < 2)
        return {};
    struct Center {
        int x = 0, y = 0, size = 0;
    };
    std::vector<Center> centers(count);
    for (int i = 0; i < area; ++i) {
        if (!labels[i])
            continue;
        auto &p = centers[labels[i] - 1];
        p.x += i % side;
        p.y += i / side;
        ++p.size;
    }
    std::vector<Peak> peaks;
    for (auto p : centers) {
        int x = int(std::nearbyint(double(p.x) / p.size));
        int y = int(std::nearbyint(double(p.y) / p.size));
        Peak candidate{x, y, distance[y * side + x], 0, {}};
        if (measure(candidate, source))
            peaks.push_back(candidate);
    }
    std::stable_sort(peaks.begin(), peaks.end(),
                     [](const Peak &a, const Peak &b) { return a.score > b.score; });
    if (peaks.size() > 80)
        peaks.resize(80);
    return peaks;
}
}

std::optional<Features::Pair> Features::dark_pair(const Source &source) {
    std::vector<Mark> marks;
    std::optional<Pair> best;
    double confidence = .32;
    for (auto peak : dark_peaks(source)) {
        Mark b{(peak.x + .5) / side, (peak.y + .5) / side, peak.radius / side, peak.score, peak.ink};
        if (std::any_of(marks.begin(), marks.end(),
                        [&](const Mark &a) { return std::hypot(a.x - b.x, a.y - b.y) < 1.8 * a.radius; }))
            continue;
        for (const auto &a : marks) {
            double dx = std::abs(a.x - b.x), dy = std::abs(a.y - b.y);
            double larger = std::max(a.radius, b.radius);
            if (dx < 3.2 * larger || dx > .38 || dy >= .35 * dx)
                continue;
            double ratio = std::min(a.radius, b.radius) / larger;
            if (ratio < .56 || std::sqrt(squared(from_rgb(a.ink) - from_rgb(b.ink))) > .13f)
                continue;
            double strength = std::min(a.quality, b.quality) * std::sqrt(ratio) * std::exp(-1.2 * dy / dx);
            if (strength > confidence) {
                confidence = strength;
                best = a.x < b.x ? Pair{a, b} : Pair{b, a};
            }
        }
        marks.push_back(b);
    }
    return best;
}

std::vector<Features::Accent> Features::accents(const Source &source) {
    const Plane &alpha = source.alpha;
    const Grid &values = source.values;
    int opaque = int(std::count_if(alpha.begin(), alpha.end(), [](float a) { return a > .75f; }));
    if (!opaque)
        return {};
    Plane density = context(alpha), a(area), b(area);
    for (int i = 0; i < area; ++i) {
        a[i] = alpha[i] * values[i].a;
        b[i] = alpha[i] * values[i].b;
    }
    a = context(a);
    b = context(b);
    Mask islands(area);
    Plane signal(area), distance(area);
    for (int i = 0; i < area; ++i) {
        if (alpha[i] <= .73f)
            continue;
        float scale = std::max(.025f, density[i]);
        distance[i] = chroma(values[i] - Lab{0, a[i] / scale, b[i] / scale});
        signal[i] = distance[i] * std::min(1.f, chroma(values[i]) / .1f) * alpha[i];
        islands[i] = signal[i] > .09f;
    }
    std::vector<int> labels;
    int count = components(islands, side, side, labels);
    if (!count)
        return {};
    std::vector<std::vector<Sample>> groups(count);
    Plane inside = interior_distance(islands);
    for (int i = 0; i < area; ++i)
        if (labels[i])
            groups[labels[i] - 1].push_back({i, (inside[i] + .25f) * signal[i]});
    std::vector<Accent> result;
    for (auto &samples : groups) {
        double fraction = double(samples.size()) / area;
        if (fraction < .00025 || fraction > .042)
            continue;
        float radius = 0;
        double sum = 0;
        int x0 = side, y0 = side;
        for (auto p : samples) {
            radius = std::max(radius, inside[p.index]);
            sum += p.weight;
            x0 = std::min(x0, p.index % side);
            y0 = std::min(y0, p.index / side);
        }
        double compact = std::min(1., pi * (radius - .25) * (radius - .25) / samples.size());
        if (compact < .15)
            continue;
        Lab ink{};
        double difference = 0, surrounding = 0, x = 0, y = 0;
        for (auto &p : samples) {
            p.weight /= float(sum);
            ink = ink + values[p.index] * p.weight;
            difference += p.weight * distance[p.index];
            surrounding += p.weight * density[p.index];
            x += p.weight * (p.index % side - x0);
            y += p.weight * (p.index / side - y0);
        }
        double strength =
            std::pow(difference / .16, 1.25) * std::min(1., compact / .46) * std::min(1., surrounding / .58);
        if (strength < .4)
            continue;
        double spread = 0;
        for (auto p : samples)
            spread += p.weight * chroma(values[p.index] - ink);
        if (spread > .063)
            continue;
        int similar = 0;
        for (int i = 0; i < area && similar <= .08 * opaque; ++i) {
            if (alpha[i] > .75f) {
                Lab delta = values[i] - ink;
                similar += delta.a * delta.a + delta.b * delta.b < .0025f;
            }
        }
        if (similar > .08 * opaque)
            continue;
        double priority = std::sqrt(.065 / (fraction * strength));
        result.push_back(
            {(x0 + .5 + float(x)) / side, (y0 + .5 + float(y)) / side, priority, ink, std::move(samples)});
    }
    std::stable_sort(result.begin(), result.end(),
                     [](const Accent &l, const Accent &r) { return l.priority < r.priority; });
    return result;
}

void Features::preserve(Pixels &view, int cols, int rows, double edge) const {
    Grid values(view.size());
    std::vector<int> active;
    for (int i = 0; i < cols * rows; ++i) {
        if (!view[i][3])
            continue;
        active.push_back(i);
        values[i] = color(view[i]);
    }
    int remaining = std::max(1, int(std::nearbyint(.05 * active.size())));
    Mask used(view.size());
    Plane support(area);
    float cell_area = float(double(area) / (cols * rows));
    for (const auto &point : points) {
        if (point.priority > edge || !remaining)
            break;
        auto distance = [&](int i) {
            return std::hypot(i % cols + .5 - point.x * cols, i / cols + .5 - point.y * rows);
        };
        bool present = false;
        float nearest = .11f;
        Lab ink = point.ink;
        for (int i : active) {
            Lab delta = values[i] - point.ink;
            float difference = chroma(delta);
            if (difference < .072f && distance(i) < 1.06) {
                present = true;
                break;
            }
            if (difference >= .055f)
                continue;
            float error = std::sqrt(squared(delta));
            if (error < nearest) {
                nearest = error;
                ink = values[i];
            }
        }
        if (present)
            continue;
        for (auto p : point.samples)
            support[p.index] = p.weight;
        Plane mass = reduce(support, side, side, cols, rows);
        for (auto p : point.samples)
            support[p.index] = 0;
        double best = -1;
        int slot = -1;
        for (int i : active) {
            float weight = mass[i] * cell_area;
            if (weight <= .085f || values[i].l < point.ink.l - .18f)
                continue;
            double d = distance(i);
            double quality = weight - .20 * d;
            if (d < .90 && quality > best) {
                best = quality;
                slot = i;
            }
        }
        if (best < .03 || used[slot])
            continue;
        recolor(view[slot], to_rgb(ink));
        used[slot] = true;
        --remaining;
    }
}

void Features::reinforce(Pixels &view, int cols, int rows, double edge) const {
    Mask used(view.size());
    for (const auto &point : points) {
        if (point.priority > edge)
            break;
        int slot = int(point.y * rows) * cols + int(point.x * cols);
        if (used[slot] || !view[slot][3])
            continue;
        Lab now = color(view[slot]), ink = point.ink;
        float dot = now.a * ink.a + now.b * ink.b;
        if (dot < .12f * (ink.a * ink.a + ink.b * ink.b))
            continue;
        if (chroma(now - ink) > .172f || std::abs(now.l - ink.l) > .31f || chroma(now) > .9f * chroma(ink))
            continue;
        float amount = .65f * unit((edge / point.priority - .7) / 1.6);
        recolor(view[slot], to_rgb(mix(now, ink, amount)));
        used[slot] = true;
    }
}

void Features::keep_marks(Pixels &view, int cols, int rows, double edge) const {
    if (!pair)
        return;
    const auto &[a, b] = *pair;
    if ((b.x - a.x) * cols < 1.38 || std::min(a.radius, b.radius) * edge < .091)
        return;
    struct Cell {
        int slot;
        double dx, dy;
    };
    auto candidates = [&](const Mark &mark) {
        std::vector<Cell> cells;
        double x = mark.x * cols, y = mark.y * rows;
        for (int j = std::max(0, int(y) - 1); j <= std::min(rows - 1, int(y) + 1); ++j) {
            for (int i = std::max(0, int(x) - 1); i <= std::min(cols - 1, int(x) + 1); ++i) {
                int slot = j * cols + i;
                double dx = i + .5 - x, dy = j + .5 - y;
                if (view[slot][3] && std::hypot(dx, dy) < 1.03)
                    cells.push_back({slot, dx, dy});
            }
        }
        return cells;
    };
    auto left = candidates(a), right = candidates(b);
    double best = 0;
    int first = -1, second = -1;
    for (auto p : left) {
        for (auto q : right) {
            if (q.slot % cols - p.slot % cols < 2)
                continue;
            double dx = q.dx - p.dx, dy = q.dy - p.dy;
            double loss = p.dy * p.dy + p.dx * p.dx + q.dy * q.dy + q.dx * q.dx + .25 * (dy * dy + dx * dx);
            if (first < 0 || loss < best) {
                best = loss;
                first = p.slot;
                second = q.slot;
            }
        }
    }
    if (first < 0)
        return;
    auto paint = [&](int slot, RGB ink) {
        Lab now = color(view[slot]);
        if (now.l > from_rgb(ink).l + .16f && chroma(now) < .175f)
            recolor(view[slot], ink);
    };
    paint(first, a.ink);
    paint(second, b.ink);
}

Features::Features(const Source &source) : pair(dark_pair(source)), points(accents(source)) {}

void Features::apply(Pixels &view, int cols, int rows) const {
    double edge = std::sqrt(double(cols) * rows);
    if (!points.empty() && points.front().priority <= edge) {
        preserve(view, cols, rows, edge);
        reinforce(view, cols, rows, edge);
    }
    keep_marks(view, cols, rows, edge);
}
}
