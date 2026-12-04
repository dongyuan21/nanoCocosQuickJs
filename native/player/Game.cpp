#include "Game.h"
#include "RectBinding.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace cqj {
// The numeric drawing hot path borrows the QuickJS arguments directly.
static JSValue fillRect(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    double args[5];
    if (argc != 5) return JS_ThrowTypeError(ctx, "invalid native function arguments");
    for (int i = 0; i < 5; ++i) {
        if (!JS_IsNumber(argv[i]) || JS_ToFloat64(ctx, &args[i], argv[i]) < 0 || !std::isfinite(args[i]))
            return JS_ThrowTypeError(ctx, "invalid native function arguments");
    }
    if (args[4] < 0 || args[4] > 0xffffff)
        return JS_ThrowTypeError(ctx, "invalid native function arguments");
    auto &game = *static_cast<Game *>(JS_GetContextOpaque(ctx));
    game.fill(args[0], args[1], args[2], args[3], static_cast<uint32_t>(args[4]));
    return JS_UNDEFINED;
}
static bool drawSprite(se::State &s) {
    const auto &a = s.args();
    return a.size() == 3 && a[0].isString() && a[1].isNumber() && a[2].isNumber() &&
        static_cast<Game *>(s.nativeThisObject())->sprite(a[0].toString(),a[1].toDouble(),a[2].toDouble());
}
SE_BIND_FUNC(drawSprite)
bool Game::sprite(const std::string &name, double x, double y) {
    auto it = sprites.find(name);
    if (it == sprites.end() || !std::isfinite(x) || !std::isfinite(y)) return false;
    const auto &sprite = it->second;
    if (x >= w || y >= h || x <= -sprite.width || y <= -sprite.height) return true;
    int left = int(std::floor(x)), top = int(std::floor(y));
    for (int row = std::max(0,-top); row < std::min(sprite.height,h-top); ++row) {
        for (int col = std::max(0,-left); col < std::min(sprite.width,w-left); ++col) {
            uint32_t src = sprite.rgba[row*sprite.width+col], alpha = src >> 24;
            auto &dest = surface[(top+row)*w + (left+col)];
            if (alpha == 255) dest = src;
            else if (alpha) {
                uint32_t blended = 0xff000000;
                for (int shift = 0; shift <= 16; shift += 8)
                    blended |= ((((src>>shift)&255)*alpha + ((dest>>shift)&255)*(255-alpha)+127)/255)<<shift;
                dest = blended;
            }
        }
    }
    return true;
}
void Game::fill(double x, double y, double width, double height, uint32_t rgb) {
    if (width <= 0 || height <= 0) return;
    auto edge = [](double n, int limit) { return static_cast<int>(std::clamp(std::floor(n), 0., double(limit))); };
    const int left = edge(x, w), right = edge(x + width, w);
    const int top = edge(y, h), bottom = edge(y + height, h);
    // Android RGBA_8888 and preview share one little-endian RGBA surface.
    const uint32_t color = 0xff000000 | (rgb >> 16) | (rgb & 0xff00) | ((rgb & 255) << 16);
    if (left == 0 && right == w) {
        std::fill(surface.begin() + top*w, surface.begin() + bottom*w, color);
        return;
    }
    for (int row = top; row < bottom; ++row)
        std::fill(surface.begin() + row*w + left, surface.begin() + row*w + right, color);
}
Game::~Game() {
    if (auto *ctx = vm.getContext()) {
        JS_FreeValue(ctx, touch);
        JS_FreeValue(ctx, draw);
        JS_FreeValue(ctx, scene);
    }
}
bool Game::load(const uint8_t *data, size_t size) {
    if (vm.getContext()) { error = "create a new Game to load another package"; return false; }
    if (!data || size <= 12 || (std::memcmp(data, "CQJ1", 4) && std::memcmp(data, "CQJ2", 4))) { error = "invalid CQJ package"; return false; }
    w = data[4] | (data[5] << 8);
    h = data[6] | (data[7] << 8);
    const uint32_t payload = data[8] | (data[9] << 8) | (data[10] << 16) | (uint32_t(data[11]) << 24);
    if (!w || !h || w > 1024 || h > 1024 || payload > (4u << 20) || !payload || payload > size-12) {
        error = "invalid stage dimensions or bytecode length"; return false;
    }
    const size_t remaining = size-12-payload;
    if ((data[3] == '1' && remaining) ||
        (data[3] == '2' && !decodeSprites(data+12+payload,remaining,sprites))) {
        error = "invalid sprite section"; return false;
    }
    surface.assign(size_t(w)*h, 0xff000000);
    if (!vm.start(this)) { error = "could not start QuickJS"; return false; }
    JSContext *ctx = vm.getContext();
    JSValue global = JS_GetGlobalObject(ctx);
    JSValue api = JS_NewObject(ctx);
    bool installed = !JS_IsException(api) &&
        JS_SetPropertyStr(ctx, api, "width", JS_NewInt32(ctx, w)) >= 0 &&
        JS_SetPropertyStr(ctx, api, "height", JS_NewInt32(ctx, h)) >= 0 &&
        JS_SetPropertyStr(ctx, api, "rect", JS_NewCFunction(ctx, fillRect, "rect", 5)) >= 0 &&
        JS_SetPropertyStr(ctx, api, "sprite", JS_NewCFunction(ctx, _SE(drawSprite), "sprite", 3)) >= 0 &&
        installRect(ctx, api) && nodes.install(ctx, api);
    if (installed) installed = JS_SetPropertyStr(ctx, global, "stage", api) >= 0;
    else JS_FreeValue(ctx, api);
    if (!installed || !vm.runBytecode(data + 12, payload) || !vm.drainJobs()) {
        JS_FreeValue(ctx, global);
        if (!installed) vm.accept(JS_EXCEPTION);
        return false;
    }
    scene = JS_GetPropertyStr(ctx, global, "scene");
    JS_FreeValue(ctx, global);
    if (!JS_IsObject(scene)) { error = "game must define globalThis.scene"; return false; }
    draw = JS_GetPropertyStr(ctx, scene, "frame");
    touch = JS_GetPropertyStr(ctx, scene, "pointer");
    ready = JS_IsFunction(ctx, draw) && (JS_IsUndefined(touch) || JS_IsFunction(ctx, touch));
    if (!ready) error = "scene requires frame(dt) and an optional pointer(x,y,down)";
    return ready;
}
bool Game::call(JSValueConst function, int argc, JSValue *args) {
    auto *ctx = vm.getContext();
    JSValue result = JS_Call(ctx, function, scene, argc, args);
    for (int i = 0; i < argc; ++i) JS_FreeValue(ctx, args[i]);
    ready = vm.accept(result) && vm.drainJobs();
    return ready;
}
bool Game::frame(double seconds) {
    if (!ready || !std::isfinite(seconds)) return false;
    JSValue dt = JS_NewFloat64(vm.getContext(), std::clamp(seconds, 0., .1));
    if (nodes.enabled) std::fill(surface.begin(), surface.end(), 0xff000000u);
    if (!call(draw, 1, &dt)) return false;
    nodes.render(*this);
    return true;
}
bool Game::pointer(double x, double y, bool down) {
    if (!ready || !std::isfinite(x) || !std::isfinite(y)) return false;
    if (JS_IsUndefined(touch)) return true;
    auto *ctx = vm.getContext();
    JSValue args[] = {JS_NewFloat64(ctx, x), JS_NewFloat64(ctx, y), JS_NewBool(ctx, down)};
    return call(touch, 3, args);
}
}
