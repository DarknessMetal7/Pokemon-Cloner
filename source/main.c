#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#pragma GCC diagnostic ignored "-Wformat"
#pragma GCC diagnostic ignored "-Wformat-extra-args"
#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include "savefile.h"
#include "clone_data.h"
#include "builds_db.h"
#include "names.h"
#include "moves_gen7.h"
#include "formas_data.h"
#include "formas_sprite_data.h" /* sprite/gen por forma */
#include "sprite.h" /* sprites embutidos no romfs (source/sprite.c) */
#include "sprites_t3x.h" /* Gerada pelo bin2o no build (ver Makefile). */
#include "bgm.h" /* Musica de fundo em loop (romfs:/bgm.wav). */
#include "logo_som.h"
#include "logo_efeito.h" /* fade/zoom/brilho da logo */ /* riff oficial da logo Team Darkness Metal */

/* Pokemon Cloner — por DarknessMetal7
 * Homebrew SO de clonagem de Pokemon (PKSM-Core, GPL-3.0, FlagBrew).
 * Le saves descriptografados do Checkpoint (arquivo "main") de
 * Gen 1/2 (Virtual Console), Gen 4/5 (cartucho de DS) e Gen 6/7
 * (cartucho de 3DS). NENHUMA funcao de edicao existe neste app.
 *
 * REFORMULACAO OPCAO A (estilo PKSM, igual a Pokedex aprovada):
 *  - Tela de baixo: grade de toque 6x5 com sprites embutidos
 *    (romfs:/sprites, cor corrigida em source/sprite.c);
 *    primeiro toque seleciona, segundo toque (ou A) abre a pagina.
 *    Toque NUNCA clona direto da grade nem dos cards.
 *  - Tela de cima: selecionado grande + contexto (jogo/save).
 *  - Pagina: 6 cards (3 Competitivo + 3 Historia) da base 3+3 por
 *    jogo (romfs:/builds/builds.bin, source/builds_db.c).
 *  - Navegar/ver SEM jogo/save: menu "Ver Pokemon" escolhe um dos
 *    16 grupos de jogos; clonar so com save carregado. Ao carregar
 *    o save, o contexto troca para o jogo do save e tudo e
 *    revalidado antes de qualquer confirmacao.
 *  - Quem nao pode ser injetado naquele jogo aparece igual aos
 *    demais, SO com contorno vermelho no quadro/celula e nos
 *    cards. Sem selo de texto na tela. Vale tambem p/ a FORMA:
 *    forma nao clonavel ou de geracao maior que a do jogo ganha
 *    contorno vermelho na pagina e o clone e recusado.
 *  - Sprite grande da pagina = sprite da forma selecionada
 *    (289 sprites de forma embutidos, mesma base da Pokedex;
 *    forma sem sprite proprio mostra o da base, com aviso).
 * Seguranca (docs/seguranca.md): .bak fora da pasta do Checkpoint
 * ANTES de qualquer escrita; gate do proprio core; confirmacao
 * dupla; verificacao pos-escrita por releitura; restore do .bak
 * em falha; Y restaura o .bak manualmente.
 * Botoes (convencoes do PKSM/Pokedex): D-pad/Circle Pad move,
 * A abre/confirma, B volta (no menu, 2x sai), L/R rola a grade de
 * pagina / troca o card na pagina, D-pad esq/dir na pagina troca
 * o card, X troca forma, Y restaura o .bak, START menu inicial,
 * SELECT segurado ajuda. Leve em todos os 3DS (64MB, sem 3D). */

#define COL_RED     C2D_Color32(255, 82, 82, 255)
#define COL_GREEN   C2D_Color32(82, 230, 142, 255)
#define COL_YELLOW  C2D_Color32(255, 214, 64, 255)
#define COL_MAGENTA C2D_Color32(255, 120, 220, 255)
#define COL_CYAN    C2D_Color32(72, 224, 255, 255)
#define COL_WHITE   C2D_Color32(248, 246, 255, 255)
#define COL_GRAY    C2D_Color32(190, 181, 220, 255)
#define COL_PURPLE  C2D_Color32(147, 82, 255, 255)
#define COL_BG      C2D_Color32(7, 5, 18, 255)
#define COL_OVERLAY C2D_Color32(7, 5, 18, 205)
#define COL_PANEL   C2D_Color32(18, 13, 38, 242)
#define COL_PANEL2  C2D_Color32(27, 18, 54, 242)
#define COL_LINE    C2D_Color32(91, 55, 160, 255)
#define COL_CONTORNO C2D_Color32(255, 40, 40, 255) /* incompatível */

#define MAX_SAVES 40
#define MAX_PATH 512

enum {
    SCR_MENU = 0, SCR_JOGOS, SCR_SAVES, SCR_GRADE, SCR_PAGINA,
    SCR_DEST, SCR_SLOT, SCR_AJUDA
};

/* Intervalos de dex por geracao (filtro do botao Geracao). */
static const int GEN_DEX_MIN[10] = {1, 1, 152, 252, 387, 494, 650, 722, 810, 906};
static const int GEN_DEX_MAX[10] = {1025, 151, 251, 386, 493, 649, 721, 809, 905, 1025};

typedef struct {
    char name[64];
    char folder[MAX_PATH];
    char file[MAX_PATH];
    long size;
} SaveEntry;

static SaveEntry saves[MAX_SAVES];
static int saveCount = 0;
static int screen = SCR_MENU;
static int menuSel = 0;
static int jogoSel = 11;      /* destaque no seletor (Black 2/White 2) */
static int contextoJogo = 11; /* jogo do contexto (sem save) */
static int saveSel = 0;
static int saveScroll = 0;
static int genFilter = 0;     /* 0 = todas, 1-9 = geracao */
static int dexList[1025];
static int dexCount = 0;
static int dexSel = 0;        /* posicao na dexList */
static int formaIdx = 0;      /* 0 = base, 1..n = formas da especie */
static int varSel = 0;        /* card 0-5 na pagina */
static int destSel = 0;
static int slotSel = 0;
static int ajudaScroll = 0;
static int needConfirm = 0;
static int exitArmed = 0;
static int ajudaSelect = 0;
static int pendentePagina = 0; /* pediu save a partir da pagina */
static char msg[160] = "";
static u32 msgColor;
static int romfsOk = 0;

/* Save carregado na memoria (buf do arquivo "main"). */
static u8 *curBuf = NULL;
static long curSize = 0;
static char curPath[MAX_PATH] = "";
static char curGame[64] = "";
static int curGen = 0;
static int curJogo = -1;      /* grupo 0-15 do save, -1 sem save */
static int curSaveIdx = -1;
static PartyPkm curParty[6];
static char lastBak[MAX_PATH] = "";

/* Pagina atual: builds do contexto (ou consulta do 1o jogo legitimo). */
static BuildInfo builds[BUILDS_POR_ESPECIE];
static int buildsOk = 0;
static int buildsJogo = -1;   /* jogo de onde vieram os cards */
static int compativel = 0;    /* legitimo no jogo do contexto */
static int gateReason[BUILDS_POR_ESPECIE];
static int curForm = 0;
static char curFormName[48] = "Base";
static int formaClonavel = 1;
static int curFormaSprite = -1; /* indice em sprites/formas, -1 = base */
static int curFormaGen = 0;     /* geracao em que a forma existe */
static uint16_t curMegaStone = 0;

static void setMsg(const char *m, u32 color) {
    snprintf(msg, sizeof(msg), "%s", m);
    msgColor = color;
}
static void cancelConfirm(void) { needConfirm = 0; exitArmed = 0; }
static int dexAtual(void) { return dexCount > 0 ? dexList[dexSel] : 0; }
static int jogoContexto(void) {
    return curBuf != NULL && curJogo >= 0 ? curJogo : contextoJogo;
}
/* Ao escolher/trocar o jogo (com ou sem save), o filtro de
 * geracao reseta p/ a geracao daquele jogo: a grade abre so com
 * os Pokemon daquela geracao. O botao Geracao continua livre
 * depois, p/ consultar outras geracoes (contorno vermelho). */
static void aplicarFiltroDoJogo(int jogo) {
    if (jogo >= 0 && jogo < BUILDS_JOGOS)
        genFilter = BUILDS_JOGO_GERACAO[jogo];
}
/* Incompativel no contexto: base 3+3 diz nao, ou (com save) o
 * proprio core diz que a especie nao existe naquele jogo. */
static int incompativel(int dex) {
    if (!builds_db_legitimo(jogoContexto(), dex)) return 1;
    if (curBuf != NULL && pksmcore_species_available(dex) == 0) return 1;
    return 0;
}

static void freeCurSave(void) {
    savefile_close();
    if (curBuf) { free(curBuf); curBuf = NULL; }
    curSize = 0; curPath[0] = '\0'; curGame[0] = '\0';
    curGen = 0; curJogo = -1; curSaveIdx = -1;
    memset(curParty, 0, sizeof(curParty));
}
static void refreshPartyCache(void) {
    int i;
    if (!curBuf) return;
    for (i = 0; i < 6; i++)
        if (savefile_read_party(i, &curParty[i]) != 0) curParty[i].empty = 1;
}

/* Grupo 0-15 a partir do nome que o core da ao save (a fonte e o
 * Sav, nao a pasta do Checkpoint). -1 se nao reconhecer: nesse
 * caso o clone fica bloqueado (nunca adivinhar a versao). */
static int jogoDoNome(const char *nome) {
    static const struct { const char *trecho; int jogo; } MAPA[] = {
        {"Ultra Sun", 15}, {"Ultra Moon", 15},
        {"Omega Ruby", 13}, {"Alpha Sapphire", 13},
        {"HeartGold", 9}, {"SoulSilver", 9},
        {"Black 2", 11}, {"White 2", 11},
        {"Diamond", 7}, {"Pearl", 7}, {"Platinum", 8},
        {"Black", 10}, {"White", 10},
        {"Sun", 14}, {"Moon", 14},
        {"Crystal", 3}, {"Gold", 2}, {"Silver", 2},
        {"Yellow", 1}, {"Red", 0}, {"Green", 0}, {"Blue", 0},
        {"Pokemon X", 12}, {"Pokemon Y", 12},
    };
    size_t i;
    for (i = 0; i < sizeof(MAPA) / sizeof(MAPA[0]); i++)
        if (strstr(nome, MAPA[i].trecho) != NULL) return MAPA[i].jogo;
    return -1;
}

