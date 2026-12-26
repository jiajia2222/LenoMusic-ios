/* Independent iOS adapter for the public LenoMusic miniaudio ABI.
 * Links pinned upstream miniaudio, rather than reusing desktop binaries.
 * SPDX-License-Identifier: Apache-2.0
 */
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#include <stdint.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__)
#define API __attribute__((visibility("default")))
#else
#define API
#endif

static ma_engine engine;
static ma_bool32 initialized = MA_FALSE;
static ma_sound direct_sound;
static ma_bool32 direct_ready = MA_FALSE;

API int32_t ma_dll_engine_init(void) {
    if (initialized) return MA_SUCCESS;
    ma_engine_config config = ma_engine_config_init();
    /* The offline host test renders manually without an audio device. */
#ifdef LENO_AUDIO_OFFLINE_TEST
    config.noDevice = MA_TRUE;
    config.channels = 2;
    config.sampleRate = 48000;
#endif
    ma_result r = ma_engine_init(&config, &engine);
    initialized = (r == MA_SUCCESS);
    return r;
}
API int32_t ma_dll_engine_stop(void) {
    if (!initialized) return MA_INVALID_OPERATION;
    if (direct_ready) ma_sound_stop(&direct_sound);
    return ma_engine_stop(&engine);
}
API void ma_dll_engine_uninit(void) {
    if (!initialized) return;
    if (direct_ready) { ma_sound_uninit(&direct_sound); direct_ready = MA_FALSE; }
    ma_engine_uninit(&engine); initialized = MA_FALSE;
}
API int32_t ma_dll_engine_get_sample_rate(void) { return initialized ? (int32_t)ma_engine_get_sample_rate(&engine) : 0; }
API int32_t ma_dll_engine_get_channels(void) { return initialized ? (int32_t)ma_engine_get_channels(&engine) : 0; }
API void ma_dll_engine_set_volume(double v) { if (initialized && isfinite(v)) ma_engine_set_volume(&engine, (float)v); }
API double ma_dll_engine_get_volume(void) { return initialized ? ma_engine_get_volume(&engine) : 0; }
API int32_t ma_dll_engine_play_sound(const char *path) {
    if (!initialized || !path) return MA_INVALID_ARGS;
    if (direct_ready) { ma_sound_uninit(&direct_sound); direct_ready = MA_FALSE; }
    ma_result r = ma_sound_init_from_file(&engine, path, MA_SOUND_FLAG_STREAM, NULL, NULL, &direct_sound);
    if (r != MA_SUCCESS) return r;
    direct_ready = MA_TRUE;
    r = ma_engine_start(&engine);
    if (r != MA_SUCCESS) return r;
    return ma_sound_start(&direct_sound);
}
API void *ma_dll_sound_create(const char *path) {
    if (!initialized || !path) return NULL;
    ma_sound *s = calloc(1, sizeof(*s));
    if (!s) return NULL;
    if (ma_sound_init_from_file(&engine, path, MA_SOUND_FLAG_STREAM, NULL, NULL, s) != MA_SUCCESS) { free(s); return NULL; }
    return s;
}
API void ma_dll_sound_destroy(void *h) { if (h) { ma_sound_uninit(h); free(h); } }
API int32_t ma_dll_sound_start(void *h) { return h ? ma_sound_start(h) : MA_INVALID_ARGS; }
API int32_t ma_dll_sound_stop(void *h) { return h ? ma_sound_stop(h) : MA_INVALID_ARGS; }
API int32_t ma_dll_sound_is_playing(void *h) { return h && ma_sound_is_playing(h); }
API void ma_dll_sound_set_volume(void *h,double v) { if (h && isfinite(v)) ma_sound_set_volume(h,(float)v); }
API double ma_dll_sound_get_volume(void *h) { return h ? ma_sound_get_volume(h) : 0; }
API int32_t ma_dll_sound_seek(void *h,double sec) {
    if (!h || !isfinite(sec) || sec < 0) return MA_INVALID_ARGS;
    ma_uint32 rate=0;
    ma_result r=ma_sound_get_data_format(h,NULL,NULL,&rate,NULL,0);
    if (r!=MA_SUCCESS || !rate || sec >= 0x1p64/rate) return MA_INVALID_ARGS;
    return ma_sound_seek_to_pcm_frame(h,(ma_uint64)(sec*rate));
}
API float ma_dll_sound_get_position(void *h) {
    float v=0; if (h) ma_sound_get_cursor_in_seconds(h,&v); return v;
}
API float ma_dll_sound_get_duration(void *h) {
    float v=0; if (h) ma_sound_get_length_in_seconds(h,&v); return v;
}
API void ma_dll_sound_set_looping(void *h,int32_t v) { if (h) ma_sound_set_looping(h,v!=0); }
API int32_t ma_dll_sound_is_looping(void *h) { return h && ma_sound_is_looping(h); }
API void ma_dll_sound_set_pitch(void *h,double v) { if (h && isfinite(v) && v>0) ma_sound_set_pitch(h,(float)v); }
API double ma_dll_sound_get_pitch(void *h) { return h ? ma_sound_get_pitch(h) : 0; }
API void ma_dll_sound_set_pan(void *h,double v) { if (h && isfinite(v)) ma_sound_set_pan(h,(float)v); }
API double ma_dll_sound_get_pan(void *h) { return h ? ma_sound_get_pan(h) : 0; }

