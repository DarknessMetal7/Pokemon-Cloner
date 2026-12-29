/* Stub minimo de libctru <3ds/ndsp/channel.h> SO para checagem de
 * sintaxe no PC (gcc -fsyntax-only). NAO e a header real do
 * devkitARM e NAO serve para compilar o app de verdade — o build
 * real e o GitHub Actions (ver .github/workflows/build.yml).
 * Os nomes e valores seguem a channel.h da libctru atual
 * (NDSP_FORMAT_* sao compostos pelos macros NDSP_CHANNELS e
 * NDSP_ENCODING, como na header real). */
#pragma once

#include <3ds.h>
#include <3ds/ndsp/ndsp.h>

enum {
    NDSP_ENCODING_PCM8 = 0,
    NDSP_ENCODING_PCM16,
    NDSP_ENCODING_ADPCM,
};

#define NDSP_CHANNELS(n)  ((u32)(n) & 3)
#define NDSP_ENCODING(n) (((u32)(n) & 3) << 2)

enum {
    NDSP_FORMAT_MONO_PCM8    = NDSP_CHANNELS(1) | NDSP_ENCODING(NDSP_ENCODING_PCM8),
    NDSP_FORMAT_MONO_PCM16   = NDSP_CHANNELS(1) | NDSP_ENCODING(NDSP_ENCODING_PCM16),
    NDSP_FORMAT_MONO_ADPCM   = NDSP_CHANNELS(1) | NDSP_ENCODING(NDSP_ENCODING_ADPCM),
    NDSP_FORMAT_STEREO_PCM8  = NDSP_CHANNELS(2) | NDSP_ENCODING(NDSP_ENCODING_PCM8),
    NDSP_FORMAT_STEREO_PCM16 = NDSP_CHANNELS(2) | NDSP_ENCODING(NDSP_ENCODING_PCM16),
    NDSP_FORMAT_PCM8  = NDSP_FORMAT_MONO_PCM8,
    NDSP_FORMAT_PCM16 = NDSP_FORMAT_MONO_PCM16,
    NDSP_FORMAT_ADPCM = NDSP_FORMAT_MONO_ADPCM,
};

typedef enum {
    NDSP_INTERP_POLYPHASE = 0,
    NDSP_INTERP_LINEAR    = 1,
    NDSP_INTERP_NONE      = 2
} ndspInterpType;

void ndspChnReset(int id);
void ndspChnSetInterp(int id, ndspInterpType type);
void ndspChnSetRate(int id, float rate);
void ndspChnSetFormat(int id, u16 format);
void ndspChnSetMix(int id, float mix[12]);
void ndspChnWaveBufAdd(int id, ndspWaveBuf* buf);
void ndspChnWaveBufClear(int id);
void ndspChnSetPaused(int id, bool paused);
