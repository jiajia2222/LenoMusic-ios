#!/usr/bin/env python3
"""Prepare pinned LenoLang for iOS without runtime executable memory."""
from pathlib import Path
import sys

root, out = map(Path, sys.argv[1:3])
out.mkdir(parents=True, exist_ok=True)

def replace_one(text, old, new):
    if text.count(old) != 1:
        raise SystemExit("Pinned upstream mismatch: " + old[:100])
    return text.replace(old, new, 1)

p = root / "src/module/sys/sys.c"
s = p.read_text()
p.write_text(replace_one(s, "#if TARGET_OS_MAC", "#if TARGET_OS_OSX"))

p = root / "src/module/ffi/ffi.c"
s = p.read_text()
# The pinned upstream has 1024 slots. A slot has a permanent text address.
assert "#define MAX_FFI_CALLBACKS 1024" in s
s = replace_one(s, "static double g_callback_float_result = 0.0;",
    "static _Thread_local double g_callback_float_result = 0.0;")
# Use object identity in addition to the permanent code address for GC.
s = replace_one(s, "static void callback_registry_release_if_owned(int cb_id, void* trampoline) {",
    "static int callback_registry_release_if_owned(int cb_id, void* trampoline, Object* owner) {")
a = s.index("static int callback_registry_release_if_owned(")
b = s.index("/* =====", a)
block = s[a:b]
block = block.replace("return;", "return 0;")
block = replace_one(block, "!g_callback_registry[cb_id].active) {",
    "!g_callback_registry[cb_id].active ||\n"
    "        (owner && (!val_is_obj(g_callback_registry[cb_id].obj) ||\n"
    "                   val_as_obj(g_callback_registry[cb_id].obj) != owner))) {")
block = replace_one(block, "platform_mutex_unlock(&g_callback_mutex);\n}\n",
    "platform_mutex_unlock(&g_callback_mutex);\n    return 1;\n}\n")
s = s[:a] + block + s[b:]
assert s.count("callback_registry_release_if_owned(cb->callback_id, cb->trampoline);") == 2
s = s.replace("callback_registry_release_if_owned(cb->callback_id, cb->trampoline);",
              "callback_registry_release_if_owned(cb->callback_id, cb->trampoline, (Object*)cb);")
s = replace_one(s, "callback_registry_release_if_owned(i, tramp);",
    "if (!callback_registry_release_if_owned(i, tramp, (Object*)cbobj)) return val_bool(0);")
# Decode the low 32 bits of a captured S register as a float, not a double.
s = replace_one(s, """            if (float_idx < max_float_regs)
                ffi_args[i].value.d = regs->float_args[float_idx++];
            else
                ffi_args[i].value.d = 0.0;""",
    """            if (float_idx < max_float_regs) {
                if (atype == FFI_TYPE_FLOAT) {
                    float v;
                    memcpy(&v, &regs->float_args[float_idx++], sizeof(v));
                    ffi_args[i].value.d = (double)v;
                } else {
                    ffi_args[i].value.d = regs->float_args[float_idx++];
                }
            } else {
                ffi_args[i].value.d = 0.0;
            }""")
s = replace_one(s, """            if (int_idx < max_int_regs)
                ffi_args[i].value.i = regs->int_args[int_idx++];
            else
                ffi_args[i].value.i = 0;""",
    """            if (int_idx < max_int_regs) {
                int64_t v = regs->int_args[int_idx++];
                switch (atype) {
                    case FFI_TYPE_INT8: v = (int8_t)v; break;
                    case FFI_TYPE_INT16: v = (int16_t)v; break;
                    case FFI_TYPE_INT32: v = (int32_t)v; break;
                    case FFI_TYPE_UINT8: v = (uint8_t)v; break;
                    case FFI_TYPE_UINT16: v = (uint16_t)v; break;
                    case FFI_TYPE_UINT32: v = (uint32_t)v; break;
                    case FFI_TYPE_BOOL: v = (uint8_t)v != 0; break;
                    default: break;
                }
                ffi_args[i].value.i = v;
            } else {
                ffi_args[i].value.i = 0;
            }""")
