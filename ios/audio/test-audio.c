#include <assert.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
extern int32_t ma_dll_engine_init(void);
extern void ma_dll_engine_uninit(void);
extern void *ma_dll_sound_create(const char *);
extern void ma_dll_sound_destroy(void *);
extern float ma_dll_sound_get_duration(void *);
extern int32_t ma_dll_sound_seek(void *, double);
extern void *ma_dll_decoder_open(const char *);
extern void ma_dll_decoder_close(void *);
extern int32_t ma_dll_decoder_get_sample_rate(void *);
extern int32_t ma_dll_decoder_get_length_in_pcm_frames(void *);
extern void *ma_dll_spectrum_create(const char *,int32_t);
extern int32_t ma_dll_spectrum_update(void *,double,int32_t,float *,int32_t);
extern void ma_dll_spectrum_destroy(void *);

int main(int argc,char **argv) {
    assert(argc==2);
    void *d=ma_dll_decoder_open(argv[1]);
    assert(d && ma_dll_decoder_get_sample_rate(d)==48000);
    assert(ma_dll_decoder_get_length_in_pcm_frames(d)==48000);
    ma_dll_decoder_close(d);
    assert(ma_dll_engine_init()==0);
    void *s=ma_dll_sound_create(argv[1]);
    assert(s && fabsf(ma_dll_sound_get_duration(s)-1.0f)<0.02f);
    assert(ma_dll_sound_seek(s,0.25)==0);
    ma_dll_sound_destroy(s);
    ma_dll_engine_uninit();
    void *sp=ma_dll_spectrum_create(argv[1],2048);
    assert(sp);
    float out[32]={0};
    assert(ma_dll_spectrum_update(sp,0.5,32,out,32)==32);
    float max=0;
    for(int i=0;i<32;i++) { assert(isfinite(out[i])&&out[i]>=0&&out[i]<=1); if(out[i]>max)max=out[i]; }
    assert(max>0.1f);
    ma_dll_spectrum_destroy(sp);
    puts("LENO_AUDIO_TEST=PASS");
    return 0;
}
