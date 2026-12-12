/* builds_db.c — leitura sob demanda da base 3+3 (ver builds_db.h).
 * Só stdio/stdint: compila igual no 3DS e no teste local (host). */
#include "builds_db.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const BUILDS_JOGO_NOME[BUILDS_JOGOS] = {
    "Pokemon Red/Blue", "Pokemon Yellow",
    "Pokemon Gold/Silver", "Pokemon Crystal",
    "Pokemon Ruby/Sapphire", "Pokemon Emerald",
    "Pokemon FireRed/LeafGreen",
    "Pokemon Diamond/Pearl", "Pokemon Platinum",
    "Pokemon HeartGold/SoulSilver",
    "Pokemon Black/White", "Pokemon Black 2/White 2",
    "Pokemon X/Y", "Pokemon Omega Ruby/Alpha Sapphire",
    "Pokemon Sun/Moon", "Pokemon Ultra Sun/Ultra Moon"
};
const uint8_t BUILDS_JOGO_GERACAO[BUILDS_JOGOS] = {
    1, 1, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 6, 6, 7, 7
};
/* Dicionário de papéis da base (ordem do gerador). */
const char *const BUILDS_PAPEL_NOME[13] = {
    "Clima", "Defensivo", "Defensor", "Equilibrado", "Especial",
    "Fisico", "Misto", "Ofensivo", "Setup", "Suporte",
    "Trick Room", "Utilidade", "Velocidade"
};

#define MASK_BYTES 129 /* ceil(1025/8) */
#define MAX_PADROES 32

static FILE *g_f = NULL;
static uint32_t g_crc = 0;
static uint32_t g_off_registros = 0;
static uint32_t g_total_registros = 0;
static uint32_t g_inicio[BUILDS_JOGOS];   /* 1º registro do jogo */
static uint16_t g_legitimos[BUILDS_JOGOS];
static uint8_t g_mask[BUILDS_JOGOS][MASK_BYTES];
static uint8_t g_iv_padrao[MAX_PADROES][6];
static uint16_t g_ev_padrao[MAX_PADROES][6];
static int g_n_iv = 0, g_n_ev = 0;

static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}
static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* CRC32 IEEE (mesmo do zlib.crc32 do gerador), por blocos. */
static uint32_t crc32_bloco(uint32_t crc, const uint8_t *buf, size_t n) {
    size_t i;
    int k;
    crc = ~crc;
    for (i = 0; i < n; i++) {
        crc ^= buf[i];
        for (k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)-(int32_t)(crc & 1u));
    }
    return ~crc;
}

static int ler_em(uint32_t off, void *dst, size_t n) {
    if (g_f == NULL) return 0;
    if (fseek(g_f, (long)off, SEEK_SET) != 0) return 0;
    return fread(dst, 1, n, g_f) == n;
}

void builds_db_fechar(void) {
    if (g_f != NULL) { fclose(g_f); g_f = NULL; }
    g_crc = 0; g_total_registros = 0; g_n_iv = 0; g_n_ev = 0;
}

int builds_db_ok(void) { return g_f != NULL; }
uint32_t builds_db_crc(void) { return g_crc; }

