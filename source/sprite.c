/* Pokemon Cloner — Sprites EMBUTIDOS no romfs (sob demanda)
 * por DarknessMetal7.
 *
 * Os sprites dos 1.025 Pokemon vao EMBUTIDOS no .cia/.3dsx, em
 * romfs:/sprites/%04d.png (96x96, fonte PokeAPI — os mesmos PNGs
 * do Pokemon Save Editor V2, ver tools/sprites.zip), e o app
 * carrega do romfs so o que esta na tela: a pagina atual da grade
 * 6x5 (30 sprites pre-reduzidos, cache em main.c) + o sprite
 * grande do selecionado. Sem nenhuma configuracao do usuario,
 * tudo funciona. ZERO arquivos no SD.
 *
 * ORDEM DE BUSCA: (1) o cartao SD, em
 * sdmc:/3ds/PokemonCloner/sprites/%04d.png, se o arquivo existir —
 * e uma sobrescrita OPCIONAL, para sprites personalizados;
 * (2) senao o romfs embutido. Sem o arquivo em nenhum dos dois
 * lugares, o app desenha o emblema do tipo e continua com todas
 * as informacoes em texto. O app funciona 100% offline.
 *
 * MEMORIA (por que pre-reduzir a grade): uma textura 128x128
 * RGBA8 ocupa 64 KB de memoria linear; as 30 celulas da grade
 * 6x5 em tamanho cheio seriam ~1,9 MB so de sprites, alem dos
 * fundos e do sprite grande — arriscado no Old 3DS (64 MB de
 * SystemMode, memoria linear disputada). Pre-reduzindo cada
 * sprite da grade para 48x48 (media de area, uma vez por pagina,
 * nunca por movimento), a textura cai para 64x64 = 16 KB e a
 * pagina inteira fica em ~480 KB. O sprite grande continua
 * 96x96 (textura 128x128 = 64 KB, um so). Total: ~544 KB.
 * A alternativa (manter 96x96 e confiar so no GPU_LINEAR para
 * minificar 96 -> 40px) gastaria 4x mais memoria e amostragem
 * da GPU a cada frame, sem ganho visual numa celula de 40px;
 * a media de area na CPU, uma vez por pagina, e mais barata e
 * da um resultado mais limpo (sem serrilhado de minificacao).
 *
 * CORRECAO DAS CORES (sprites cinza/desbotados no 3DS real):
 * o lodepng entrega os pixels em R,G,B,A (nessa ordem de bytes),
 * mas o formato GPU_RGBA8 do 3DS espera A,B,G,R. Copiar o u32
 * direto, como a versao anterior fazia, troca os canais (o alfa
 * vai parar no vermelho etc.) e o sprite sai cinza/desbotado.
 * A correcao e inverter os 4 bytes de cada pixel com
 * __builtin_bswap32 na hora do upload — e o que o tex3ds e os
 * carregadores de PNG do 3DS fazem. Nao muda a orientacao.
 *
 * Como funciona: o lodepng decodifica o PNG para RGBA8 (linha 0 =
 * topo da imagem); se pedido, a imagem e pre-reduzida por media
 * de area; depois os pixels sao reescritos em blocos 8x8 (ordem
 * de Morton), como a GPU do 3DS espera (mesma formula usada pelo
 * Anemone3DS e pelo exemplo de imagem em memoria do citro2d).
 * A textura precisa ter dimensoes potencia de 2 (min. 64, max.
 * 1024), entao a imagem e colocada no canto de uma textura POT
 * maior e a subtextura aponta so para a regiao usada. UVs:
 * top=1.0f, bottom=1-h/th (padrao do citro2d/tex3ds).
 * Filtro GPU_LINEAR nos dois sentidos: a grade desenha 48 -> 40px
 * e o sprite grande 96 -> ~90px; com GPU_NEAREST a minificacao
 * serrilha. LINEAR aqui e barato (poucas dezenas de quads).
 *
 * ORIENTACAO: o sprite aparece DE PE, sem correcao (a escrita
 * linha j do PNG -> linha j da textura + UVs acima reproduzem o
 * layout do tex3ds oficial e do Anemone3DS). A versao anterior
 * ja foi testada no 3DS real e a orientacao estava certa; esta
 * reconstrucao nao mexe nisso, so nos canais de cor e no tamanho.
 *
 * Formas com sprite proprio (289, romfs:/sprites/formas/) usam
 * esse sprite na pagina; sem sprite proprio, cai para a base e
 * a tela avisa (ver source/formas_sprite_data.h).
 * O lodepng.c/h e o LodePNG oficial (licenca zlib, incluido aqui
 * para o build nao depender de pacote portlibs; compilado como C). */

