#include "Sprites.h"
#include <algorithm>

namespace cqj {
static uint32_t le32(const uint8_t *p) {
    return p[0] | (p[1]<<8) | (p[2]<<16) | (uint32_t(p[3])<<24);
}
bool decodeSprites(const uint8_t *p, size_t size, Sprites &out) {
    if (!size) return false;
    const auto *end = p+size;
    const int count = *p++;
    size_t total = 0;
    for (int i = 0; i < count; ++i) {
        if (end-p < 10) return false;
        const int nameSize = p[0], encoding = p[1], w = p[2] | (p[3]<<8), h = p[4] | (p[5]<<8);
        const uint32_t length = le32(p+6);
        p += 10;
        if (!nameSize || nameSize > 63 || end-p < nameSize || !w || !h || w>1024 || h>1024) return false;
        std::string name(reinterpret_cast<const char *>(p),nameSize);
        p += nameSize;
        if (length > size_t(end-p) || out.count(name)) return false;
        const size_t pixels = size_t(w)*h;
        total += pixels;
        if (total > 4194304) return false;
        Sprite sprite{w,h,{}};
        sprite.rgba.reserve(pixels);
        const auto *stop = p+length;
        if (encoding == 0) {
            if (length != pixels*4) return false;
            while (p < stop) { sprite.rgba.push_back(le32(p)); p += 4; }
        } else if (encoding == 1) {
            while (p < stop) {
                if (stop-p < 5 || !p[0] || p[0] > pixels-sprite.rgba.size()) return false;
                sprite.rgba.insert(sprite.rgba.end(),p[0],le32(p+1)); p += 5;
            }
            if (sprite.rgba.size() != pixels) return false;
        } else return false;
        out.emplace(std::move(name),std::move(sprite));
    }
    return p == end;
}
}
