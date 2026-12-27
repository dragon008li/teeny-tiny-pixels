#include "teeny_tiny_pixels.h"
#include <array>
#include <cstdio>
#include <memory>

int main() {
    constexpr int width = 96, height = 64;
    std::array<uint8_t, width * height * 4> rgba{};
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = 4 * (y * width + x);
            rgba[i] = uint8_t(x * 255 / (width - 1));
            rgba[i + 1] = uint8_t(y * 255 / (height - 1));
            rgba[i + 2] = 80;
            rgba[i + 3] = 255;
        }
    }
    std::unique_ptr<TtpDrawing, decltype(&ttp_destroy)> drawing(
        ttp_prepare_rgba(rgba.data(), width, height, 1), ttp_destroy);
    if (!drawing) return 1;
    for (int n : {8, 15, 30}) {
        std::array<uint8_t, 30 * 30 * 4> grid{};
        if (!ttp_render_rgba(drawing.get(), n, n, grid.data())) return 2;
        int filled = 0;
        for (int i = 0; i < n * n; ++i)
            filled += grid[i * 4 + 3] == 255;
        const uint8_t *center = grid.data() + 4 * ((n / 2) * n + n / 2);
        std::printf("%d x %d: %d cells, center #%02X%02X%02X\n",
                    n, n, filled, unsigned(center[0]), unsigned(center[1]), unsigned(center[2]));
    }
}
