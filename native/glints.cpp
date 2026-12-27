#include "glints.hpp"
#include <optional>

namespace ttp {
namespace {
constexpr double pi = 3.14159265358979323846;
constexpr std::array<int, 10> radii{4, 7, 12, 18, 25, 32, 44, 60, 80, 104};
constexpr int rays = 24;
constexpr int inner_samples = 2 * rays;

struct Location {
    int y, x;
};

int reflect(int i) { return i < 0 ? -i : i < side ? i : 2 * side - 2 - i; }

Plane box_mean(const Plane &input, int radius) {
    Plane result(input.size());
    std::array<double, side> columns{};
    for (int y = -radius; y < radius; ++y)
        for (int x = 0; x < side; ++x)
            columns[x] += input[reflect(y) * side + x];
    const double scale = 1.0 / ((2 * radius + 1) * (2 * radius + 1));
    for (int y = 0; y < side; ++y) {
        const int top = reflect(y - radius) * side, bottom = reflect(y + radius) * side;
        for (int x = 0; x < side; ++x)
            columns[x] += input[bottom + x];
        double sum = 0;
        for (int x = -radius; x < radius; ++x)
            sum += columns[reflect(x)];
        for (int x = 0; x < side; ++x) {
            sum += columns[reflect(x + radius)];
            result[y * side + x] = float(sum * scale);
            sum -= columns[reflect(x - radius)];
        }
        for (int x = 0; x < side; ++x)
            columns[x] -= input[top + x];
    }
    return result;
}

Plane ellipse(const Plane &input, bool dilate) {
    constexpr int span[] = {0, 2, 3, 3, 3, 2, 0};
    Plane result = input;
    for (int dy = -3; dy <= 3; ++dy) {
        const int r = span[dy + 3];
        for (int dx = -r; dx <= r; ++dx) {
            if (!dx && !dy)
                continue;
            const int begin = std::max(0, -dx), end = std::min(side, side - dx);
            for (int y = std::max(0, -dy); y < std::min(side, side - dy); ++y) {
                const float *row = input.data() + (y + dy) * side;
                float *out = result.data() + y * side;
                for (int x = begin; x < end; ++x)
                    out[x] = dilate ? std::max(out[x], row[x + dx]) : std::min(out[x], row[x + dx]);
            }
        }
    }
    return result;
}

bool peak(const Source &src, int y, int x, float light) {
    for (int ry = std::max(0, y - 3); ry <= std::min(side - 1, y + 3); ++ry)
        for (int rx = std::max(0, x - 3); rx <= std::min(side - 1, x + 3); ++rx)
            if (src.values[ry * side + rx].l > light)
                return false;
    for (int ry = std::max(0, y - 6); ry <= std::min(side - 1, y + 6); ++ry)
        for (int rx = std::max(0, x - 6); rx <= std::min(side - 1, x + 6); ++rx)
            if (src.alpha[ry * side + rx] <= .05f)
                return false;
    return true;
}

struct Bounds {
    int top = side, bottom = 0, left = side, right = 0, count = 0, sy = 0, sx = 0;
    int first_block = side * side;

    void add(int y, int x) {
        first_block = std::min(first_block, (y / 2) * (side / 2) + x / 2);
        top = std::min(top, y);
        bottom = std::max(bottom, y);
        left = std::min(left, x);
        right = std::max(right, x);
        sy += y;
        sx += x;
        ++count;
    }