static int loadSave(int idx) {
    u8 *buf = NULL;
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
    curJogo = jogoDoNome(curGame);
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
    DIR *d;
    struct dirent *e;
    saveCount = 0;
    d = opendir("sdmc:/3ds/Checkpoint/saves");
    if (!d) return;
    while ((e = readdir(d)) != NULL) {
        char gpath[MAX_PATH];
        DIR *dg;
        struct dirent *eb;
        if (e->d_name[0] == '.') continue;
        snprintf(gpath, sizeof(gpath), "%s/%s",
                 "sdmc:/3ds/Checkpoint/saves", e->d_name);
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
                SaveEntry *s = &saves[saveCount];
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

/* ---------- Grade / formas / pagina ---------- */

static void rebuildDexList(int manterDex) {
    int d, i;
    dexCount = 0;
    for (d = GEN_DEX_MIN[genFilter]; d <= GEN_DEX_MAX[genFilter]; d++)
        dexList[dexCount++] = d;
    dexSel = 0;
    if (manterDex > 0)
        for (i = 0; i < dexCount; i++)
            if (dexList[i] == manterDex) { dexSel = i; break; }
}
static int formasDaEspecie(int dex) {
    int n = 0, i;
    for (i = 0; i < FORMAS_COUNT; i++)
        if (FORMAS[i].dex == dex) n++;
    return n;
}
/* idx 0 = base. Devolve form_index, nome, clonavel, mega stone,
 * sprite da forma (FORMA_SPRITE, -1 = usar o da base) e a geracao
 * em que a forma passou a existir (FORMA_GEN). */
static void formaEntrada(int dex, int idx, int *form_index,
                         const char **nome, int *clonavel,
                         uint16_t *mega_stone, int *sprite, int *gen) {
    static int indices[64];
    int n = 0, i;
    for (i = 0; i < FORMAS_COUNT && n < 64; i++)
        if (FORMAS[i].dex == dex) indices[n++] = i;
    if (idx <= 0 || idx > n) {
        *form_index = 0; *nome = "Base"; *clonavel = 1; *mega_stone = 0;
        *sprite = -1; *gen = 0;
        return;
    }
    i = indices[idx - 1];
    *form_index = FORMAS[i].form_index;
    *nome = FORMAS[i].nome;
    *clonavel = FORMAS[i].clonavel;
    *mega_stone = FORMAS[i].mega_stone_item;
    *sprite = FORMA_SPRITE[i];
    *gen = FORMA_GEN[i];
}
static void aplicarForma(void) {
    const char *nm;
    formaEntrada(dexAtual(), formaIdx, &curForm, &nm,
                 &formaClonavel, &curMegaStone,
                 &curFormaSprite, &curFormaGen);
    snprintf(curFormName, sizeof(curFormName), "%s", nm);
}

/* Build do card como CloneBuild (p/ gate/clone via shim). */
static void cloneDoCard(int v, CloneBuild *out) {
    builds_db_para_clone(&builds[v], out);
}
/* Forma incompativel com o jogo do contexto: nao clonavel em
 * nenhum jogo (Gigantamax, Megas novas, Paradoxo...) ou forma de
 * geracao maior que a do jogo (ex.: Alolan no Black 2, Mega no
 * Red/Blue). Contorno vermelho na pagina e clone recusado sem
 * escrever nada — igual a especie incompativel. */
static int formaIncompativel(void) {
    if (formaIdx <= 0) return 0;
    if (!formaClonavel) return 1;
    if (curFormaGen > 0 &&
        curFormaGen > BUILDS_JOGO_GERACAO[jogoContexto()]) return 1;
    return 0;
}
/* Gate dos 6 cards no save aberto (dry-run do core, nao escreve).
 * Sem save ou incompativel: motivo generico, A nao injeta. */
static void refreshGate(void) {
    int v;
    for (v = 0; v < BUILDS_POR_ESPECIE; v++) {
        CloneBuild cb;
        PksmBuild pb;
        if (!buildsOk || !compativel || curBuf == NULL || formaIncompativel()) {
            gateReason[v] = CLONE_VITRINE_ESPECIE;
            continue;
        }
        cloneDoCard(v, &cb);
        savefile_clone_to_pksm(&cb, curForm, curMegaStone, &pb);
        gateReason[v] = savefile_gate_build(&pb);
    }
}
/* (Re)carrega os cards da pagina p/ o contexto atual. Se a especie
 * nao e legitima no contexto, mostra os cards do primeiro jogo em
 * que ela e legitima, so como consulta (contorno vermelho). */
static void refreshPagina(void) {
    int dex = dexAtual();
    int ctx = jogoContexto();
    compativel = dex > 0 && !incompativel(dex);
    buildsJogo = compativel ? ctx : builds_db_primeiro_jogo(dex);
    buildsOk = buildsJogo >= 0 && builds_db_ler(buildsJogo, dex, builds);
    aplicarForma();
    refreshGate();
}
static void abrirPagina(void) {
    if (dexAtual() <= 0) return;
    formaIdx = 0;
    varSel = 0;
    cancelConfirm();
    refreshPagina();
    screen = SCR_PAGINA;
}

/* ---------- Verificacao pos-clone (por releitura) ---------- */
static int verifyClone(int dest, int slot, int box, int box_slot,
                       const CloneBuild *cb) {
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
    if (curGen != 1 && chk.shiny != (cb->shiny != 0)) return 0;
    if (curGen == 1 || curGen == 2) {
        if (curGen == 2 && cb->shiny) {
            if (chk.ivs[2] != 10 || chk.ivs[3] != 10 ||
                chk.ivs[4] != 10 || chk.ivs[5] != 10) return 0;
            if ((chk.ivs[1] & 2) == 0) return 0;
            if (chk.ivs[0] != ((chk.ivs[1] & 1) ? 8 : 0)) return 0;
        } else {
            for (i = 0; i < 6; i++) {
                int exp = (cb->ivs[i] * 15) / 31;
                if (i == 1 && (curGen == 2 || cb->genero >= 0)) continue;
                if (chk.ivs[i] != exp) return 0;
            }
        }
    }
    return 1;
}

/* ---------- Clonagem (sempre com .bak antes) ---------- */
static int doClone(int v, int dest, int slot) {
    time_t now;
    struct tm *tmv;
    int r, box = 0, bslot = 0;
    CloneBuild cb;
    PksmBuild pb;
    if (!buildsOk || !compativel || curBuf == NULL || formaIncompativel())
        return -1;
    cloneDoCard(v, &cb);
    savefile_clone_to_pksm(&cb, curForm, curMegaStone, &pb);
    /* Gate final na hora do clone (save/contexto podem ter mudado). */
    r = savefile_gate_build(&pb);
    if (r != CLONE_OK) {
        setMsg("Nao da pra clonar neste jogo. Nada foi alterado.", COL_YELLOW);
        return -2;
    }
    if (dest == 1 && savefile_find_free_box(&box, &bslot) != 0) {
        setMsg("Caixa cheia! Libere um espaco.", COL_RED);
        return -1;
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
        if (!verifyClone(dest, slot, box, bslot, &cb)) {
            if (restoreCurBackup()) setMsg("Verificacao falhou. Backup restaurado.", COL_RED);
            else setMsg("Falhou e NAO restaurei o .bak!", COL_RED);
            return -1;
        }
    }
    refreshPagina();
    if (dest == 0) setMsg("OK! Clonado p/ o time! Restaure no Checkpoint.", COL_GREEN);
    else setMsg("OK! Clonado p/ a caixa! Restaure no Checkpoint.", COL_GREEN);
    return 0;
}

/* ---------- Interface grafica (citro2d, Opcao A da Pokedex) ---------- */
#define APP_VERSION "1.1.0" /* logo Team Darkness Metal na abertura */

static C3D_RenderTarget *topTarget = NULL;
static C3D_RenderTarget *botTarget = NULL;
static C2D_SpriteSheet sheet = NULL;
static C2D_Image imgTop;      /* sprites.t3s indice 0 (top.png) */
static C2D_Image imgBot;      /* sprites.t3s indice 1 (bottom.png) */
static C2D_Image imgLogoTeam; /* sprites.t3s indice 2 (logo_team.png,
                               * AO FIM p/ nao deslocar 0/1) */
static int bgOk = 0;
static int logoOk = 0;

/* Helpers de texto definidos abaixo (depois da splash):
 * declaracao antecipada p/ a etapa Apresenta reusar a
 * mesma fonte/desenho do app. */
static void desenharTextoCentro(const char *texto, float cx,
                                float y, float escala, u32 cor);
static void desenharTextoCentroFit(const char *texto, float cx,
                                   float y, float maxW,
                                   float escala, u32 cor);

/* Splash da logo Team Darkness Metal (400x240, tela de cima cheia;
 * tela de baixo preta), ANTES da UI e da BGM: ~144 quadros
 * (~2,4 s), nao pulavel (botao/toque ignorado). HOME no meio:
 * aptMainLoop() devolve falso e a funcao retorna 1 p/ o main ir
 * direto a limpeza (sem UI/BGM). Se a logo nao carregar
 * (sheet NULL ou indice ausente), retorna 0 e o app abre normal:
 * a splash nunca impede o uso. */
static int splashLogoTeam(void) {
    int frame;
    /* Etapa 1 da intro da desenvolvedora (2026-12-30): texto
     * "Team Darkness Metal Apresenta" por 90 quadros (1,5 s),
     * fade de entrada/saida, fundo preto (sem branco), ANTES
     * da logo com o riff (etapa 2, logo abaixo). NAO pulavel:
     * botao/toque e consumido e ignorado (nao vaza pra UI);
     * so o HOME do sistema fecha: aptMainLoop falso devolve o
     * retorno de saida e o main vai pra limpeza, sem UI/BGM. */
    if (topTarget != NULL && botTarget != NULL) {
        int qa;
        for (qa = 0; qa < LOGO_APRESENTA_QUADROS; qa++) {
            int alfa;
            if (!aptMainLoop()) return 1; /* HOME */
            hidScanInput();
            (void)hidKeysDown(); /* consome: nao pula */
            alfa = logo_apresenta_alfa(qa);
            C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
            C2D_TargetClear(topTarget, C2D_Color32(0, 0, 0, 255));
            C2D_SceneBegin(topTarget);
            desenharTextoCentroFit("Team Darkness Metal", 200.0f, 96.0f, 380.0f, 0.70f, COL_WHITE);
            desenharTextoCentro("Apresenta", 200.0f, 132.0f, 0.52f, COL_PURPLE);
            if (alfa > 0)
                C2D_DrawRectSolid(0.0f, 0.0f, 0.99f, 400.0f, 240.0f,
                                  C2D_Color32(0, 0, 0, (u8)alfa));
            C2D_TargetClear(botTarget, C2D_Color32(0, 0, 0, 255));
            C2D_SceneBegin(botTarget);
            C3D_FrameEnd(0);
        }
    }
    if (!logoOk || topTarget == NULL || botTarget == NULL) return 0;
    logo_som_tocar(); /* riff junto da logo, antes da UI/BGM */
    for (frame = 0; frame < 144; frame++) {
        if (!aptMainLoop()) { logo_som_parar(); return 1; } /* HOME */
        hidScanInput();
        (void)hidKeysDown(); /* nao pulavel: consome o botao */
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_TargetClear(topTarget, C2D_Color32(0, 0, 0, 255));
        C2D_SceneBegin(topTarget);
        {
            float escala = logo_efeito_escala(frame);
            int alfa = logo_efeito_alfa(frame);
            int brilho = logo_efeito_brilho(frame);
            C2D_DrawImageAt(imgLogoTeam, (400.0f - 400.0f * escala) / 2.0f,
                            (240.0f - 240.0f * escala) / 2.0f, 0.5f, NULL,
                            escala, escala);
            if (brilho > 0)
                C2D_DrawRectSolid(0.0f, 0.0f, 0.85f, 400.0f, 240.0f,
                                  C2D_Color32(255, 255, 255, (u8)brilho));
            if (alfa > 0)
                C2D_DrawRectSolid(0.0f, 0.0f, 0.9f, 400.0f, 240.0f,
                                  C2D_Color32(0, 0, 0, (u8)alfa));
        }
        C2D_TargetClear(botTarget, C2D_Color32(0, 0, 0, 255));
        C2D_SceneBegin(botTarget);
        C3D_FrameEnd(0);
    }
    logo_som_parar(); /* fim/HOME corta o riff antes da BGM */
    return 0;
}
static C2D_TextBuf textBuf = NULL;
static float uiPainelZ = 0.2f;
static float uiTextoZ = 0.75f;

static float larguraTexto(const char *texto, float escala) {
    C2D_Text t;
    float w = 0.0f, h = 0.0f;
    if (textBuf == NULL) return (float)strlen(texto) * 15.0f * escala;
    C2D_TextBufClear(textBuf);
    C2D_TextParse(&t, textBuf, texto);
    C2D_TextOptimize(&t);
    C2D_TextGetDimensions(&t, escala, escala, &w, &h);
    return w;
}
static void desenharTexto(const char *texto, float x, float y,
                          float escala, u32 cor) {
    C2D_Text t;
    if (textBuf == NULL || texto[0] == '\0') return;
    C2D_TextBufClear(textBuf);
    C2D_TextParse(&t, textBuf, texto);
    C2D_TextOptimize(&t);
    C2D_DrawText(&t, C2D_WithColor, x, y, uiTextoZ, escala, escala, cor);
}
static void desenharTextoCentro(const char *texto, float cx, float y,
                                float escala, u32 cor) {
    desenharTexto(texto, cx - larguraTexto(texto, escala) / 2.0f, y, escala, cor);
}
static void desenharTextoDireita(const char *texto, float xDir, float y,
                                 float escala, u32 cor) {
    desenharTexto(texto, xDir - larguraTexto(texto, escala), y, escala, cor);
}
static void desenharTextoCentroFit(const char *texto, float cx, float y,
                                   float maxW, float escala, u32 cor) {
    while (escala > 0.30f && larguraTexto(texto, escala) > maxW) escala -= 0.03f;
    desenharTextoCentro(texto, cx, y, escala, cor);
}
static void desenharTextoFitEsq(const char *texto, float x, float y,
                                float maxW, float escala, u32 cor) {
    while (escala > 0.28f && larguraTexto(texto, escala) > maxW) escala -= 0.03f;
    desenharTexto(texto, x, y, escala, cor);
}
static void moldura(float x, float y, float w, float h, u32 cor, float esp) {
    float z = uiPainelZ + 0.48f;
    if (z > 0.93f) z = 0.93f;
    C2D_DrawRectSolid(x, y, z, w, esp, cor);
    C2D_DrawRectSolid(x, y + h - esp, z, w, esp, cor);
    C2D_DrawRectSolid(x, y, z, esp, h, cor);
    C2D_DrawRectSolid(x + w - esp, y, z, esp, h, cor);
}
static void painel(float x, float y, float w, float h, u32 fill, u32 borda) {
    C2D_DrawRectSolid(x, y, uiPainelZ, w, h, fill);
    moldura(x, y, w, h, borda, 1.0f);
}
static void botao(float x, float y, float w, float h,
                  const char *rotulo, int ativo) {
    painel(x, y, w, h, ativo ? COL_PURPLE : COL_PANEL2,
           ativo ? COL_CYAN : COL_LINE);
    desenharTextoCentroFit(rotulo, x + w / 2.0f, y + h / 2.0f - 7.0f,
                           w - 6.0f, 0.48f, COL_WHITE);
}
static void cabecalho(float largura, const char *titulo, const char *sub) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.15f, largura, 34.0f,
                      C2D_Color32(13, 8, 31, 245));
    C2D_DrawRectSolid(0.0f, 34.0f, 0.15f, largura, 2.0f, COL_PURPLE);
    {
        float escala = 0.62f;
        float livre = largura - 20.0f -
            ((sub != NULL && sub[0] != '\0')
                 ? larguraTexto(sub, 0.45f) + 12.0f : 0.0f);
        while (escala > 0.34f && larguraTexto(titulo, escala) > livre)
            escala -= 0.03f;
        desenharTexto(titulo, 10.0f, 6.0f, escala, COL_WHITE);
    }
    if (sub != NULL && sub[0] != '\0')
        desenharTextoDireita(sub, largura - 10.0f, 10.0f, 0.45f, COL_GRAY);
}
static void rodape(float largura, const char *texto, u32 cor) {
    C2D_DrawRectSolid(0.0f, 218.0f, 0.15f, largura, 22.0f,
                      C2D_Color32(11, 7, 27, 245));
    C2D_DrawRectSolid(0.0f, 218.0f, 0.15f, largura, 1.0f, COL_LINE);
    desenharTextoCentroFit(texto, largura / 2.0f, 221.0f,
                           largura - 12.0f, 0.42f, cor);
}
static void contextoTexto(char *dst, int n) {
    if (curBuf != NULL)
        snprintf(dst, (size_t)n, "%s (save)", curGame);
    else
        snprintf(dst, (size_t)n, "%s - sem save",
                 BUILDS_JOGO_NOME[contextoJogo]);
}
static const char *nomeGolpe(int id) {
    if (id >= 1 && id <= 621) return MOVE_NAMES[id];
    if (id >= 622 && id <= 722 && MOVE_NAMES_GEN7[id - 622] != NULL)
        return MOVE_NAMES_GEN7[id - 622];
    return NULL;
}
static void nomeItem(const BuildInfo *b, char *dst, int n) {
    uint16_t item = curMegaStone ? curMegaStone : b->item_id;
    if (item == 0) snprintf(dst, (size_t)n, "Sem item");
    else if (item <= ITEM_NAMES_MAX && ITEM_NAMES[item] != NULL)
        snprintf(dst, (size_t)n, "%s", ITEM_NAMES[item]);
    else snprintf(dst, (size_t)n, "Item #%d", item);
}

