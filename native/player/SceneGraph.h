#pragma once
#include "core/scene-graph/Node.h"
#include "quickjs.h"

namespace cqj {
class Game;

class DrawNode final : public cc::Node {
public:
    enum class Content { group, rectangle, sprite };
    Content content = Content::group;
    double width = 0, height = 0;
    uint32_t color = 0;
    std::string sprite;
};

class SceneGraph final {
public:
    bool install(JSContext *ctx, JSValueConst stage);
    void render(Game &game) const;
    // Legacy immediate-mode games retain their framebuffer between frames.
    bool enabled = false;
    cc::IntrusivePtr<DrawNode> root;
};
}
