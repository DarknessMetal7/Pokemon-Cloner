/* Som da logo Team Darkness Metal: ver logo_som.h.
 * PCM embutido em logo_som_data.h (22050 Hz mono, 2,4 s),
 * canal NDSP 23 (BGM usa o 0), mix 0,55 nos dois lados
 * (volume seguro). O NDSP e desligado em logo_som_parar()
 * para a BGM iniciar do zero, sem sobrepor. Sem
 * dspfirm.cdc/NDSP/memoria: silencio, app segue normal. */
#include <3ds.h>
#include <stdio.h>
#include <string.h>
#include "logo_som.h"
#include "logo_som_data.h"
#define LOGO_SOM_CHN 23
#define LOGO_SOM_TAXA 22050.0f
#define LOGO_SOM_VOLUME 0.55f
static void *g_logo_buf = NULL;
static ndspWaveBuf g_logo_wave;
static int g_logo_ativo = 0;
void logo_som_tocar(void) {
    FILE *f;
    float mix[12] = {LOGO_SOM_VOLUME, LOGO_SOM_VOLUME, 0.0f, 0.0f,
                     0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    if (g_logo_ativo) return;
    /* Sem dspfirm.cdc no SD o NDSP pode crashar em titulo
     * instalado: silencio, igual a BGM dos irmaos. */
    f = fopen("sdmc:/3ds/dspfirm.cdc", "rb");
    if (!f) return;
    fclose(f);
    g_logo_buf = linearAlloc(LOGO_SOM_AMOSTRAS * sizeof(s16));
    if (!g_logo_buf) return;
    memcpy(g_logo_buf, logo_som_pcm, LOGO_SOM_AMOSTRAS * sizeof(s16));
    if (ndspInit() != 0) {
        linearFree(g_logo_buf);
        g_logo_buf = NULL;
        return;
    }
    DSP_FlushDataCache(g_logo_buf, LOGO_SOM_AMOSTRAS * sizeof(s16));
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(LOGO_SOM_CHN);
    ndspChnSetInterp(LOGO_SOM_CHN, NDSP_INTERP_LINEAR);
    ndspChnSetRate(LOGO_SOM_CHN, LOGO_SOM_TAXA);
    ndspChnSetFormat(LOGO_SOM_CHN, NDSP_FORMAT_MONO_PCM16);
    ndspChnSetMix(LOGO_SOM_CHN, mix);
    memset(&g_logo_wave, 0, sizeof(g_logo_wave));
    g_logo_wave.data_vaddr = g_logo_buf;
    g_logo_wave.nsamples = LOGO_SOM_AMOSTRAS;
    g_logo_wave.looping = false;
    ndspChnWaveBufAdd(LOGO_SOM_CHN, &g_logo_wave);
    g_logo_ativo = 1;
}
void logo_som_parar(void) {
    if (!g_logo_ativo) return;
    g_logo_ativo = 0;
    ndspChnSetPaused(LOGO_SOM_CHN, true);
    ndspChnWaveBufClear(LOGO_SOM_CHN);
    ndspExit(); /* BGM inicia depois, sem sobrepor */
    if (g_logo_buf) {
        linearFree(g_logo_buf);
        g_logo_buf = NULL;
    }
}