    int span() const { return std::max(bottom - top, right - left); }
};

std::vector<Location> local_peaks(const Source &src, const Plane &light, Plane &detail) {
    const Plane local = box_mean(light, 6);
    std::vector<int> possible;
    for (int i = 0; i < side * side; ++i)
        if (light[i] > .38f && light[i] - local[i] > .15f && local[i] < .56f &&
            peak(src, i / side, i % side, light[i]))
            possible.push_back(i);
    if (possible.empty())
        return {};
    detail = ellipse(ellipse(light, false), true);
    for (int i = 0; i < side * side; ++i)
        detail[i] = light[i] - detail[i];
    const Plane texture = box_mean(detail, 10);
    std::vector<uint8_t> mask(light.size());
    for (int i : possible)
        mask[i] = texture[i] < .19f * (light[i] - local[i]);
    std::vector<int> labels;
    const int count = components(mask, side, side, labels);
    std::vector<Bounds> bounds(count);
    for (int i : possible)
        if (mask[i])
            bounds[labels[i] - 1].add(i / side, i % side);
    std::sort(bounds.begin(), bounds.end(),
              [](const Bounds &a, const Bounds &b) { return a.first_block < b.first_block; });
    std::vector<Location> centers;
    for (const auto &b : bounds) {
        if (b.span() >= 9)
            continue;
        const int y = int(std::nearbyint(double(b.sy) / b.count));
        const int x = int(std::nearbyint(double(b.sx) / b.count));
        if (mask[y * side + x] && std::min({y, x, side - 1 - y, side - 1 - x}) >= 7)
            centers.push_back({y, x});
    }
    return centers;
}

float gaussian(const Plane &light, int y, int x) {
    constexpr float center = .40261996f, adjacent = .24420135f, far = .054488685f;
    float rows[5];
    for (int i = -2; i <= 2; ++i) {
        const float *row = light.data() + reflect(y + i) * side;
        rows[i + 2] = center * row[x] + adjacent * (row[reflect(x - 1)] + row[reflect(x + 1)]) +
                      far * (row[reflect(x - 2)] + row[reflect(x + 2)]);
    }
    return center * rows[2] + adjacent * (rows[1] + rows[3]) + far * (rows[0] + rows[4]);
}

float median(std::array<float, inner_samples> &values) {
    auto middle = values.begin() + inner_samples / 2;
    std::nth_element(values.begin(), middle, values.end());
    return .5f * (*middle + *std::max_element(values.begin(), middle));
}

struct Ring {
    std::array<float, rays> outer{};
    double spread = 0, mean = 0;
    float dim = 0;
};

auto ring_offsets() {
    std::array<std::array<Location, rays>, radii.size()> offsets;
    for (int j = 0; j < rays; ++j) {
        const double angle = j * pi / 12.0;
        for (int i = 0; i < int(radii.size()); ++i)
            offsets[i][j] = {int(std::nearbyint(radii[i] * std::sin(angle))),
                             int(std::nearbyint(radii[i] * std::cos(angle)))};
    }
    return offsets;
}

struct Spot {
    double y, x, width, opacity;
};

std::optional<Spot> measure(const Source &src, Location p, float base, float diff, float opacity) {
    constexpr int size = 13, half = size / 2;
    const float floor = std::max(.32f, 1.f - .48f / diff);
    std::vector<uint8_t> mask(size * size);
    std::array<float, size * size> relative;
    const int start = (p.y - half) * side + p.x - half;
    for (int i = 0; i < size * size; ++i) {
        const int k = start + i / size * side + i % size;
        relative[i] = unit((src.values[k].l - base) / diff);
        mask[i] = relative[i] > floor;
    }
    std::vector<int> labels;
    components(mask, size, size, labels);
    const int center = labels[size * size / 2];
    Bounds bounds;
    float area = 0, coverage = 0;
    double sy = 0, sx = 0, total = 0;
    for (int i = 0; i < size * size; ++i) {
        if (labels[i] != center)
            continue;
        const int y = i / size, x = i % size;
        if (y == 0 || y == size - 1 || x == 0 || x == size - 1)
            return {};
        bounds.add(y, x);
        const float mass = relative[i] * relative[i];
        const double focus = (mass * mass) * (mass * mass);
        area += mass;
        coverage += mass * src.alpha[start + y * side + x];
        sy += (y - half) * focus;
        sx += (x - half) * focus;
        total += focus;
    }
    if (bounds.count < 2 || bounds.count > 45 || area < 1.35 ||
        bounds.span() * bounds.span() > 4 * bounds.count)
        return {};
    return Spot{p.y + .5 + sy / total, p.x + .5 + sx / total, std::sqrt(double(area)),
                std::min(1.f, coverage / area / opacity)};
}

bool busy(const Plane &detail, Location p, float diff) {
    const int top = std::max(0, p.y - 24), bottom = std::min(side, p.y + 25);
    const int left = std::max(0, p.x - 24), right = std::min(side, p.x + 25);
    int count = 0;
    for (int y = top; y < bottom; ++y)
        for (int x = left; x < right; ++x)
            count += detail[y * side + x] > .40f * diff;
    return count > .05 * (bottom - top) * (right - left);
}

struct Candidate {
    double score;
    Glint point;
};

std::optional<Candidate> inspect(const Source &src, const Plane &light, const Plane &detail, Location p) {
    static const auto offsets = ring_offsets();
    const Lab ink = src.values[p.y * side + p.x];
    if (std::sqrt(ink.a * ink.a + ink.b * ink.b) >= .105f)
        return {};
    std::array<float, inner_samples> l, a, b, alpha;
    for (int i = 0; i < inner_samples; ++i) {
        const Location d = offsets[i / rays][i % rays];
        const int k = (p.y + d.y) * side + p.x + d.x;
        if (src.alpha[k] <= .35f)
            return {};
        l[i] = light[k];
        a[i] = src.values[k].a;
        b[i] = src.values[k].b;
        alpha[i] = src.alpha[k];
    }
    const float base = median(l), diff = ink.l - base;
    if (base >= .46f || diff <= .21f)
        return {};
    const float ca = median(a), cb = median(b);
    if (std::sqrt(ca * ca + cb * cb) > .08f || busy(detail, p, diff))
        return {};
    const auto spot = measure(src, p, base, diff, median(alpha));
    if (!spot)
        return {};
    std::array<Ring, radii.size()> rings;
    int stable = 0, stop = -1;
    double depth = 0;
    for (int i = 0; i < int(radii.size()); ++i) {
        Ring &ring = rings[i];
        int visible = 0, bright = 0;
        float sum = 0;
        for (int j = 0; j < rays; ++j) {
            const int y = p.y + offsets[i][j].y, x = p.x + offsets[i][j].x;
            if (y < 0 || y >= side || x < 0 || x >= side || src.alpha[y * side + x] <= .35f)
                continue;
            const float value = gaussian(light, y, x) - base;
            ring.outer[j] = value;
            ++visible;
            sum += value;
            bright += value > .06f;
            ring.dim += unit((.19f - value) / .10f);
            if (i < 2)
                stable += std::abs(value) < .13f;
        }
        ring.dim /= rays;
        ring.spread = visible < 15 ? 0 : double(bright) / visible;
        ring.mean = double(sum) / std::max(1, visible);
        if (i > 0 && radii[i - 1] >= 18 && std::min(ring.spread, rings[i - 1].spread) >= .75) {
            depth = .5 * (ring.mean + rings[i - 1].mean);
            if (depth >= .17) {
                stop = i - 1;
                break;
            }
        }
    }
    const double stability = double(stable) / inner_samples;
    if (stop < 0 || stability < .45 || (radii[stop] > 32 && stability <= .84))
        return {};
    double dim = 1, radius = radii[0];
    for (int i = 1; i <= stop + 1; ++i) {
        dim = std::min(dim, double(rings[i].dim));
        radius += (radii[i] - radii[i - 1]) * dim;
    }
    if (spot->width < .05 * radius)
        return {};
    int bright = 0;
    for (int j = 0; j < rays; ++j) {
        for (int i = 0; i <= stop + 1; ++i) {
            if (radii[i] > spot->width && radii[i] <= .7 * radius && rings[i].outer[j] > .13f) {
                ++bright;
                break;
            }
        }
    }
    if (bright > rays / 2)
        return {};
    const double strength = .30 + .10 * std::clamp((depth - .15) / .15, 0., 1.);
    return Candidate{diff * stability,
                     {spot->y / side, spot->x / side, ink, base, spot->width / side, radius / side,
                      spot->opacity, strength}};
}
}

std::vector<Glint> glints(const Source &source) {
    Plane light(source.values.size()), detail;
    std::transform(source.values.begin(), source.values.end(), light.begin(), [](Lab c) { return c.l; });
    std::vector<Candidate> candidates;
    for (Location p : local_peaks(source, light, detail))
        if (auto candidate = inspect(source, light, detail, p))
            candidates.push_back(*candidate);
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const Candidate &a, const Candidate &b) { return a.score > b.score; });
    std::vector<Glint> best;
    for (const auto &candidate : candidates) {
        const Glint &p = candidate.point;
        const bool nearby = std::any_of(best.begin(), best.end(), [&](const Glint &q) {
            return std::hypot(p.y - q.y, p.x - q.x) < std::max(12.0 / side, q.radius);
        });
        if (!nearby)
            best.push_back(p);
    }
    return best;
}

