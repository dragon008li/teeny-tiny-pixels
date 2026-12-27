#include "bands.hpp"
#include <limits>
#include <numeric>

namespace ttp {
namespace {
using namespace guidance;
using Color = std::array<double, 3>;

struct Sample {
    Color value{};
    double mass = 0;

    void add(const Color &c, double weight) {
        mass += weight;
        for (int k = 0; k < 3; ++k)
            value[k] += c[k] * weight;
    }

    Color mean() const { return {value[0] / mass, value[1] / mass, value[2] / mass}; }
};

double distance(const Color &a, const Color &b) {
    constexpr Color weight{.91f, 1.20f, 1.20f};
    double d = 0;
    for (int k = 0; k < 3; ++k) {
        double delta = (a[k] - b[k]) * weight[k];
        d += delta * delta;
    }
    return d;
}

int nearest(const Color &value, const std::vector<Color> &colors) {
    int best = 0;
    double low = distance(value, colors[0]);
    for (int i = 1; i < int(colors.size()); ++i) {
        double d = distance(value, colors[i]);
        if (d < low) {
            best = i;
            low = d;
        }
    }
    return best;
}

std::vector<Color> cluster(const std::vector<Sample> &bins) {
    auto first = std::max_element(bins.begin(), bins.end(), [](auto &a, auto &b) { return a.mass < b.mass; });
    std::vector<Color> colors{first->value};
    std::vector<double> error(bins.size(), std::numeric_limits<double>::infinity());
    const double penalty = .33 * .0019 * std::pow(8. / 5, .55);
    const double stop = .234 * std::sqrt(.33) / (1. + .103 * 5);
    while (colors.size() < bins.size() && colors.size() < max_inks) {
        int pick = -1;
        double best = 0;
        for (int i = 0; i < int(bins.size()); ++i) {
            error[i] = std::min(error[i], distance(bins[i].value, colors.back()));
            if (error[i] <= stop * stop)
                continue;
            double score = std::pow(bins[i].mass, .71) * error[i];
            if (score > best) {
                best = score;
                pick = i;
            }
        }
        if (best < penalty)
            break;
        colors.push_back(bins[pick].value);
    }
    for (int pass = 0; pass < 6; ++pass) {
        std::array<Sample, max_inks> sums{};
        for (const auto &bin : bins)
            sums[nearest(bin.value, colors)].add(bin.value, bin.mass);
        std::vector<Color> next;
        double change = 0;
        for (int j = 0; j < int(colors.size()); ++j) {
            if (sums[j].mass <= 1.e-10)
                continue;
            auto value = sums[j].mean();
            for (int k = 0; k < 3; ++k)
                change = std::max(change, std::abs(value[k] - colors[j][k]));
            next.push_back(value);
        }
        if (next.size() == colors.size() && change < 1.e-5)
            break;
        colors.swap(next);
    }
    return colors;
}

void blend(Model &model, const Grid &colors, const std::array<double, max_inks> &mass) {
    const int n = int(colors.size());
    std::array<int, max_inks> order{}, owner{};
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.begin() + n,
              [&](int a, int b) { return mass[a] == mass[b] ? a < b : mass[a] > mass[b]; });
    owner.fill(-1);
    Weights depth{};
    std::array<std::array<float, 5>, max_inks> axes{};
    for (int j = 0; j < n; ++j) {
        auto p = colors[j];
        depth[j] = std::sqrt(p.a * p.a + p.b * p.b);
        float norm = .06f + depth[j];
        axes[j] = {.70f * p.l, .88f * p.a, .88f * p.b, p.a / norm * .26f, p.b / norm * .26f};
    }
    constexpr float threshold = float(.088 * 1.54 / (1. + .066 * 5));
    for (int i = 0; i < n; ++i) {
        int j = order[i];
        if (owner[j] >= 0)
            continue;
        for (int k = 0; k < n; ++k) {
            if (owner[k] >= 0)
                continue;
            float d = 0;
            for (int axis = 0; axis < 5; ++axis) {
                float diff = axes[j][axis] - axes[k][axis];
                d += diff * diff;
            }
            if (std::sqrt(d) < threshold || (colors[k].l < .24f && colors[j].l < .24f))
                owner[k] = j;
        }
    }
    std::array<Sample, max_inks> sums{};
    std::array<int, max_inks> index{};
    for (int j = 0; j < n; ++j) {
        auto c = colors[j];
        sums[owner[j]].add({c.l, c.a, c.b}, mass[j] * (1.f + .5f * depth[j] + .45f * c.l));
    }
    for (int j = 0; j < n; ++j) {
        if (sums[j].mass <= 0)
            continue;
        auto c = colors[j];
        auto m = sums[j].mean();
        index[j] = model.size();
        model.colors.push_back(
            {float(.3f * c.l + .7 * m[0]), float(.3f * c.a + .7 * m[1]), float(.3f * c.b + .7 * m[2])});
        model.palette.push_back(pixel(model.colors.back()));
    }
    for (int &j : model.labels)
        if (j >= 0)
            j = index[owner[j]];
}

bool describe(const Source &src, Model &model) {
    constexpr int area = side * side;
    if (src.alpha.size() != area || src.pixels.size() != area || src.values.size() != area)
        return false;
    std::vector<int> keys(area, -1);
    std::vector<int> lookup(32 * 48 * 48, -1);
    std::vector<Sample> samples;
    int left = side, right = -1, top = side, bottom = -1;
    for (int i = 0; i < area; ++i) {
        if (src.pixels[i][3] >= 40) {
            left = std::min(left, i % side);
            right = std::max(right, i % side);
            top = std::min(top, i / side);
            bottom = i / side;
        }
        float a = src.alpha[i];
        if (a <= 1.e-3f)
            continue;
        auto c = src.values[i];
        if (!(a <= 1 && std::abs(c.l) <= 1.01f && std::abs(c.a) <= 1 && std::abs(c.b) <= 1))
            return false;
        const auto quantize = [](float v, double step) { return int(std::nearbyint(float(v / step))); };
        int key = (quantize(c.l, .034) * 48 + quantize(c.a, .025) + 24) * 48 + quantize(c.b, .025) + 24;
        if (key < 0 || key >= int(lookup.size()))
            return false;
        int &slot = lookup[key];
        if (slot < 0) {
            slot = int(samples.size());
            samples.emplace_back();
        }
        samples[slot].add({c.l, c.a, c.b}, a);
        keys[i] = key;
    }
    if (right < left || samples.empty())
        return false;
    std::vector<Sample> bins;
    bins.reserve(samples.size());
    for (int &i : lookup) {
        if (i < 0)
            continue;
        const auto &sample = samples[i];
        i = int(bins.size());
        bins.push_back({sample.mean(), sample.mass * (25. / area)});
    }
    auto centers = cluster(bins);
    Grid colors;
    for (auto c : centers)
        colors.push_back({float(c[0]), float(c[1]), float(c[2])});
    for (int &i : lookup)
        if (i >= 0)
            i = nearest(bins[i].value, centers);
    std::array<double, max_inks> mass{};
    for (int i = 0; i < area; ++i)
        if (keys[i] >= 0)
            mass[lookup[keys[i]]] += src.alpha[i];
    model.width = right - left + 1;
    model.height = bottom - top + 1;
    model.alpha.reserve(model.width * model.height);
    model.labels.reserve(model.width * model.height);
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right; ++x) {
            int i = y * side + x;
            model.alpha.push_back(src.alpha[i]);
            model.labels.push_back(keys[i] < 0 ? -1 : lookup[keys[i]]);
        }
    }
    blend(model, colors, mass);
    return model.size() > 0;
}

