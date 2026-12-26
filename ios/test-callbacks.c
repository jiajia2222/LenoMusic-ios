// Test AOT register capture and return on the arm64 CI host.
#include <assert.h>
#include <stdint.h>
#include <string.h>
typedef struct { int64_t i[8]; double d[8]; } Regs;
typedef struct { uint64_t i, fp; } Result;
extern void leno_ios_callback_0(void);
extern void leno_ios_callback_17(void);
extern void leno_ios_callback_1023(void);
Result leno_ios_callback_bridge(int id, Regs *r) {
    Result ret = {0,0};
    if (id == 0) {
        assert(r->i[0] == 123 && r->i[1] == 456 && r->d[0] == 1.25);
        ret.i = 579;
    } else if (id == 17) {
        float f, value = 3.25f;
        memcpy(&f, &r->d[0], sizeof(f));
        assert(f == 1.5f);
        uint32_t bits; memcpy(&bits, &value, sizeof(bits)); ret.fp = bits;
    } else {
        assert(id == 1023 && r->d[0] == 2.5);
        double value = 7.75;
        memcpy(&ret.fp, &value, sizeof(value));
    }
    return ret;
}
int main(void) {
    assert(((int64_t (*)(int64_t, double, int64_t))leno_ios_callback_0)(123,1.25,456) == 579);
    assert(((float (*)(float))leno_ios_callback_17)(1.5f) == 3.25f);
    assert(((double (*)(double))leno_ios_callback_1023)(2.5) == 7.75);
    return 0;
}