void keep_glints(Pixels &view, int cols, int rows, const std::vector<Glint> &points) {
    const double edge = std::sqrt(double(cols) * rows);
    std::vector<Location> used;
    for (const Glint &p : points) {
        const double radius = edge * p.radius, area = pi * (radius * radius);
        if (area <= 1.5)
            continue;
        const int y = int(p.y * rows), x = int(p.x * cols);
        Pixel &cell = view[y * cols + x];
        if (!cell[3] || std::any_of(used.begin(), used.end(), [&](Location q) {
                return std::max(std::abs(y - q.y), std::abs(x - q.x)) <= 1;
            }))
            continue;
        const Lab current = color(cell);
        const double span = std::min(1., edge * p.width);
        const double share = p.strength + (1. - p.strength) * span;
        const float target = float(p.base + share * (p.ink.l - p.base));
        if (current.l >= target)
            continue;
        float support = 0;
        for (int r = std::max(0, y - 1); r <= std::min(rows - 1, y + 1); ++r) {
            for (int c = std::max(0, x - 1); c <= std::min(cols - 1, x + 1); ++c) {
                const Pixel &neighbor = view[r * cols + c];
                if ((r != y || c != x) && neighbor[3])
                    support += unit((float(p.base + .19) - color(neighbor).l) / .10f);
            }
        }
        const double room = std::min({1., (area - 1.5) / .95, support * .55});
        if (room <= 0)
            continue;
        const float amount = float(room * p.opacity) * (target - current.l) / (p.ink.l - current.l);
        const RGB rgb = to_rgb(mix(current, p.ink, amount));
        std::copy(rgb.begin(), rgb.end(), cell.begin());
        used.push_back({y, x});
    }
}
}