/* --- Sprites: cache da pagina da grade + sprite grande --- */
#define GRID_COLS 6
#define GRID_ROWS 5
#define GRID_PER_PAGE (GRID_COLS * GRID_ROWS)
#define GRADE_SPRITE_MAX 48
static Sprite gradeSprites[GRID_PER_PAGE];
static int gradeSpritesPagina = -1;
static int gradeSpritesGen = -1;
static Sprite spriteGrande;
static int spriteGrandeDex = 0;
static int spriteGrandeForma = -2; /* sprite de forma carregado, -1 base */
static int spriteGrandeEhBase = 1; /* 1 = mostrando sprite da base */

static int paginaAtual(void) { return dexSel / GRID_PER_PAGE; }
static int totalPaginas(void) {
    return dexCount <= 0 ? 1 : (dexCount + GRID_PER_PAGE - 1) / GRID_PER_PAGE;
}
static void carregarPaginaGrade(void) {
    int pagina = paginaAtual(), base, i;
    if (gradeSpritesPagina == pagina && gradeSpritesGen == genFilter) return;
    for (i = 0; i < GRID_PER_PAGE; i++) sprite_liberar(&gradeSprites[i]);
    base = pagina * GRID_PER_PAGE;
    for (i = 0; i < GRID_PER_PAGE; i++) {
        int pos = base + i;
        if (pos >= dexCount) break;
        sprite_carregar_reduzido((u16)dexList[pos], &gradeSprites[i],
                                 GRADE_SPRITE_MAX);
    }
    gradeSpritesPagina = pagina;
    gradeSpritesGen = genFilter;
}
static void garantirSpriteGrande(void) {
    int dex = dexAtual();
    /* Na pagina, o sprite grande e o da FORMA selecionada (X troca
     * forma); na grade, sempre o da especie base. Forma sem sprite
     * proprio (curFormaSprite < 0 ou arquivo ausente): cai para a
     * base e a pagina avisa. */
    int forma = (screen == SCR_PAGINA && formaIdx > 0) ? curFormaSprite : -1;
    if (dex == spriteGrandeDex && forma == spriteGrandeForma) return;
    sprite_liberar(&spriteGrande);
    spriteGrandeDex = dex;
    spriteGrandeForma = forma;
    spriteGrandeEhBase = 1;
    if (dex <= 0) return;
    if (forma >= 0 && sprite_carregar_forma(forma, &spriteGrande)) {
        spriteGrandeEhBase = 0;
        return;
    }
    sprite_carregar((u16)dex, &spriteGrande);
}
static void desenharSprite(const Sprite *sp, float cx, float cy,
                           float tamanho) {
    if (sp != NULL && sp->ok != 0 && sp->img.subtex != NULL) {
        C2D_Image img = sp->img;
        float w = (float)img.subtex->width;
        float h = (float)img.subtex->height;
        float maior = (w > h) ? w : h;
        float s = (maior > 0.0f) ? tamanho / maior : 1.0f;
        C2D_DrawImageAt(img, cx - (w * s) / 2.0f, cy - (h * s) / 2.0f,
                        0.6f, NULL, s, s);
        return;
    }
    /* Sem sprite: emblema simples (nao deveria acontecer com o
     * romfs completo; o build confere os 1.025 PNGs). */
    C2D_DrawCircleSolid(cx, cy, 0.6f, tamanho / 2.0f, COL_PURPLE);
    C2D_DrawCircleSolid(cx, cy, 0.7f, tamanho / 4.0f, COL_WHITE);
}

/* Geometria da grade (mesma da Pokedex): celula 48x35, barrinha
 * lateral em x=305..316. Uma fonte so p/ desenho e toque. */