int builds_db_abrir(const char *path) {
    uint8_t cab[64];
    uint8_t tab[BUILDS_JOGOS * 12];
    uint32_t off_tabela, off_mask, off_dic, crc_esperado, crc;
    long tamanho;
    int i, j;

    builds_db_fechar();
    g_f = fopen(path != NULL ? path : "romfs:/builds/builds.bin", "rb");
    if (g_f == NULL) return 0;
    if (fseek(g_f, 0, SEEK_END) != 0) { builds_db_fechar(); return 0; }
    tamanho = ftell(g_f);
    if (tamanho < 64 || !ler_em(0, cab, sizeof(cab))) {
        builds_db_fechar(); return 0;
    }
    /* Magic "PKVB", versão 1, cabeçalho 64, 16 jogos, registro 24. */
    if (memcmp(cab, "PKVB", 4) != 0 || rd16(cab + 4) != 1 ||
        rd16(cab + 6) != 64 || cab[8] != BUILDS_JOGOS || cab[9] != 24) {
        builds_db_fechar(); return 0;
    }
    g_total_registros = rd32(cab + 12);
    off_tabela = rd32(cab + 16);
    off_mask = rd32(cab + 20);
    off_dic = rd32(cab + 24);
    g_off_registros = rd32(cab + 28);
    crc_esperado = rd32(cab + 32);
    if (g_off_registros > (uint32_t)tamanho ||
        g_total_registros !=
            ((uint32_t)tamanho - g_off_registros) / 24u ||
        off_tabela + sizeof(tab) > (uint32_t)tamanho ||
        off_mask + BUILDS_JOGOS * MASK_BYTES > (uint32_t)tamanho ||
        off_dic >= g_off_registros) {
        builds_db_fechar(); return 0;
    }
    if (!ler_em(off_tabela, tab, sizeof(tab)) ||
        !ler_em(off_mask, g_mask, sizeof(g_mask))) {
        builds_db_fechar(); return 0;
    }
    for (i = 0; i < BUILDS_JOGOS; i++) {
        const uint8_t *t = tab + i * 12;
        /* version_group u8, geracao u8, teto u16, inicio u32,
         * legitimos u16, reservado u16 */
        if (t[1] != BUILDS_JOGO_GERACAO[i]) { builds_db_fechar(); return 0; }
        g_inicio[i] = rd32(t + 4);
        g_legitimos[i] = rd16(t + 8);
        if (g_inicio[i] + (uint32_t)g_legitimos[i] * BUILDS_POR_ESPECIE >
            g_total_registros) {
            builds_db_fechar(); return 0;
        }
    }
    /* Dicionários: n_iv u8, n_ev u8, padrões IV 6xu8, EV 6xu16. */
    {
        uint8_t dic[2 + MAX_PADROES * 6 + MAX_PADROES * 12];
        uint32_t dic_tam = g_off_registros - off_dic;
        if (dic_tam > sizeof(dic) || !ler_em(off_dic, dic, dic_tam)) {
            builds_db_fechar(); return 0;
        }
        g_n_iv = dic[0]; g_n_ev = dic[1];
        if (g_n_iv > MAX_PADROES || g_n_ev > MAX_PADROES ||
            dic_tam != 2u + (uint32_t)g_n_iv * 6u + (uint32_t)g_n_ev * 12u) {
            builds_db_fechar(); return 0;
        }
        memcpy(g_iv_padrao, dic + 2, (size_t)g_n_iv * 6);
        for (i = 0; i < g_n_ev; i++)
            for (j = 0; j < 6; j++)
                g_ev_padrao[i][j] =
                    rd16(dic + 2 + g_n_iv * 6 + (i * 6 + j) * 2);
    }
    /* CRC32(registros + dicionários), mesma ordem do gerador.
     * Lido em blocos de 8 KB: não carrega a base na memória. */
    crc = 0;
    {
        uint8_t bloco[8192];
        uint32_t pos = g_off_registros;
        uint32_t fim = (uint32_t)tamanho;
        while (pos < fim) {
            size_t n = fim - pos;
            if (n > sizeof(bloco)) n = sizeof(bloco);
            if (!ler_em(pos, bloco, n)) { builds_db_fechar(); return 0; }
            crc = crc32_bloco(crc, bloco, n);
            pos += (uint32_t)n;
        }
        pos = off_dic;
        while (pos < g_off_registros) {
            size_t n = g_off_registros - pos;
            if (n > sizeof(bloco)) n = sizeof(bloco);
            if (!ler_em(pos, bloco, n)) { builds_db_fechar(); return 0; }
            crc = crc32_bloco(crc, bloco, n);
            pos += (uint32_t)n;
        }
    }
    if (crc != crc_esperado) { builds_db_fechar(); return 0; }
    g_crc = crc;
    return 1;
}

int builds_db_legitimo(int jogo, int dex) {
    if (g_f == NULL || jogo < 0 || jogo >= BUILDS_JOGOS ||
        dex < 1 || dex > 1025)
        return 0;
    return (g_mask[jogo][(dex - 1) / 8] >> ((dex - 1) % 8)) & 1;
}