#include "sprite.h"
#include "lodepng.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SPRITE_DIR "sdmc:/3ds/PokemonCloner/sprites"
#define SPRITE_ROMFS_DIR "romfs:/sprites"
#define SPRITE_TEX_MIN 64
#define SPRITE_TEX_MAX 1024

/* Menor potencia de 2 >= n, entre 64 e 1024. */
static u32 pot_acima(u32 n) {
    u32 p = SPRITE_TEX_MIN;
    while (p < n && p < SPRITE_TEX_MAX) p <<= 1;
    return p;
}

/* Pre-reduz `rgba` (w x h, R,G,B,A) para caber em maxDim x maxDim
 * por MEDIA DE AREA: cada pixel de saida e a media dos pixels da
 * caixa de origem correspondente, com a cor pesada pelo alfa
 * (premultiplicado) para a borda transparente nao escurecer nem
 * criar halo. 96 -> 48 e exato (caixas 2x2). Devolve um buffer
 * novo (malloc) e o novo tamanho em outW/outH, ou NULL se nao
 * precisava reduzir (ja cabe) ou faltou memoria — nesses casos o
 * chamador usa o buffer original. */
static unsigned char *reduzir_area(const unsigned char *rgba, unsigned w,
                                   unsigned h, int maxDim,
                                   unsigned *outW, unsigned *outH) {
    unsigned dw, dh, x, y;
    unsigned char *dst;
    if (maxDim <= 0 || ((int)w <= maxDim && (int)h <= maxDim)) return NULL;
    if (w >= h) {
        dw = (unsigned)maxDim;
        dh = (h * dw + w / 2) / w;
    } else {
        dh = (unsigned)maxDim;
        dw = (w * dh + h / 2) / h;
    }
    if (dw == 0) dw = 1;
    if (dh == 0) dh = 1;
    dst = (unsigned char *)malloc((size_t)dw * dh * 4);
    if (dst == NULL) return NULL;
    for (y = 0; y < dh; y++) {
        unsigned sy0 = (y * h) / dh;
        unsigned sy1 = ((y + 1) * h) / dh;
        if (sy1 <= sy0) sy1 = sy0 + 1;
        if (sy1 > h) sy1 = h;
        for (x = 0; x < dw; x++) {
            unsigned sx0 = (x * w) / dw;
            unsigned sx1 = ((x + 1) * w) / dw;
            unsigned ix, iy;
            unsigned long somaA = 0, somaR = 0, somaG = 0, somaB = 0;
            unsigned n = 0;
            unsigned char *px;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sx1 > w) sx1 = w;
            for (iy = sy0; iy < sy1; iy++) {
                for (ix = sx0; ix < sx1; ix++) {
                    const unsigned char *p = rgba + ((size_t)iy * w + ix) * 4;
                    unsigned a = p[3];
                    somaA += a;
                    somaR += (unsigned)p[0] * a;
                    somaG += (unsigned)p[1] * a;
                    somaB += (unsigned)p[2] * a;
                    n++;
                }
            }
            px = dst + ((size_t)y * dw + x) * 4;
            px[3] = (unsigned char)(n ? (somaA + n / 2) / n : 0);
            if (somaA > 0) {
                px[0] = (unsigned char)((somaR + somaA / 2) / somaA);
                px[1] = (unsigned char)((somaG + somaA / 2) / somaA);
                px[2] = (unsigned char)((somaB + somaA / 2) / somaA);
            } else {
                px[0] = px[1] = px[2] = 0;
            }
        }
    }
    *outW = dw;
    *outH = dh;
    return dst;
}

/* Tenta carregar o PNG de `path` (decodifica, reduz se maxDim > 0
 * e monta a textura). Retorna 1 e preenche sp se carregou; 0 se o
 * arquivo nao existe, nao e PNG valido ou e grande demais. */
