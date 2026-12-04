#pragma once
#include "State.h"
#include "quickjs.h"

namespace se {
class ScriptEngine final {
public:
    ScriptEngine() = default;
    ~ScriptEngine();
    ScriptEngine(const ScriptEngine &) = delete;
    ScriptEngine &operator=(const ScriptEngine &) = delete;
    bool start(void *host);
    bool evalString(const char *code, size_t length);
    bool runBytecode(const uint8_t *bytes, size_t length);
    bool drainJobs();
    bool accept(JSValue owned);
    JSContext *getContext() const { return ctx; }
    const std::string &lastError() const { return error; }
private:
    JSRuntime *rt = nullptr;
    JSContext *ctx = nullptr;
    std::string error;
    void recordException(JSContext *source);
};

using Binding = bool (*)(State &);
JSValue invokeBinding(JSContext *ctx, JSValueConst receiver, int argc,
                      JSValueConst *argv, Binding binding, void *native);

#define _SE(name) name##Registry
#define SE_BIND_FUNC(name) \
    static JSValue name##Registry(JSContext *ctx, JSValueConst self, int argc, JSValueConst *args) { \
        return se::invokeBinding(ctx, self, argc, args, name, JS_GetContextOpaque(ctx)); \
    }
}
