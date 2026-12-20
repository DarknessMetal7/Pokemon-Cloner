#include "savefile.h"
#include "pksmcore_wrap.h"
#include <sys/stat.h>
#include <time.h>

/* Toda a edicao do save passa pelo PKSM-Core (shim pksmcore_wrap.*).
 * Este arquivo so adapta a API do shim para main.c e cuida do
 * arquivo/.bak. Nenhum offset de save aparece aqui: o core e a
 * fonte da verdade para offsets, criptografia de PKM, checksums e
 * re-assinatura (Gen 7). */

static int g_openChecksumsOk = -1;

int savefile_load(const char* path, u8** out_buf, long* out_size) {
    FILE* f;
    long sz;
    u8* buf;
    int gen;
    if (!path || !out_buf || !out_size) return -1;
    f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return -1; }
    buf = (u8*)malloc((size_t)sz);
    if (!buf) { fclose(f); return -4; }
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        free(buf); fclose(f); return -3;
    }
    fclose(f);
    /* Abre a sessao do core sobre o buffer (o core edita o buffer
     * em place; a sessao morre em savefile_close, antes do free).
     * O jogo e identificado pelo Sav — o tamanho do arquivo so diz
     * se o core reconhece o formato. */
    if (pksmcore_open(buf, (u32)sz) != 0) {
        free(buf);
        return -5;
    }
    g_openChecksumsOk = pksmcore_open_checksums_ok();
    gen = pksmcore_generation();
    if (gen != 1 && gen != 2 && gen != 4 && gen != 5 && gen != 6 && gen != 7) {
        savefile_close();
        free(buf);
        return -6;
    }
    if (g_openChecksumsOk == 0) {
        /* Save ja inconsistente na abertura: recusar o clone (o .bak
         * perderia o sentido como "ultimo estado bom conhecido"). */
        savefile_close();
        free(buf);
        return -7;
    }
    *out_buf = buf; *out_size = sz;
    return 0;
}

void savefile_close(void) {
    pksmcore_close();
    g_openChecksumsOk = -1;
}

int savefile_open_checksums_ok(void) {
    return g_openChecksumsOk;
}

int savefile_generation(void) {
    return pksmcore_generation();
}

int savefile_game_name(char* out, size_t n) {
    return pksmcore_game_name(out, n);
}

/* Cria diretorios (mkdir -p simplificado). `path` e um diretorio.
 * 1 ok, 0 falhou. */
static int mkdirs(const char* path) {
    char tmp[600];
    size_t i;
    if (!path) return 0;
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (i = 1; tmp[i]; i++) {
        if (tmp[i] == '/') {
            tmp[i] = '\0';
            mkdir(tmp, 0777);
            tmp[i] = '/';
        }
    }
    mkdir(tmp, 0777);
    return 1;
}

static long file_size(const char* path);
/* Copia atomica (tmp+rename): restore nao trunca o save antes de a
 * copia estar completa e com o tamanho conferido (auditoria
 * 2026-12-20, irmaos Editor/Cloner/Tomodachi). */
static int copy_file(const char* src, const char* dst) {
    FILE* in = fopen(src, "rb");
    FILE* out;
    u8 buf[8192];
    char tmp[600];
    size_t n;
    int ok = 1;
    if (!in) return 0;
    snprintf(tmp, sizeof(tmp), "%s.tmp", dst);
    out = fopen(tmp, "wb");
    if (!out) { fclose(in); return 0; }
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) { ok = 0; break; }
    }
    if (ferror(in)) ok = 0;
    if (fclose(out) != 0) ok = 0;
    fclose(in);
    if (ok && file_size(tmp) != file_size(src)) ok = 0;
    if (!ok) { remove(tmp); return 0; }
    if (rename(tmp, dst) != 0) { remove(tmp); return 0; }
    return file_size(dst) == file_size(src);
}

static long file_size(const char* path) {
    FILE* f = fopen(path, "rb");
    long sz;
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    sz = ftell(f);
    fclose(f);
    return sz;
}

/* Grava via temporario + rename, checando fwrite/fclose e o tamanho
 * final (docs/seguranca.md §4.7-4.8). */