static int tentar_carregar(const char *path, Sprite *sp, int maxDim) {
    unsigned char *rgba = NULL;
    unsigned char *reduzido = NULL;
    unsigned w = 0, h = 0;
    unsigned erro;
    C3D_Tex *tex;
    Tex3DS_SubTexture *sub;
    u32 tw, th, i, j;

    erro = lodepng_decode32_file(&rgba, &w, &h, path);
    if (erro != 0 || rgba == NULL || w == 0 || h == 0 ||
        w > SPRITE_TEX_MAX || h > SPRITE_TEX_MAX) {
        free(rgba);
        return 0;
    }

    if (maxDim > 0) {
        unsigned rw = 0, rh = 0;
        reduzido = reduzir_area(rgba, w, h, maxDim, &rw, &rh);
        if (reduzido != NULL) {
            free(rgba);
            rgba = reduzido;
            w = rw;
            h = rh;
        }
    }

    tw = pot_acima(w);
    th = pot_acima(h);
    tex = (C3D_Tex *)malloc(sizeof(C3D_Tex));
    sub = (Tex3DS_SubTexture *)malloc(sizeof(Tex3DS_SubTexture));
    if (tex == NULL || sub == NULL) {
        free(tex); free(sub); free(rgba);
        return 0;
    }
    if (C3D_TexInit(tex, (u16)tw, (u16)th, GPU_RGBA8) == false) {
        free(tex); free(sub); free(rgba);
        return 0;
    }
    /* LINEAR: minificacao suave (grade 48->40px, grande 96->~90px). */
    C3D_TexSetFilter(tex, GPU_LINEAR, GPU_LINEAR);
    memset(tex->data, 0, (size_t)tw * th * sizeof(u32));

    /* Reescreve o RGBA linear em blocos 8x8 (ordem de Morton), como
     * a GPU do 3DS espera. j = linha da imagem (0 = topo).
     * __builtin_bswap32: o lodepng entrega R,G,B,A e o GPU_RGBA8
     * espera A,B,G,R — inverter os bytes de cada pixel e a
     * correcao dos sprites cinza/desbotados (ver o topo do arquivo). */
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            u32 off = ((((j >> 3) * (tw >> 3) + (i >> 3)) << 6) +
                       ((i & 1) | ((j & 1) << 1) | ((i & 2) << 1) | ((j & 2) << 2) |
                        ((i & 4) << 2) | ((j & 4) << 3)));
            ((u32 *)tex->data)[off] =
                __builtin_bswap32(((u32 *)rgba)[(size_t)j * w + i]);
        }
    }
    free(rgba);
    C3D_TexFlush(tex);

    sub->width = (float)w;
    sub->height = (float)h;
    sub->left = 0.0f;
    sub->top = 1.0f;
    sub->right = (float)w / (float)tw;
    sub->bottom = 1.0f - ((float)h / (float)th);

    sp->img.tex = tex;
    sp->img.subtex = sub;
    sp->ok = 1;
    return 1;
}

static int carregar_dex(u16 dex, Sprite *sp, int maxDim) {
    char path[128];

    if (sp == NULL) return 0;
    memset(sp, 0, sizeof(*sp));

    /* (1) SD: sobrescrita opcional (sprites personalizados). */
    snprintf(path, sizeof(path), SPRITE_DIR "/%04d.png", (int)dex);
    if (tentar_carregar(path, sp, maxDim)) return 1;

    /* (2) RomFS embutido: padrao, sem configuracao do usuario. */
    snprintf(path, sizeof(path), SPRITE_ROMFS_DIR "/%04d.png", (int)dex);
    if (tentar_carregar(path, sp, maxDim)) return 1;

    /* Sem sprite em nenhum lugar: placeholder (sp->ok = 0). */
    return 0;
}

int sprite_carregar(u16 dex, Sprite *sp) {
    return carregar_dex(dex, sp, 0);
}

int sprite_carregar_forma(int formaSprite, Sprite *sp) {
    char path[128];
    if (sp == NULL || formaSprite < 0) return 0;
    memset(sp, 0, sizeof(*sp));
    /* (1) SD: sobrescrita opcional, igual ao sprite base. */
    snprintf(path, sizeof(path), SPRITE_DIR "/formas/%03d.png", formaSprite);
    if (tentar_carregar(path, sp, 0)) return 1;
    /* (2) RomFS embutido: padrao, sem configuracao do usuario. */
    snprintf(path, sizeof(path), SPRITE_ROMFS_DIR "/formas/%03d.png",
             formaSprite);
    if (tentar_carregar(path, sp, 0)) return 1;
    return 0;
}

int sprite_carregar_reduzido(u16 dex, Sprite *sp, int maxDim) {
    return carregar_dex(dex, sp, maxDim);
}

void sprite_liberar(Sprite *sp) {
    if (sp == NULL) return;
    if (sp->img.tex != NULL) {
        C3D_TexDelete(sp->img.tex);
        free(sp->img.tex);
    }
    if (sp->img.subtex != NULL) {
        free((void *)sp->img.subtex);
    }
    memset(sp, 0, sizeof(*sp));
}
