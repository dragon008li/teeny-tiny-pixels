#include "image.h"
#include <array>
#include <cstdio>

int main() {
    constexpr int width = 96, height = 64, cols = 12, rows = 8;
    std::array<uint8_t, width * height * 4> rgba{};
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int offset = 4 * (y * width + x);
            rgba[offset] = uint8_t(x * 255 / (width - 1));
            rgba[offset + 1] = uint8_t(y * 255 / (height - 1));
            rgba[offset + 2] = 80;
            rgba[offset + 3] = (x < 8 && y < 8) ? 0 : 255;
        }
    }
    std::array<uint8_t, cols * rows * 3> colors{};
    std::array<int32_t, cols * rows> labels{};
    int used = ttp_pixelate_rgba(rgba.data(), width, height, cols, rows, nullptr, 0, 8,
                                  1.0f, 0, colors.data(), labels.data());
    if (used < 0 || used > 8 || labels[0] != -1) return 1;
    for (int i = 0; i < used; ++i)
        std::printf("%d  #%02X%02X%02X\n", i, unsigned(colors[i * 3]),
                    unsigned(colors[i * 3 + 1]), unsigned(colors[i * 3 + 2]));
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            auto id = labels[y * cols + x];
            if (id < -1 || id >= used) return 2;
            std::putchar(id < 0 ? '.' : '0' + id);
        }
        std::putchar('\n');
    }
}
