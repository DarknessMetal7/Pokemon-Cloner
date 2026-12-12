#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#pragma GCC diagnostic ignored "-Wformat"
#pragma GCC diagnostic ignored "-Wformat-extra-args"
#pragma GCC diagnostic ignored "-Wint-conversion"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include <3ds.h>
#include <citro2d.h>
#include <citro3d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include "savefile.h"
#include "clone_data.h"
#include "names.h"
#include "formas_data.h"
#include "sprites_t3x.h" /* Gerada pelo bin2o no build (ver Makefile). */
#include "bgm.h" /* Musica de fundo em loop (romfs:/bgm.wav). */

/* Pokemon Cloner — por Darkness Metal
 * Homebrew SO de clonagem de Pokemon (PKSM-Core, GPL-3.0, FlagBrew).
 * Le saves descriptografados do Checkpoint (arquivo "main") de
 * Gen 1/2 (Virtual Console), Gen 4/5 (cartucho de DS) e Gen 6/7
 * (cartucho de 3DS). O usuario escolhe a especie, a forma, 1 das
 * 10 variacoes e o destino (time/caixa); o app clona. NENHUMA funcao
 * de edicao existe neste app — nao ha como editar um Pokemon.
 * Interface toda em pt-BR, com citro2d sobre top.png/bottom.png
 * embutidos (mesmo padrao do Tomodachi Life Save Editor V4.3).
 * Seguranca (docs/seguranca.md): .bak fora da pasta do Checkpoint
 * ANTES de qualquer escrita; gate de vitrine com o proprio core;
 * verificacao pos-escrita por releitura; restore do .bak em falha. */

#define COL_RED     C2D_Color32(255, 90, 90, 255)
#define COL_GREEN   C2D_Color32(80, 255, 120, 255)
#define COL_YELLOW  C2D_Color32(255, 220, 0, 255)
#define COL_MAGENTA C2D_Color32(255, 120, 220, 255)
#define COL_CYAN    C2D_Color32(80, 180, 255, 255)
#define COL_WHITE   C2D_Color32(255, 255, 255, 255)
#define COL_GRAY    C2D_Color32(190, 190, 190, 255)
#define COL_PANEL   C2D_Color32(0, 0, 0, 140)

#define MAX_SAVES 40
#define MAX_PATH 512

enum {
    SCR_MENU = 0, SCR_SAVES, SCR_ESPECIES, SCR_FORMAS, SCR_VARIACOES,
    SCR_DETALHE, SCR_DEST, SCR_SLOT, SCR_AJUDA
};

static const char* PAPEL_NOME[10] = {
    "Fisico", "Especial", "Defensor", "Suporte", "Setup",
    "Scarf", "Trick Room", "Clima", "Misto", "Duplas"
};
/* Intervalos de dex por geracao (para o filtro SELECT). Gen 7 vai
 * ate #809 (Meltan/Melmetal); Gen 8 comeca em #810. */
static const int GEN_DEX_MIN[10] = {1, 1, 152, 252, 387, 494, 650, 722, 810, 906};
static const int GEN_DEX_MAX[10] = {1025, 151, 251, 386, 493, 649, 721, 809, 905, 1025};

typedef struct {
    char name[64];      /* nome da pasta do backup (slot do Checkpoint) */
    char folder[MAX_PATH];
    char file[MAX_PATH];
    long size;
} SaveEntry;

static SaveEntry saves[MAX_SAVES];
static int saveCount = 0;
static int screen = SCR_MENU;
static int menuSel = 0;
static int saveSel = 0;
static int saveScroll = 0;
static int genFilter = 0; /* 0 = todas, 1-9 = geracao */
static int dexList[1025];
static int dexCount = 0;
static int dexSel = 0;
static int dexScroll = 0;
static int formaSel = 0;
static int formaScroll = 0;
static int formaCount = 0; /* entradas da especie na tabela FORMAS + base */
static int varSel = 0;
static int varReason[10];
static int destSel = 0;
static int slotSel = 0;
static int ajudaScroll = 0;
static int needConfirm = 0;
static int exitArmed = 0; /* B no menu: primeiro aperto arma a saida */
static char msg[160] = "";
static u32 msgColor;
static int needRedraw = 1;

/* Save carregado na memoria (buf do arquivo "main"). */
static u8* curBuf = NULL;
static long curSize = 0;
static char curPath[MAX_PATH] = "";
static char curGame[64] = "";
static int curGen = 0;
static int curSaveIdx = -1;
static PartyPkm curParty[6];
static char lastBak[MAX_PATH] = "";

/* Especie/forma/variacao escolhidas. */
static int curDex = 0;
static int curForm = 0;          /* indice alternativeForm (0 = base) */
static char curFormName[48] = "Base";
static uint16_t curMegaStone = 0;
static const CloneBuild* curBuilds = NULL;

/* --- Interface grafica (citro2d, padrao Tomodachi V4.3) --- */
static C3D_RenderTarget* topTarget = NULL;
static C3D_RenderTarget* botTarget = NULL;
static C2D_SpriteSheet sheet = NULL;
static C2D_Image imgTop;
static C2D_Image imgBot;
static int bgOk = 0;
static C2D_TextBuf textBuf = NULL;

#define UI_MAX_LINES 96
#define UI_MAX_LEN 64
#define UI_TOP_Y 56
#define UI_TOP_STEP 15
#define UI_BOT_Y 8
#define UI_BOT_STEP 15
typedef struct { char text[UI_MAX_LEN]; u32 color; } UiLine;
static UiLine topLines[UI_MAX_LINES];
static int topLineCount = 0;
static UiLine botLines[UI_MAX_LINES];
static int botLineCount = 0;

