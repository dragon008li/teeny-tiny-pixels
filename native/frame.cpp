#include "frame.hpp"
#include <cstring>

namespace ttp {
namespace {
static_assert(sizeof(Pixel) == 4);
constexpr int max_side = 16384;
constexpr int max_extent = 128 * max_side;
constexpr int work_side = 1800;
constexpr int precision = 1 << 22;

bool valid_input(const uint8_t *rgba, int width, int height) {
    return rgba && width > 0 && height > 0 && width <= max_side && height <= max_side &&
           width * height <= 32000000;
}

struct Rect {
    double x, y, w, h;
};

Pixel premultiply(const uint8_t *p) {
    const int a = p[3];
    return {uint8_t((p[0] * a + 127) / 255), uint8_t((p[1] * a + 127) / 255), uint8_t((p[2] * a + 127) / 255),
            p[3]};
}

Pixel unpremultiply(Pixel p) {
    if (p[3] && p[3] < 255)
        for (int c = 0; c < 3; ++c)
            p[c] = uint8_t(std::min(255, 255 * p[c] / p[3]));
    return p;
}

double sinc(double x) {
    if (x == 0)
        return 1;
    const double t = x * 3.14159265358979323846;
    return std::sin(t) / t;
}

struct Kernel {
    int start = 0;
    std::vector<int> weights;

    Pixel apply(const Pixel *line, int step = 1) const {
        std::array<int64_t, 4> sum{};
        int i = start * step;
        for (int weight : weights) {
            for (int c = 0; c < 4; ++c)
                sum[c] += int64_t(weight) * line[i][c];
            i += step;
        }
        Pixel result{};
        for (int c = 0; c < 4; ++c)
            result[c] = uint8_t(std::clamp<int64_t>((sum[c] + precision / 2) / precision, 0, 255));
        return result;
    }
};

struct Axis {
    int begin, end, offset = 0;
    std::vector<Kernel> kernels;

