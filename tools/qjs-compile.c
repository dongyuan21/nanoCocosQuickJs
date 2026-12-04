#define _POSIX_C_SOURCE 200809L
#include "quickjs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char *read_source(const char *path, size_t *length) {
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    long size = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    char *data = size >= 0 && fseek(file, 0, SEEK_SET) == 0 ? malloc((size_t)size + 1) : NULL;
    if (data && fread(data, 1, (size_t)size, file) == (size_t)size && !ferror(file)) {
        data[size] = '\0';
        *length = (size_t)size;
    } else {
        free(data);
        data = NULL;
    }
    fclose(file);
    return data;
}

static int publish(const char *path, const uint8_t *bytes, size_t length) {
    char *temp = malloc(strlen(path) + sizeof(".XXXXXX"));
    if (!temp) return 0;
    sprintf(temp, "%s.XXXXXX", path);
    int fd = mkstemp(temp);
    int ok = 0;
    if (fd >= 0) {
        FILE *file = fdopen(fd, "wb");
        if (file) {
            ok = fwrite(bytes, 1, length, file) == length;
            if (fclose(file) != 0) ok = 0;
        } else {
            close(fd);
        }
        if (ok) ok = rename(temp, path) == 0;
        if (!ok) unlink(temp);
    }
    free(temp);
    return ok;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "Usage: qjs-compile input.js output.jsc\n");
        return 2;
    }
    size_t length = 0;
    char *source = read_source(argv[1], &length);
    if (!source) { perror(argv[1]); return 1; }
    JSRuntime *rt = JS_NewRuntime();
    JSContext *ctx = rt ? JS_NewContext(rt) : NULL;
    int ok = 0;
    if (ctx) {
        JSValue script = JS_Eval(ctx, source, length, "game.js",
                                 JS_EVAL_TYPE_GLOBAL | JS_EVAL_FLAG_COMPILE_ONLY);
        size_t size = 0;
        if (!JS_IsException(script)) {
            uint8_t *bytes = JS_WriteObject(ctx, &size, script, JS_WRITE_OBJ_BYTECODE |
                                            JS_WRITE_OBJ_STRIP_DEBUG | JS_WRITE_OBJ_STRIP_SOURCE);
            if (bytes) {
                ok = publish(argv[2], bytes, size);
                if (!ok) perror(argv[2]);
                js_free(ctx, bytes);
            }
        }
        JS_FreeValue(ctx, script);
        if (JS_HasException(ctx)) {
            JSValue error = JS_GetException(ctx);
            const char *message = JS_ToCString(ctx, error);
            fprintf(stderr, "%s\n", message ? message : "QuickJS compilation failed");
            JS_FreeCString(ctx, message);
            JS_FreeValue(ctx, error);
        }
        JS_FreeContext(ctx);
    }
    if (rt) JS_FreeRuntime(rt);
    free(source);
    return !ok;
}
