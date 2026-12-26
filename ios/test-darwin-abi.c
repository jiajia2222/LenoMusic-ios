#include "leno_ffi.h"
#include "ios_curl_varargs.h"
#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>

static int32_t stack_ints(int32_t a,int32_t b,int32_t c,int32_t d,int32_t e,
                         int32_t f,int32_t g,int32_t h,int32_t i,int32_t j) {
    return a+b+c+d+e+f+g+h+i*10+j*100;
}
static double stack_floats(float a,float b,float c,float d,float e,float f,
                           float g,float h,float i,double j) {
    return a+b+c+d+e+f+g+h+i*10+j*100;
}
static int fake_curl(void *handle,int option,...) {
    assert(handle==(void*)0x1234);
    va_list ap; va_start(ap,option);
    int result=0;
    switch(option) {
        case 13: assert(va_arg(ap,long)==12345L); break;
        case 10002: assert(strcmp(va_arg(ap,void*),"https://example.com")==0); break;
        case 30115: assert(va_arg(ap,int64_t)==INT64_C(0x123456789)); break;
        case 0x200002: *va_arg(ap,long*)=42; break;
        default: result=43; break;
    }
    va_end(ap); return result;
}
int main(void) {
    FFISignature sig={.ret_type=FFI_TYPE_INT32,.nargs=10};
    FFIArg a[FFI_MAX_ARGS]={0};
    for(int i=0;i<10;++i){a[i].type=FFI_TYPE_INT32;a[i].value.i=i+1;}
    assert((int32_t)ffi_call((void*)stack_ints,&sig,a).i==1126);
    sig.ret_type=FFI_TYPE_DOUBLE;
    for(int i=0;i<9;++i){a[i].type=FFI_TYPE_FLOAT;a[i].value.f=(float)(i+1);}
    a[9].type=FFI_TYPE_DOUBLE;a[9].value.d=10;
    assert(ffi_call((void*)stack_floats,&sig,a).d==1126.0);
    sig.nargs=3;
    a[0].type=FFI_TYPE_POINTER;a[0].value.p=(void*)0x1234;
    a[1].type=FFI_TYPE_INT;a[2].type=FFI_TYPE_INT;
    FFIValue r={0};
    a[1].value.i=13;a[2].value.i=12345;
    assert(leno_ios_curl_varargs("curl_easy_setopt",(void*)fake_curl,&sig,a,&r)&&r.i==0);
    a[1].value.i=10002;a[2].type=FFI_TYPE_POINTER;a[2].value.p="https://example.com";
    assert(leno_ios_curl_varargs("curl_easy_setopt",(void*)fake_curl,&sig,a,&r)&&r.i==0);
    a[1].value.i=30115;a[2].type=FFI_TYPE_INT;a[2].value.i=INT64_C(0x123456789);
    assert(leno_ios_curl_varargs("curl_easy_setopt",(void*)fake_curl,&sig,a,&r)&&r.i==0);
    long status=0;a[1].value.i=0x200002;a[2].type=FFI_TYPE_POINTER;a[2].value.p=&status;
    assert(leno_ios_curl_varargs("curl_easy_getinfo",(void*)fake_curl,&sig,a,&r)&&r.i==0&&status==42);
    return 0;
}