    Axis(int length, double origin, double span, int count) {
        kernels.reserve(count);
        const int first = int(std::floor(origin)), last = int(std::ceil(origin + span));
        begin = std::clamp(first, 0, length);
        end = std::clamp(last, 0, length);
        const double pitch = span / count;
        const double radius = std::max(1.0, pitch);
        std::vector<double> raw;
        for (int i = 0; i < count; ++i) {
            const double center = origin + (i + 0.5) * pitch;
            if (origin + (i + 1) * pitch <= 0) {
                ++offset;
                continue;
            }
            if (origin + i * pitch >= length)
                break;
            const int lo = std::max(first, int(std::ceil(center - 3 * radius - 0.5)));
            const int hi = std::min(last, int(std::ceil(center + 3 * radius - 0.5)));
            raw.clear();
            double total = 0;
            for (int j = lo; j < hi; ++j) {
                const double u = (j + 0.5 - center) / radius;
                const double weight = sinc(u) * sinc(u / 3);
                total += weight;
                if (j >= begin && j < end)
                    raw.push_back(weight);
            }
            auto &kernel = kernels.emplace_back();
            kernel.start = std::max(lo - begin, 0);
            kernel.weights.reserve(raw.size());
            for (double weight : raw)
                kernel.weights.push_back(int(std::round(weight / total * precision)));
        }
    }
};

Pixels resize(const uint8_t *rgba, int width, int height, Rect rect, int columns, int rows,
              bool premultiplied = false) {
    Pixels result(columns * rows);
    if (rect.x >= width || rect.y >= height || rect.x + rect.w <= 0 || rect.y + rect.h <= 0)
        return result;
    if (rect.w == columns && rect.h == rows && rect.x == std::floor(rect.x) && rect.y == std::floor(rect.y)) {
        const int x = int(rect.x), y = int(rect.y);
        const int left = std::max(0, -x), right = std::min(columns, width - x);
        for (int i = std::max(0, -y); i < std::min(rows, height - y); ++i)
            std::memcpy(result.data() + i * columns + left, rgba + 4 * ((i + y) * width + x + left),
                        4 * (right - left));
        return result;
    }

    const Axis horizontal(width, rect.x, rect.w, columns);
    const Axis vertical(height, rect.y, rect.h, rows);
    if (horizontal.kernels.empty() || vertical.kernels.empty())
        return result;
    const bool vertical_first = rect.h > rows && rect.h - rows > 2 * (rect.w - columns);
    const Axis &first = vertical_first ? vertical : horizontal;
    const Axis &second = vertical_first ? horizontal : vertical;
    const int count = int(first.kernels.size());
    const int step = vertical_first ? width : 1, stride = vertical_first ? 1 : width;
    const int group = vertical_first ? 16 : 1;
    Pixels lines((first.end - first.begin) * group);
    Pixels filtered(count * (second.end - second.begin));
    for (int j = second.begin; j < second.end; j += group) {
        const int batch = std::min(group, second.end - j);
        for (int i = first.begin; i < first.end; ++i) {
            const auto *input = rgba + 4 * (j * stride + i * step);
            for (int k = 0; k < batch; ++k) {
                const auto *p = input + 4 * k;
                lines[(i - first.begin) * batch + k] =
                    premultiplied ? Pixel{p[0], p[1], p[2], p[3]} : premultiply(p);
            }
        }
        for (int k = 0; k < batch; ++k) {
            for (int i = 0; i < count; ++i)
                filtered[(j + k - second.begin) * count + i] =
                    first.kernels[i].apply(lines.data() + k, batch);
        }
    }
    for (int j = 0; j < int(second.kernels.size()); ++j) {
        const auto &kernel = second.kernels[j];
        for (int i = 0; i < count; ++i) {
            const int x = horizontal.offset + (vertical_first ? j : i);
            const int y = vertical.offset + (vertical_first ? i : j);
            result[y * columns + x] = unpremultiply(kernel.apply(filtered.data() + i, count));
        }
    }
    return result;
}

Pixels thumbnail(const uint8_t *rgba, int width, int height, int &w, int &h) {
    w = width;
    h = height;
    if (width * height <= work_side * work_side && std::max(width, height) <= 4096) {
        Pixels source(width * height);
        std::memcpy(source.data(), rgba, 4 * source.size());
        return source;
    }

    const double aspect = double(width) / height;
    if (width > height) {
        w = work_side;
        const int lower = std::max(1, int(w / aspect));
        h = std::abs(double(w) / lower - aspect) <= std::abs(double(w) / (lower + 1) - aspect) ? lower
                                                                                               : lower + 1;
    } else {
        h = work_side;
        w = std::max(1, int(std::ceil(h * aspect - 0.5)));
    }
    const int dx = std::max(1, width / (2 * w)), dy = std::max(1, height / (2 * h));
    if (dx == 1 && dy == 1)
        return resize(rgba, width, height, {0, 0, double(width), double(height)}, w, h);

    const int cols = (width + dx - 1) / dx, rows = (height + dy - 1) / dy;
    Pixels blocks(cols * rows);
    for (int y = 0; y < height; y += dy) {
        const int stop_y = std::min(y + dy, height);
        for (int x = 0; x < width; x += dx) {
            const int stop_x = std::min(x + dx, width);
            const int n = (stop_y - y) * (stop_x - x);
            std::array<int, 4> sum{};
            for (int j = y; j < stop_y; ++j) {
                for (int i = x; i < stop_x; ++i) {
                    const auto p = premultiply(rgba + 4 * (j * width + i));
                    for (int c = 0; c < 4; ++c)
                        sum[c] += p[c];
                }
            }
            const int bias = n / 2 - ((n & (n - 1)) != 0);
            auto &pixel = blocks[(y / dy) * cols + x / dx];
            for (int c = 0; c < 4; ++c)
                pixel[c] = uint8_t((sum[c] + bias) / n);
        }
    }
    return resize(blocks.front().data(), cols, rows,
                  {0, 0, double(float(width) / dx), double(float(height) / dy)}, w, h, true);
}

void remove_border(Pixels &image, int width, int height) {
    std::vector<int> border;
    for (int x = 0; x < width; ++x) {
        border.push_back(x);
        border.push_back((height - 1) * width + x);
    }
    for (int y = 1; y < height - 1; ++y) {
        border.push_back(y * width);
        border.push_back((y + 1) * width - 1);
    }
    std::array<int, 3> median_twice{};
    for (int c = 0; c < 3; ++c) {
        std::array<int, 256> histogram{};
        for (int i : border)
            ++histogram[image[i][c]];
        int n = 0;
        for (int i = 0; i < 256; ++i) {
            const int middle = int(border.size()) / 2;
            if (n < middle && n + histogram[i] >= middle)
                median_twice[c] += i;
            n += histogram[i];
            if (n > middle) {
                median_twice[c] += i;
                break;
            }
        }
    }
    const auto near = [&](int index, int tolerance) {
        int distance = 0;
        for (int c = 0; c < 3; ++c) {
            const int d = image[index][c] * 2 - median_twice[c];
            distance += d * d;
        }
        return distance < 4 * tolerance * tolerance;
    };
    int matches = 0;
    for (int i : border)
        matches += near(i, 8);
    if (1000 * matches < 965 * int(border.size()))
        return;

    std::vector<uint8_t> mask(image.size());
    for (int i = 0; i < int(image.size()); ++i)
        mask[i] = near(i, 18);
    if (std::all_of(mask.begin(), mask.end(), [](uint8_t value) { return value != 0; }))
        return;
    std::vector<int> labels;
    std::vector<uint8_t> touching(components(mask, width, height, labels) + 1);
    for (int i : border)
        touching[labels[i]] = 1;
    touching[0] = 0;
    for (size_t i = 0; i < image.size(); ++i)
        if (touching[labels[i]])
            image[i][3] = 0;
}
}

Pixels frame_image(const uint8_t *rgba, int width, int height, bool remove_background, double *rect) {
    if (!valid_input(rgba, width, height))
        return {};
    int w, h;
    Pixels image = thumbnail(rgba, width, height, w, h);
    if (remove_background && std::all_of(image.begin(), image.end(), [](Pixel p) { return p[3] == 255; }))
        remove_border(image, w, h);

    int left = w, top = h, right = 0, bottom = 0;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (image[y * w + x][3] < 40)
                continue;
            left = std::min(left, x);
            top = std::min(top, y);
            right = std::max(right, x + 1);
            bottom = std::max(bottom, y + 1);
        }
    }
    const bool visible = right > 0;
    if (!visible) {
        left = top = 0;
        right = w;
        bottom = h;
    }

    const int cw = right - left, ch = bottom - top;
    const auto scaled = [&](int n) {
        return std::max(1, int(std::nearbyint(side * 0.94 * n / std::max(cw, ch))));
    };
    const int columns = scaled(cw), rows = scaled(ch);
    const int x = (side - columns) / 2, y = (side - rows) / 2;
    if (rect) {
        const double sx = double(width) / w, sy = double(height) / h;
        rect[0] = sx * (left - double(x) * cw / columns);
        rect[1] = sy * (top - double(y) * ch / rows);
        rect[2] = sx * side * cw / columns;
        rect[3] = sy * side * ch / rows;
    }
    Pixels frame(side * side);
    if (!visible)
        return frame;
    const auto item = resize(image.front().data(), w, h, {double(left), double(top), double(cw), double(ch)},
                             columns, rows);
    for (int j = 0; j < rows; ++j)
        std::copy_n(item.data() + j * columns, columns, frame.data() + (j + y) * side + x);
    return frame;
}

Pixels sample_frame(const uint8_t *rgba, int width, int height, double x, double y, double w, double h) {
    if (!valid_input(rgba, width, height) || !(std::abs(x) <= max_extent && std::abs(y) <= max_extent) ||
        !(w > 0 && h > 0 && w <= max_extent && h <= max_extent) || x + w <= x || y + h <= y)
        return {};
    return resize(rgba, width, height, {x, y, w, h}, side, side);
}
}
