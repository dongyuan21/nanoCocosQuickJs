#include "ScriptEngine.h"
#include "RectBinding.h"
#include <cstdio>
#include <cstring>
static bool doubleNumber(se::State &s) {
    if (s.args().size() != 1 || !s.args()[0].isNumber()) return false;
    s.rval().setDouble(2*s.args()[0].toDouble());
    return true;
}
SE_BIND_FUNC(doubleNumber)
int main() {
    se::ScriptEngine engine;
    if (!engine.start(nullptr)) return 1;
    auto *ctx = engine.getContext();
    JSValue global = JS_GetGlobalObject(ctx);
    const bool registered = JS_SetPropertyStr(ctx,global,"twice",JS_NewCFunction(ctx,_SE(doubleNumber),"twice",1)) >= 0
                            && cqj::installRect(ctx,global);
    JS_FreeValue(ctx,global);
    if (!registered) return 1;
    const char code[] = "let r=new Rect(1,2,3,4); r.x=4;"
                        "if(twice(21)!==42 || r.x!==4 || !r.contains(5,3)) throw Error('unexpected SE result');"
                        "Promise.resolve().then(()=>globalThis.ready=1)";
    const char check[] = "if(globalThis.ready!==1) throw Error('pending job')";
    if (!engine.evalString(code,strlen(code)) || !engine.drainJobs() || !engine.evalString(check,strlen(check))) {
        std::fprintf(stderr,"%s\n",engine.lastError().c_str());
        return 1;
    }
    JS_RunGC(JS_GetRuntime(ctx));
    return 0;
}
