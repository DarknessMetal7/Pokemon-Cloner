/* Harness de dados do Pokemon Cloner — HOST ONLY (gcc comum).
 * Uso: gcc -std=gnu11 -w -I source tools/check_data.c \
 *        source/clone_data.c source/clone_data_gen*.c -o /tmp/check_data \
 *        && /tmp/check_data
 * Nao faz parte do build do 3DS; so valida as tabelas de builds,
 * nomes e formas antes do upload. */
#include <stdio.h>
#include <string.h>
#include "clone_data.h"
#include "names.h"
#include "formas_data.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FALHOU: " __VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    int dex, v, i;
    int inj_xy = 0, inj_oras = 0, inj_sm = 0, inj_usum = 0, inj_any = 0;
    int slot0 = 0, slot1 = 0, slot2 = 0, slot3 = 0;

    for (dex = 1; dex <= 1025; dex++) {
        int n = 0;
        const CloneBuild *b = clone_builds_for_species(dex, &n);
        CHECK(b != NULL && n == 10, "dex %d: n=%d (esperado 10)", dex, n);
        if (!b || n != 10) continue;
        CHECK(SPECIES_NAMES[dex] != NULL && SPECIES_NAMES[dex][0] != '\0',
              "dex %d sem nome", dex);
        for (v = 0; v < 10; v++) {
            const CloneBuild *cb = &b[v];
            int ev_total = 0;
            CHECK(cb->dex == dex, "dex %d var %d: dex=%d", dex, v + 1, cb->dex);
            CHECK(cb->variacao == v + 1, "dex %d: variacao %d (esperado %d)", dex, cb->variacao, v + 1);
            CHECK(cb->papel == v + 1, "dex %d: papel %d (esperado %d)", dex, cb->papel, v + 1);
            CHECK(cb->forma == 0, "dex %d var %d: forma=%d (esperado 0)", dex, v + 1, cb->forma);
            CHECK(cb->nivel >= 1 && cb->nivel <= 100, "dex %d var %d: nivel %d", dex, v + 1, cb->nivel);
            CHECK(cb->nature_id <= 24, "dex %d var %d: nature %d", dex, v + 1, cb->nature_id);
            CHECK(cb->habilidade_id >= 1 && cb->habilidade_id <= 314, "dex %d var %d: habilidade %d", dex, v + 1, cb->habilidade_id);
            CHECK(cb->habilidade_slot <= 3, "dex %d var %d: slot %d", dex, v + 1, cb->habilidade_slot);
            CHECK(cb->item_id <= 810, "dex %d var %d: item %d", dex, v + 1, cb->item_id);
            CHECK(cb->shiny <= 1, "dex %d var %d: shiny %d", dex, v + 1, cb->shiny);
            CHECK(cb->genero >= -1 && cb->genero <= 2, "dex %d var %d: genero %d", dex, v + 1, cb->genero);
            for (i = 0; i < 4; i++)
                CHECK(cb->golpes[i] <= 621, "dex %d var %d: golpe %d = %d", dex, v + 1, i, cb->golpes[i]);
            for (i = 0; i < 6; i++) {
                CHECK(cb->ivs[i] <= 31, "dex %d var %d: iv[%d]=%d", dex, v + 1, i, cb->ivs[i]);
                CHECK(cb->evs[i] <= 252, "dex %d var %d: ev[%d]=%d", dex, v + 1, i, cb->evs[i]);
                ev_total += cb->evs[i];
            }
            CHECK(ev_total <= 510, "dex %d var %d: ev_total %d", dex, v + 1, ev_total);
            if (cb->habilidade_slot == 0) slot0++;
            else if (cb->habilidade_slot == 1) slot1++;
            else if (cb->habilidade_slot == 2) slot2++;
            else slot3++;
            if (clone_build_injetavel(cb, JOGO_XY)) inj_xy++;
            if (clone_build_injetavel(cb, JOGO_ORAS)) inj_oras++;
            if (clone_build_injetavel(cb, JOGO_SM)) inj_sm++;
            if (clone_build_injetavel(cb, JOGO_USUM)) inj_usum++;
            if (cb->injetavel) inj_any++;
        }
    }
    /* Nomes: natures 25, habilidades 1..314, golpes 1..621, itens. */
    for (i = 0; i < 25; i++)
        CHECK(NATURE_NAMES[i] != NULL, "nature %d sem nome", i);
    for (i = 1; i <= 314; i++)
        CHECK(ABILITY_NAMES[i] != NULL, "habilidade %d sem nome", i);
    for (i = 1; i <= 621; i++)
        CHECK(MOVE_NAMES[i] != NULL, "golpe %d sem nome", i);
    /* Formas: indices verificados (base = 0, clonavels sequenciais). */
    CHECK(FORMAS_COUNT == 317, "FORMAS_COUNT=%d (esperado 317)", FORMAS_COUNT);
    {
        int rotom_wash = -1, landorus_therian = -1, n_clonavel = 0;
        for (i = 0; i < FORMAS_COUNT; i++) {
            if (FORMAS[i].dex == 479 && strcmp(FORMAS[i].nome, "Wash Rotom") == 0)
                rotom_wash = FORMAS[i].form_index;
            if (FORMAS[i].dex == 645 && strcmp(FORMAS[i].nome, "Therian Forme") == 0)
                landorus_therian = FORMAS[i].form_index;
            if (FORMAS[i].clonavel) n_clonavel++;
        }
        CHECK(rotom_wash == 2, "Rotom Wash form_index=%d (esperado 2)", rotom_wash);
        CHECK(landorus_therian == 1, "Landorus Therian form_index=%d (esperado 1)", landorus_therian);
        printf("formas clonaveis: %d / %d\n", n_clonavel, FORMAS_COUNT);
    }
    /* Builds curados de forma com forma=0 no CSV (o app aplica a forma). */
    {
        int n = 0;
        const CloneBuild *rotom = clone_builds_for_species(479, &n);
        const CloneBuild *landorus = clone_builds_for_species(645, &n);
        CHECK(rotom && rotom[2].forma == 0, "Rotom-Wash v3 forma=%d (esperado 0)", rotom ? rotom[2].forma : -1);
        CHECK(landorus && landorus[0].forma == 0, "Landorus-Therian v1 forma=%d (esperado 0)", landorus ? landorus[0].forma : -1);
    }
    printf("builds: 10250 (1025 especies x 10)\n");
    printf("injetaveis: XY=%d ORAS=%d SM=%d USUM=%d algum=%d\n", inj_xy, inj_oras, inj_sm, inj_usum, inj_any);
    printf("habilidade_slot: 0=%d 1=%d 2=%d 3=%d\n", slot0, slot1, slot2, slot3);
    if (fails == 0) printf("OK: todos os checks passaram.\n");
    else printf("FALHAS: %d\n", fails);
    return fails ? 1 : 0;
}
