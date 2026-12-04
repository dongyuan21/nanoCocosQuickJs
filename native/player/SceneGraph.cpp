#include "SceneGraph.h"
#include "Game.h"
#include <algorithm>
#include <cmath>
#include <new>

namespace cqj {
namespace {
constexpr int maxDepth = 128;

int subtreeHeight(const cc::Node &node) {
    int height = 1;
    for (const auto &child : node.getChildren())
        height = std::max(height, 1 + subtreeHeight(*child));
    return height;
}
int depth(const cc::Node *node) {
    int n = 0;
    for (; node; node = node->getParent()) ++n;
    return n;
}
bool number(JSContext *ctx, JSValueConst value, double &n) {
    // Cocos transforms store floats. Keep coordinates in the exact integer range.
    return JS_IsNumber(value) && JS_ToFloat64(ctx, &n, value) == 0 &&
           std::isfinite(n) && std::abs(n) <= 16777216;
}
JSValue wrap(JSContext *ctx, JSClassID id, DrawNode *node) {
    JSValue handle = JS_NewObjectClass(ctx, id);
    if (JS_IsException(handle)) return handle;
    node->addRef();
    JS_SetOpaque(handle, node);
    return handle;
}
void finalize(JSRuntime *, JSValue handle) {
    auto *node = static_cast<DrawNode *>(JS_GetOpaque(handle, JS_GetClassID(handle)));
    if (node) node->release();
}

enum class Op { child, position, rectangle, sprite, visible, parent, order };
template<Op operation>
JSValue invoke(JSContext *ctx, JSValueConst self, int argc, JSValueConst *args, int id) {
    auto *node = static_cast<DrawNode *>(JS_GetOpaque2(ctx, self, id));
    if (!node) return JS_EXCEPTION;
    auto &game = *static_cast<Game *>(JS_GetContextOpaque(ctx));
    auto &graph = game.graph();
    try {
        if constexpr (operation == Op::child) {
            if (argc != 0) return JS_ThrowTypeError(ctx, "child() takes no arguments");
            if (depth(node) >= maxDepth) return JS_ThrowRangeError(ctx, "node hierarchy too deep");
            cc::IntrusivePtr<DrawNode> child(new DrawNode);
            JSValue handle = wrap(ctx, id, child.get());
            if (JS_IsException(handle)) return handle;
            try { child->setParent(node); }
            catch (...) { JS_FreeValue(ctx, handle); throw; }
            graph.enabled = true;
            return handle;
        } else if constexpr (operation == Op::position) {
            double x, y;
            if (argc != 2 || !number(ctx, args[0], x) || !number(ctx, args[1], y))
                return JS_ThrowTypeError(ctx, "setPosition(x, y) requires finite coordinates");
            node->setPosition(static_cast<float>(x), static_cast<float>(y));
        } else if constexpr (operation == Op::rectangle) {
            double w, h, color;
            if (argc != 3 || !number(ctx, args[0], w) || !number(ctx, args[1], h) ||
                !number(ctx, args[2], color) || w < 0 || h < 0 || color < 0 ||
                color > 0xffffff || color != std::floor(color))
                return JS_ThrowTypeError(ctx, "setRect(width, height, rgb) requires nonnegative dimensions and RGB");
            node->width = w;
            node->height = h;
            node->color = static_cast<uint32_t>(color);
            node->content = DrawNode::Content::rectangle;
        } else if constexpr (operation == Op::sprite) {
            if (argc != 1 || !JS_IsString(args[0])) return JS_ThrowTypeError(ctx, "expected sprite name");
            size_t length;
            const char *name = JS_ToCStringLen(ctx, &length, args[0]);
            if (!name) return JS_EXCEPTION;
            std::string key;
            try { key.assign(name, length); }
            catch (...) { JS_FreeCString(ctx, name); throw; }
            JS_FreeCString(ctx, name);
            if (!game.hasSprite(key)) return JS_ThrowReferenceError(ctx, "unknown sprite");
            node->sprite = std::move(key);
            node->content = DrawNode::Content::sprite;
        } else if constexpr (operation == Op::visible) {
            if (argc != 1 || !JS_IsBool(args[0])) return JS_ThrowTypeError(ctx, "expected visible boolean");
            node->setActive(JS_ToBool(ctx, args[0]));
        } else if constexpr (operation == Op::parent) {
            if (argc != 1 || graph.root.get() == node)
                return JS_ThrowTypeError(ctx, "only child nodes can be reparented");
            DrawNode *parent = nullptr;
            if (!JS_IsNull(args[0])) {
                parent = static_cast<DrawNode *>(JS_GetOpaque2(ctx, args[0], id));
                if (!parent) return JS_EXCEPTION;
                if (parent->isChildOf(node)) return JS_ThrowRangeError(ctx, "node hierarchy cycle");
                if (parent != node->getParent() && depth(parent) + subtreeHeight(*node) > maxDepth)
                    return JS_ThrowRangeError(ctx, "node hierarchy too deep");
            }
            node->setParent(parent);
        } else if constexpr (operation == Op::order) {
            double index;
            if (!node->getParent() || argc != 1 || !number(ctx, args[0], index) || index < 0 ||
                index != std::floor(index) || index >= node->getParent()->getChildren().size())
                return JS_ThrowRangeError(ctx, "sibling index out of range");
            node->setSiblingIndex(static_cast<int>(index));
        }
        graph.enabled = true;
        return JS_DupValue(ctx, self);
    } catch (const std::bad_alloc &) {
        return JS_ThrowOutOfMemory(ctx);
    }
}

void renderBranch(const DrawNode &node, Game &game) {
    if (!node.isActive()) return;
    const auto &pos = node.getWorldPosition();
    switch (node.content) {
        case DrawNode::Content::rectangle:
            game.fill(pos.x, pos.y, node.width, node.height, node.color);
            break;
        case DrawNode::Content::sprite:
            game.sprite(node.sprite, pos.x, pos.y);
            break;
        case DrawNode::Content::group:
            break;
    }
    for (const auto &child : node.getChildren())
        renderBranch(static_cast<const DrawNode &>(*child), game);
}
}

bool SceneGraph::install(JSContext *ctx, JSValueConst stage) {
    auto *rt = JS_GetRuntime(ctx);
    JSClassID id = 0;
    JS_NewClassID(rt, &id);
    JSClassDef def{};
    def.class_name = "Node";
    def.finalizer = finalize;
    if (JS_NewClass(rt, id, &def) < 0) return false;
    JSValue proto = JS_NewObject(ctx);
    if (JS_IsException(proto)) return false;
    struct Method { const char *name; int argc; JSCFunctionMagic *func; };
    const Method methods[] = {
        {"child", 0, invoke<Op::child>}, {"setPosition", 2, invoke<Op::position>},
        {"setRect", 3, invoke<Op::rectangle>}, {"setSprite", 1, invoke<Op::sprite>},
        {"setVisible", 1, invoke<Op::visible>}, {"setParent", 1, invoke<Op::parent>},
        {"setSiblingIndex", 1, invoke<Op::order>}
    };
    for (const auto &m : methods) {
        JSValue fn = JS_NewCFunctionMagic(ctx, m.func, m.name, m.argc, JS_CFUNC_generic_magic, id);
        if (JS_IsException(fn) || JS_SetPropertyStr(ctx, proto, m.name, fn) < 0) {
            JS_FreeValue(ctx, proto);
            return false;
        }
    }
    JS_SetClassProto(ctx, id, proto);
    try { root = new DrawNode; }
    catch (const std::bad_alloc &) { JS_ThrowOutOfMemory(ctx); return false; }
    JSValue handle = wrap(ctx, id, root.get());
    return !JS_IsException(handle) && JS_SetPropertyStr(ctx, stage, "root", handle) >= 0;
}
void SceneGraph::render(Game &game) const {
    if (enabled) renderBranch(*root, game);
}
}