template <class T> T support_sum(const std::array<T, max_inks> &weights, int n) {
    if (n < 8)
        return std::accumulate(weights.begin(), weights.begin() + n, T{});
    T first = (weights[0] + weights[1]) + (weights[2] + weights[3]);
    T next = (weights[4] + weights[5]) + (weights[6] + weights[7]);
    return std::accumulate(weights.begin() + 8, weights.begin() + n, first + next);
}

struct Support {
    float mass = 0;
    Weights shares{};
    std::array<double, max_inks> scores{};

    float minimum() const { return std::min(.05f, .75f * *std::max_element(shares.begin(), shares.end())); }
};

std::vector<Support> support(const Model &model, int width) {
    constexpr double weight[]{.12, .5, 1., .5, .12};
    std::vector<Support> cells(5 * width);
    for (int j = 0; j < model.size(); ++j) {
        auto totals = model.coverage(j, width * 5, 5);
        for (int k = 0; k < int(cells.size()); ++k) {
            for (int x = 0; x < 5; ++x) {
                float value = totals[5 * k + x];
                cells[k].scores[j] += weight[x] * value;
                cells[k].shares[j] += value;
            }
        }
    }
    for (auto &cell : cells) {
        double emphasis = support_sum(cell.scores, model.size());
        float total = support_sum(cell.shares, model.size());
        cell.mass = total / 5.f;
        for (int j = 0; j < model.size(); ++j) {
            auto p = model.colors[j];
            float depth = std::min(1.f, std::sqrt(p.a * p.a + p.b * p.b) / .125f);
            double centered = cell.scores[j] / std::max(.01, emphasis);
            cell.shares[j] /= std::max(.01f, total);
            cell.scores[j] = (.7 * centered + .3f * cell.shares[j]) * (.9f + .38f * depth);
        }
    }
    return cells;
}

