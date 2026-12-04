#pragma once
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <vector>

namespace cqj {
struct Viewport {
    int x, y, w, h;
};
inline Viewport fitViewport(int w, int h, int sourceW, int sourceH) {
    const double scale = std::min(double(w) / sourceW, double(h) / sourceH);
    const int width = std::max(1, int(sourceW * scale));
    const int height = std::max(1, int(sourceH * scale));
    return {(w-width)/2, (h-height)/2, width, height};
}

class WindowScaler {
public:
    void draw(uint32_t *dest, int width, int height, int stride,
              const uint32_t *source, int sourceW, int sourceH) {
        const auto view = fitViewport(width, height, sourceW, sourceH);
        if (sourceW != view.w && (sourceW != lastSourceW || view.w != lastViewW)) {
            columns.resize(view.w);
            scanline.resize(view.w);
            for (int x = 0; x < view.w; ++x)
                columns[x] = int(int64_t(x) * sourceW / view.w);
            lastSourceW = sourceW;
            lastViewW = view.w;
        }
        int previous = -1;
        const uint32_t *line = nullptr;
        for (int y = 0; y < height; ++y, dest += stride) {
            if (y < view.y || y >= view.y + view.h) {
                std::fill_n(dest, width, black);
                continue;
            }
            const int row = int(int64_t(y - view.y) * sourceH / view.h);
            if (row != previous) {
                line = source + std::size_t(row) * sourceW;
                if (sourceW != view.w) {
                    for (int x = 0; x < view.w; ++x)
                        scanline[x] = line[columns[x]];
                    line = scanline.data();
                }
                previous = row;
            }
            std::fill_n(dest, view.x, black);
            std::copy_n(line, view.w, dest + view.x);
            std::fill(dest + view.x + view.w, dest + width, black);
        }
    }
private:
    static constexpr uint32_t black = 0xff000000;
    int lastSourceW = 0, lastViewW = 0;
    std::vector<int> columns;
    std::vector<uint32_t> scanline;
};
}
