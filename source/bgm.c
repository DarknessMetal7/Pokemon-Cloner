#include <3ds.h>
#include <3ds/ndsp/ndsp.h>
#include <3ds/ndsp/channel.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bgm.h"

/* BGM em loop via NDSP: carrega o WAV inteiro (~739 KB, 17,1 s a
 * 22050 Hz mono) na memoria linear e enfileira UM wavebuf com
 * looping=true — o DSP repete sozinho, sem thread e sem custo de
 * CPU no Old 3DS. Mesmo padrao de init do audio.c do Save Editor. */

#define BGM_CHN 0
#define BGM_TAXA 22050.0f
#define BGM_PATH "romfs:/bgm.wav"

static void* g_pcm = NULL;
static ndspWaveBuf g_wave;
static int g_started = 0;

static u32 rd32(const u8* p) {
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}
static u16 rd16(const u8* p) { return (u16)(p[0] | (p[1] << 8)); }

/* Le o WAV e devolve o PCM em memoria linear (ou NULL). Valida o
 * formato exato esperado: PCM 16 bits, mono, 22050 Hz. */
static void* bgm_carregar(u32* nsamples) {
    FILE* f = fopen(BGM_PATH, "rb");
    long size;
    u8* buf;
    void* pcm = NULL;
    u32 pos;
    int fmt_ok = 0;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size < 44 || size > 4 * 1024 * 1024) { fclose(f); return NULL; }
    buf = (u8*)malloc((size_t)size);
    if (!buf) { fclose(f); return NULL; }
    if (fread(buf, 1, (size_t)size, f) != (size_t)size) goto fim;
    if (memcmp(buf, "RIFF", 4) != 0 || memcmp(buf + 8, "WAVE", 4) != 0) goto fim;
    for (pos = 12; pos + 8 <= (u32)size; ) {
        u32 chunk = rd32(buf + pos + 4);
        const u8* dados = buf + pos + 8;
        if (pos + 8 + chunk > (u32)size) break;
        if (memcmp(buf + pos, "fmt ", 4) == 0 && chunk >= 16) {
            fmt_ok = (rd16(dados) == 1 && rd16(dados + 2) == 1 &&
                      rd32(dados + 4) == 22050 && rd16(dados + 14) == 16);
        } else if (memcmp(buf + pos, "data", 4) == 0 && fmt_ok && chunk >= 2) {
            *nsamples = chunk / 2;
            pcm = linearAlloc(chunk);
            if (pcm) {
                memcpy(pcm, dados, chunk);
            }
            break;
        }
        pos += 8 + chunk + (chunk & 1);
    }
fim:
    fclose(f);
    free(buf);
    return pcm;
}

static int dsp_disponivel(void) {
    /* Sem dspfirm.cdc no SD o NDSP pode crashar em titulo instalado
     * (o HBL fornece DSP, por isso no .3dsx funcionava). Sem o
     * arquivo: silencio, app segue normal. */
    FILE *f = fopen("sdmc:/3ds/dspfirm.cdc", "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

void bgm_init(void) {
    u32 nsamples = 0;
    float mix[12] = {0.8f, 0.8f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    if (g_started) return;
    g_pcm = bgm_carregar(&nsamples);
    if (!g_pcm || nsamples == 0) return; /* sem BGM: silencioso */
    if (!dsp_disponivel() || ndspInit() != 0) { linearFree(g_pcm); g_pcm = NULL; return; }
    DSP_FlushDataCache(g_pcm, nsamples * sizeof(s16));
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(BGM_CHN);
    ndspChnSetInterp(BGM_CHN, NDSP_INTERP_LINEAR);
    ndspChnSetRate(BGM_CHN, BGM_TAXA);
    ndspChnSetFormat(BGM_CHN, NDSP_FORMAT_MONO_PCM16);
    ndspChnSetMix(BGM_CHN, mix);
    memset(&g_wave, 0, sizeof(g_wave));
    g_wave.data_vaddr = g_pcm;
    g_wave.nsamples = nsamples;
    g_wave.looping = true; /* loop infinito na tela principal */
    g_wave.status = NDSP_WBUF_FREE;
    ndspChnWaveBufAdd(BGM_CHN, &g_wave);
    g_started = 1;
}

void bgm_exit(void) {
    if (!g_started) return;
    g_started = 0;
    ndspChnSetPaused(BGM_CHN, true);
    ndspChnWaveBufClear(BGM_CHN);
    ndspExit();
    if (g_pcm) { linearFree(g_pcm); g_pcm = NULL; }
}
