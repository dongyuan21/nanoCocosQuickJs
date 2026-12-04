#include "Game.h"
#include <android/asset_manager.h>
#include <android/log.h>
#include <android_native_app_glue.h>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace {
using Clock = std::chrono::steady_clock;
struct Player {
    cqj::Game game;
    bool focused = false;
    bool running = true;
    bool resetClock = true;
    int finger = -1;
};
struct View {
    int x, y, w, h;
};
View fit(int w, int h, const cqj::Game &game) {
    double scale = std::min(double(w) / game.width(), double(h) / game.height());
    int width = std::max(1, int(game.width()*scale)), height = std::max(1, int(game.height()*scale));
    return {(w-width)/2, (h-height)/2, width, height};
}
void command(android_app *app, int32_t cmd) {
    auto &p = *static_cast<Player *>(app->userData);
    if (cmd == APP_CMD_INIT_WINDOW && app->window)
        ANativeWindow_setBuffersGeometry(app->window, 0, 0, WINDOW_FORMAT_RGBA_8888);
    if (cmd == APP_CMD_GAINED_FOCUS) p.focused = true;
    if (cmd == APP_CMD_LOST_FOCUS || cmd == APP_CMD_PAUSE || cmd == APP_CMD_TERM_WINDOW) {
        if (p.finger >= 0 && p.running) p.running = p.game.pointer(-1,-1,false);
        p.finger = -1;
        p.focused = false;
    }
    p.resetClock = true;
}
int32_t input(android_app *app, AInputEvent *event) {
    auto &p = *static_cast<Player *>(app->userData);
    if (!app->window || !p.running || AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION) return 0;
    const int action = AMotionEvent_getAction(event);
    const int type = action & AMOTION_EVENT_ACTION_MASK;
    if (type == AMOTION_EVENT_ACTION_CANCEL) {
        if (p.finger >= 0) p.running = p.game.pointer(-1,-1,false);
        p.finger = -1; return 1;
    }
    if (type != AMOTION_EVENT_ACTION_DOWN && type != AMOTION_EVENT_ACTION_MOVE &&
        type != AMOTION_EVENT_ACTION_UP && type != AMOTION_EVENT_ACTION_POINTER_UP) return 0;
    const auto count = AMotionEvent_getPointerCount(event);
    if (!count) return 0;
    if (type == AMOTION_EVENT_ACTION_DOWN) p.finger = AMotionEvent_getPointerId(event, 0);
    size_t i = 0;
    while (i < count && AMotionEvent_getPointerId(event,i) != p.finger) ++i;
    if (i == count) return 0;
    if (type == AMOTION_EVENT_ACTION_POINTER_UP && size_t(action >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT) != i)
        return 0;
    const auto view = fit(ANativeWindow_getWidth(app->window), ANativeWindow_getHeight(app->window), p.game);
    const double x = (AMotionEvent_getX(event,i)-view.x)*p.game.width()/view.w;
    const double y = (AMotionEvent_getY(event,i)-view.y)*p.game.height()/view.h;
    const bool down = type == AMOTION_EVENT_ACTION_DOWN || type == AMOTION_EVENT_ACTION_MOVE;
    p.running = p.game.pointer(x,y,down);
    if (!down) p.finger = -1;
    return 1;
}
void present(ANativeWindow *window, const cqj::Game &game) {
    ANativeWindow_Buffer buffer{};
    if (ANativeWindow_lock(window, &buffer, nullptr) != 0) return;
    if (buffer.format == WINDOW_FORMAT_RGBA_8888 || buffer.format == WINDOW_FORMAT_RGBX_8888) {
        const auto v = fit(buffer.width,buffer.height,game);
        auto *base = static_cast<uint32_t *>(buffer.bits);
        for (int y = 0; y < buffer.height; ++y) {
            auto *row = base + size_t(y)*buffer.stride;
            if (y < v.y || y >= v.y+v.h) { std::fill_n(row,buffer.width,0xff000000u); continue; }
            auto *src = game.pixels().data() + size_t((y-v.y)*game.height()/v.h)*game.width();
            std::fill_n(row,v.x,0xff000000u);
            for (int x = 0; x < v.w; ++x) row[v.x+x] = src[x*game.width()/v.w];
            std::fill(row+v.x+v.w,row+buffer.width,0xff000000u);
        }
    }
    ANativeWindow_unlockAndPost(window);
}
bool load(android_app *app, Player &p) {
    AAsset *asset = AAssetManager_open(app->activity->assetManager,"game.cqj",AASSET_MODE_BUFFER);
    if (!asset) return false;
    const auto *bytes = static_cast<const uint8_t *>(AAsset_getBuffer(asset));
    bool ok = p.game.load(bytes,AAsset_getLength(asset));
    AAsset_close(asset);
    return ok;
}
}
void android_main(android_app *app) {
    Player p;
    app->userData = &p;
    app->onAppCmd = command;
    app->onInputEvent = input;
    p.running = load(app,p);
    auto previous = Clock::now(), next = previous;
    bool closing = false;
    while (!app->destroyRequested) {
        if (!p.running && !closing) {
            __android_log_print(ANDROID_LOG_ERROR,"cqj","Game stopped: %s",p.game.lastError().c_str());
            ANativeActivity_finish(app->activity);
            closing = true;
        }
        bool active = p.running && p.focused && app->window;
        int timeout = -1;
        if (active) timeout = p.resetClock ? 0 : std::max(0, int(std::ceil(std::chrono::duration<double,std::milli>(next-Clock::now()).count())));
        android_poll_source *source = nullptr;
        ALooper_pollOnce(timeout,nullptr,nullptr,reinterpret_cast<void **>(&source));
        if (source) source->process(app,source);
        if (app->destroyRequested || !p.running || !p.focused || !app->window) continue;
        const auto now = Clock::now();
        if (p.resetClock) { previous = next = now; p.resetClock = false; }
        if (now < next) continue;
        p.running = p.game.frame(std::chrono::duration<double>(now-previous).count());
        if (p.running) present(app->window,p.game);
        previous = now;
        next = now + std::chrono::microseconds(16667);
    }
}
