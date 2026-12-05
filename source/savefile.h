#pragma once

#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "clone_data.h"
#include "pksmcore_wrap.h"

/* Acesso ao save descriptografado do Checkpoint ("main").
 * O motor de saves e o PKSM-Core (source/pksmcore_wrap.*). Diferente
 * do V2, NAO ha lista fixa de jogos/tamanhos: qualquer "main" que o
 * core reconheca (Sav::getSave) e aceito, e o jogo e identificado pelo
 * Sav (geracao/versao), nunca pelo nome da pasta do Checkpoint — as
 * pastas de VC (Gen 1/2) e de DS (Gen 4/5) nao seguem o padrao dos
 * titulos 3DS (docs/seguranca.md §1.1).
 *
 * O buffer do save continua sendo um malloc do lado C; o shim do
 * core o edita em place. A sessao do shim DEVE ser fechada
 * (savefile_close) antes de liberar o buffer.
 *
 * BACKUP: o .bak NAO fica ao lado do "main" (a pasta de import do
 * Checkpoint so pode conter o "main"). Ele vai para
 *   sdmc:/3ds/PokemonClone/backups/<jogo>/<AAAAMMDD-HHMMSS>/main.bak
 * onde <jogo> e o nome do jogo sem espacos. O restore do app (Y)
 * copia o .bak mais recente dessa pasta de volta para o "main".
 */

#define CLONE_BACKUP_DIR "sdmc:/3ds/PokemonClone/backups"

/* Info lida de um slot do time ou da caixa (via core). */
typedef struct {
    u16 species;
    u8 level;
    u8 shiny;
    u8 nature;
    u8 form;
    u8 ivs[6];
    u16 moves[4];
    u16 tid, sid;
    char ot_name[16]; /* nome do treinador original (ASCII) */
    int empty;
} PartyPkm;

/* Carrega o save inteiro na memoria e abre a sessao do PKSM-Core
 * sobre o buffer. Retorna 0 se ok; -1 nao abriu; -3 erro de leitura;
 * -4 sem memoria; -5 o core nao reconheceu o save; -6 geracao nao
 * suportada (Gen 3, LGPE, Gen 8/9); -7 checksums invalidos na
 * abertura (o Cloner recusa clonar por cima de save inconsistente).
 * O buffer deve ser liberado com free() DEPOIS de savefile_close(). */
int savefile_load(const char* path, u8** out_buf, long* out_size);
/* Fecha a sessao do core sobre o buffer. Chamar antes de free(). */
void savefile_close(void);
/* 1 se os checksums do save estavam validos quando foi aberto,
 * 0 se ja estavam invalidos, -1 sem sessao aberta. */
int savefile_open_checksums_ok(void);
/* Geracao do save aberto (1, 2, 4, 5, 6, 7) ou 0 sem sessao. */
int savefile_generation(void);
/* Nome do jogo ("Pokemon Ultra Sun", ...) no buffer out. 0 ok. */
int savefile_game_name(char* out, size_t n);

/* Grava o buffer inteiro de volta com temp + rename (o rename no FAT
 * e o mais proximo de atomico que existe). 0 ok, -1 erro. */
int savefile_write(const char* path, const u8* buf, long size);
/* Copia o save para a pasta de backups do app (fora do Checkpoint).
 * Devolve em out_bak o caminho do .bak criado. 1 ok, 0 falhou. */
int savefile_backup(const char* path, char* out_bak, size_t out_n);
/* Restaura o .bak mais recente do save (da pasta de backups do app)
 * por cima do "main". 1 ok, 0 falhou (sem .bak). */
int savefile_restore(const char* path);
/* Registra o .bak como "ultimo" do jogo (para o restore do Y).
 * Chamado pelo main.c depois de um backup bem-sucedido. */
int savefile_register_last_bak(const char* bak_path);

int savefile_party_count(void);
int savefile_party_slot_empty(int slot);
/* Le um slot do time (via core). 0 ok, -1 slot vazio/invalido. */
int savefile_read_party(int slot, PartyPkm* out);

/* Procura o primeiro espaco vazio da caixa. 0 ok (box/slot saidos);
 * -1 caixa cheia. */
int savefile_find_free_box(int* out_box, int* out_slot);
/* Especie no slot da caixa (0 = vazio). Para verificar o clone. */
int savefile_box_species(int box, int slot);
/* Le um slot da caixa (mesmo layout de PartyPkm). 0 ok,
 * -1 slot vazio/invalido. Para verificar o clone na caixa. */
int savefile_read_box(int box, int slot, PartyPkm* out);

/* Gate de vitrine da build (com a forma ja resolvida) no save aberto.
 * Retorna CLONE_OK (0) ou um motivo CLONE_VITRINE_* / CLONE_ERRO_*.
 * Nao escreve nada no save. */
int savefile_gate_build(const PksmBuild* b);

/* Constroi um PKM a partir da build com o PKSM-Core e o grava no
 * destino (dest: 0 = time/slot, 1 = caixa/box, box_slot).
 * seed alimenta o RNG do core; met_year e o ano completo (2026).
 * TID/SID/OT/versao/idioma sao lidos do proprio save pelo core.
 * Retorna CLONE_OK (0) ou um motivo CLONE_VITRINE_* / CLONE_ERRO_*. */
int savefile_clone_build(const PksmBuild* b, u32 seed,
                         int met_year, int met_month, int met_day,
                         int dest, int slot, int box, int box_slot);

/* Converte uma CloneBuild (tabela) + forma para PksmBuild (shim).
 * Aplica a forma escolhida (0 = base) e, se for Mega com pedra
 * conhecida, troca o item pela Mega Stone. genero -1 vira 3 (padrao).
 * A habilidade fica como esta na tabela (slot 0 = por ID). */
void savefile_clone_to_pksm(const CloneBuild* cb, int form,
                            uint16_t mega_stone_item, PksmBuild* out);