int savefile_write(const char* path, const u8* buf, long size) {
    char tmp[600];
    FILE* f;
    if (!path || !buf || size <= 0) return -1;
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    f = fopen(tmp, "wb");
    if (!f) return -1;
    if (fwrite(buf, 1, (size_t)size, f) != (size_t)size) {
        fclose(f); remove(tmp); return -1;
    }
    if (fclose(f) != 0) { remove(tmp); return -1; }
    if (file_size(tmp) != size) { remove(tmp); return -1; }
    if (rename(tmp, path) != 0) { remove(tmp); return -1; }
    if (file_size(path) != size) return -1;
    return 0;
}

/* Nome da pasta do backup: <jogo>/<AAAAMMDD-HHMMSS>. O <jogo> vem do
 * Sav (sem espacos); o timestamp evita sobrescrever o .bak anterior
 * antes de ele ser verificado. */
int savefile_backup(const char* path, char* out_bak, size_t out_n) {
    char game[64], dir[600], bak[600];
    time_t now;
    struct tm* tmv;
    if (!path) return 0;
    if (savefile_game_name(game, sizeof(game)) != 0)
        snprintf(game, sizeof(game), "Jogo");
    {
        char* p;
        for (p = game; *p; p++) if (*p == ' ') *p = '_';
    }
    now = time(NULL);
    tmv = localtime(&now);
    snprintf(dir, sizeof(dir), "%s/%s/%04d%02d%02d-%02d%02d%02d",
             CLONE_BACKUP_DIR, game,
             tmv ? (tmv->tm_year + 1900) : 2026,
             tmv ? (tmv->tm_mon + 1) : 1,
             tmv ? tmv->tm_mday : 1,
             tmv ? tmv->tm_hour : 0,
             tmv ? tmv->tm_min : 0,
             tmv ? tmv->tm_sec : 0);
    mkdirs(dir);
    snprintf(bak, sizeof(bak), "%s/main.bak", dir);
    if (!copy_file(path, bak)) return 0;
    /* Verifica o backup: mesmo tamanho do original. */
    if (file_size(bak) != file_size(path)) { remove(bak); return 0; }
    if (out_bak && out_n > 0) snprintf(out_bak, out_n, "%s", bak);
    return 1;
}

int savefile_restore(const char* path) {
    /* Restaura o .bak registrado como "ultimo" do jogo em
     * sdmc:/3ds/PokemonClone/backups/<jogo>/ultimo.txt (registrado
     * por savefile_register_last_bak na hora do clone). */
    char game[64], idx[600], bak[600];
    FILE* f;
    if (!path) return 0;
    if (savefile_game_name(game, sizeof(game)) != 0)
        snprintf(game, sizeof(game), "Jogo");
    {
        char* p;
        for (p = game; *p; p++) if (*p == ' ') *p = '_';
    }
    snprintf(idx, sizeof(idx), "%s/%s/ultimo.txt", CLONE_BACKUP_DIR, game);
    f = fopen(idx, "r");
    if (!f) return 0;
    if (!fgets(bak, sizeof(bak), f)) { fclose(f); return 0; }
    fclose(f);
    /* Tira o \n do fim. */
    {
        size_t l = strlen(bak);
        while (l > 0 && (bak[l - 1] == '\n' || bak[l - 1] == '\r')) bak[--l] = '\0';
    }
    if (!copy_file(bak, path)) return 0;
    if (file_size(path) != file_size(bak)) return 0;
    return 1;
}

/* Registra o .bak como "ultimo" do jogo (para o restore do Y).
 * Chamado pelo main.c depois de um backup bem-sucedido. */
int savefile_register_last_bak(const char* bak_path) {
    char game[64], gdir[600], idx[600];
    FILE* f;
    if (!bak_path) return 0;
    if (savefile_game_name(game, sizeof(game)) != 0)
        snprintf(game, sizeof(game), "Jogo");
    {
        char* p;
        for (p = game; *p; p++) if (*p == ' ') *p = '_';
    }
    snprintf(gdir, sizeof(gdir), "%s/%s", CLONE_BACKUP_DIR, game);
    snprintf(idx, sizeof(idx), "%s/ultimo.txt", gdir);
    mkdirs(gdir);
    f = fopen(idx, "w");
    if (!f) return 0;
    if (fputs(bak_path, f) == EOF) { fclose(f); return 0; }
    if (fclose(f) != 0) return 0;
    return 1;
}

