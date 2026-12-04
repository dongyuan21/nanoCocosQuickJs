#include "vm.h"
#include "quickjs.h"
#include <stdio.h>

static void report_exception(JSContext *ctx) {
    JSValue error = JS_GetException(ctx);
    const char *message = JS_ToCString(ctx, error);
    fprintf(stderr, "%s\n", message ? message : "QuickJS execution failed");
    JS_FreeCString(ctx, message);
    JS_FreeValue(ctx, error);
}

int cqj_run_bytecode(const uint8_t *data, size_t length) {
    if (!data || !length) return 1;
    JSRuntime *rt = JS_NewRuntime();
    if (!rt) return 1;
    JS_SetMemoryLimit(rt, 64u * 1024 * 1024);
    JS_SetMaxStackSize(rt, 1024u * 1024);
    JSContext *ctx = JS_NewContext(rt);
    int failed = 1;
    if (ctx) {
        JSValue result = JS_ReadObject(ctx, data, length, JS_READ_OBJ_BYTECODE);
        if (!JS_IsException(result)) result = JS_EvalFunction(ctx, result);
        failed = JS_IsException(result);
        JS_FreeValue(ctx, result);
        if (failed) {
            report_exception(ctx);
        } else {
            JSContext *job_ctx = NULL;
            int status;
            do { status = JS_ExecutePendingJob(rt, &job_ctx); } while (status > 0);
            if (status < 0) {
                report_exception(job_ctx);
                failed = 1;
            }
        }
        JS_FreeContext(ctx);
    }
    JS_FreeRuntime(rt);
    return failed;
}