static void setMsg(const char* m, u32 color) {
    snprintf(msg, sizeof(msg), "%s", m);
    msgColor = color;
    needRedraw = 1;
}
static void addLine(UiLine* lines, int* count, u32 color, const char* fmt, ...) {
    va_list ap;
    if (*count >= UI_MAX_LINES) return;
    va_start(ap, fmt);
    vsnprintf(lines[*count].text, UI_MAX_LEN, fmt, ap);
    va_end(ap);
    lines[*count].color = color;
    (*count)++;
}
static void truncLine(char* dst, const char* src, int max) {
    if ((int)strlen(src) <= max) { strcpy(dst, src); return; }
    strncpy(dst, src, max - 3); dst[max - 3] = '\0'; strcat(dst, "...");
}
static void drawTextLine(const char* text, float x, float y, u32 color) {
    C2D_Text t;
    if (textBuf == NULL) return;
    C2D_TextBufClear(textBuf);
    C2D_TextParse(&t, textBuf, text);
    C2D_TextOptimize(&t);
    C2D_DrawText(&t, C2D_WithColor, x, y, 0.5f, 0.5f, 0.5f, color);
}

static void freeCurSave(void) {
    savefile_close();
    if (curBuf) { free(curBuf); curBuf = NULL; }
    curSize = 0; curPath[0] = '\0'; curGame[0] = '\0'; curGen = 0; curSaveIdx = -1;
    memset(curParty, 0, sizeof(curParty));
}

static void refreshPartyCache(void) {
    int i;
    if (!curBuf) return;
    for (i = 0; i < 6; i++) {
        if (savefile_read_party(i, &curParty[i]) != 0)
            curParty[i].empty = 1;
    }
}

static int loadSave(int idx) {
    u8* buf = NULL;
    long sz = 0;
    int r;
    if (idx < 0 || idx >= saveCount) return -1;
    freeCurSave();
    r = savefile_load(saves[idx].file, &buf, &sz);
    if (r != 0) return r;
    curBuf = buf; curSize = sz;
    snprintf(curPath, sizeof(curPath), "%s", saves[idx].file);
    curSaveIdx = idx;
    curGen = savefile_generation();
    savefile_game_name(curGame, sizeof(curGame));
    refreshPartyCache();
    return 0;
}

static int restoreCurBackup(void) {
    int ok;
    if (!curPath[0]) return 0;
    ok = savefile_restore(curPath);
    if (ok && curSaveIdx >= 0) loadSave(curSaveIdx);
    return ok;
}

