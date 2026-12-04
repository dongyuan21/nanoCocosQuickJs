#pragma once
#include "ScriptEngine.h"
#include <vector>
#include "Sprites.h"
#include "SceneGraph.h"

namespace cqj {
// A Game owns one JS context and logical pixel surface for its entire lifetime.
class Game final {
public:
    ~Game();
    bool load(const uint8_t *data, size_t size);
    bool frame(double seconds);
    bool pointer(double x, double y, bool down);
    void fill(double x, double y, double width, double height, uint32_t rgb);
    bool sprite(const std::string &name, double x, double y);
    SceneGraph &graph() { return nodes; }
    bool hasSprite(const std::string &key) const { return sprites.count(key) != 0; }
    int width() const { return w; }
    int height() const { return h; }
    const std::vector<uint32_t> &pixels() const { return surface; }
    const std::string &lastError() const { return error.empty() ? vm.lastError() : error; }
private:
    bool call(JSValueConst function, int argc, JSValue *args);
    se::ScriptEngine vm;
    JSValue scene = JS_UNDEFINED, draw = JS_UNDEFINED, touch = JS_UNDEFINED;
    std::vector<uint32_t> surface;
    Sprites sprites;
    SceneGraph nodes;
    std::string error;
    int w = 0, h = 0;
    bool ready = false;
};
}