API void *ma_dll_decoder_open(const char *path) {
    if (!path) return NULL;
    ma_decoder *d=calloc(1,sizeof(*d)); if (!d) return NULL;
    if (ma_decoder_init_file(path,NULL,d)!=MA_SUCCESS) { free(d); return NULL; }
    return d;
}
API void ma_dll_decoder_close(void *h) { if (h) { ma_decoder_uninit(h); free(h); } }
API int32_t ma_dll_decoder_get_sample_rate(void *h) { return h ? (int32_t)((ma_decoder*)h)->outputSampleRate : 0; }
API int32_t ma_dll_decoder_get_channels(void *h) { return h ? (int32_t)((ma_decoder*)h)->outputChannels : 0; }
API int32_t ma_dll_decoder_get_format(void *h) {
    if (!h) return -1;
    switch (((ma_decoder*)h)->outputFormat) {
        case ma_format_f32: return 0; case ma_format_s16: return 1;
        case ma_format_s24: return 2; case ma_format_s32: return 3;
        case ma_format_u8: return 4; default: return -1;
    }
}
API int32_t ma_dll_decoder_get_length_in_pcm_frames(void *h) {
    ma_uint64 n=0;
    if (!h || ma_decoder_get_length_in_pcm_frames(h,&n)!=MA_SUCCESS) return 0;
    return n>INT32_MAX ? INT32_MAX : (int32_t)n;
}

/* Original visualizer needs a separate decoder tracking playback time.
 * Mono conversion, Hann window and radix-2 FFT are implemented here. */
