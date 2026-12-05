/* clone_data.c — consulta as tabelas C dos builds de clonagem.
 * GERADO por scripts/gerar_listas.py — NAO editar a mao. */
#include "clone_data.h"

static const struct {
    int inicio;
    int fim;
    const CloneBuild *builds;
    int count;
} CLONE_TABELA[] = {
    {1, 151, CLONE_BUILDS_GEN1, CLONE_BUILDS_GEN1_COUNT},
    {152, 251, CLONE_BUILDS_GEN2, CLONE_BUILDS_GEN2_COUNT},
    {252, 386, CLONE_BUILDS_GEN3, CLONE_BUILDS_GEN3_COUNT},
    {387, 493, CLONE_BUILDS_GEN4, CLONE_BUILDS_GEN4_COUNT},
    {494, 649, CLONE_BUILDS_GEN5, CLONE_BUILDS_GEN5_COUNT},
    {650, 721, CLONE_BUILDS_GEN6, CLONE_BUILDS_GEN6_COUNT},
    {722, 809, CLONE_BUILDS_GEN7, CLONE_BUILDS_GEN7_COUNT},
    {810, 905, CLONE_BUILDS_GEN8, CLONE_BUILDS_GEN8_COUNT},
    {906, 1025, CLONE_BUILDS_GEN9, CLONE_BUILDS_GEN9_COUNT},
};

const CloneBuild *clone_builds_for_species(int dex, int *count)
{
    int i;
    if (count != NULL)
        *count = 0;
    if (dex < 1 || dex > CLONE_TOTAL_ESPECIES)
        return NULL;
    for (i = 0; i < (int)(sizeof(CLONE_TABELA) / sizeof(CLONE_TABELA[0])); i++) {
        if (dex >= CLONE_TABELA[i].inicio && dex <= CLONE_TABELA[i].fim) {
            if (count != NULL)
                *count = CLONE_VARIACOES;
            return &CLONE_TABELA[i].builds[(dex - CLONE_TABELA[i].inicio) * CLONE_VARIACOES];
        }
    }
    return NULL;
}

int clone_build_injetavel(const CloneBuild *b, int jogo_id)
{
    if (b == NULL)
        return 0;
    return (b->injetavel && (b->jogos & (uint8_t)jogo_id)) ? 1 : 0;
}
