/* clone_data.h — tabelas C dos 10250 builds de clonagem do Pokémon Cloner.
 * GERADO por scripts/gerar_listas.py — NAO editar a mao.
 * Fonte: data/lista_clone.csv (1025 especies x 10 variacoes).
 * Repositorio: https://github.com/DarknessMetal7/Pokemon-Cloner
 *
 * Como usar no app:
 *   int n = 0;
 *   const CloneBuild *b = clone_builds_for_species(25, &n);
 *   // b[0..9] sao as 10 variacoes do Pikachu; n == 10.
 *   if (clone_build_injetavel(&b[0], JOGO_USUM)) { ... clonar ... }
 *   // senao: so vitrine — mostrar, sem escrever no save.
 */
#ifndef POKEMON_CLONE_DATA_H
#define POKEMON_CLONE_DATA_H

#include <stdint.h>
#include <stddef.h>

#define CLONE_TOTAL_ESPECIES 1025
#define CLONE_VARIACOES 10
#define CLONE_TOTAL_BUILDS 10250

/* Jogos do 3DS (bitmask; um bit por jogo, para clone_build_injetavel). */
#define JOGO_XY   1
#define JOGO_ORAS 2
#define JOGO_SM   4
#define JOGO_USUM 8

/* Um build de clonagem. Ordem dos IVs/EVs: HP, Atk, Def, Spe, SpA, SpD
 * (a mesma de listas.c). `papel` e a variacao (1-10); `genero` -1 =
 * padrao (o app nao define genero); `injetavel` 0 = so vitrine. */
typedef struct {
    uint16_t dex;
    uint8_t forma;            /* sempre 0 na lista clone (especie base) */
    uint8_t variacao;         /* 1-10 */
    uint8_t papel;            /* = variacao (1 Fisico ... 10 Duplas) */
    uint8_t nature_id;        /* 0-24 */
    uint16_t habilidade_id;
    uint8_t habilidade_slot;  /* 0 padrao (build curado sem slot definido
                                 em listas.c — usar a habilidade pelo ID),
                                 1, 2 ou 3 (oculta) */
    uint16_t item_id;
    uint16_t golpes[4];       /* IDs 1-621 */
    uint8_t ivs[6];
    uint8_t evs[6];
    uint8_t nivel;            /* sempre 100 */
    uint8_t shiny;            /* 0 ou 1 */
    int8_t genero;            /* -1 padrao, 0 macho, 1 femea, 2 sem genero */
    uint8_t injetavel;        /* 1 = existe em algum jogo de 3DS */
    uint8_t jogos;            /* bitmask JOGO_* */
} CloneBuild;

extern const CloneBuild CLONE_BUILDS_GEN1[];
extern const CloneBuild CLONE_BUILDS_GEN2[];
extern const CloneBuild CLONE_BUILDS_GEN3[];
extern const CloneBuild CLONE_BUILDS_GEN4[];
extern const CloneBuild CLONE_BUILDS_GEN5[];
extern const CloneBuild CLONE_BUILDS_GEN6[];
extern const CloneBuild CLONE_BUILDS_GEN7[];
extern const CloneBuild CLONE_BUILDS_GEN8[];
extern const CloneBuild CLONE_BUILDS_GEN9[];
/* Quantidade de builds em cada tabela (define, nao variavel: precisa ser
 * expressao constante para inicializar CLONE_TABELA em clone_data.c). */
#define CLONE_BUILDS_GEN1_COUNT 1510
#define CLONE_BUILDS_GEN2_COUNT 1000
#define CLONE_BUILDS_GEN3_COUNT 1350
#define CLONE_BUILDS_GEN4_COUNT 1070
#define CLONE_BUILDS_GEN5_COUNT 1560
#define CLONE_BUILDS_GEN6_COUNT 720
#define CLONE_BUILDS_GEN7_COUNT 880
#define CLONE_BUILDS_GEN8_COUNT 960
#define CLONE_BUILDS_GEN9_COUNT 1200

/* Retorna os 10 builds da especie (ou NULL se dex fora de 1-1025).
 * Em *count sai 10 (ou 0 se nao achou). O ponteiro aponta para dentro
 * da tabela da geracao — nao liberar. */
const CloneBuild *clone_builds_for_species(int dex, int *count);

/* 1 se o build pode ser clonado no jogo carregado (jogo_id = JOGO_XY,
 * JOGO_ORAS, JOGO_SM ou JOGO_USUM), 0 se e so vitrine naquele jogo.
 * Jogos de Gen 1/2 (VC) e Gen 4/5 (DS) nao usam estas listas: os
 * builds sao de Gen 6/7 (itens/golpes de XY/ORAS/SM/USUM) — o app
 * trata esses saves pelo PKSM normal, sem a lista de clone. */
int clone_build_injetavel(const CloneBuild *b, int jogo_id);

#endif /* POKEMON_CLONE_DATA_H */