#define GRADE_X0 3.0f
#define GRADE_Y0 26.0f
#define GRADE_CW 50.0f
#define GRADE_CH 37.0f
#define GRADE_CELL_W 48.0f
#define GRADE_CELL_H 35.0f
#define BARRA_X 305.0f
#define BARRA_W 11.0f
#define BARRA_H (GRID_ROWS * GRADE_CH - 2.0f)
static void retCelula(int i, float *x, float *y) {
    *x = GRADE_X0 + (float)(i % GRID_COLS) * GRADE_CW;
    *y = GRADE_Y0 + (float)(i / GRID_COLS) * GRADE_CH;
}
static const char *BOTAO_GRADE[4] = {"Jogo", "Save", "Geracao", "Ajuda"};
static void retBotaoGrade(int i, float *x, float *y, float *w, float *h) {
    *x = 5.0f + (float)i * 78.0f; *y = 214.0f; *w = 74.0f; *h = 22.0f;
}
/* Cards da pagina: 3 Competitivo em cima, 3 Historia embaixo. */
static void retCard(int v, float *x, float *y, float *w, float *h) {
    *x = 6.0f + (float)(v % 3) * 104.0f;
    *y = (v < 3) ? 46.0f : 128.0f;
    *w = 100.0f; *h = 56.0f;
}

/* --- Grade: cima = selecionado grande; baixo = grade de toque --- */
static void desenharGradeTopo(void) {
    char sub[96], buf[160];
    int dex = dexAtual();
    contextoTexto(sub, sizeof(sub));
    cabecalho(400.0f, "Pokemon Cloner", sub);
    if (dex <= 0) {
        painel(10.0f, 44.0f, 380.0f, 164.0f, COL_PANEL, COL_PURPLE);
        desenharTextoCentro("Nenhum Pokemon neste filtro.", 200.0f, 110.0f,
                            0.55f, COL_YELLOW);
        rodape(400.0f, msg, msgColor);
        return;
    }
    painel(10.0f, 44.0f, 140.0f, 164.0f, COL_PANEL,
           incompativel(dex) ? COL_CONTORNO : COL_PURPLE);
    if (incompativel(dex))
        moldura(10.0f, 44.0f, 140.0f, 164.0f, COL_CONTORNO, 3.0f);
    C2D_DrawCircleSolid(80.0f, 99.0f, 0.25f, 45.0f,
                        C2D_Color32(42, 25, 82, 255));
    desenharSprite(&spriteGrande, 80.0f, 99.0f, 88.0f);
    snprintf(buf, sizeof(buf), "#%04d", dex);
    desenharTextoCentro(buf, 80.0f, 148.0f, 0.48f, COL_CYAN);
    desenharTextoCentroFit(SPECIES_NAMES[dex], 80.0f, 163.0f, 132.0f,
                           0.66f, COL_WHITE);
    painel(160.0f, 44.0f, 230.0f, 164.0f, COL_PANEL, COL_LINE);
    desenharTexto("Selecionado", 175.0f, 50.0f, 0.48f, COL_GRAY);
    snprintf(buf, sizeof(buf), "Jogo: %s", BUILDS_JOGO_NOME[jogoContexto()]);
    desenharTextoFitEsq(buf, 175.0f, 70.0f, 204.0f, 0.5f, COL_WHITE);
    if (curBuf != NULL)
        snprintf(buf, sizeof(buf), "Save carregado: %s (Gen %d)",
                 curGame, curGen);
    else
        snprintf(buf, sizeof(buf), "Sem save: so consulta.");
    desenharTextoFitEsq(buf, 175.0f, 90.0f, 204.0f, 0.46f, COL_GRAY);
    desenharTexto("3 Competitivo + 3 Historia", 175.0f, 114.0f, 0.5f, COL_WHITE);
    desenharTextoFitEsq("prontos p/ este jogo (A abre).", 175.0f, 132.0f,
                        204.0f, 0.46f, COL_GRAY);
    if (genFilter == 0)
        snprintf(buf, sizeof(buf), "Filtro: todas as geracoes");
    else
        snprintf(buf, sizeof(buf), "Filtro: Gen %d (#%d-#%d)", genFilter,
                 GEN_DEX_MIN[genFilter], GEN_DEX_MAX[genFilter]);
    desenharTextoFitEsq(buf, 175.0f, 158.0f, 204.0f, 0.44f, COL_CYAN);
    snprintf(buf, sizeof(buf), "Pagina %d/%d - %d Pokemon",
             paginaAtual() + 1, totalPaginas(), dexCount);
    desenharTextoFitEsq(buf, 175.0f, 178.0f, 204.0f, 0.44f, COL_GRAY);
    if (msg[0] != '\0') rodape(400.0f, msg, msgColor);
    else rodape(400.0f, "D-pad: mover   A: pagina   L/R: rolar grade   B: menu",
                COL_GRAY);
}
static void desenharGradeBaixo(void) {
    char buf[64];
    int i;
    C2D_DrawRectSolid(0.0f, 0.0f, 0.15f, 320.0f, 24.0f,
                      C2D_Color32(13, 8, 31, 245));
    C2D_DrawRectSolid(0.0f, 24.0f, 0.15f, 320.0f, 2.0f, COL_PURPLE);
    desenharTexto("Escolha um Pokemon", 8.0f, 3.0f, 0.55f, COL_WHITE);
    snprintf(buf, sizeof(buf), "Pagina %d/%d", paginaAtual() + 1,
             totalPaginas());
    desenharTextoDireita(buf, 312.0f, 5.0f, 0.45f, COL_GRAY);
    for (i = 0; i < GRID_PER_PAGE; i++) {
        float x, y;
        retCelula(i, &x, &y);
        painel(x, y, GRADE_CELL_W, GRADE_CELL_H, COL_PANEL2, COL_LINE);
    }
    for (i = 0; i < GRID_PER_PAGE; i++) {
        int pos = paginaAtual() * GRID_PER_PAGE + i;
        float x, y;
        int dex;
        if (pos >= dexCount) break;
        dex = dexList[pos];
        retCelula(i, &x, &y);
        desenharSprite(&gradeSprites[i], x + GRADE_CELL_W / 2.0f,
                       y + GRADE_CELL_H / 2.0f - 2.0f, 40.0f);
        C2D_DrawRectSolid(x + 2.0f, y + GRADE_CELL_H - 12.0f, 0.65f,
                          31.0f, 10.0f, C2D_Color32(7, 5, 18, 200));
        snprintf(buf, sizeof(buf), "%03d", dex);
        desenharTextoCentro(buf, x + 17.5f, y + GRADE_CELL_H - 11.0f,
                            0.36f, COL_GRAY);
        /* Contorno vermelho: nao injeta neste jogo. So o contorno,
         * sem nenhum selo de texto. */
        if (incompativel(dex))
            moldura(x, y, GRADE_CELL_W, GRADE_CELL_H, COL_CONTORNO, 2.0f);
        if (pos == dexSel) {
            moldura(x - 2.0f, y - 2.0f, GRADE_CELL_W + 4.0f,
                    GRADE_CELL_H + 4.0f, COL_CYAN, 3.0f);
            moldura(x, y, GRADE_CELL_W, GRADE_CELL_H, COL_YELLOW, 1.0f);
        }
    }
    /* Barrinha lateral tocavel/arrastavel. */
    painel(BARRA_X, GRADE_Y0, BARRA_W, BARRA_H, COL_PANEL, COL_LINE);
    {
        int paginas = totalPaginas();
        float cursorH, cursorY;
        if (paginas <= 1 || dexCount <= 0) {
            cursorH = BARRA_H - 4.0f; cursorY = GRADE_Y0 + 2.0f;
        } else {
            cursorH = BARRA_H * (float)GRID_PER_PAGE / (float)dexCount;
            if (cursorH < 20.0f) cursorH = 20.0f;
            if (cursorH > BARRA_H - 4.0f) cursorH = BARRA_H - 4.0f;
            cursorY = GRADE_Y0 + (BARRA_H - cursorH) *
                      (float)paginaAtual() / (float)(paginas - 1);
        }
        C2D_DrawRectSolid(BARRA_X + 2.0f, cursorY, 0.5f, BARRA_W - 4.0f,
                          cursorH, paginas <= 1 ? COL_LINE : COL_PURPLE);
        moldura(BARRA_X + 2.0f, cursorY, BARRA_W - 4.0f, cursorH,
                COL_CYAN, 1.0f);
    }
    for (i = 0; i < 4; i++) {
        float x, y, w, h;
        retBotaoGrade(i, &x, &y, &w, &h);
        botao(x, y, w, h, BOTAO_GRADE[i], 0);
    }
}

