#pragma once
#include "leno_ffi.h"
#include <string.h>
#include <math.h>
#include <limits.h>

// Known libcurl variadic APIs only. Other arbitrary variadic functions still
// require a declared ABI adapter; this does not pretend to infer signatures.
static int leno_ios_curl_varargs(const char *name, void *symbol,
    const FFISignature *sig, const FFIArg *args, FFIValue *out) {
    int set = strcmp(name, "curl_easy_setopt") == 0;
    int get = strcmp(name, "curl_easy_getinfo") == 0;
    if (!set && !get) return 0;
    out->i = 43; // CURLE_BAD_FUNCTION_ARGUMENT
    if (sig->nargs != 3 || args[0].type != FFI_TYPE_POINTER ||
        args[1].type == FFI_TYPE_POINTER || args[1].type == FFI_TYPE_FLOAT ||
        args[1].type == FFI_TYPE_DOUBLE) return 1;
    typedef int (*CurlVariadic)(void*, int, ...);
    CurlVariadic call = (CurlVariadic)symbol;
    void *handle = args[0].value.p;
    int option = (int)args[1].value.i;
    FFIType type = args[2].type;
    if (get) {
        if (type == FFI_TYPE_POINTER)
            out->i = call(handle, option, args[2].value.p);
        return 1;
    }
    if (option < 0) return 1;
    int group = option / 10000;
    if (group == 0 || group == 3) {
        if (type == FFI_TYPE_POINTER) return 1;
        int64_t value;
        if (type == FFI_TYPE_FLOAT || type == FFI_TYPE_DOUBLE) {
            double number = type == FFI_TYPE_FLOAT ? args[2].value.f : args[2].value.d;
            if (!isfinite(number) || number < -0x1p63 || number >= 0x1p63) return 1;
            value = (int64_t)number;
        } else value = args[2].value.i;
        if (group == 0) out->i = call(handle, option, (long)value);
        else out->i = call(handle, option, (int64_t)value); // curl_off_t
    } else if (group == 1 || group == 2 || group == 4) {
        if (type != FFI_TYPE_POINTER && args[2].value.i != 0) return 1;
        // Darwin ARM64 object and function pointers use the same variadic slot.
        void *value = type == FFI_TYPE_POINTER ? args[2].value.p : NULL;
        out->i = call(handle, option, value);
    }
    return 1;
}
