#include "RectBinding.h"
#include "ScriptEngine.h"
#include "math/Geometry.h"
#include <cmath>
#include <limits>
#include <new>

namespace cqj {
static JSValue makeRect(JSContext *ctx, JSValueConst target, int argc, JSValueConst *argv, int id) {
    if (argc != 4) return JS_ThrowTypeError(ctx,"Rect(x,y,width,height) requires four numbers");
    float dimensions[4];
    for (int i = 0; i < 4; ++i) {
        double v;
        if (!JS_IsNumber(argv[i]) || JS_ToFloat64(ctx,&v,argv[i]) < 0 ||
            !std::isfinite(v) || std::abs(v) > std::numeric_limits<float>::max())
            return JS_ThrowTypeError(ctx,"invalid Rect dimension");
        dimensions[i] = static_cast<float>(v);
    }
    JSValue proto = JS_GetPropertyStr(ctx,target,"prototype");
    if (JS_IsException(proto)) return proto;
    JSValue obj = JS_NewObjectProtoClass(ctx,proto,id);
    JS_FreeValue(ctx,proto);
    if (JS_IsException(obj)) return obj;
    auto *rect = new(std::nothrow) cc::Rect(dimensions[0],dimensions[1],dimensions[2],dimensions[3]);
    if (!rect) { JS_FreeValue(ctx,obj); return JS_ThrowOutOfMemory(ctx); }
    JS_SetOpaque(obj,rect);
    return obj;
}
static void finalize(JSRuntime *, JSValue value) {
    delete static_cast<cc::Rect *>(JS_GetOpaque(value,JS_GetClassID(value)));
}
static bool contains(se::State &state) {
    const auto &a = state.args();
    if (a.size() != 2 || !a[0].isNumber() || !a[1].isNumber()) return false;
    const auto *rect = static_cast<cc::Rect *>(state.nativeThisObject());
    state.rval().setBoolean(rect->containsPoint(cc::Vec2(a[0].toFloat(),a[1].toFloat())));
    return true;
}
static JSValue hit(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv, int id) {
    void *rect = JS_GetOpaque2(ctx,self,id);
    return rect ? se::invokeBinding(ctx,self,argc,argv,contains,rect) : JS_EXCEPTION;
}
static JSValue getX(JSContext *ctx, JSValueConst self, int, JSValueConst *, int id) {
    auto *rect = static_cast<cc::Rect *>(JS_GetOpaque2(ctx,self,id));
    return rect ? JS_NewFloat64(ctx,rect->x) : JS_EXCEPTION;
}
static JSValue setX(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv, int id) {
    auto *rect = static_cast<cc::Rect *>(JS_GetOpaque2(ctx,self,id));
    if (!rect) return JS_EXCEPTION;
    double x;
    if (argc != 1 || !JS_IsNumber(argv[0]) || JS_ToFloat64(ctx,&x,argv[0]) < 0 ||
        !std::isfinite(x) || std::abs(x) > std::numeric_limits<float>::max())
        return JS_ThrowTypeError(ctx,"Rect.x requires a finite float");
    rect->x = static_cast<float>(x);
    return JS_UNDEFINED;
}
bool installRect(JSContext *ctx, JSValueConst stage) {
    JSRuntime *rt = JS_GetRuntime(ctx);
    JSClassID id = 0;
    JS_NewClassID(rt,&id);
    JSClassDef def{};
    def.class_name = "Rect";
    def.finalizer = finalize;
    if (JS_NewClass(rt,id,&def) < 0) return false;
    JSValue proto = JS_NewObject(ctx);
    if (JS_IsException(proto)) return false;
    JSValue ctor = JS_NewCFunctionMagic(ctx,makeRect,"Rect",4,JS_CFUNC_constructor_magic,id);
    bool ok = !JS_IsException(ctor) && JS_SetConstructor(ctx,ctor,proto) >= 0;
    if (ok) {
        JSAtom name = JS_NewAtom(ctx,"x");
        JSValue getter = JS_NewCFunctionMagic(ctx,getX,"get x",0,JS_CFUNC_generic_magic,id);
        JSValue setter = JS_NewCFunctionMagic(ctx,setX,"set x",1,JS_CFUNC_generic_magic,id);
        if (name == JS_ATOM_NULL || JS_IsException(getter) || JS_IsException(setter)) {
            JS_FreeValue(ctx,getter); JS_FreeValue(ctx,setter); ok = false;
        } else {
            ok = JS_DefinePropertyGetSet(ctx,proto,name,getter,setter,JS_PROP_CONFIGURABLE) >= 0;
        }
        JS_FreeAtom(ctx,name);
    }
    if (ok) {
        JSValue method = JS_NewCFunctionMagic(ctx,hit,"contains",2,JS_CFUNC_generic_magic,id);
        ok = !JS_IsException(method) && JS_SetPropertyStr(ctx,proto,"contains",method) >= 0;
    }
    if (ok) {
        JS_SetClassProto(ctx,id,proto);
        return JS_SetPropertyStr(ctx,stage,"Rect",ctor) >= 0;
    }
    JS_FreeValue(ctx,proto); JS_FreeValue(ctx,ctor);
    return false;
}
}