/* --- Pagina: cima = detalhe do card; baixo = 6 cards --- */
static void desenharPaginaTopo(void) {
    char titulo[80], sub[96], buf[192];
    int dex = dexAtual();
    const BuildInfo *b = buildsOk ? &builds[varSel] : NULL;
    snprintf(titulo, sizeof(titulo), "#%04d  %s", dex, SPECIES_NAMES[dex]);
    contextoTexto(sub, sizeof(sub));
    cabecalho(400.0f, titulo, sub);
    painel(10.0f, 44.0f, 132.0f, 164.0f, COL_PANEL,
           (compativel && !formaIncompativel()) ? COL_PURPLE : COL_CONTORNO);
    if (!compativel || formaIncompativel())
        moldura(10.0f, 44.0f, 132.0f, 164.0f, COL_CONTORNO, 3.0f);
    C2D_DrawCircleSolid(76.0f, 101.0f, 0.25f, 49.0f,
                        C2D_Color32(43, 26, 84, 255));
    desenharSprite(&spriteGrande, 76.0f, 101.0f, 92.0f);
    snprintf(buf, sizeof(buf), "Forma: %s", curFormName);
    desenharTextoCentroFit(buf, 76.0f, 156.0f, 124.0f, 0.48f, COL_CYAN);
    if (formaIdx > 0 && spriteGrandeEhBase)
        desenharTextoCentro("(sprite da especie base)", 76.0f, 174.0f,
                            0.36f, COL_GRAY);
    if (formasDaEspecie(dex) > 0)
        desenharTextoCentro("X: trocar forma", 76.0f, 190.0f, 0.44f, COL_GRAY);
    painel(152.0f, 44.0f, 238.0f, 164.0f, COL_PANEL, COL_LINE);
    if (!buildsOk || b == NULL) {
        desenharTextoFitEsq("Sem variacoes p/ este Pokemon", 165.0f, 60.0f,
                            212.0f, 0.5f, COL_YELLOW);
        desenharTextoFitEsq("nesta base (so consulta).", 165.0f, 80.0f,
                            212.0f, 0.46f, COL_GRAY);
    } else {
        float y = 52.0f;
        int m;
        snprintf(buf, sizeof(buf), "%s %d - %s%s",
                 varSel < 3 ? "Competitivo" : "Historia",
                 (varSel % 3) + 1, BUILDS_PAPEL_NOME[b->papel % 13],
                 b->origem == 1 ? " (curado)" :
                 b->origem == 2 ? " (curado adaptado)" : "");
        desenharTextoFitEsq(buf, 165.0f, y, 212.0f, 0.54f, COL_WHITE);
        y += 22.0f;
        if (!compativel) {
            snprintf(buf, sizeof(buf), "Cards de %s (consulta):",
                     BUILDS_JOGO_NOME[buildsJogo]);
            desenharTextoFitEsq(buf, 165.0f, y, 212.0f, 0.44f, COL_YELLOW);
            y += 18.0f;
        }
        if (b->nature_id < 25 && b->habilidade_id > 0)
            snprintf(buf, sizeof(buf), "Nat: %s / Hab: %s%s",
                     NATURE_NAMES[b->nature_id],
                     b->habilidade_id <= 314
                         ? ABILITY_NAMES[b->habilidade_id] : "?",
                     b->habilidade_slot == 3 ? " (oculta)" : "");
        else if (b->nature_id < 25)
            snprintf(buf, sizeof(buf), "Nat: %s", NATURE_NAMES[b->nature_id]);
        else
            snprintf(buf, sizeof(buf), "Sem nature/habilidade nesta gen.");
        desenharTextoFitEsq(buf, 165.0f, y, 212.0f, 0.46f, COL_GRAY);
        y += 19.0f;
        {
            char item[64];
            nomeItem(b, item, sizeof(item));
            snprintf(buf, sizeof(buf), "Item: %s  Nv %d", item, b->nivel);
        }
        desenharTextoFitEsq(buf, 165.0f, y, 212.0f, 0.46f, COL_GRAY);
        y += 19.0f;
        desenharTexto("Golpes:", 165.0f, y, 0.48f, COL_WHITE);
        y += 18.0f;
        for (m = 0; m < 4; m++) {
            const char *mn;
            if (b->golpes[m] == 0) continue;
            mn = nomeGolpe(b->golpes[m]);
            if (mn != NULL) snprintf(buf, sizeof(buf), "- %s", mn);
            else snprintf(buf, sizeof(buf), "- Golpe #%d", b->golpes[m]);
            desenharTextoFitEsq(buf, 175.0f, y, 202.0f, 0.46f, COL_WHITE);
            y += 16.0f;
        }
        /* IV/EV na ordem da base: HP Atk Def SpA SpD Spe. */
        snprintf(buf, sizeof(buf), "IV %d/%d/%d/%d/%d/%d  EV %d/%d/%d/%d/%d/%d",
                 b->ivs[0], b->ivs[1], b->ivs[2], b->ivs[3], b->ivs[4],
                 b->ivs[5],
                 b->evs[0] > 252 ? 252 : b->evs[0],
                 b->evs[1] > 252 ? 252 : b->evs[1],
                 b->evs[2] > 252 ? 252 : b->evs[2],
                 b->evs[3] > 252 ? 252 : b->evs[3],
                 b->evs[4] > 252 ? 252 : b->evs[4],
                 b->evs[5] > 252 ? 252 : b->evs[5]);
        desenharTextoFitEsq(buf, 165.0f, 190.0f, 212.0f, 0.40f, COL_GRAY);
    }
    if (needConfirm)
        rodape(400.0f, "Aperte A DE NOVO p/ confirmar o clone!", COL_YELLOW);
    else if (msg[0] != '\0') rodape(400.0f, msg, msgColor);
    else if (!compativel || formaIncompativel())
        rodape(400.0f, "Contorno vermelho: nao injeta neste jogo. B: voltar",
               COL_GRAY);
    else if (curBuf == NULL)
        rodape(400.0f, "A: escolher save p/ clonar   B: voltar", COL_GRAY);
    else
        rodape(400.0f, "A: CLONAR (2x)   L/R: card   X: forma   B: voltar",
               COL_GRAY);
}
static void desenharPaginaBaixo(void) {
    int v;
    C2D_DrawRectSolid(0.0f, 0.0f, 0.15f, 320.0f, 24.0f,
                      C2D_Color32(13, 8, 31, 245));
    C2D_DrawRectSolid(0.0f, 24.0f, 0.15f, 320.0f, 2.0f, COL_PURPLE);
    desenharTexto("Variacoes prontas", 8.0f, 3.0f, 0.55f, COL_WHITE);
    desenharTextoDireita(BUILDS_JOGO_NOME[buildsJogo >= 0 ? buildsJogo
                                                          : jogoContexto()],
                         312.0f, 5.0f, 0.42f, COL_GRAY);
    desenharTexto("Competitivo", 8.0f, 28.0f, 0.5f, COL_CYAN);
    desenharTexto("Historia", 8.0f, 110.0f, 0.5f, COL_GREEN);
    for (v = 0; v < BUILDS_POR_ESPECIE; v++) {
        float x, y, w, h;
        char buf[96], item[64];
        retCard(v, &x, &y, &w, &h);
        painel(x, y, w, h, v == varSel ? COL_PANEL : COL_PANEL2,
               (compativel && !formaIncompativel()) ? COL_LINE : COL_CONTORNO);
        if (!compativel || formaIncompativel())
            moldura(x, y, w, h, COL_CONTORNO, 2.0f);
        if (v == varSel) {
            moldura(x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, COL_CYAN, 3.0f);
            moldura(x, y, w, h, COL_YELLOW, 1.0f);
        }
        if (!buildsOk) {
            desenharTextoCentro("-", x + w / 2.0f, y + 18.0f, 0.5f, COL_GRAY);
            continue;
        }
        snprintf(buf, sizeof(buf), "%d. %s", (v % 3) + 1,
                 BUILDS_PAPEL_NOME[builds[v].papel % 13]);
        desenharTextoCentroFit(buf, x + w / 2.0f, y + 4.0f, w - 8.0f,
                               0.5f, COL_WHITE);
        if (builds[v].nature_id < 25)
            snprintf(buf, sizeof(buf), "%s", NATURE_NAMES[builds[v].nature_id]);
        else
            snprintf(buf, sizeof(buf), "Nv %d", builds[v].nivel);
        desenharTextoCentroFit(buf, x + w / 2.0f, y + 22.0f, w - 8.0f,
                               0.42f, COL_GRAY);
        nomeItem(&builds[v], item, sizeof(item));
        desenharTextoCentroFit(item, x + w / 2.0f, y + 38.0f, w - 8.0f,
                               0.42f, COL_GRAY);
    }
    botao(6.0f, 192.0f, 100.0f, 26.0f, "Voltar (B)", 0);
    botao(110.0f, 192.0f, 204.0f, 26.0f,
          needConfirm ? "Confirmar clone (A)" :
          curBuf == NULL ? "Escolher save p/ clonar (A)" : "Clonar (A)",
          needConfirm);
}