bool anchors(const Model &model, Path &primary) {
    auto rows = support(model, 1);
    const int n = model.size(), columns = 5 * n;
    std::array<double, max_inks> bonus{};
    for (const auto &row : rows) {
        if (row.mass <= 0)
            return false;
        for (int j = 0; j < n; ++j)
            bonus[j] = std::max(bonus[j], .28 * std::min(1., row.scores[j] / .24));
    }
    std::array<double, 5> u{};
    std::array<double, 5 * max_inks> v{};
    std::array<int, 5 * max_inks> owner{};
    owner.fill(-1);
    Path assigned{};
    for (int start = 0; start < 5; ++start) {
        std::array<double, 5 * max_inks> cost{};
        cost.fill(std::numeric_limits<double>::infinity());
        std::array<int, 5 * max_inks> prior{}, free{};
        for (int i = 0; i < columns; ++i)
            free[i] = columns - 1 - i;
        int row = start, remaining = columns, end = -1;
        double length = 0;
        while (end < 0) {
            const auto &cell = rows[row];
            float low = cell.minimum();
            int best = 0;
            for (int k = 0; k < remaining; ++k) {
                int col = free[k], j = col % n;
                double score = cell.shares[j] < low ? -1.e6 : cell.scores[j] + (col < n ? bonus[j] : 0.);
                double d = length - score - u[row] - v[col];
                if (d < cost[col]) {
                    cost[col] = d;
                    prior[col] = row;
                }
                if (cost[col] < cost[free[best]] || (cost[col] == cost[free[best]] && owner[col] < 0))
                    best = k;
            }
            int col = free[best];
            free[best] = free[--remaining];
            free[remaining] = col;
            length = cost[col];
            row = owner[col];
            if (row < 0)
                end = col;
        }
        u[start] += length;
        for (int i = remaining; i < columns; ++i) {
            int col = free[i];
            if (owner[col] >= 0)
                u[owner[col]] += length - cost[col];
            v[col] -= length - cost[col];
        }
        do {
            row = prior[end];
            owner[end] = row;
            std::swap(assigned[row], end);
        } while (row != start);
    }
    for (int y = 0; y < 5; ++y)
        primary[y] = assigned[y] % n;
    return true;
}

Path route(const std::vector<Support> &cells, const Path &primary) {
    std::array<double, 15> score{};
    for (int k = 0; k < 15; ++k) {
        const auto &c = cells[k];
        float evidence = c.mass * c.shares[primary[k / 3]];
        score[k] = std::log(.015 + evidence + .04 * c.mass);
    }
    double best = -std::numeric_limits<double>::infinity();
    Path path{};
    for (int i = 0; i < 243; ++i) {
        int code = i, steps = 0, empty = 0;
        Path candidate{};
        for (int y = 4; y >= 0; --y, code /= 3)
            candidate[y] = code % 3;
        double value = 0;
        for (int y = 0; y < 5; ++y) {
            int k = 3 * y + candidate[y];
            int move = y ? std::abs(candidate[y] - candidate[y - 1]) : 0;
            if (move > 1) {
                value = -std::numeric_limits<double>::infinity();
                break;
            }
            value += score[k];
            steps += move;
            empty += cells[k].mass < .004;
        }
        value -= 12. * empty;
        value -= .15 * steps;
        if (value > best) {
            best = value;
            path = candidate;
        }
    }
    return path;
}

std::vector<Frame> stages(const Model &model, const Path &primary) {
    auto cells = support(model, 3);
    auto path = route(cells, primary);
    Frame grid{};
    std::array<int, max_inks> count{};
    std::array<float, 5> row_mass{};
    std::array<float, 3> column_mass{};
    for (int k = 0; k < 15; ++k) {
        row_mass[k / 3] += cells[k].mass;
        column_mass[k % 3] += cells[k].mass;
    }
    for (int y = 0; y < 5; ++y) {
        grid[3 * y + path[y]] = model.palette[primary[y]];
        ++count[primary[y]];
    }
    std::vector<Frame> frames{grid};
    while (frames.size() < 6) {
        Path rows{};
        std::array<int, 3> cols{};
        for (int k = 0; k < 15; ++k) {
            rows[k / 3] += grid[k][3] != 0;
            cols[k % 3] += grid[k][3] != 0;
        }
        int next = -1;
        double best = -std::numeric_limits<double>::infinity();
        auto mask = occupied(grid);
        for (int k = 0; k < 15; ++k) {
            if (grid[k][3] || cells[k].mass <= .003f || !(neighbors(k) & mask))
                continue;
            double value = cells[k].mass + .16 * (double(row_mass[k / 3]) - rows[k / 3]) +
                           .08 * (double(column_mass[k % 3]) - cols[k % 3]);
            if (value > best) {
                best = value;
                next = k;
            }
        }
        if (next < 0)
            break;
        const auto &cell = cells[next];
        float low = cell.minimum();
        int choice = 0;
        double grade = -1;
        for (int j = 0; j < model.size(); ++j) {
            if (cell.shares[j] < low)
                continue;
            double bonus = count[j] ? 0. : .10 * std::min(1.f, cell.shares[j] / .15f);
            double value = cell.scores[j] + bonus;
            if (value > grade) {
                grade = value;
                choice = j;
            }
        }
        grid[next] = model.palette[choice];
        ++count[choice];
        frames.push_back(grid);
    }
    return frames;
}
}

Guide five_rows(const Source &source) {
    Model model;
    Path primary{};
    if (!describe(source, model) || !anchors(model, primary))
        return {};
    auto frames = stages(model, primary);
    Guide result;
    if (!Contour(model).compose(frames, result))
        return {};
    restore(model, frames.front(), result);
    return result;
}
}