typedef struct { ma_decoder d; int n; float *pcm,*re,*im; } Spectrum;
static void fft(float *re,float *im,int n) {
    for (int i=1,j=0;i<n;i++) {
        int bit=n>>1;
        for (; j&bit; bit>>=1) j^=bit;
        j^=bit;
        if (i<j) { float a=re[i],b=im[i]; re[i]=re[j]; im[i]=im[j]; re[j]=a; im[j]=b; }
    }
    for (int len=2;len<=n;len<<=1) {
        double angle=-6.283185307179586/len;
        float wr0=(float)cos(angle),wi0=(float)sin(angle);
        for (int i=0;i<n;i+=len) {
            float wr=1,wi=0;
            for(int j=0;j<len/2;j++) {
                int a=i+j,b=a+len/2;
                float tr=wr*re[b]-wi*im[b],ti=wr*im[b]+wi*re[b];
                re[b]=re[a]-tr; im[b]=im[a]-ti; re[a]+=tr; im[a]+=ti;
                float tmp=wr*wr0-wi*wi0; wi=wr*wi0+wi*wr0; wr=tmp;
            }
        }
    }
}
API void *ma_dll_spectrum_create(const char *path,int32_t n) {
    if (!path || n<64 || n>32768 || (n&(n-1))) return NULL;
    Spectrum *s=calloc(1,sizeof(*s)); if (!s) return NULL;
    s->n=n;
    ma_decoder_config cfg=ma_decoder_config_init(ma_format_f32,1,0);
    if (ma_decoder_init_file(path,&cfg,&s->d)!=MA_SUCCESS) { free(s); return NULL; }
    s->pcm=calloc((size_t)n*3,sizeof(float));
    if (!s->pcm) { ma_decoder_uninit(&s->d); free(s); return NULL; }
    s->re=s->pcm+n; s->im=s->re+n;
    return s;
}
API void ma_dll_spectrum_destroy(void *h) {
    Spectrum *s=h; if (s) { ma_decoder_uninit(&s->d); free(s->pcm); free(s); }
}
API int32_t ma_dll_spectrum_get_sample_rate(void *h) { return h ? (int32_t)((Spectrum*)h)->d.outputSampleRate : 0; }
API int32_t ma_dll_spectrum_get_channels(void *h) { return h ? (int32_t)((Spectrum*)h)->d.outputChannels : 0; }
API int32_t ma_dll_spectrum_get_fft_size(void *h) { return h ? ((Spectrum*)h)->n : 0; }
API int32_t ma_dll_spectrum_update(void *h,double pos,int32_t bands,float *out,int32_t cap) {
    Spectrum *s=h;
    if (!s || !out || bands<1 || bands>128 || cap<bands || !isfinite(pos) || pos<0) return MA_INVALID_ARGS;
    double sample=pos*s->d.outputSampleRate;
    if (sample>=0x1p64) return MA_INVALID_ARGS;
    ma_uint64 start=(ma_uint64)sample;
    if (start>(ma_uint64)s->n/2) start-=s->n/2; else start=0;
    if (ma_decoder_seek_to_pcm_frame(&s->d,start)!=MA_SUCCESS) return MA_ERROR;
    ma_uint64 got=0;
    memset(s->pcm,0,(size_t)s->n*sizeof(float));
    ma_result r=ma_decoder_read_pcm_frames(&s->d,s->pcm,s->n,&got);
    if (r!=MA_SUCCESS && r!=MA_AT_END) return r;
    for(int i=0;i<s->n;i++) {
        s->re[i]=s->pcm[i]*(float)(0.5-0.5*cos(6.283185307179586*i/(s->n-1)));
        s->im[i]=0;
    }
    fft(s->re,s->im,s->n);
    double low=20.0,high=fmin(20000.0,s->d.outputSampleRate/2.0);
    if (high<=low) return MA_INVALID_ARGS;
    for(int b=0;b<bands;b++) {
        int lo=(int)floor(low*pow(high/low,(double)b/bands)*s->n/s->d.outputSampleRate);
        int hi=(int)ceil(low*pow(high/low,(double)(b+1)/bands)*s->n/s->d.outputSampleRate);
        if(lo<1) lo=1;
        if(hi<=lo) hi=lo+1;
        if(hi>s->n/2) hi=s->n/2;
        float mag=0;
        for(int k=lo;k<hi;k++) mag=fmaxf(mag,hypotf(s->re[k],s->im[k])*4/s->n);
        out[b]=fminf(1.0f,mag);
    }
    return bands;
}

API int32_t ma_dll_get_version(void) { return MA_VERSION_MAJOR*10000 + MA_VERSION_MINOR*100 + MA_VERSION_REVISION; }
API int32_t ma_dll_has_vorbis(void) { return 0; } /* no stb_vorbis in this pinned build */