/* --- Listas simples (menu/jogos/saves/destino/slot/ajuda) --- */
#define LISTA_X 10.0f
#define LISTA_Y0 48.0f
#define LISTA_H 26.0f
static void desenharLinhaLista(int i, const char *texto, int sel,
                               float largura) {
    float y = LISTA_Y0 + (float)i * (LISTA_H + 4.0f);
    painel(LISTA_X, y, largura - 20.0f, LISTA_H,
           sel ? COL_PURPLE : COL_PANEL2, sel ? COL_CYAN : COL_LINE);
    desenharTextoFitEsq(texto, LISTA_X + 12.0f, y + 4.0f,
                        largura - 44.0f, 0.52f, COL_WHITE);
}
static void desenharMenuTopo(void) {
    static const char *ITEMS[3] = {
        "Ver Pokemon (sem save)", "Escolher save", "Como funciona"
    };
    char sub[96];
    int i;
    contextoTexto(sub, sizeof(sub));
    cabecalho(400.0f, "Pokemon Cloner", "por DarknessMetal7");
    for (i = 0; i < 3; i++) desenharLinhaLista(i, ITEMS[i], i == menuSel, 400.0f);
    painel(10.0f, 148.0f, 380.0f, 60.0f, COL_PANEL, COL_LINE);
    desenharTextoFitEsq("Clone Pokemon prontos p/ o save. Sem edicao:",
                        22.0f, 154.0f, 356.0f, 0.48f, COL_WHITE);
    desenharTextoFitEsq("so escolher a variacao e clonar (3+3 por jogo).",
                        22.0f, 172.0f, 356.0f, 0.48f, COL_WHITE);
    desenharTextoFitEsq(sub, 22.0f, 190.0f, 356.0f, 0.44f, COL_CYAN);
    if (msg[0] != '\0') rodape(400.0f, msg, msgColor);
    else rodape(400.0f, "Cima/Baixo: escolher   A: abrir   B: sair", COL_GRAY);
}
static void desenharJogosTopo(void) {
    int i, start = jogoSel >= 6 ? jogoSel - 5 : 0;
    cabecalho(400.0f, "Qual jogo voce quer ver?", "sem save: so consulta");
    for (i = 0; i < 6 && start + i < BUILDS_JOGOS; i++) {
        char buf[96];
        int j = start + i;
        snprintf(buf, sizeof(buf), "%s (Gen %d)%s", BUILDS_JOGO_NOME[j],
                 BUILDS_JOGO_GERACAO[j],
                 BUILDS_JOGO_GERACAO[j] == 3 ? " - so consulta" : "");
        desenharLinhaLista(i, buf, j == jogoSel, 400.0f);
    }
    if (msg[0] != '\0') rodape(400.0f, msg, msgColor);
    else rodape(400.0f, "A: ver os Pokemon deste jogo   B: voltar", COL_GRAY);
}
static void desenharSavesTopo(void) {
    int i;
    cabecalho(400.0f, "Meus saves (Checkpoint)", "arquivo main");
    if (saveCount == 0) {
        painel(10.0f, 48.0f, 380.0f, 130.0f, COL_PANEL, COL_RED);
        desenharTexto("NENHUM SAVE ACHADO!", 24.0f, 58.0f, 0.58f, COL_RED);
        desenharTexto("1. Abra o Checkpoint no 3DS", 24.0f, 88.0f, 0.5f, COL_WHITE);
        desenharTexto("2. Faca backup do jogo Pokemon", 24.0f, 108.0f, 0.5f, COL_WHITE);
        desenharTexto("3. Aperte X aqui pra atualizar", 24.0f, 128.0f, 0.5f, COL_WHITE);
    } else {
        for (i = 0; i < 5 && saveScroll + i < saveCount; i++) {
            char buf[128];
            int s = saveScroll + i;
            snprintf(buf, sizeof(buf), "%s  (%ld KB)", saves[s].name,
                     (long)(saves[s].size / 1024));
            desenharLinhaLista(i, buf, s == saveSel, 400.0f);
        }
    }
    if (msg[0] != '\0') rodape(400.0f, msg, msgColor);
    else rodape(400.0f, "A: abrir o save   X: atualizar   B: voltar", COL_GRAY);
}
static void desenharDestTopo(void) {
    char buf[128];
    cabecalho(400.0f, "Clonar para onde?", curGame);
    snprintf(buf, sizeof(buf), "%s - %s %d (%s)", SPECIES_NAMES[dexAtual()],
             varSel < 3 ? "Competitivo" : "Historia", (varSel % 3) + 1,
             BUILDS_PAPEL_NOME[builds[varSel].papel % 13]);
    desenharTextoFitEsq(buf, 14.0f, 40.0f, 372.0f, 0.5f, COL_CYAN);
    /* linhas comecam em LISTA_Y0+...: desenha manual p/ nao cobrir */
    {
        float y0 = 68.0f;
        int i;
        static const char *OPS[2] = {
            "Time (escolher o slot)", "Caixa (primeiro espaco livre)"
        };
        for (i = 0; i < 2; i++) {
            float y = y0 + (float)i * (LISTA_H + 4.0f);
            painel(LISTA_X, y, 380.0f, LISTA_H,
                   i == destSel ? COL_PURPLE : COL_PANEL2,
                   i == destSel ? COL_CYAN : COL_LINE);
            desenharTextoFitEsq(OPS[i], LISTA_X + 12.0f, y + 4.0f,
                                356.0f, 0.52f, COL_WHITE);
        }
    }
    painel(10.0f, 140.0f, 380.0f, 68.0f, COL_PANEL, COL_LINE);
    desenharTextoFitEsq("O save sera copiado p/ .bak antes de clonar.",
                        22.0f, 148.0f, 356.0f, 0.48f, COL_YELLOW);
    desenharTextoFitEsq("O .bak fica fora da pasta do Checkpoint.",
                        22.0f, 166.0f, 356.0f, 0.48f, COL_YELLOW);
    desenharTextoFitEsq("Depois, restaure o save no Checkpoint p/ jogar.",
                        22.0f, 184.0f, 356.0f, 0.48f, COL_WHITE);
    if (msg[0] != '\0') rodape(400.0f, msg, msgColor);
    else rodape(400.0f, "A: confirmar   B: voltar", COL_GRAY);
}
static void desenharSlotTopo(void) {
    int i;
    cabecalho(400.0f, "Escolha o slot do time", curGame);
    desenharTexto("O Pokemon no slot sera SUBSTITUIDO!", 14.0f, 38.0f,
                  0.5f, COL_YELLOW);
    for (i = 0; i < 6; i++) {
        char buf[96];
        float y = 60.0f + (float)i * 24.0f;
        if (curParty[i].empty)
            snprintf(buf, sizeof(buf), "Slot %d: (vazio)", i + 1);
        else
            snprintf(buf, sizeof(buf), "Slot %d: %s  Nv %d%s", i + 1,
                     curParty[i].species <= 1025
                         ? SPECIES_NAMES[curParty[i].species] : "?",
                     curParty[i].level, curParty[i].shiny ? " SHINY" : "");
        painel(LISTA_X, y, 380.0f, 22.0f,
               i == slotSel ? COL_PURPLE : COL_PANEL2,
               i == slotSel ? COL_CYAN : COL_LINE);
        desenharTextoFitEsq(buf, LISTA_X + 12.0f, y + 3.0f, 356.0f,
                            0.5f, COL_WHITE);
    }
    if (needConfirm)
        rodape(400.0f, "Aperte A DE NOVO p/ clonar neste slot!", COL_YELLOW);
    else if (msg[0] != '\0') rodape(400.0f, msg, msgColor);
    else rodape(400.0f, "A: CLONAR (2x p/ confirmar)   B: voltar", COL_GRAY);
}
static const char *AJUDA_LINHAS[] = {
    "1. Ver Pokemon: navegue sem save,",
    "   escolhendo o jogo (16 grupos).",
    "2. P/ clonar: faca backup no",
    "   Checkpoint e escolha o save.",
    "3. Grade: toque 1x seleciona,",
    "   2x (ou A) abre a pagina.",
    "4. Pagina: 3 Competitivo +",
    "   3 Historia prontos p/ o jogo.",
    "5. A 2x confirma, escolha time",
    "   ou caixa, e restaure o save",
    "   no Checkpoint p/ jogar.",
    "",
    "Contorno vermelho = nao existe",
    "neste jogo. Aparece p/ consulta,",
    "mas o app recusa e nao escreve",
    "nada no save.",
    "",
    "Antes de clonar, o app copia o",
    "save p/ .bak (fora da pasta do",
    "Checkpoint). Se algo falhar, o",
    ".bak volta sozinho. Y restaura",
    "o .bak na mao.",
    "",
    "Teste primeiro num save",
    "descartavel, um por vez, em",
    "cada geracao.",
    "",
    "Gen 1: sem nature, habilidade,",
    "item ou shiny. IVs viram DVs.",
    "Gen 2: shiny trava os DVs.",
    "Gen 3: so consulta (sem save).",
    "",
    "Motor: PKSM-Core (FlagBrew),",
    "GPL-3.0. Checksums recalculados",
    "pelo core a cada clone.",
};
#define AJUDA_TOTAL ((int)(sizeof(AJUDA_LINHAS) / sizeof(AJUDA_LINHAS[0])))
static void desenharAjudaTopo(void) {
    char buf[64];
    int i, end = ajudaScroll + 11;
    cabecalho(400.0f, "Como funciona", "Pokemon Cloner");
    painel(10.0f, 44.0f, 380.0f, 164.0f, COL_PANEL, COL_LINE);
    if (end > AJUDA_TOTAL) end = AJUDA_TOTAL;
    for (i = ajudaScroll; i < end; i++)
        desenharTexto(AJUDA_LINHAS[i], 24.0f,
                      52.0f + (float)(i - ajudaScroll) * 14.0f,
                      0.46f, COL_WHITE);
    snprintf(buf, sizeof(buf), "(%d/%d)  Base 3+3 CRC %08x",
             ajudaScroll + 1, AJUDA_TOTAL, builds_db_crc());
    desenharTextoDireita(buf, 386.0f, 192.0f, 0.4f, COL_GRAY);
    rodape(400.0f, "Cima/Baixo: rolar   B: voltar", COL_GRAY);
}
/* Tela de baixo das listas: controles + contexto + mensagem. */
static void desenharBaixoGenerico(const char *l1, const char *l2) {
    char buf[128];
    C2D_DrawRectSolid(0.0f, 0.0f, 0.15f, 320.0f, 24.0f,
                      C2D_Color32(13, 8, 31, 245));
    C2D_DrawRectSolid(0.0f, 24.0f, 0.15f, 320.0f, 2.0f, COL_PURPLE);
    desenharTexto("Controles", 8.0f, 3.0f, 0.55f, COL_WHITE);
    painel(8.0f, 34.0f, 304.0f, 120.0f, COL_PANEL, COL_LINE);
    desenharTextoFitEsq(l1, 20.0f, 46.0f, 280.0f, 0.5f, COL_WHITE);
    desenharTextoFitEsq(l2, 20.0f, 68.0f, 280.0f, 0.5f, COL_WHITE);
    desenharTextoFitEsq("START: menu inicial", 20.0f, 90.0f, 280.0f,
                        0.46f, COL_GRAY);
    desenharTextoFitEsq("SELECT segurado: ajuda", 20.0f, 108.0f, 280.0f,
                        0.46f, COL_GRAY);
    contextoTexto(buf, sizeof(buf));
    desenharTextoFitEsq(buf, 20.0f, 130.0f, 280.0f, 0.46f, COL_CYAN);
    if (needConfirm)
        desenharTextoCentroFit("Aperte A DE NOVO pra confirmar!", 160.0f,
                               168.0f, 300.0f, 0.52f, COL_YELLOW);
    if (exitArmed)
        desenharTextoCentroFit("Aperte B de novo pra sair (A continua)",
                               160.0f, 168.0f, 300.0f, 0.5f, COL_RED);
    if (msg[0] != '\0')
        desenharTextoCentroFit(msg, 160.0f, 196.0f, 304.0f, 0.46f, msgColor);
    desenharTextoCentroFit("Backup .bak antes de cada clone. Y restaura.",
                           160.0f, 218.0f, 304.0f, 0.4f, COL_GRAY);
}
static void desenharAjudaOverlay(int telaBaixo) {
    static const char *LINHAS[8] = {
        "D-pad/Circle Pad: mover na grade",
        "A: abrir pagina / confirmar (2x clona)",
        "B: voltar (no menu, 2x sai)",
        "L/R: rolar grade / trocar card",
        "X: trocar forma   Y: restaurar .bak",
        "START: menu inicial",
        "Toque: 1x seleciona, 2x abre a pagina",
        "Contorno vermelho: nao injeta aqui",
    };
    float largura = telaBaixo ? 320.0f : 400.0f;
    float x = telaBaixo ? 16.0f : 56.0f;
    float w = largura - x * 2.0f;
    int i;
    C2D_DrawRectSolid(0.0f, 0.0f, 0.85f, largura, 240.0f,
                      C2D_Color32(0, 0, 0, 170));
    uiPainelZ = 0.90f; uiTextoZ = 0.95f;
    painel(x, 30.0f, w, 180.0f, COL_PANEL, COL_CYAN);
    desenharTextoCentro("Ajuda", largura / 2.0f, 40.0f, 0.66f, COL_YELLOW);
    for (i = 0; i < 8; i++)
        desenharTextoFitEsq(LINHAS[i], x + 18.0f, 72.0f + (float)i * 16.0f,
                            w - 36.0f, 0.5f, COL_WHITE);
    uiPainelZ = 0.2f; uiTextoZ = 0.75f;
}
static void desenharFundo(C2D_Image img, float largura) {
    if (bgOk != 0) C2D_DrawImageAt(img, 0.0f, 0.0f, 0.0f, NULL, 1.0f, 1.0f);
    else C2D_DrawRectSolid(0.0f, 0.0f, 0.0f, largura, 240.0f, COL_BG);
    C2D_DrawRectSolid(0.0f, 0.0f, 0.05f, largura, 240.0f, COL_OVERLAY);
}
static void drawUI(void) {
    if (screen == SCR_GRADE) {
        carregarPaginaGrade();
        garantirSpriteGrande();
    } else if (screen == SCR_PAGINA) {
        garantirSpriteGrande();
    }
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TargetClear(topTarget, COL_BG);
    C2D_SceneBegin(topTarget);
    desenharFundo(imgTop, 400.0f);
    switch (screen) {
    case SCR_MENU: desenharMenuTopo(); break;
    case SCR_JOGOS: desenharJogosTopo(); break;
    case SCR_SAVES: desenharSavesTopo(); break;
    case SCR_GRADE: desenharGradeTopo(); break;
    case SCR_PAGINA: desenharPaginaTopo(); break;
    case SCR_DEST: desenharDestTopo(); break;
    case SCR_SLOT: desenharSlotTopo(); break;
    case SCR_AJUDA: desenharAjudaTopo(); break;
    }
    if (ajudaSelect) desenharAjudaOverlay(0);
    C2D_TargetClear(botTarget, COL_BG);
    C2D_SceneBegin(botTarget);
    desenharFundo(imgBot, 320.0f);
    switch (screen) {
    case SCR_GRADE: desenharGradeBaixo(); break;
    case SCR_PAGINA: desenharPaginaBaixo(); break;
    case SCR_MENU:
        desenharBaixoGenerico("Cima/Baixo: escolher", "A: abrir   B: sair");
        break;
    case SCR_JOGOS:
        desenharBaixoGenerico("Cima/Baixo: escolher o jogo",
                              "A: ver Pokemon   B: voltar");
        break;
    case SCR_SAVES:
        desenharBaixoGenerico("Cima/Baixo: escolher o save",
                              "A: abrir   X: atualizar   B: voltar");
        break;
    case SCR_DEST:
        desenharBaixoGenerico("Cima/Baixo: escolher o destino",
                              "A: confirmar   B: voltar");
        break;
    case SCR_SLOT:
        desenharBaixoGenerico("Cima/Baixo: escolher o slot",
                              "A: CLONAR (2x)   B: voltar");
        break;
    case SCR_AJUDA:
        desenharBaixoGenerico("Cima/Baixo: rolar o texto", "B: voltar");
        break;
    }
    if (ajudaSelect) desenharAjudaOverlay(1);
    C3D_FrameEnd(0);
}

