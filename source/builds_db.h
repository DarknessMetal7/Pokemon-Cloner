/* builds_db.h — base 3+3 variações por jogo (romfs:/builds/builds.bin).
 *
 * Base aprovada pelo Guigo (2026-12-11): 3 variações competitivas +
 * 3 de história de cada Pokémon, para cada um dos 16 grupos de jogos
 * Gen 1–7 em que ele aparece legitimamente (46.728 variações,
 * 7.788 combinações espécie×jogo, validação 0 erros). O mesmo
 * builds.bin vai no Editor e no Cloner (plano em
 * variacoes-por-jogo/docs/plano-integracao-editor-cloner.md).
 *
 * Formato v1 (little-endian): cabeçalho 64 B (magic "PKVB", versão,
 * contagens, offsets, CRC32 dos registros+dicionários) + tabela de
 * 16 jogos (12 B cada) + bitmask de legitimidade por jogo (129 B,
 * 1.025 bits) + dicionários de padrões IV/DV e EV/Stat Exp +
 * registros fixos de 24 B ordenados por jogo, dex, modo_var
 * (0–2 competitivo, 3–5 história). Leitura sob demanda por seek:
 * a grade lê só a bitmask (2.064 B p/ os 16 jogos) e a página lê
 * 6 registros (144 B). Nada da base inteira fica na memória —
 * leve no Old 3DS (64 MB).
 *
 * ORDEM DOS STATS na base: HP, Atk, Def, SpA, SpD, Spe.
 * A conversão p/ CloneBuild (HP, Atk, Def, Spe, SpA, SpD — ordem
 * do shim/PKSM-Core) é feita em builds_db_para_clone().
 *
 * A base é da espécie base (forma 0). Forma alternativa continua
 * sendo aplicada por cima pelo app (como antes) e o gate do
 * PKSM-Core é a rede de segurança final antes de qualquer escrita.
 */
#pragma once

#include <stdint.h>
#include "clone_data.h"

#define BUILDS_JOGOS 16
#define BUILDS_POR_ESPECIE 6 /* 3 competitivo + 3 história */

/* Uma variação da base, já expandida (padrões IV/EV resolvidos).
 * ivs/evs na ordem da BASE: HP, Atk, Def, SpA, SpD, Spe.
 * nature_id 255 = sem nature (Gen 1/2). item_id 0 = sem item.
 * golpe 0 = slot vazio. flags: 1 habilidade oculta, 2 macho,
 * 4 fêmea, 8 sem gênero, 16 slot de golpe vazio. */
typedef struct {
    uint16_t dex;
    uint8_t jogo;          /* índice 0–15 (BUILDS_JOGO_NOME) */
    uint8_t modo_var;      /* 0–2 competitivo, 3–5 história */
    uint8_t papel;         /* índice em BUILDS_PAPEL_NOME */
    uint8_t origem;        /* 0 gerado, 1 curado, 2 curado adaptado */
    uint8_t nature_id;     /* 0–24 ou 255 (sem nature) */
    uint8_t habilidade_slot; /* 0 padrão, 1, 2 ou 3 (oculta) */
    uint16_t habilidade_id;
    uint16_t item_id;
    uint16_t golpes[4];
    uint16_t ivs[6];       /* IV 0–31 ou DV 0–15 (Gen 1/2) */
    uint16_t evs[6];       /* EV 0–252 ou Stat Exp (Gen 1/2) */
    uint8_t nivel;         /* 100 */
    uint8_t flags;
} BuildInfo;

/* Nomes pt-BR dos 16 grupos (mesma ordem do builds.bin/jogos.csv).
 * ASCII sem acentos: a fonte padrão do 3DS pode não renderizar. */
extern const char *const BUILDS_JOGO_NOME[BUILDS_JOGOS];
extern const uint8_t BUILDS_JOGO_GERACAO[BUILDS_JOGOS];
extern const char *const BUILDS_PAPEL_NOME[13];

/* Abre e valida o builds.bin (magic, versão, tamanhos e CRC32).
 * path NULL usa "romfs:/builds/builds.bin". Retorna 1 se ok.
 * Sem a base, o app continua navegável, mas sem variações/clone. */
int builds_db_abrir(const char *path);
void builds_db_fechar(void);
int builds_db_ok(void);
/* CRC32 da base (p/ tela de ajuda conferir a versão dos dados). */
uint32_t builds_db_crc(void);

/* 1 se a espécie é legítima naquele jogo (bitmask da base);
 * 0 = contorno vermelho (não injeta). Sem base aberta, retorna 0. */
int builds_db_legitimo(int jogo, int dex);

/* Lê as 6 variações de (jogo, dex) para out[6]. Retorna 1 se a
 * espécie é legítima e os registros conferem; 0 caso contrário
 * (incompatível: o app mostra as do primeiro jogo legítimo só
 * como consulta, com o nome desse jogo no cabeçalho). */
int builds_db_ler(int jogo, int dex, BuildInfo out[BUILDS_POR_ESPECIE]);

/* Primeiro jogo (índice) em que a espécie é legítima, ou -1. */
int builds_db_primeiro_jogo(int dex);

/* Converte uma variação p/ CloneBuild (ordem de stats do shim,
 * gênero das flags, nature 255 -> 0, EV capado em 252 — em
 * Gen 1/2 o shim transforma EV>0 em Stat Exp máxima). Shiny = 0:
 * a base não força shiny. */
void builds_db_para_clone(const BuildInfo *b, CloneBuild *out);
