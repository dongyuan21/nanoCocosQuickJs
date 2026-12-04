#pragma once
#include <cstring>
#include <string>
#include "RefCounter.h"
#include "base/memory/Memory.h"
#include "quickjs.h"

#define SAFE_DEC_REF(obj) do { if (obj) { (obj)->decRef(); (obj) = nullptr; } } while (0)

namespace se {
// A wrapper owns one reference. Additional Cocos roots share one extra
// engine reference between the first root and the last unroot.
class Object final : public RefCounter {
public:
    Object(JSContext *context, JSValueConst value, void *native = nullptr)
    : ctx(context), handle(JS_DupValue(ctx, value)), nativeData(native) {}
    void root() { if (roots++ == 0) JS_DupValue(ctx, handle); }
    void unroot() { if (roots && --roots == 0) JS_FreeValue(ctx, handle); }
    void *getPrivateData() const { return nativeData; }
    JSValue duplicate() const { return JS_DupValue(ctx, handle); }
    std::string toString() const {
        const char *text = JS_ToCString(ctx, handle);
        if (!text) return {};
        std::string result(text);
        JS_FreeCString(ctx, text);
        return result;
    }
private:
    ~Object() override {
        if (roots) JS_FreeValue(ctx, handle);
        JS_FreeValue(ctx, handle);
    }
    JSContext *ctx;
    JSValue handle;
    void *nativeData;
    unsigned roots = 0;
};
}
