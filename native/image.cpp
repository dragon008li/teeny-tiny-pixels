#include "teeny_tiny_pixels.h"
#include "frame.hpp"
#include "sampling.hpp"
#include <cstring>
#include <memory>

struct TtpDrawing {
    std::array<double, 4> rect{};
    std::unique_ptr<ttp::Drawing> drawing;
};

namespace {
static_assert(sizeof(ttp::Pixel) == 4);

template <class F> auto checked(F body) -> decltype(body()) {
#if defined(__cpp_exceptions)
    try {
        return body();
    } catch (...) {
        return {};
    }
#else
    return body();
#endif
}

TtpDrawing *prepare(ttp::Pixels pixels, std::array<double, 4> rect) {
    if (pixels.size() != ttp::side * ttp::side)
        return nullptr;
    auto handle = std::make_unique<TtpDrawing>();
    handle->rect = rect;
    if (std::any_of(pixels.begin(), pixels.end(), [](ttp::Pixel p) { return p[3] >= 40; })) {
        const auto source = ttp::make_source(std::move(pixels));
        handle->drawing = std::make_unique<ttp::Drawing>(source);
    }
    return handle.release();
}
}

int ttp_abi_version(void) { return 2; }

TtpDrawing *ttp_prepare_rgba(const uint8_t *rgba, int width, int height, int remove_background) {
    if (remove_background != 0 && remove_background != 1)
        return nullptr;
    return checked([&] {
        std::array<double, 4> rect{};
        auto framed = ttp::frame_image(rgba, width, height, remove_background != 0, rect.data());
        return prepare(std::move(framed), rect);
    });
}

TtpDrawing *ttp_prepare_frame(const uint8_t *rgba, int width, int height, double x, double y, double w,
                              double h) {
    return checked([&] { return prepare(ttp::sample_frame(rgba, width, height, x, y, w, h), {x, y, w, h}); });
}

int ttp_source_rect(const TtpDrawing *drawing, double *xywh) {
    if (!drawing || !xywh)
        return 0;
    std::copy(drawing->rect.begin(), drawing->rect.end(), xywh);
    return 1;
}

int ttp_render_rgba(const TtpDrawing *drawing, int columns, int rows, uint8_t *output) {
    if (!drawing || !output || !ttp::valid_grid(columns, rows))
        return 0;
    const size_t bytes = size_t(columns) * rows * 4;
    if (!drawing->drawing) {
        std::memset(output, 0, bytes);
        return 1;
    }
    return checked([&] {
        const auto view = drawing->drawing->render(columns, rows);
        std::memcpy(output, view.data(), bytes);
        return 1;
    });
}

void ttp_destroy(TtpDrawing *drawing) { delete drawing; }

int ttp_pixelate_rgba(const uint8_t *rgba, int width, int height, int columns, int rows,
                      int remove_background, uint8_t *output) {
    if (!output || !ttp::valid_grid(columns, rows))
        return 0;
    std::unique_ptr<TtpDrawing> handle(ttp_prepare_rgba(rgba, width, height, remove_background));
    return ttp_render_rgba(handle.get(), columns, rows, output);
}