static void scanSaves(void) {
    DIR* d;
    struct dirent* e;
    saveCount = 0;
    d = opendir("sdmc:/3ds/Checkpoint/saves");
    if (!d) return;
    while ((e = readdir(d)) != NULL) {
        char gpath[MAX_PATH];
        DIR* dg;
        struct dirent* eb;
        if (e->d_name[0] == '.') continue;
        snprintf(gpath, sizeof(gpath), "%s/%s", "sdmc:/3ds/Checkpoint/saves", e->d_name);
        dg = opendir(gpath);
        if (!dg) continue;
        while ((eb = readdir(dg)) != NULL) {
            char sub[MAX_PATH], mainFile[MAX_PATH];
            struct stat st;
            if (eb->d_name[0] == '.') continue;
            snprintf(sub, sizeof(sub), "%s/%s", gpath, eb->d_name);
            if (stat(sub, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
            snprintf(mainFile, sizeof(mainFile), "%s/main", sub);
            if (stat(mainFile, &st) != 0 || S_ISDIR(st.st_mode)) continue;
            if (saveCount >= MAX_SAVES) break;
            {
                SaveEntry* s = &saves[saveCount];
                memset(s, 0, sizeof(*s));
                snprintf(s->name, sizeof(s->name), "%s", eb->d_name);
                snprintf(s->folder, sizeof(s->folder), "%s", sub);
                snprintf(s->file, sizeof(s->file), "%s", mainFile);
                s->size = st.st_size;
                saveCount++;
            }
        }
        closedir(dg);
    }
    closedir(d);
    if (saveSel >= saveCount) saveSel = 0;
    if (saveScroll > saveSel) saveScroll = saveSel;
}

/* ---------- Listas (especies / formas / variacoes) ---------- */

static void rebuildDexList(void) {
    int d;
    dexCount = 0;
    for (d = GEN_DEX_MIN[genFilter]; d <= GEN_DEX_MAX[genFilter]; d++)
        dexList[dexCount++] = d;
    if (dexSel >= dexCount) dexSel = 0;
    if (dexScroll > dexSel) dexScroll = dexSel;
}

/* Numero de entradas de forma da especie atual (FORMAS, sem a base). */
static int formasDaEspecie(int dex) {
    int n = 0, i;
    for (i = 0; i < FORMAS_COUNT; i++) {
        if (FORMAS[i].dex == dex) n++;
    }
    return n;
}
/* A i-esima entrada de forma (0 = base). Devolve form_index, nome,
 * clonavel e mega_stone_item. */
static void formaEntrada(int dex, int idx, int* form_index, const char** nome,
                         int* clonavel, uint16_t* mega_stone) {
    static const FormaEntry* lista[64];
    int n = 0, i;
    for (i = 0; i < FORMAS_COUNT && n < 64; i++) {
        if (FORMAS[i].dex == dex) lista[n++] = &FORMAS[i];
    }
    if (idx <= 0 || idx > n) {
        *form_index = 0; *nome = "Base"; *clonavel = 1; *mega_stone = 0;
        return;
    }
    *form_index = lista[idx - 1]->form_index;
    *nome = lista[idx - 1]->nome;
    *clonavel = lista[idx - 1]->clonavel;
    *mega_stone = lista[idx - 1]->mega_stone_item;
}

static void refreshVariacoes(void) {
    int i;
    if (!curBuilds) return;
    for (i = 0; i < 10; i++) {
        PksmBuild pb;
        savefile_clone_to_pksm(&curBuilds[i], curForm, curMegaStone, &pb);
        varReason[i] = savefile_gate_build(&pb);
    }
}

static const CloneBuild* curVariation(void) {
    if (!curBuilds || varSel < 0 || varSel >= 10) return NULL;
    return &curBuilds[varSel];
}

/* ---------- Verificacao pos-clone (por releitura) ---------- */

/* DVs esperados em Gen 1/2 (mapeamento IV*15/31) e regra do shiny
 * em Gen 2 (DEF/SPD/SPATK/SPDEF=10, ATK com bit 1, HP derivado).
 * Retorna 1 se o clone confere, 0 se nao. */
static int verifyClone(int dest, int slot, int box, int box_slot, const CloneBuild* cb) {
    PartyPkm chk;
    int i;
    if (!cb) return 0;
    if (dest == 0) {
        if (savefile_read_party(slot, &chk) != 0) return 0;
    } else {
        if (savefile_read_box(box, box_slot, &chk) != 0) return 0;
    }
    if (chk.species != cb->dex) return 0;
    if (chk.level != cb->nivel) return 0;
    /* Gen 1 nao tem shiny no jogo: nao verifica (o flag derivado dos
     * DVs nao significa nada la). */
    if (curGen != 1 && chk.shiny != (cb->shiny != 0)) return 0;
    if (curGen == 1 || curGen == 2) {
        if (curGen == 2 && cb->shiny) {
            /* Regra do shiny Gen 2 (o setter do core forca os DVs). */
            if (chk.ivs[2] != 10 || chk.ivs[3] != 10 || chk.ivs[4] != 10 || chk.ivs[5] != 10) return 0;
            if ((chk.ivs[1] & 2) == 0) return 0;
            if (chk.ivs[0] != ((chk.ivs[1] & 1) ? 8 : 0)) return 0;
        } else {
            for (i = 0; i < 6; i++) {
                int exp = (cb->ivs[i] * 15) / 31;
                /* Gen 2 sem shiny: o setter shiny(false) poe ATK=8;
                 * Gen 1/2 com genero: o setter de genero pode mudar
                 * o DV de Atk. Nos dois casos, nao confere o ATK. */
                if (i == 1 && (curGen == 2 || cb->genero >= 0)) continue;
                if (chk.ivs[i] != exp) return 0;
            }
        }
    }
    return 1;
}

/* ---------- Acao de clonagem (sempre com .bak antes) ---------- */

static int doClone(const CloneBuild* cb, int dest, int slot) {
    time_t now;
    struct tm* tmv;
    int r, box = 0, bslot = 0;
    PksmBuild pb;
    if (!cb || !curBuf) return -1;
    savefile_clone_to_pksm(cb, curForm, curMegaStone, &pb);
    /* Gate final na hora do clone (a lista pode ter mudado de save). */
    r = savefile_gate_build(&pb);
    if (r != CLONE_OK) {
        setMsg("Vitrine! Nada foi alterado.", COL_YELLOW);
        return -2;
    }
    if (dest == 1) {
        if (savefile_find_free_box(&box, &bslot) != 0) {
            setMsg("Caixa cheia! Libere um espaco.", COL_RED);
            return -1;
        }
    }
    lastBak[0] = '\0';
    if (!savefile_backup(curPath, lastBak, sizeof(lastBak))) {
        setMsg("Falha no backup. Nao clonei.", COL_RED);
        return -1;
    }
    savefile_register_last_bak(lastBak);
    now = time(NULL);
    tmv = localtime(&now);
    r = savefile_clone_build(&pb, (u32)svcGetSystemTick(),
                             tmv ? (tmv->tm_year + 1900) : 2026,
                             tmv ? (tmv->tm_mon + 1) : 1,
                             tmv ? tmv->tm_mday : 1,
                             dest, slot, box, bslot);
    if (r != CLONE_OK) {
        if (restoreCurBackup()) setMsg("Falha ao clonar. Backup restaurado.", COL_RED);
        else setMsg("Falhou e NAO restaurei o .bak!", COL_RED);
        return -1;
    }
    if (savefile_write(curPath, curBuf, curSize) != 0) {
        if (restoreCurBackup()) setMsg("Falha ao gravar. Backup restaurado.", COL_RED);
        else setMsg("Falhou e NAO restaurei o .bak!", COL_RED);
        return -1;
    }
    {
        int idx = curSaveIdx;
        if (loadSave(idx) != 0) { setMsg("Erro ao reler o save.", COL_RED); return -1; }
        if (!verifyClone(dest, slot, box, bslot, cb)) {
            if (restoreCurBackup()) setMsg("Verificacao falhou. Backup restaurado.", COL_RED);
            else setMsg("Falhou e NAO restaurei o .bak!", COL_RED);
            return -1;
        }
    }
    if (dest == 0) setMsg("OK! Pokemon clonado p/ o time! Restaure no Checkpoint.", COL_GREEN);
    else setMsg("OK! Pokemon clonado p/ a caixa! Restaure no Checkpoint.", COL_GREEN);
    return 0;
}

/* ---------- Telas ---------- */

static void buildTopLines(void) {
    int i;
    topLineCount = 0;
    switch (screen) {
    case SCR_MENU:
        addLine(topLines, &topLineCount, COL_MAGENTA, "Pokemon Cloner");
        addLine(topLines, &topLineCount, COL_GRAY, "por DarknessMetal7");
        addLine(topLines, &topLineCount, COL_GRAY, "----------------------------------------");
        addLine(topLines, &topLineCount, COL_WHITE, "Clone Pokemon prontos p/ o save.");
        addLine(topLines, &topLineCount, COL_WHITE, "Sem edicao: so escolher e clonar.");
        addLine(topLines, &topLineCount, COL_GRAY, "----------------------------------------");
        {
            const char* items[] = {"Escolher save", "Como funciona"};
            for (i = 0; i < 2; i++) {
                if (i == menuSel) addLine(topLines, &topLineCount, COL_GREEN, "> %s", items[i]);
                else addLine(topLines, &topLineCount, COL_WHITE, "  %s", items[i]);
            }
        }
        addLine(topLines, &topLineCount, COL_GRAY, "----------------------------------------");
        addLine(topLines, &topLineCount, COL_YELLOW, "Gen 1/2 (VC), Gen 4/5 (DS), Gen 6/7 (3DS)");
        if (curBuf) addLine(topLines, &topLineCount, COL_GREEN, "Save: %s", curGame);
        else addLine(topLines, &topLineCount, COL_GRAY, "Nenhum save carregado.");
        break;
    case SCR_SAVES:
        addLine(topLines, &topLineCount, COL_MAGENTA, "MEUS SAVES (Checkpoint)");
        addLine(topLines, &topLineCount, COL_GRAY, "----------------------------------------");
        if (saveCount == 0) {
            addLine(topLines, &topLineCount, COL_RED, "NENHUM SAVE ACHADO!");
            addLine(topLines, &topLineCount, COL_WHITE, "1. Abra o Checkpoint no 3DS");
            addLine(topLines, &topLineCount, COL_WHITE, "2. Faca backup do jogo Pokemon");
            addLine(topLines, &topLineCount, COL_WHITE, "3. Aperte X pra atualizar");
        } else {
            int end = saveScroll + 5;
            if (end > saveCount) end = saveCount;
            for (i = saveScroll; i < end; i++) {
                char nameT[48]; truncLine(nameT, saves[i].name, 40);
                if (i == saveSel) addLine(topLines, &topLineCount, COL_GREEN, "> %s", nameT);
                else addLine(topLines, &topLineCount, COL_WHITE, "  %s", nameT);
                addLine(topLines, &topLineCount, COL_CYAN, "    %ld KB", (long)(saves[i].size / 1024));
            }
            if (saveCount > 5)
                addLine(topLines, &topLineCount, COL_GRAY, "(%d/%d)", saveSel + 1, saveCount);
        }
        break;
    case SCR_ESPECIES:
        addLine(topLines, &topLineCount, COL_MAGENTA, "ESCOLHA A ESPECIE - %s", curGame);
        addLine(topLines, &topLineCount, COL_GRAY, "----------------------------------------");
        {
            const char* f = genFilter == 0 ? "Todas" : "Gen";
            if (genFilter == 0) addLine(topLines, &topLineCount, COL_YELLOW, "Filtro: Todas (SELECT muda)");
            else addLine(topLines, &topLineCount, COL_YELLOW, "Filtro: Gen %d (SELECT muda)", genFilter);
            (void)f;
            int end = dexScroll + 9;
            if (end > dexCount) end = dexCount;
            for (i = dexScroll; i < end; i++) {
                int dex = dexList[i];
                int avail = pksmcore_species_available(dex);
                if (i == dexSel) addLine(topLines, &topLineCount, COL_GREEN, "> #%d %s%s",
                    dex, SPECIES_NAMES[dex], avail == 0 ? " [VITRINE]" : "");
                else addLine(topLines, &topLineCount, COL_WHITE, "  #%d %s%s",
                    dex, SPECIES_NAMES[dex], avail == 0 ? " [VITRINE]" : "");
            }
            addLine(topLines, &topLineCount, COL_GRAY, "(%d/%d)", dexSel + 1, dexCount);
        }
        break;
    case SCR_FORMAS:
        addLine(topLines, &topLineCount, COL_MAGENTA, "#%d %s - FORMAS", curDex, SPECIES_NAMES[curDex]);
        addLine(topLines, &topLineCount, COL_GRAY, "----------------------------------------");
        {
            int n = formaCount;
            int j;
            int end = formaScroll + 8;
            if (end > n) end = n;
            for (j = formaScroll; j < end; j++) {
                int fi, cl; const char* nm; uint16_t ms;
                formaEntrada(curDex, j, &fi, &nm, &cl, &ms);
                if (j == formaSel) addLine(topLines, &topLineCount, COL_GREEN, "> %s%s", nm, cl ? "" : " [VITRINE]");
                else addLine(topLines, &topLineCount, COL_WHITE, "  %s%s", nm, cl ? "" : " [VITRINE]");
            }
            if (n > 8) addLine(topLines, &topLineCount, COL_GRAY, "(%d/%d)", formaSel + 1, n);
            addLine(topLines, &topLineCount, COL_GRAY, "----------------------------------------");
            addLine(topLines, &topLineCount, COL_YELLOW, "A forma muda tipo/habilidade/stats.");
            addLine(topLines, &topLineCount, COL_YELLOW, "Vitrine: so pra ver, nao clona.");
        }
        break;
    case SCR_VARIACOES:
        addLine(topLines, &topLineCount, COL_MAGENTA, "#%d %s (%s)", curDex, SPECIES_NAMES[curDex], curFormName);
        addLine(topLines, &topLineCount, COL_GRAY, "----------------------------------------");
        {
            int v;
            for (v = 0; v < 10; v++) {
                const CloneBuild* b = &curBuilds[v];
                if (varReason[v] == CLONE_OK) {
                    if (v == varSel) addLine(topLines, &topLineCount, COL_GREEN, "> %d. %s  Nv %d%s",
                        v + 1, PAPEL_NOME[v], b->nivel, b->shiny ? " SHINY" : "");
                    else addLine(topLines, &topLineCount, COL_WHITE, "  %d. %s  Nv %d%s",
                        v + 1, PAPEL_NOME[v], b->nivel, b->shiny ? " SHINY" : "");
                } else {
                    if (v == varSel) addLine(topLines, &topLineCount, COL_YELLOW, "> %d. %s  [VITRINE]",
                        v + 1, PAPEL_NOME[v]);
                    else addLine(topLines, &topLineCount, COL_GRAY, "  %d. %s  [VITRINE]",
                        v + 1, PAPEL_NOME[v]);
                }
            }
        }
        break;
    case SCR_DETALHE: {
        const CloneBuild* b = curVariation();
        if (!b) { addLine(topLines, &topLineCount, COL_RED, "Variacao invalida."); break; }
        addLine(topLines, &topLineCount, COL_MAGENTA, "#%d %s (%s)", curDex, SPECIES_NAMES[curDex], curFormName);
        addLine(topLines, &topLineCount, COL_WHITE, "%s  Nv %d%s", PAPEL_NOME[varSel], b->nivel, b->shiny ? " SHINY" : "");
        if (varReason[varSel] != CLONE_OK) {
            addLine(topLines, &topLineCount, COL_RED, "SO DE VITRINE: %s", pksmcore_reason_text(varReason[varSel]));
            addLine(topLines, &topLineCount, COL_YELLOW, "Nada sera escrito no save.");
        }
        {
            const char* ab = (b->habilidade_id <= 314) ? ABILITY_NAMES[b->habilidade_id] : "?";
            addLine(topLines, &topLineCount, COL_WHITE, "Nat: %s / Hab: %s%s",
                b->nature_id < 25 ? NATURE_NAMES[b->nature_id] : "?", ab,
                b->habilidade_slot == 3 ? " (oculta)" : "");
        }
        {
            uint16_t item = curMegaStone ? curMegaStone : b->item_id;
            const char* in = (item <= ITEM_NAMES_MAX && ITEM_NAMES[item]) ? ITEM_NAMES[item] : NULL;
            if (in) addLine(topLines, &topLineCount, COL_WHITE, "Item: %s", in);
            else addLine(topLines, &topLineCount, COL_WHITE, "Item: #%d", item);
            if (curMegaStone) addLine(topLines, &topLineCount, COL_CYAN, "(Mega Stone da forma)");
            else if (curForm != 0 && curFormName[0] == 'M')
                addLine(topLines, &topLineCount, COL_YELLOW, "(Mega Stone sem ID: item original)");
        }
        addLine(topLines, &topLineCount, COL_WHITE, "Golpes:");
        {
            int m;
            for (m = 0; m < 4; m++) {
                const char* mn = (b->golpes[m] >= 1 && b->golpes[m] <= 621) ? MOVE_NAMES[b->golpes[m]] : "?";
                addLine(topLines, &topLineCount, COL_WHITE, "  - %s", mn);
            }
        }
        addLine(topLines, &topLineCount, COL_WHITE, "IV %d/%d/%d/%d/%d/%d  EV %d/%d/%d/%d/%d/%d",
            b->ivs[0], b->ivs[1], b->ivs[2], b->ivs[3], b->ivs[4], b->ivs[5],
            b->evs[0], b->evs[1], b->evs[2], b->evs[3], b->evs[4], b->evs[5]);
        break;
    }
    case SCR_DEST:
        addLine(topLines, &topLineCount, COL_MAGENTA, "CLONAR PARA ONDE?");
        addLine(topLines, &topLineCount, COL_GRAY, "----------------------------------------");
        {
            const CloneBuild* b = curVariation();
            if (b) addLine(topLines, &topLineCount, COL_WHITE, "Pokemon: %s (%s)", SPECIES_NAMES[curDex], PAPEL_NOME[varSel]);
            addLine(topLines, &topLineCount, COL_WHITE, "");
            if (destSel == 0) addLine(topLines, &topLineCount, COL_GREEN, "> Time (escolher o slot)");
            else addLine(topLines, &topLineCount, COL_WHITE, "  Time (escolher o slot)");
            if (destSel == 1) addLine(topLines, &topLineCount, COL_GREEN, "> Caixa (primeiro espaco livre)");
            else addLine(topLines, &topLineCount, COL_WHITE, "  Caixa (primeiro espaco livre)");
            addLine(topLines, &topLineCount, COL_WHITE, "");
            addLine(topLines, &topLineCount, COL_YELLOW, "O save sera copiado p/ .bak antes.");
            addLine(topLines, &topLineCount, COL_YELLOW, "O .bak fica fora da pasta do Checkpoint.");
        }
        break;
    case SCR_SLOT:
        addLine(topLines, &topLineCount, COL_MAGENTA, "ESCOLHA O SLOT DO TIME");
        addLine(topLines, &topLineCount, COL_GRAY, "----------------------------------------");
        addLine(topLines, &topLineCount, COL_YELLOW, "O Pokemon no slot sera SUBSTITUIDO!");
        addLine(topLines, &topLineCount, COL_WHITE, "");
        for (i = 0; i < 6; i++) {
            if (i == slotSel) addLine(topLines, &topLineCount, COL_GREEN, "> Slot %d: %s", i + 1,
                curParty[i].empty ? "(vazio)" : SPECIES_NAMES[curParty[i].species]);
            else addLine(topLines, &topLineCount, COL_WHITE, "  Slot %d: %s", i + 1,
                curParty[i].empty ? "(vazio)" : SPECIES_NAMES[curParty[i].species]);
        }
        break;
    case SCR_AJUDA:
        addLine(topLines, &topLineCount, COL_MAGENTA, "COMO FUNCIONA");
        addLine(topLines, &topLineCount, COL_GRAY, "----------------------------------------");
        {
            static const char* lines[] = {
                "1. Faca backup no Checkpoint.",
                "2. Escolha o save aqui.",
                "3. Escolha a especie, a forma",
                "   e 1 das 10 variacoes.",
                "4. Escolha time ou caixa.",
                "5. Confirme 2 vezes.",
                "6. Restaure o save no",
                "   Checkpoint p/ jogar.",
                "",
                "VITRINE = nao existe neste",
                "jogo. Aparece p/ consulta,",
                "mas o app recusa e nao",
                "escreve nada no save.",
                "",
                "Antes de clonar, o app copia",
                "o save p/ .bak (fora da",
                "pasta do Checkpoint). Se",
                "algo falhar, o .bak volta",
                "sozinho. Y restaura o .bak.",
                "",
                "Teste primeiro num save",
                "descartavel, um build por",
                "vez, em cada geracao.",
                "",
                "Gen 1: sem nature, habilidade,",
                "item ou shiny. IVs viram DVs.",
                "Gen 2: nature vem da EXP;",
                "shiny trava os DVs.",
                "Gen 4: habilidade oculta nao",
                "entra (nao confirmada).",
                "",
                "Motor: PKSM-Core (FlagBrew),",
                "GPL-3.0. O core recalcula",
                "checksums e re-assina o save.",
            };
            int total = (int)(sizeof(lines) / sizeof(lines[0]));
            int start = ajudaScroll;
            int end = start + 11;
            if (end > total) end = total;
            for (i = start; i < end; i++)
                addLine(topLines, &topLineCount, COL_WHITE, "%s", lines[i]);
            addLine(topLines, &topLineCount, COL_GRAY, "(%d/%d)", start + 1, total);
        }
        break;
    }
}

static void buildBotLines(void) {
    botLineCount = 0;
    addLine(botLines, &botLineCount, COL_CYAN, "--- CONTROLES ---");
    switch (screen) {
    case SCR_MENU:
        addLine(botLines, &botLineCount, COL_WHITE, "Cima/Baixo: escolher");
        addLine(botLines, &botLineCount, COL_WHITE, "A: abrir   B: sair   START: HOME");
        break;
    case SCR_SAVES:
        addLine(botLines, &botLineCount, COL_WHITE, "Cima/Baixo: escolher");
        addLine(botLines, &botLineCount, COL_WHITE, "A: abrir o save   X: atualizar");
        addLine(botLines, &botLineCount, COL_WHITE, "B: voltar   START: HOME");
        break;
    case SCR_ESPECIES:
        addLine(botLines, &botLineCount, COL_WHITE, "Cima/Baixo: escolher   L/R: pagina");
        addLine(botLines, &botLineCount, COL_WHITE, "SELECT: filtro de geracao");
        addLine(botLines, &botLineCount, COL_WHITE, "A: formas/variacoes   B: voltar");
        break;
    case SCR_FORMAS:
        addLine(botLines, &botLineCount, COL_WHITE, "Cima/Baixo: escolher a forma");
        addLine(botLines, &botLineCount, COL_WHITE, "A: ver variacoes   B: voltar");
        break;
    case SCR_VARIACOES:
        addLine(botLines, &botLineCount, COL_WHITE, "Cima/Baixo: escolher a variacao");
        addLine(botLines, &botLineCount, COL_WHITE, "A: detalhes   B: voltar");
        addLine(botLines, &botLineCount, COL_WHITE, "[VITRINE] = so pra ver, nao clona.");
        break;
    case SCR_DETALHE:
        if (varReason[varSel] == CLONE_OK)
            addLine(botLines, &botLineCount, COL_WHITE, "A: CLONAR (2x p/ confirmar)");
        else
            addLine(botLines, &botLineCount, COL_YELLOW, "Vitrine: A mostra o motivo.");
        addLine(botLines, &botLineCount, COL_WHITE, "B: voltar   START: HOME");
        break;
    case SCR_DEST:
        addLine(botLines, &botLineCount, COL_WHITE, "Cima/Baixo: escolher");
        addLine(botLines, &botLineCount, COL_WHITE, "A: confirmar   B: voltar");
        break;
    case SCR_SLOT:
        addLine(botLines, &botLineCount, COL_WHITE, "Cima/Baixo: escolher o slot");
        addLine(botLines, &botLineCount, COL_WHITE, "A: CLONAR (2x p/ confirmar)");
        addLine(botLines, &botLineCount, COL_WHITE, "B: voltar");
        break;
    case SCR_AJUDA:
        addLine(botLines, &botLineCount, COL_WHITE, "Cima/Baixo: rolar o texto");
        addLine(botLines, &botLineCount, COL_WHITE, "B: voltar   START: HOME");
        break;
    }
    if (needConfirm) addLine(botLines, &botLineCount, COL_YELLOW, "Aperte A DE NOVO pra confirmar!");
    if (exitArmed) {
        addLine(botLines, &botLineCount, COL_RED, "Aperte B de novo pra sair");
        addLine(botLines, &botLineCount, COL_RED, "ou A pra continuar no app.");
    }
    addLine(botLines, &botLineCount, COL_GRAY, "--------------------------------------");
    if (curBuf) {
        addLine(botLines, &botLineCount, COL_YELLOW, "Save: %s (Gen %d)", curGame, curGen);
        addLine(botLines, &botLineCount, COL_GRAY, "Backup .bak antes de cada clone.");
        addLine(botLines, &botLineCount, COL_GRAY, "Se o jogo recusar, Y restaura o .bak.");
    } else {
        addLine(botLines, &botLineCount, COL_GRAY, "Backup .bak antes de cada clone.");
    }
    {
        char msgCopy[160]; snprintf(msgCopy, sizeof(msgCopy), "%s", msg);
        char* line = msgCopy;
        for (char* p = msgCopy; ; p++) {
            if ((*p == '\n') || (*p == '\0')) {
                char end = *p; *p = '\0';
                if (line[0] != '\0') addLine(botLines, &botLineCount, msgColor, "%s", line);
                if (end == '\0') break;
                line = p + 1;
            }
        }
    }
}

static void drawUI(void) {
    int i;
    buildTopLines();
    buildBotLines();
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TargetClear(topTarget, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(topTarget);
    if (bgOk) { C2D_DrawImageAt(imgTop, 0.0f, 0.0f, 0.0f, NULL, 1.0f, 1.0f); }
    else { C2D_DrawRectSolid(0.0f, 0.0f, 0.0f, 400.0f, 240.0f, C2D_Color32(0, 10, 30, 255)); }
    C2D_DrawRectSolid(0.0f, 48.0f, 0.1f, 400.0f, 192.0f, COL_PANEL);
    for (i = 0; i < topLineCount; i++)
        drawTextLine(topLines[i].text, 8.0f, (float)(UI_TOP_Y + 13 + i * UI_TOP_STEP), topLines[i].color);
    C2D_TargetClear(botTarget, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(botTarget);
    if (bgOk) { C2D_DrawImageAt(imgBot, 0.0f, 0.0f, 0.0f, NULL, 1.0f, 1.0f); }
    else { C2D_DrawRectSolid(0.0f, 0.0f, 0.0f, 320.0f, 240.0f, C2D_Color32(0, 10, 30, 255)); }
    C2D_DrawRectSolid(0.0f, 0.0f, 0.1f, 320.0f, 240.0f, COL_PANEL);
    for (i = 0; i < botLineCount; i++)
        drawTextLine(botLines[i].text, 8.0f, (float)(UI_BOT_Y + 13 + i * UI_BOT_STEP), botLines[i].color);
    C3D_FrameEnd(0);
}

/* ---------- Fluxo de selecao ---------- */

static void enterEspecies(void) {
    rebuildDexList();
    screen = SCR_ESPECIES;
}

static void enterFormas(int dex) {
    int n;
    curDex = dex;
    curBuilds = clone_builds_for_species(dex, &n);
    formaCount = formasDaEspecie(dex) + 1; /* + base */
    formaSel = 0;
    formaScroll = 0;
    curForm = 0;
    snprintf(curFormName, sizeof(curFormName), "Base");
    curMegaStone = 0;
    if (formaCount <= 1) {
        /* Sem formas: vai direto para as variacoes. */
        varSel = 0;
        refreshVariacoes();
        screen = SCR_VARIACOES;
    } else {
        screen = SCR_FORMAS;
    }
}

static void enterVariacoes(void) {
    int fi, cl; const char* nm; uint16_t ms;
    formaEntrada(curDex, formaSel, &fi, &nm, &cl, &ms);
    if (!cl) {
        setMsg("Essa forma e so de vitrine. Nada sera clonado.", COL_YELLOW);
        return;
    }
    curForm = fi;
    snprintf(curFormName, sizeof(curFormName), "%s", nm);
    curMegaStone = ms;
    varSel = 0;
    refreshVariacoes();
    screen = SCR_VARIACOES;
}

static void cancelConfirm(void) { needConfirm = 0; exitArmed = 0; }

int main(int argc, char** argv) {
    (void)argc; (void)argv;
    int romfsOk;
    int personalMask;
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    topTarget = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    botTarget = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    textBuf = C2D_TextBufNew(UI_MAX_LINES * 64);
    romfsOk = (romfsInit() == 0);
    if (romfsOk) bgm_init(); /* loop na tela principal; falha = silencio */
    sheet = C2D_SpriteSheetLoadFromMem(sprites_t3x, sprites_t3x_size);
    if (sheet != NULL) {
        imgTop = C2D_SpriteSheetGetImage(sheet, 0);
        imgBot = C2D_SpriteSheetGetImage(sheet, 1);
        bgOk = 1;
    }
    msgColor = COL_GREEN;
    personalMask = pksmcore_personal_ok();
    scanSaves();
    rebuildDexList();
    if (!romfsOk) setMsg("AVISO: romfs nao montado! O clone vai falhar.", COL_RED);
    else if (personalMask == 0) setMsg("AVISO: tabelas Personal nao achadas!", COL_RED);
    else if (saveCount == 0) setMsg("Nenhum save. Abra o Checkpoint e faca backup.", COL_RED);
    else setMsg("Pronto. Escolha uma opcao.", COL_GREEN);
    drawUI();

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        int acted = 0;
        int quit = 0;

        if ((kDown & KEY_START) != 0) {
            cancelConfirm();
            setMsg("Voltando ao menu HOME...", COL_CYAN); drawUI();
            aptJumpToHomeMenu();
            needRedraw = 1;
            setMsg("De volta! Escolha uma opcao.", COL_GREEN);
            acted = 1;
        }

        if ((kDown & KEY_DUP) != 0) {
            switch (screen) {
            case SCR_MENU: menuSel = (menuSel + 1) % 2; break;
            case SCR_SAVES:
                if (saveCount > 0) {
                    saveSel = (saveSel + saveCount - 1) % saveCount;
                    if (saveSel < saveScroll) saveScroll = saveSel;
                }
                break;
            case SCR_ESPECIES:
                if (dexCount > 0) {
                    dexSel = (dexSel + dexCount - 1) % dexCount;
                    if (dexSel < dexScroll) dexScroll = dexSel;
                }
                break;
            case SCR_FORMAS:
                if (formaCount > 0) {
                    formaSel = (formaSel + formaCount - 1) % formaCount;
                    if (formaSel < formaScroll) formaScroll = formaSel;
                }
                break;
            case SCR_VARIACOES: varSel = (varSel + 9) % 10; break;
            case SCR_DEST: destSel = (destSel + 1) % 2; break;
            case SCR_SLOT: slotSel = (slotSel + 5) % 6; break;
            case SCR_AJUDA: if (ajudaScroll > 0) ajudaScroll--; break;
            }
            cancelConfirm(); acted = 1;
        }
        if ((kDown & KEY_DDOWN) != 0) {
            switch (screen) {
            case SCR_MENU: menuSel = (menuSel + 1) % 2; break;
            case SCR_SAVES:
                if (saveCount > 0) {
                    saveSel = (saveSel + 1) % saveCount;
                    if (saveSel >= saveScroll + 5) saveScroll = saveSel - 4;
                }
                break;
            case SCR_ESPECIES:
                if (dexCount > 0) {
                    dexSel = (dexSel + 1) % dexCount;
                    if (dexSel >= dexScroll + 9) dexScroll = dexSel - 8;
                }
                break;
            case SCR_FORMAS:
                if (formaCount > 0) {
                    formaSel = (formaSel + 1) % formaCount;
                    if (formaSel >= formaScroll + 8) formaScroll = formaSel - 7;
                }
                break;
            case SCR_VARIACOES: varSel = (varSel + 1) % 10; break;
            case SCR_DEST: destSel = (destSel + 1) % 2; break;
            case SCR_SLOT: slotSel = (slotSel + 1) % 6; break;
            case SCR_AJUDA: ajudaScroll++; break;
            }
            cancelConfirm(); acted = 1;
        }
        if ((kDown & KEY_DLEFT) != 0) {
            if (screen == SCR_ESPECIES && dexCount > 0) {
                dexSel = dexSel >= 10 ? dexSel - 10 : 0;
                if (dexSel < dexScroll) dexScroll = dexSel;
                cancelConfirm(); acted = 1;
            }
        }
        if ((kDown & KEY_DRIGHT) != 0) {
            if (screen == SCR_ESPECIES && dexCount > 0) {
                dexSel = dexSel + 10 < dexCount ? dexSel + 10 : dexCount - 1;
                if (dexSel >= dexScroll + 9) dexScroll = dexSel - 8;
                cancelConfirm(); acted = 1;
            }
        }

        if ((kDown & KEY_SELECT) != 0) {
            if (screen == SCR_ESPECIES) {
                genFilter = (genFilter + 1) % 10;
                rebuildDexList();
                setMsg("Filtro atualizado.", COL_CYAN);
                cancelConfirm(); acted = 1;
            }
        }

        if ((kDown & KEY_X) != 0) {
            if (screen == SCR_SAVES) {
                scanSaves();
                setMsg("Lista atualizada.", COL_CYAN);
                cancelConfirm(); acted = 1;
            }
        }

        if ((kDown & KEY_Y) != 0) {
            if (curBuf && curPath[0]) {
                if (restoreCurBackup()) setMsg("Backup .bak restaurado!", COL_GREEN);
                else setMsg("Sem backup .bak pra restaurar.", COL_RED);
                cancelConfirm(); acted = 1;
            }
        }

        if ((kDown & KEY_A) != 0) {
            if (exitArmed) {
                exitArmed = 0;
                setMsg("Continuando no app.", COL_GREEN);
                acted = 1;
            } else switch (screen) {
            case SCR_MENU:
                cancelConfirm();
                if (menuSel == 0) { screen = SCR_SAVES; }
                else { ajudaScroll = 0; screen = SCR_AJUDA; }
                acted = 1;
                break;
            case SCR_SAVES:
                cancelConfirm();
                if (saveCount == 0) { setMsg("Sem save pra abrir.", COL_RED); }
                else {
                    int r = loadSave(saveSel);
                    if (r == 0) { enterEspecies(); setMsg("Save carregado.", COL_GREEN); }
                    else if (r == -5) setMsg("Save nao reconhecido pelo PKSM-Core.", COL_RED);
                    else if (r == -6) setMsg("Geracao nao suportada por este app.", COL_RED);
                    else if (r == -7) setMsg("Checksums invalidos! Restaure o backup no Checkpoint.", COL_RED);
                    else setMsg("Falha ao abrir o save.", COL_RED);
                }
                acted = 1;
                break;
            case SCR_ESPECIES:
                cancelConfirm();
                if (dexCount > 0) {
                    enterFormas(dexList[dexSel]);
                    acted = 1;
                }
                break;
            case SCR_FORMAS:
                cancelConfirm();
                enterVariacoes();
                acted = 1;
                break;
            case SCR_VARIACOES:
                cancelConfirm();
                screen = SCR_DETALHE;
                acted = 1;
                break;
            case SCR_DETALHE:
                if (varReason[varSel] != CLONE_OK) {
                    setMsg("So de vitrine! Nada sera clonado.", COL_YELLOW);
                    cancelConfirm();
                } else if (!needConfirm) {
                    needConfirm = 1;
                    setMsg("A de novo p/ CLONAR este Pokemon!", COL_YELLOW);
                } else {
                    cancelConfirm();
                    destSel = 0;
                    screen = SCR_DEST;
                }
                acted = 1;
                break;
            case SCR_DEST:
                cancelConfirm();
                if (destSel == 0) { slotSel = 0; screen = SCR_SLOT; }
                else {
                    setMsg("Clonando p/ a caixa, aguarde...", COL_YELLOW); drawUI();
                    doClone(curVariation(), 1, 0);
                    screen = SCR_VARIACOES;
                }
                acted = 1;
                break;
            case SCR_SLOT:
                if (!needConfirm) {
                    needConfirm = 1;
                    if (!curParty[slotSel].empty)
                        setMsg("Slot OCUPADO! A de novo p/ SUBSTITUIR o Pokemon!", COL_YELLOW);
                    else
                        setMsg("A de novo p/ clonar neste slot!", COL_YELLOW);
                } else {
                    cancelConfirm();
                    setMsg("Clonando p/ o time, aguarde...", COL_YELLOW); drawUI();
                    doClone(curVariation(), 0, slotSel);
                    screen = SCR_VARIACOES;
                }
                acted = 1;
                break;
            default:
                cancelConfirm();
                acted = 1;
                break;
            }
        }

        if ((kDown & KEY_B) != 0) {
            if (screen == SCR_MENU) {
                if (exitArmed) { quit = 1; }
                else {
                    exitArmed = 1;
                    setMsg("Aperte B de novo pra sair", COL_RED);
                }
            } else {
                cancelConfirm();
                switch (screen) {
                case SCR_SAVES: screen = SCR_MENU; break;
                case SCR_ESPECIES: screen = SCR_SAVES; break;
                case SCR_FORMAS: screen = SCR_ESPECIES; break;
                case SCR_VARIACOES: screen = (formaCount <= 1) ? SCR_ESPECIES : SCR_FORMAS; break;
                case SCR_DETALHE: screen = SCR_VARIACOES; break;
                case SCR_DEST: screen = SCR_DETALHE; break;
                case SCR_SLOT: screen = SCR_DEST; break;
                case SCR_AJUDA: screen = SCR_MENU; break;
                default: break;
                }
            }
            acted = 1;
        }

        if (acted || needRedraw) { drawUI(); needRedraw = 0; }
        gspWaitForVBlank();
        if (quit) break;
    }

    freeCurSave();
    if (sheet != NULL) { C2D_SpriteSheetFree(sheet); }
    if (textBuf != NULL) { C2D_TextBufDelete(textBuf); }
    C2D_Fini();
    C3D_Fini();
    bgm_exit();
    romfsExit();
    gfxExit();
    return 0;
}
