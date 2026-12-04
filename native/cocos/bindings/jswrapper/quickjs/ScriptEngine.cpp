#include "ScriptEngine.h"
#include <new>

namespace se {
ScriptEngine::~ScriptEngine() {
    if (ctx) JS_FreeContext(ctx);
    if (rt) JS_FreeRuntime(rt);
}
bool ScriptEngine::start(void *host) {
    if (rt) return false;
    rt = JS_NewRuntime();
    if (!rt) return false;
    JS_SetMemoryLimit(rt, 64u << 20);
    JS_SetMaxStackSize(rt, 1u << 20);
    ctx = JS_NewContext(rt);
    if (ctx) JS_SetContextOpaque(ctx, host);
    return ctx != nullptr;
}
void ScriptEngine::recordException(JSContext *source) {
    JSValue e = JS_GetException(source);
    const char *message = JS_ToCString(source, e);
    error = message ? message : "QuickJS exception";
    JS_FreeCString(source, message);
    JS_FreeValue(source, e);
}
bool ScriptEngine::accept(JSValue value) {
    if (JS_IsException(value)) { recordException(ctx); return false; }
    JS_FreeValue(ctx, value);
    return true;
}
bool ScriptEngine::evalString(const char *code, size_t length) {
    return ctx && accept(JS_Eval(ctx, code, length, "scene.js", JS_EVAL_TYPE_GLOBAL));
}
bool ScriptEngine::runBytecode(const uint8_t *bytes, size_t length) {
    if (!ctx || !bytes || !length) return false;
    JSValue code = JS_ReadObject(ctx, bytes, length, JS_READ_OBJ_BYTECODE);
    if (JS_IsException(code)) return accept(code);
    return accept(JS_EvalFunction(ctx, code));
}
bool ScriptEngine::drainJobs() {
    JSContext *source = nullptr;
    int result;
    do { result = JS_ExecutePendingJob(rt, &source); } while (result > 0);
    if (result < 0) recordException(source);
    return result >= 0;
}

static bool fromJs(JSContext *ctx, JSValueConst js, Value &v) {
    if (JS_IsNumber(js)) {
        double number;
        if (JS_ToFloat64(ctx, &number, js) < 0) return false;
        v.setDouble(number);
    } else if (JS_IsBool(js)) v.setBoolean(JS_ToBool(ctx, js));
    else if (JS_IsNull(js)) v.setNull();
    else if (JS_IsUndefined(js)) v.setUndefined();
    else if (JS_IsString(js)) {
        size_t length;
        const char *s = JS_ToCStringLen(ctx, &length, js);
        if (!s) return false;
        v.setString(std::string(s, length));
        JS_FreeCString(ctx, s);
    } else if (JS_IsObject(js)) {
        auto *obj = new Object(ctx, js);
        v.setObject(obj);
        obj->decRef();
    } else { JS_ThrowTypeError(ctx, "unsupported binding argument"); return false; }
    return true;
}
static JSValue toJs(JSContext *ctx, const Value &v) {
    if (v.isNumber()) return JS_NewFloat64(ctx, v.toDouble());
    if (v.isBoolean()) return JS_NewBool(ctx, v.toBoolean());
    if (v.isObject()) return v.toObject()->duplicate();
    if (v.isString()) return JS_NewStringLen(ctx, v.toString().data(), v.toString().size());
    if (v.isNull()) return JS_NULL;
    return JS_UNDEFINED;
}
JSValue invokeBinding(JSContext *ctx, JSValueConst receiver, int argc,
                      JSValueConst *argv, Binding binding, void *native) {
    try {
        ValueArray args(argc);
        for (int i = 0; i < argc; ++i) if (!fromJs(ctx, argv[i], args[i])) return JS_EXCEPTION;
        auto *object = new Object(ctx, receiver, native);
        State state(object, args);
        object->decRef();
        if (!binding(state)) return JS_ThrowTypeError(ctx, "invalid native function arguments");
        return toJs(ctx, state.rval());
    } catch (const std::bad_alloc &) { return JS_ThrowOutOfMemory(ctx); }
}
}