# No executable-memory allocator or runtime instruction emission in the iOS build.
a = s.index("#ifdef _WIN32\n#include <windows.h>\n\nstatic void* alloc_executable_memory")
b = s.index("void ffi_callback_free_resources", a)
s = s[:a] + """static void free_executable_memory(void* ptr, size_t size) {
    /* Fixed trampolines reside in the signed Mach-O __TEXT segment. */
    (void)ptr; (void)size;
}

""" + s[b:]
a = s.index("static void* create_callback_trampoline(int cb_id, FFIType ret_type) {")
b = s.index("/* ==================== 兼容函数", a)
s = s[:a] + """#include "leno_ios_callback_table.inc"

typedef struct {
    uint64_t integer_bits;
    uint64_t float_bits;
} LenoIOSCallbackResult;

_Static_assert(sizeof(CallbackRegState) == 128, "callback register layout");
_Static_assert(sizeof(LenoIOSCallbackResult) == 16, "callback return layout");

/* Called by the static assembly entry point. The two integer return registers
 * carry raw result bits; assembly copies the floating result into D0/S0. */
LenoIOSCallbackResult leno_ios_callback_bridge(int cb_id, CallbackRegState* regs) {
    LenoIOSCallbackResult out = {0, 0};
    if (cb_id < 0 || cb_id >= MAX_FFI_CALLBACKS ||
        !g_callback_registry[cb_id].active || !g_callback_registry[cb_id].sig)
        return out;
    FFIType rt = g_callback_registry[cb_id].sig->ret_type;
    FFIValue result = callback_dispatch(cb_id, regs);
    if (rt == FFI_TYPE_FLOAT) {
        float value = (float)result.d;
        uint32_t bits;
        memcpy(&bits, &value, sizeof(bits));
        out.float_bits = bits;
    } else if (rt == FFI_TYPE_DOUBLE) {
        memcpy(&out.float_bits, &result.d, sizeof(out.float_bits));
    } else {
        memcpy(&out.integer_bits, &result, sizeof(out.integer_bits));
    }
    return out;
}

static void* create_callback_trampoline(int cb_id, FFIType ret_type) {
    (void)ret_type;
    if (cb_id < 0 || cb_id >= MAX_FFI_CALLBACKS) return NULL;
    return (void*)leno_ios_callback_table[cb_id];
}

""" + s[b:]
# Existing dispatcher reads register arguments only. Fail explicitly for an
# unsupported signature instead of silently reading zero for stack arguments.
needle = "    int cb_id = callback_registry_reserve();"
s = replace_one(s, needle, """    int ints = 0, floats = 0;
    if (param_count < 0 || param_count > FFI_MAX_ARGS) {
        native_throw_error("iOS callback signature exceeds FFI argument limit");
        return val_null();
    }
    for (int i = 0; i < param_count; ++i) {
        if (param_types[i] == FFI_TYPE_FLOAT || param_types[i] == FFI_TYPE_DOUBLE)
            ++floats;
        else ++ints;
    }
    if (ints > 8 || floats > 8) {
        native_throw_error("iOS callback stack arguments are not implemented");
        return val_null();
    }
""" + needle)
s = s.replace('native_throw_error("无法分配可执行内存");',
              'native_throw_error("iOS static callback slot unavailable");')
p.write_text(s)

# Generate a separate entry point for every upstream callback slot, then one
# common register-saving dispatcher. These instructions are linked AOT.
n = 1024
asm = [".text", ".p2align 2"]
table = []
for i in range(n):
    name = f"leno_ios_callback_{i}"
    asm += [f".globl _{name}", f"_{name}:", f"    mov x16, #{i}",
            "    b L_lenocb_common"]
    table.append(f"extern void {name}(void);")