int savefile_party_count(void) {
    return pksmcore_party_count();
}

int savefile_party_slot_empty(int slot) {
    int r = pksmcore_party_slot_empty(slot);
    return r < 0 ? 1 : r;
}

int savefile_read_party(int slot, PartyPkm* out) {
    PksmPartyPkm tmp;
    int i, r;
    if (!out || slot < 0 || slot >= 6) return -1;
    memset(out, 0, sizeof(*out));
    r = pksmcore_read_party(slot, &tmp);
    if (r != 0) { out->empty = 1; return -1; }
    out->species = tmp.species;
    out->level = tmp.level;
    out->shiny = tmp.shiny;
    out->nature = tmp.nature;
    out->form = tmp.form;
    for (i = 0; i < 6; i++) out->ivs[i] = tmp.ivs[i];
    for (i = 0; i < 4; i++) out->moves[i] = tmp.moves[i];
    out->tid = tmp.tid;
    out->sid = tmp.sid;
    snprintf(out->ot_name, sizeof(out->ot_name), "%s", tmp.ot_name);
    out->empty = 0;
    return 0;
}

int savefile_find_free_box(int* out_box, int* out_slot) {
    return pksmcore_find_free_box(out_box, out_slot);
}

int savefile_box_species(int box, int slot) {
    return pksmcore_box_species(box, slot);
}

int savefile_read_box(int box, int slot, PartyPkm* out) {
    PksmPartyPkm tmp;
    int i, r;
    if (!out || box < 0 || slot < 0) return -1;
    memset(out, 0, sizeof(*out));
    r = pksmcore_read_box(box, slot, &tmp);
    if (r != 0) { out->empty = 1; return -1; }
    out->species = tmp.species;
    out->level = tmp.level;
    out->shiny = tmp.shiny;
    out->nature = tmp.nature;
    out->form = tmp.form;
    for (i = 0; i < 6; i++) out->ivs[i] = tmp.ivs[i];
    for (i = 0; i < 4; i++) out->moves[i] = tmp.moves[i];
    out->tid = tmp.tid;
    out->sid = tmp.sid;
    snprintf(out->ot_name, sizeof(out->ot_name), "%s", tmp.ot_name);
    out->empty = 0;
    return 0;
}

int savefile_gate_build(const PksmBuild* b) {
    if (!b) return CLONE_ERRO_ARGS;
    return pksmcore_gate_build(b, 0x12345678u);
}

int savefile_clone_build(const PksmBuild* b, u32 seed,
                         int met_year, int met_month, int met_day,
                         int dest, int slot, int box, int box_slot) {
    return pksmcore_clone_build(b, seed, met_year, met_month, met_day,
                                dest, slot, box, box_slot);
}

void savefile_clone_to_pksm(const CloneBuild* cb, int form,
                            uint16_t mega_stone_item, PksmBuild* out) {
    int i;
    if (!cb || !out) return;
    memset(out, 0, sizeof(*out));
    out->species = cb->dex;
    out->form = (uint8_t)form;
    out->level = cb->nivel;
    out->nature = cb->nature_id;
    out->ability = cb->habilidade_id;
    out->ability_slot = cb->habilidade_slot;
    /* Mega com pedra conhecida: o item vira a Mega Stone. Sem pedra
     * conhecida (mega_stone_item == 0), mantem o item do build. */
    out->item = mega_stone_item ? mega_stone_item : cb->item_id;
    for (i = 0; i < 4; i++) out->moves[i] = cb->golpes[i];
    for (i = 0; i < 6; i++) { out->ivs[i] = cb->ivs[i]; out->evs[i] = cb->evs[i]; }
    out->shiny = cb->shiny;
    out->gender = cb->genero < 0 ? 3 : (uint8_t)cb->genero;
}