/* ---------- Acoes ---------- */
static void entrarGrade(void) {
    rebuildDexList(dexAtual());
    cancelConfirm();
    screen = SCR_GRADE;
}
static void selecionarPos(int pos) {
    if (dexCount <= 0) return;
    if (pos < 0) pos = 0;
    if (pos >= dexCount) pos = dexCount - 1;
    dexSel = pos;
    cancelConfirm();
}
static void rolarGrade(int dir) {
    int pagina = paginaAtual() + dir;
    if (pagina < 0) pagina = 0;
    if (pagina >= totalPaginas()) pagina = totalPaginas() - 1;
    selecionarPos(pagina * GRID_PER_PAGE + (dexSel % GRID_PER_PAGE));
}
static void trocarForma(int dir) {
    int n = formasDaEspecie(dexAtual());
    if (n == 0) {
        setMsg("Sem formas para este Pokemon.", COL_GRAY);
        return;
    }
    formaIdx = (formaIdx + dir) % (n + 1);
    if (formaIdx < 0) formaIdx += n + 1;
    cancelConfirm();
    refreshPagina();
    if (formaIncompativel())
        setMsg("Essa forma nao existe neste jogo. Nada sera escrito.",
               COL_YELLOW);
}
/* A na pagina: fluxo de clone com confirmacao dupla. Toque no
 * botao Clonar chama esta mesma funcao (nunca clona direto). */
static void acaoClonarPagina(void) {
    if (!buildsOk) {
        setMsg("Sem variacoes p/ este Pokemon nesta base.", COL_YELLOW);
        cancelConfirm();
        return;
    }
    if (!compativel) {
        setMsg("Nao existe neste jogo. Nada sera clonado.", COL_YELLOW);
        cancelConfirm();
        return;
    }
    if (formaIncompativel()) {
        setMsg("Essa forma nao existe neste jogo. Nada sera escrito.",
               COL_YELLOW);
        cancelConfirm();
        return;
    }
    if (curBuf == NULL) {
        pendentePagina = 1;
        cancelConfirm();
        scanSaves();
        screen = SCR_SAVES;
        setMsg("Escolha o save p/ clonar este Pokemon.", COL_CYAN);
        return;
    }
    if (curJogo < 0) {
        setMsg("Jogo do save nao reconhecido. Clone bloqueado.", COL_RED);
        cancelConfirm();
        return;
    }
    if (gateReason[varSel] != CLONE_OK) {
        char buf[160];
        snprintf(buf, sizeof(buf), "Nao clona: %s",
                 pksmcore_reason_text(gateReason[varSel]));
        setMsg(buf, COL_YELLOW);
        cancelConfirm();
        return;
    }
    if (!needConfirm) {
        needConfirm = 1;
        setMsg("A de novo p/ CLONAR este Pokemon!", COL_YELLOW);
    } else {
        cancelConfirm();
        destSel = 0;
        screen = SCR_DEST;
    }
}
static void abrirSaveSelecionado(void) {
    int r;
    cancelConfirm();
    if (saveCount == 0) {
        setMsg("Sem save pra abrir. Faca backup no Checkpoint.", COL_RED);
        return;
    }
    r = loadSave(saveSel);
    if (r != 0) {
        if (r == -5) setMsg("Save nao reconhecido pelo PKSM-Core.", COL_RED);
        else if (r == -6) setMsg("Geracao nao suportada por este app.", COL_RED);
        else if (r == -7) setMsg("Checksums invalidos! Restaure no Checkpoint.", COL_RED);
        else setMsg("Falha ao abrir o save.", COL_RED);
        return;
    }
    /* Contexto troca p/ o jogo do save; grade/pagina revalidam. */
    if (curJogo >= 0) {
        contextoJogo = curJogo;
        aplicarFiltroDoJogo(curJogo);
    }
    {
        char buf[160];
        snprintf(buf, sizeof(buf), "Save carregado: %s.", curGame);
        setMsg(buf, COL_GREEN);
    }
    if (pendentePagina) {
        pendentePagina = 0;
        refreshPagina(); /* revalida especie/variacao no novo jogo */
        screen = SCR_PAGINA;
        if (!compativel)
            setMsg("Este Pokemon nao existe no jogo do save.", COL_YELLOW);
        else if (formaIncompativel())
            setMsg("Essa forma nao existe no jogo do save.", COL_YELLOW);
    } else {
        entrarGrade();
    }
}
static int dentro(float px, float py, float x, float y, float w, float h) {
    return px >= x && px < x + w && py >= y && py < y + h;
}
/* Toque na barrinha: rola a grade junto do dedo. */
static int tocarBarra(float px, float py) {
    int paginas = totalPaginas();
    float frac;
    if (screen != SCR_GRADE || paginas <= 1) return 0;
    if (!dentro(px, py, BARRA_X - 4.0f, GRADE_Y0, BARRA_W + 8.0f, BARRA_H))
        return 0;
    frac = (py - GRADE_Y0) / BARRA_H;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    selecionarPos((int)(frac * (float)dexCount));
    return 1;
}
static int tratarToque(float px, float py) {
    int i;
    if (screen == SCR_GRADE) {
        if (tocarBarra(px, py)) return 1;
        for (i = 0; i < GRID_PER_PAGE; i++) {
            float x, y;
            int pos = paginaAtual() * GRID_PER_PAGE + i;
            if (pos >= dexCount) break;
            retCelula(i, &x, &y);
            if (dentro(px, py, x, y, GRADE_CELL_W, GRADE_CELL_H)) {
                if (pos == dexSel) abrirPagina(); /* 2o toque abre */
                else selecionarPos(pos);           /* 1o so seleciona */
                return 1;
            }
        }
        for (i = 0; i < 4; i++) {
            float x, y, w, h;
            retBotaoGrade(i, &x, &y, &w, &h);
            if (!dentro(px, py, x, y, w, h)) continue;
            cancelConfirm();
            if (i == 0) { jogoSel = contextoJogo; screen = SCR_JOGOS; }
            else if (i == 1) { pendentePagina = 0; scanSaves(); screen = SCR_SAVES; }
            else if (i == 2) {
                int dex = dexAtual();
                genFilter = (genFilter + 1) % 10;
                rebuildDexList(dex);
                setMsg(genFilter == 0 ? "Filtro: todas as geracoes."
                                      : "Filtro de geracao atualizado.",
                       COL_CYAN);
            } else { ajudaScroll = 0; screen = SCR_AJUDA; }
            return 1;
        }
        return 0;
    }
    if (screen == SCR_PAGINA) {
        int v;
        for (v = 0; v < BUILDS_POR_ESPECIE; v++) {
            float x, y, w, h;
            retCard(v, &x, &y, &w, &h);
            if (dentro(px, py, x, y, w, h)) {
                varSel = v; /* toque no card so seleciona */
                cancelConfirm();
                return 1;
            }
        }
        if (dentro(px, py, 6.0f, 192.0f, 100.0f, 26.0f)) {
            cancelConfirm();
            screen = SCR_GRADE;
            return 1;
        }
        if (dentro(px, py, 110.0f, 192.0f, 204.0f, 26.0f)) {
            acaoClonarPagina(); /* mesmo fluxo do A (confirmacao dupla) */
            return 1;
        }
        return 0;
    }
    return 0;
}