asm += [
    "L_lenocb_common:",
    "    stp x29, x30, [sp, #-16]!",
    "    mov x29, sp",
    "    sub sp, sp, #128",
    "    stp x0, x1, [sp, #0]",
    "    stp x2, x3, [sp, #16]",
    "    stp x4, x5, [sp, #32]",
    "    stp x6, x7, [sp, #48]",
    "    stp d0, d1, [sp, #64]",
    "    stp d2, d3, [sp, #80]",
    "    stp d4, d5, [sp, #96]",
    "    stp d6, d7, [sp, #112]",
    "    mov x0, x16",
    "    mov x1, sp",
    "    bl _leno_ios_callback_bridge",
    "    fmov d0, x1",
    "    add sp, sp, #128",
    "    ldp x29, x30, [sp], #16",
    "    ret",
]
table += ["static void (*const leno_ios_callback_table[MAX_FFI_CALLBACKS])(void) = {"]
table += [f"    leno_ios_callback_{i}," for i in range(n)]
table += ["};"]
(out / "leno_ios_callbacks.S").write_text("\n".join(asm) + "\n")
(out / "leno_ios_callback_table.inc").write_text("\n".join(table) + "\n")

# Apple ARM64 stack arguments have their natural sizes and alignment, unlike
# generic AAPCS64's eight-byte slots. Keep the existing assembly copier, but
# pack byte offsets into its zero-initialized uint64_t buffer.
p = root / "src/module/ffi/leno_ffi_arm64.c"
s = p.read_text()
# Recover the three saved register pairs below x29, in reverse push order.
s = replace_one(s, '"    mov sp, x29\\n"', '"    sub sp, x29, #48\\n"')
s = replace_one(s,
    '"    ldp x19, x20, [sp], #16\\n"\n'
    '    "    ldp x21, x22, [sp], #16\\n"\n'
    '    "    ldp x23, x24, [sp], #16\\n"',
    '"    ldp x23, x24, [sp], #16\\n"\n'
    '    "    ldp x21, x22, [sp], #16\\n"\n'
    '    "    ldp x19, x20, [sp], #16\\n"')
s = replace_one(s, "static FFIValue call_generic(void* func,",
"""static void darwin_push_stack(uint64_t* stack, size_t* used, FFIType type, uint64_t bits) {
    size_t n = 8;
    switch (type) {
        case FFI_TYPE_BOOL: case FFI_TYPE_UINT8: case FFI_TYPE_INT8: n = 1; break;
        case FFI_TYPE_UINT16: case FFI_TYPE_INT16: n = 2; break;
        case FFI_TYPE_UINT32: case FFI_TYPE_INT32: case FFI_TYPE_FLOAT: n = 4; break;
        default: break;
    }
    *used = (*used + n - 1) & ~(n - 1);
    memcpy((unsigned char*)stack + *used, &bits, n);
    *used += n;
}

static FFIValue call_generic(void* func,""")
s = replace_one(s, "int ngp = 0, nfp = 0, nstk = 0;", "int ngp = 0, nfp = 0;\n    size_t stack_bytes = 0;")
s = replace_one(s, "else stk[nstk++] = bits;", "else darwin_push_stack(stk, &stack_bytes, t, bits);")
s = replace_one(s, "else stk[nstk++] = v;", "else darwin_push_stack(stk, &stack_bytes, t, v);")
s = replace_one(s, "f.nstk = (int64_t)nstk;", "f.nstk = (int64_t)((stack_bytes + 7) / 8);")
a = s.index("    int dcount = 0, icount = 0;", s.index("FFIValue ffi_call_aapcs("))
b = s.index("\n}\n", a)
s = s[:a] + "    return call_generic(func, sig, args, total);" + s[b:]
p.write_text(s)

# LenoWeb currently uses ffi.call_int for curl's variadic functions. Those
# calls must put unnamed arguments on the Darwin stack, not in x2. Dispatch
# only the two explicitly known APIs through a C variadic prototype.
p = root / "src/module/ffi/ffi.c"
s = p.read_text()
s = replace_one(s, "static Value ffi_call_impl(int argc,",
    '#include "ios_curl_varargs.h"\n\nstatic Value ffi_call_impl(int argc,')
s = replace_one(s, "FFIValue result = ffi_call(func, &sig, ffi_args);",
    """FFIValue result = {0};
    if (!leno_ios_curl_varargs(func_name, func, &sig, ffi_args, &result))
        result = ffi_call(func, &sig, ffi_args);""")
p.write_text(s)