int builds_db_primeiro_jogo(int dex) {
    int j;
    for (j = 0; j < BUILDS_JOGOS; j++)
        if (builds_db_legitimo(j, dex)) return j;
    return -1;
}

int builds_db_ler(int jogo, int dex, BuildInfo out[BUILDS_POR_ESPECIE]) {
    uint8_t rec[BUILDS_POR_ESPECIE * 24];
    int rank = 0, d, k, j;
    if (out == NULL || !builds_db_legitimo(jogo, dex)) return 0;
    /* Registros do jogo estão ordenados por dex: o índice da
     * espécie é o rank dela entre as legítimas (popcount da
     * bitmask antes do dex). Sem busca, sem carregar a base. */
    for (d = 1; d < dex; d++) rank += builds_db_legitimo(jogo, d);
    if (rank >= g_legitimos[jogo]) return 0;
    if (!ler_em(g_off_registros +
                    (g_inicio[jogo] + (uint32_t)rank * BUILDS_POR_ESPECIE) * 24u,
                rec, sizeof(rec)))
        return 0;
    for (k = 0; k < BUILDS_POR_ESPECIE; k++) {
        const uint8_t *r = rec + k * 24;
        BuildInfo *b = &out[k];
        memset(b, 0, sizeof(*b));
        b->dex = rd16(r);
        b->jogo = r[2];
        b->modo_var = r[3];
        b->papel = r[4];
        b->origem = r[5];
        b->nature_id = r[6];
        b->habilidade_slot = r[7];
        b->habilidade_id = rd16(r + 8);
        b->item_id = rd16(r + 10);
        for (j = 0; j < 4; j++) b->golpes[j] = rd16(r + 12 + j * 2);
        if (r[20] >= g_n_iv || r[21] >= g_n_ev) return 0;
        for (j = 0; j < 6; j++) {
            b->ivs[j] = g_iv_padrao[r[20]][j];
            b->evs[j] = g_ev_padrao[r[21]][j];
        }
        b->nivel = r[22];
        b->flags = r[23];
        /* Confere a identidade do registro: se a base estiver
         * trocada/corrompida, recusa em vez de clonar errado. */
        if (b->dex != dex || b->jogo != jogo || b->modo_var != k)
            return 0;
    }
    return 1;
}

void builds_db_para_clone(const BuildInfo *b, CloneBuild *out) {
    /* Base: HP Atk Def SpA SpD Spe -> Clone/shim: HP Atk Def Spe SpA SpD */
    static const int ORDEM[6] = {0, 1, 2, 5, 3, 4};
    int i;
    memset(out, 0, sizeof(*out));
    out->dex = b->dex;
    out->forma = 0;
    out->variacao = (uint8_t)(b->modo_var + 1);
    out->papel = b->papel;
    out->nature_id = b->nature_id == 255 ? 0 : b->nature_id;
    out->habilidade_id = b->habilidade_id;
    out->habilidade_slot = b->habilidade_slot;
    out->item_id = b->item_id;
    for (i = 0; i < 4; i++) out->golpes[i] = b->golpes[i];
    for (i = 0; i < 6; i++) {
        uint16_t ev = b->evs[ORDEM[i]];
        out->ivs[i] = (uint8_t)b->ivs[ORDEM[i]];
        /* Stat Exp de Gen 1/2 (65535) vira 252: o shim põe a
         * Stat Exp máxima quando EV > 0 nessas gerações, e o
         * gate recusa EV > 252 nas demais. */
        out->evs[i] = (uint8_t)(ev > 252 ? 252 : ev);
    }
    out->nivel = b->nivel;
    out->shiny = 0;
    if (b->flags & 2) out->genero = 0;       /* macho */
    else if (b->flags & 4) out->genero = 1;  /* fêmea */
    else if (b->flags & 8) out->genero = 2;  /* sem gênero */
    else out->genero = -1;                   /* padrão */
    out->injetavel = 1;
    out->jogos = 0;
}