int main(int argc, char **argv) {
    int personalMask, sair = 0;
    u32 lastHeld = 0, circleDir = 0;
    int holdFrames = 0, circleFrames = 0;
    (void)argc; (void)argv;
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    topTarget = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    botTarget = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    textBuf = C2D_TextBufNew(4096);
    sheet = C2D_SpriteSheetLoadFromMem(sprites_t3x, sprites_t3x_size);
    if (sheet != NULL) {
        size_t nImagens = C2D_SpriteSheetCount(sheet);
        if (nImagens >= 2) {
            imgTop = C2D_SpriteSheetGetImage(sheet, 0);
            imgBot = C2D_SpriteSheetGetImage(sheet, 1);
            bgOk = 1;
        }
        if (nImagens >= 3) {
            imgLogoTeam = C2D_SpriteSheetGetImage(sheet, 2);
            logoOk = 1;
        }
    }
    /* Logo da equipe antes da UI/BGM; HOME aqui = sair limpo
     * (sair=1 pula romfs/BGM/UI e cai na limpeza do fim, que ja
     * tolera nada iniciado: bgm_exit sem init nao faz nada,
     * builds_db_fechar/freeCurSave/sprite_liberar idem). */
    sair = splashLogoTeam();
    if (!sair) {
    romfsOk = (romfsInit() == 0);
    if (romfsOk) bgm_init(); /* loop; falha = silencio */
    msgColor = COL_GREEN;
    personalMask = pksmcore_personal_ok();
    scanSaves();
    rebuildDexList(197); /* comeca no Umbreon */
    if (!romfsOk)
        setMsg("AVISO: romfs nao montado! Clone vai falhar.", COL_RED);
    else if (!builds_db_abrir(NULL))
        setMsg("AVISO: base 3+3 nao achada no romfs!", COL_RED);
    else if (personalMask == 0)
        setMsg("AVISO: tabelas Personal nao achadas!", COL_RED);
    else
        setMsg("Pronto. Veja os Pokemon ou escolha um save.", COL_GREEN);
    drawUI();
    } /* fim do if (!sair) da splash */

    while (aptMainLoop() && !sair) {
        u32 kDown, kHeld, navHeld, dirCircle = 0;
        circlePosition cp;
        int acted = 0;
        hidScanInput();
        kDown = hidKeysDown();
        kHeld = hidKeysHeld();
        /* Repeticao ao segurar o D-pad (navegar a grade). */
        navHeld = kHeld & (KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT);
        if (navHeld != 0 && navHeld == lastHeld) {
            holdFrames++;
            if (holdFrames >= 18 && (holdFrames % 5) == 0) kDown |= navHeld;
        } else holdFrames = 0;
        lastHeld = navHeld;
        /* Circle Pad: limiar + repeticao (eixo dominante). */
        hidCircleRead(&cp);
        if (cp.dx > 45 || cp.dx < -45 || cp.dy > 45 || cp.dy < -45) {
            int adx = cp.dx < 0 ? -cp.dx : cp.dx;
            int ady = cp.dy < 0 ? -cp.dy : cp.dy;
            if (adx >= ady) dirCircle = cp.dx > 0 ? KEY_DRIGHT : KEY_DLEFT;
            else dirCircle = cp.dy > 0 ? KEY_DUP : KEY_DDOWN;
        }
        if (dirCircle != 0 && dirCircle == circleDir) {
            circleFrames++;
            if (circleFrames >= 18 && (circleFrames % 6) == 0)
                kDown |= dirCircle;
        } else {
            circleFrames = 0;
            if (dirCircle != 0) kDown |= dirCircle;
        }
        circleDir = dirCircle;
        /* SELECT segurado: ajuda modal enquanto segurar. */
        {
            int agora = (kHeld & KEY_SELECT) != 0;
            if (agora != ajudaSelect) { ajudaSelect = agora; acted = 1; }
        }
        if (ajudaSelect) {
            if (acted) drawUI();
            gspWaitForVBlank();
            svcSleepThread(2 * 1000 * 1000LL); /* cede CPU p/ NDSP/BGM: sem desenhar, o vblank retorna na hora e o laco (prioridade 16) sufocava a musica */
            continue;
        }
        if ((kDown & KEY_TOUCH) != 0) {
            touchPosition tp;
            hidTouchRead(&tp);
            if (tratarToque((float)tp.px, (float)tp.py)) acted = 1;
        }
        if (screen == SCR_GRADE && (kHeld & KEY_TOUCH) != 0 &&
            (kDown & KEY_TOUCH) == 0) {
            touchPosition tp;
            hidTouchRead(&tp);
            if (tocarBarra((float)tp.px, (float)tp.py)) acted = 1;
        }
        if ((kDown & KEY_START) != 0 && screen != SCR_MENU) {
            cancelConfirm();
            pendentePagina = 0;
            screen = SCR_MENU;
            acted = 1;
        }
        if ((kDown & KEY_Y) != 0 && curBuf != NULL && curPath[0]) {
            if (restoreCurBackup()) {
                setMsg("Backup .bak restaurado!", COL_GREEN);
                if (screen == SCR_PAGINA) refreshPagina();
            } else setMsg("Sem backup .bak pra restaurar.", COL_RED);
            cancelConfirm();
            acted = 1;
        }

        /* Navegacao vertical/horizontal por tela. */
        if ((kDown & KEY_DUP) != 0) {
            switch (screen) {
            case SCR_MENU: menuSel = (menuSel + 2) % 3; break;
            case SCR_JOGOS:
                jogoSel = (jogoSel + BUILDS_JOGOS - 1) % BUILDS_JOGOS; break;
            case SCR_SAVES:
                if (saveCount > 0) {
                    saveSel = (saveSel + saveCount - 1) % saveCount;
                    if (saveSel < saveScroll) saveScroll = saveSel;
                }
                break;
            case SCR_GRADE: selecionarPos(dexSel - GRID_COLS); break;
            case SCR_PAGINA: varSel = (varSel + 3) % 6; break;
            case SCR_DEST: destSel = (destSel + 1) % 2; break;
            case SCR_SLOT: slotSel = (slotSel + 5) % 6; break;
            case SCR_AJUDA: if (ajudaScroll > 0) ajudaScroll--; break;
            }
            cancelConfirm(); acted = 1;
        }
        if ((kDown & KEY_DDOWN) != 0) {
            switch (screen) {
            case SCR_MENU: menuSel = (menuSel + 1) % 3; break;
            case SCR_JOGOS: jogoSel = (jogoSel + 1) % BUILDS_JOGOS; break;
            case SCR_SAVES:
                if (saveCount > 0) {
                    saveSel = (saveSel + 1) % saveCount;
                    if (saveSel >= saveScroll + 5) saveScroll = saveSel - 4;
                }
                break;
            case SCR_GRADE: selecionarPos(dexSel + GRID_COLS); break;
            case SCR_PAGINA: varSel = (varSel + 3) % 6; break;
            case SCR_DEST: destSel = (destSel + 1) % 2; break;
            case SCR_SLOT: slotSel = (slotSel + 1) % 6; break;
            case SCR_AJUDA:
                if (ajudaScroll < AJUDA_TOTAL - 11) ajudaScroll++;
                break;
            }
            cancelConfirm(); acted = 1;
        }
        if ((kDown & KEY_DLEFT) != 0) {
            if (screen == SCR_GRADE) { selecionarPos(dexSel - 1); acted = 1; }
            else if (screen == SCR_PAGINA) {
                varSel = (varSel + 5) % 6; cancelConfirm(); acted = 1;
            }
        }
        if ((kDown & KEY_DRIGHT) != 0) {
            if (screen == SCR_GRADE) { selecionarPos(dexSel + 1); acted = 1; }
            else if (screen == SCR_PAGINA) {
                varSel = (varSel + 1) % 6; cancelConfirm(); acted = 1;
            }
        }
        if ((kDown & KEY_L) != 0) {
            if (screen == SCR_GRADE) { rolarGrade(-1); acted = 1; }
            else if (screen == SCR_PAGINA) {
                varSel = (varSel + 5) % 6; cancelConfirm(); acted = 1;
            }
        }
        if ((kDown & KEY_R) != 0) {
            if (screen == SCR_GRADE) { rolarGrade(1); acted = 1; }
            else if (screen == SCR_PAGINA) {
                varSel = (varSel + 1) % 6; cancelConfirm(); acted = 1;
            }
        }
        if ((kDown & KEY_X) != 0) {
            if (screen == SCR_SAVES) {
                scanSaves();
                setMsg("Lista de saves atualizada.", COL_CYAN);
                cancelConfirm(); acted = 1;
            } else if (screen == SCR_PAGINA || screen == SCR_GRADE) {
                if (screen == SCR_GRADE) abrirPagina();
                trocarForma(1);
                acted = 1;
            }
        }
        if ((kDown & KEY_A) != 0) {
            if (exitArmed && screen == SCR_MENU) {
                exitArmed = 0;
                setMsg("Continuando no app.", COL_GREEN);
            } else switch (screen) {
            case SCR_MENU:
                cancelConfirm();
                if (menuSel == 0) { jogoSel = contextoJogo; screen = SCR_JOGOS; }
                else if (menuSel == 1) {
                    pendentePagina = 0; scanSaves(); screen = SCR_SAVES;
                } else { ajudaScroll = 0; screen = SCR_AJUDA; }
                break;
            case SCR_JOGOS:
                cancelConfirm();
                contextoJogo = jogoSel;
                aplicarFiltroDoJogo(contextoJogo);
                if (curBuf != NULL && curJogo != contextoJogo) {
                    /* Ver outro jogo = consulta: solta o save p/ nao
                     * clonar no contexto errado. */
                    freeCurSave();
                    setMsg("Consulta sem save (save solto).", COL_CYAN);
                }
                entrarGrade();
                break;
            case SCR_SAVES:
                abrirSaveSelecionado();
                break;
            case SCR_GRADE:
                abrirPagina();
                break;
            case SCR_PAGINA:
                acaoClonarPagina();
                break;
            case SCR_DEST:
                cancelConfirm();
                if (destSel == 0) { slotSel = 0; screen = SCR_SLOT; }
                else {
                    setMsg("Clonando p/ a caixa, aguarde...", COL_YELLOW);
                    drawUI();
                    doClone(varSel, 1, 0);
                    screen = SCR_PAGINA;
                }
                break;
            case SCR_SLOT:
                if (!needConfirm) {
                    needConfirm = 1;
                    if (!curParty[slotSel].empty)
                        setMsg("Slot OCUPADO! A de novo p/ SUBSTITUIR!", COL_YELLOW);
                    else
                        setMsg("A de novo p/ clonar neste slot!", COL_YELLOW);
                } else {
                    cancelConfirm();
                    setMsg("Clonando p/ o time, aguarde...", COL_YELLOW);
                    drawUI();
                    doClone(varSel, 0, slotSel);
                    screen = SCR_PAGINA;
                }
                break;
            case SCR_AJUDA:
                cancelConfirm();
                screen = SCR_MENU;
                break;
            }
            acted = 1;
        }
        if ((kDown & KEY_B) != 0) {
            if (screen == SCR_MENU) {
                if (exitArmed) sair = 1;
                else {
                    exitArmed = 1;
                    setMsg("Aperte B de novo pra sair", COL_RED);
                }
            } else {
                cancelConfirm();
                switch (screen) {
                case SCR_JOGOS: screen = SCR_MENU; break;
                case SCR_SAVES:
                    pendentePagina = 0;
                    screen = curBuf != NULL ? SCR_GRADE : SCR_MENU;
                    break;
                case SCR_GRADE: screen = SCR_MENU; break;
                case SCR_PAGINA: screen = SCR_GRADE; break;
                case SCR_DEST: screen = SCR_PAGINA; break;
                case SCR_SLOT: screen = SCR_DEST; break;
                case SCR_AJUDA: screen = SCR_MENU; break;
                default: break;
                }
            }
            acted = 1;
        }
        if (acted) drawUI();
        gspWaitForVBlank();
        svcSleepThread(2 * 1000 * 1000LL); /* cede CPU p/ NDSP/BGM: sem desenhar, o vblank retorna na hora e o laco (prioridade 16) sufocava a musica */
    }

    /* Saida sem crash (2026-12-22, mesmo defeito do Editor):
     * sincronizar a GPU antes de apagar textura/target. */
    C3D_FrameSync();
    builds_db_fechar();
    freeCurSave();
    {
        int i;
        for (i = 0; i < GRID_PER_PAGE; i++) sprite_liberar(&gradeSprites[i]);
        sprite_liberar(&spriteGrande);
    }
    if (sheet != NULL) { C2D_SpriteSheetFree(sheet); sheet = NULL; }
    if (textBuf != NULL) { C2D_TextBufDelete(textBuf); textBuf = NULL; }
    /* Ordem igual a Pokedex/Comparador/Editor: desliga o NDSP e
     * desmonta o romfs ANTES de finalizar citro2d/citro3d/gfx
     * (mesma familia do crash ao sair do Editor, 2026-12-15). */
    bgm_exit();
    if (romfsOk) romfsExit();
    C2D_Fini();
    if (topTarget != NULL) { C3D_RenderTargetDelete(topTarget); topTarget = NULL; }
    if (botTarget != NULL) { C3D_RenderTargetDelete(botTarget); botTarget = NULL; }
    C3D_Fini();
    gfxExit();
    return 0;
}
