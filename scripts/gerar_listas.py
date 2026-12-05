#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
gerar_listas.py — Pokémon Cloner (homebrew so de clonagem, base PKSM)
Gera a lista CLONE (10 variacoes por especie) + a lista HISTORIA +
as tabelas C do app + os scripts PKSM (.c, picoC).

O que este script faz
---------------------
1. Le os dados de referencia do pacote (copiados do pacote do fork PKSM):
   - data/especies.csv ......... 1025 especies (#1-1025) com tipos, habilidades e base stats
   - data/natures.csv .......... as 25 natures (a ordem das linhas E o ID 0-24)
   - data/habilidades.csv ...... 314 habilidades (a ordem das linhas E o ID numerico)
   - data/itens.csv ............ 238 itens com marcacao injetavel/vitrine
   - data/formas.csv ........... 290 formas (Mega, regionais, etc.)
   - referencia/moves.csv ...... golpes 1-621 (indice = ID do golpe nos jogos Gen 6/7)
   - referencia/habilidades_ids.csv ... habilidade -> ID (ordem de habilidades.csv)
   - referencia/itens_ids.csv .. item seguravel -> ID (ITEM_TABLE do editor V1)
2. Le a base CURADA: listas.c do editor V1 corrigido (30 builds competitivos
   + 30 de historia). Esses builds sao usados EXATAMENTE como estao — o
   gerador nao os altera, so os valida (e avisa de divergencias conhecidas)
   e zera a forma deles (ver abaixo).
3. Gera 10 builds por MODELO para todas as especies da lista CLONE
   (ate #1025), um por papel (variacao 1-10: Atacante Fisico, Atacante
   Especial, Defensor, Suporte, Setup, Scarf, Trick Room, Clima, Misto,
   Duplas), marcados como "gerado" (nunca como "curado"). Os 30 curados
   ocupam o papel correspondente a eles (classificacao deterministica em
   classificar_curado, papeis 1-5); os papeis 6-10 sao 100% gerados em
   todas as especies. A lista HISTORIA continua com 1 build por especie,
   com o modelo antigo (sem variacoes).
4. FORMA: na lista CLONE, a coluna `forma` e 0 em todas as 10250 linhas
   (especie base). Os 2 builds curados de forma (Rotom-Wash = 2,
   Landorus-Therian = 1) tem a forma zerada aqui — a forma e aplicada
   pelo app no momento da selecao, a partir de data/formas_clone.csv
   (que descreve como os 10 builds de cada forma derivam dos builds da
   especie base). O nome de exibicao ("Rotom-Wash", "Landorus-Therian")
   e a descricao do build curado sao mantidos.
5. Escreve data/lista_clone.csv (10250 linhas = 1025 especies x 10
   variacoes), data/lista_historia.csv (1025 linhas),
   data/formas_clone.csv (290 formas), as tabelas C em source/
   (clone_data.h + clone_data.c + clone_data_gen1.c ... clone_data_gen9.c)
   e os scripts PKSM em scripts/gen6/ e scripts/gen7/ — um script por
   (geracao, variacao) na lista clone (20 arquivos) + 1 por geracao na
   historia (2).

Uso:
    python3 scripts/gerar_listas.py [--listas-c CAMINHO]
O caminho padrao de listas.c e ../pokemon-save-editor-corrigido/source/listas.c
(relativo a raiz deste pacote). O script falha com erro claro se algum dado
de referencia estiver inconsistente (nome de golpe/habilidade/item desconhecido,
EV total > 510, IV > 31, duas variacoes iguais na mesma especie, etc.) —
nada e inventado em silencio.

Autor: DarknessMetal7 — Licenca: GPL-3.0 (mesma do PKSM).
"""

import csv
import re
import sys
from pathlib import Path

PKG = Path(__file__).resolve().parent.parent
DATA = PKG / "data"
REF = PKG / "referencia"
SCRIPTS_DIR = PKG / "scripts"
SOURCE = PKG / "source"
DEFAULT_LISTAS_C = PKG.parent / "pokemon-save-editor-corrigido" / "source" / "listas.c"

# ---------------------------------------------------------------------------
# Tabelas do modelo (nomes resolvidos para IDs via referencia/*.csv; o
# gerador ABORTA se algum nome nao existir — nunca inventa um ID).
# Golpes: so IDs 1-621 (existem em XY/ORAS e SM/USUM). Nada de Gen 7+ aqui.
# ---------------------------------------------------------------------------

# Golpes fisicos por tipo (ordem = preferencia do modelo).
PHYS_POR_TIPO = {
    "normal": ["Return", "Body Slam", "Facade"],
    "fire": ["Flare Blitz", "Fire Punch", "Blaze Kick"],
    "water": ["Waterfall", "Aqua Tail"],
    "electric": ["Wild Charge", "Thunder Punch", "Spark"],
    "grass": ["Leaf Blade", "Wood Hammer", "Power Whip", "Seed Bomb"],
    "ice": ["Ice Punch", "Icicle Crash", "Ice Shard"],
    "fighting": ["Close Combat", "Brick Break", "Drain Punch", "Mach Punch"],
    "poison": ["Poison Jab", "Gunk Shot", "Cross Poison"],
    "ground": ["Earthquake", "Drill Run", "Bulldoze"],
    "flying": ["Brave Bird", "Drill Peck", "Acrobatics", "Aerial Ace"],
    "psychic": ["Zen Headbutt", "Psycho Cut"],
    "bug": ["X-Scissor", "Megahorn", "U-turn"],
    "rock": ["Stone Edge", "Rock Slide", "Rock Tomb"],
    "ghost": ["Shadow Claw", "Shadow Punch"],
    "dragon": ["Dragon Claw", "Outrage"],
    "dark": ["Crunch", "Knock Off", "Night Slash", "Sucker Punch"],
    "steel": ["Iron Head", "Meteor Mash", "Iron Tail"],
    "fairy": ["Play Rough"],
}

# Golpes especiais por tipo (ordem = preferencia do modelo).
SPEC_POR_TIPO = {
    "normal": ["Hyper Voice", "Tri Attack", "Swift"],
    "fire": ["Flamethrower", "Fire Blast", "Heat Wave"],
    "water": ["Surf", "Hydro Pump", "Scald", "Water Pulse"],
    "electric": ["Thunderbolt", "Thunder", "Volt Switch", "Discharge"],
    "grass": ["Energy Ball", "Giga Drain", "Solar Beam", "Leaf Storm"],
    "ice": ["Ice Beam", "Blizzard", "Freeze-Dry"],
    "fighting": ["Focus Blast", "Aura Sphere", "Vacuum Wave"],
    "poison": ["Sludge Bomb", "Sludge Wave", "Venoshock"],
    "ground": ["Earth Power"],
    "flying": ["Air Slash", "Hurricane"],
    "psychic": ["Psychic", "Psyshock", "Extrasensory"],
    "bug": ["Bug Buzz", "Signal Beam"],
    "rock": ["Power Gem", "Ancient Power"],
    "ghost": ["Shadow Ball", "Hex"],
    "dragon": ["Dragon Pulse", "Draco Meteor"],
    "dark": ["Dark Pulse", "Snarl"],
    "steel": ["Flash Cannon"],
    "fairy": ["Moonblast", "Dazzling Gleam", "Draining Kiss"],
}

# Golpes de cobertura (nome, tipo) — o modelo pega o primeiro cujo tipo nao
# seja nenhum dos tipos do Pokemon e que ainda nao esteja no build.
COBERTURA_FIS = [
    ("Earthquake", "ground"), ("Stone Edge", "rock"), ("Ice Punch", "ice"),
    ("Knock Off", "dark"), ("Close Combat", "fighting"),
    ("X-Scissor", "bug"), ("Iron Head", "steel"), ("Poison Jab", "poison"),
    ("Brick Break", "fighting"), ("Rock Slide", "rock"),
]
COBERTURA_ESP = [
    ("Focus Blast", "fighting"), ("Shadow Ball", "ghost"),
    ("Ice Beam", "ice"), ("Thunderbolt", "electric"),
    ("Energy Ball", "grass"), ("Earth Power", "ground"),
    ("Flash Cannon", "steel"), ("Dark Pulse", "dark"),
    ("Psychic", "psychic"), ("Surf", "water"),
]

# Golpes de setup / utilidade.
SETUP_FIS = "Swords Dance"
SETUP_FIS_DRAGAO = "Dragon Dance"
SETUP_ESP = "Nasty Plot"
SETUP_ESP_CALM = "Calm Mind"
UTIL_PROTECT = "Protect"
UTIL_TOXIC = "Toxic"

# Itens do modelo (nomes resolvidos via referencia/itens_ids.csv).
ITEM_LEFTOVERS = "Leftovers"
ITEM_LIFE_ORB = "Life Orb"
ITEM_CHOICE_BAND = "Choice Band"
ITEM_CHOICE_SCARF = "Choice Scarf"
ITEM_CHOICE_SPECS = "Choice Specs"
ITEM_SITRUS = "Sitrus Berry"

# Natures por papel (nomes; validadas contra data/natures.csv em tempo de
# execucao: o aumenta/diminui precisa bater com o papel).
NATURE_FIS_RAPIDO = "Jolly"      # +Spe -SpA
NATURE_FIS_LENTO = "Brave"       # +Atk -Spe
NATURE_FIS = "Adamant"           # +Atk -SpA
NATURE_ESP_RAPIDO = "Timid"      # +Spe -Atk
NATURE_ESP_LENTO = "Quiet"       # +SpA -Spe
NATURE_ESP = "Modest"            # +SpA -Atk
NATURE_WALL_FIS = "Impish"       # +Def -SpA
NATURE_WALL_FIS_ESP = "Bold"     # +Def -Atk
NATURE_WALL_ESP = "Careful"      # +SpD -SpA
NATURE_WALL_ESP_ESP = "Calm"     # +SpD -Atk
NATURE_NEUTRA = "Hardy"          # sem efeito

# Ordem dos stats em listas.c (IVs e EVs): HP, Atk, Def, Spe, SpA, SpD.
STAT_ORDEM = ["hp", "atk", "def", "spe", "spa", "spd"]

AVISOS = []  # lista de strings; impressa no resumo final.


def aviso(msg):
    AVISOS.append(msg)
    print("AVISO: " + msg)


def erro(msg):
    raise SystemExit("ERRO: " + msg)


# ---------------------------------------------------------------------------
# Leitura dos dados de referencia
# ---------------------------------------------------------------------------

def ler_csv_sem_comentarios(caminho):
    """Le um CSV ignorando linhas de comentario (# ...) e linhas vazias."""
    with open(caminho, newline="", encoding="utf-8") as f:
        return [r for r in csv.reader(f)
                if r and r[0].strip() and not r[0].lstrip().startswith("#")]


def carregar_referencias():
    ref = {}

    # Golpes: id -> nome e nome -> id.
    move_id_por_nome = {}
    move_nome_por_id = {}
    for r in ler_csv_sem_comentarios(REF / "moves.csv"):
        if r[0] == "id":
            continue
        move_id_por_nome[r[1]] = int(r[0])
        move_nome_por_id[int(r[0])] = r[1]
    ref["move_id"] = move_id_por_nome
    ref["move_nome"] = move_nome_por_id
    if len(move_id_por_nome) != 621:
        erro("referencia/moves.csv deveria ter 621 golpes, tem %d"
             % len(move_id_por_nome))

    # Habilidades: nome -> id (ordem de data/habilidades.csv = ID).
    hab_id_por_nome = {}
    for r in ler_csv_sem_comentarios(REF / "habilidades_ids.csv"):
        if r[0] == "id":
            continue
        hab_id_por_nome[r[1]] = int(r[0])
    ref["hab_id"] = hab_id_por_nome
    if len(hab_id_por_nome) != 314:
        erro("referencia/habilidades_ids.csv deveria ter 314 habilidades, tem %d"
             % len(hab_id_por_nome))

    # Itens: nome -> id.
    item_id_por_nome = {}
    item_nome_por_id = {}
    for r in ler_csv_sem_comentarios(REF / "itens_ids.csv"):
        if r[0] == "id":
            continue
        item_id_por_nome[r[1]] = int(r[0])
        item_nome_por_id[int(r[0])] = r[1]
    ref["item_id"] = item_id_por_nome
    ref["item_nome"] = item_nome_por_id

    # Especies: dex -> dict.
    especies = {}
    for r in ler_csv_sem_comentarios(DATA / "especies.csv"):
        dex = int(r[0])
        especies[dex] = {
            "dex": dex, "nome": r[1], "tipo1": r[2], "tipo2": r[3],
            "hab1": r[4], "hab2": r[5], "hab_oculta": r[6],
            "hp": int(r[7]), "atk": int(r[8]), "def": int(r[9]),
            "spa": int(r[10]), "spd": int(r[11]), "spe": int(r[12]),
        }
    if len(especies) != 1025 or min(especies) != 1 or max(especies) != 1025:
        erro("data/especies.csv deveria ter as especies #1-1025, tem %d "
             "(%d-%d)" % (len(especies), min(especies), max(especies)))
    ref["especies"] = especies

    # Natures: nome -> (id, aumenta, diminui). A ordem das linhas E o ID.
    natures = {}
    for i, r in enumerate(ler_csv_sem_comentarios(DATA / "natures.csv")):
        natures[r[0]] = {"id": i, "aumenta": r[1], "diminui": r[2]}
    if len(natures) != 25:
        erro("data/natures.csv deveria ter 25 natures, tem %d" % len(natures))
    ref["natures"] = natures

    # Itens (vitrine): nome -> injetavel_ou_vitrine.
    itens_vitrine = {}
    for r in ler_csv_sem_comentarios(DATA / "itens.csv"):
        itens_vitrine[r[0]] = r[3]
    ref["itens_vitrine"] = itens_vitrine

    # Formas: dex -> [nomes de formas] (so para validar os builds curados).
    formas = {}
    for r in ler_csv_sem_comentarios(DATA / "formas.csv"):
        formas.setdefault(int(r[0]), []).append(r[1])
    ref["formas"] = formas

    return ref


def resolver_golpe(ref, nome):
    if nome not in ref["move_id"]:
        erro("golpe desconhecido no modelo: %r (nao esta em referencia/moves.csv)"
             % nome)
    mid = ref["move_id"][nome]
    if mid < 1 or mid > 621:
        erro("golpe %r tem ID %d fora de 1-621" % (nome, mid))
    return mid


def resolver_habilidade(ref, nome):
    if nome not in ref["hab_id"]:
        erro("habilidade desconhecida: %r (nao esta em data/habilidades.csv)"
             % nome)
    return ref["hab_id"][nome]


def resolver_item(ref, nome):
    if nome not in ref["item_id"]:
        erro("item sem ID conhecido: %r (nao esta em referencia/itens_ids.csv)"
             % nome)
    return ref["item_id"][nome]


# ---------------------------------------------------------------------------
# Base curada (listas.c)
# ---------------------------------------------------------------------------

# {species,form,level,nature,ability,ability_slot,item,
#  {m1,m2,m3,m4},{iv...},{ev...},shiny,gender,"Nome","Descricao"}
RE_CURADO = re.compile(
    r"\{(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),"
    r"\{([^}]*)\},\{([^}]*)\},\{([^}]*)\},(\d+),(\d+),"
    r'"([^"]*)","([^"]*)"\}'
)


def parse_listas_c(caminho, ref):
    texto = Path(caminho).read_text(encoding="utf-8")
    comp_m = re.search(r"LISTA_COMPETITIVO\[\] = \{(.*?)\n\};",
                       texto, re.S)
    hist_m = re.search(r"LISTA_HISTORIA\[\] = \{(.*?)\n\};",
                       texto, re.S)
    if not comp_m or not hist_m:
        erro("nao achei LISTA_COMPETITIVO/LISTA_HISTORIA em %s" % caminho)
    listas = {}
    for nome, m in (("competitiva", comp_m), ("historia", hist_m)):
        builds = []
        for e in RE_CURADO.finditer(m.group(1)):
            (sp, form, lvl, nat, hab, slot, item, moves, ivs, evs,
             shiny, gender, nome_b, desc) = e.groups()
            builds.append({
                "dex": int(sp), "forma": int(form), "nivel": int(lvl),
                "nature_id": int(nat), "habilidade_id": int(hab),
                "habilidade_slot": int(slot), "item_id": int(item),
                "golpes_ids": [int(x) for x in moves.split(",")],
                "ivs": [int(x) for x in ivs.split(",")],
                "evs": [int(x) for x in evs.split(",")],
                "shiny": int(shiny), "genero": int(gender),
                "nome_exibicao": nome_b, "descricao": desc,
                "origem": "curado",
            })
        listas[nome] = builds
    return listas


def validar_curado(ref, builds, nome_lista):
    """Valida os builds curados contra os CSVs. Nao altera nada — so
    verifica e emite avisos para as divergencias conhecidas."""
    especies = ref["especies"]
    hab_nome = {v: k for k, v in ref["hab_id"].items()}
    vistos = set()
    for b in builds:
        dex = b["dex"]
        esp = especies.get(dex)
        if esp is None:
            erro("build curado (%s) com especie #%d inexistente" % (nome_lista, dex))
        if dex in vistos:
            erro("especie #%d duplicada na lista %s" % (dex, nome_lista))
        vistos.add(dex)
        # Nome: igual ao da especie, ou com sufixo de forma (Rotom-Wash).
        if not (b["nome_exibicao"] == esp["nome"]
                or b["nome_exibicao"].startswith(esp["nome"])):
            erro("nome do build curado #%d (%r) nao bate com especies.csv (%r)"
                 % (dex, b["nome_exibicao"], esp["nome"]))
        if not (0 <= b["nature_id"] <= 24):
            erro("nature invalida no build #%d: %d" % (dex, b["nature_id"]))
        if b["habilidade_id"] not in hab_nome:
            erro("habilidade ID %d desconhecida no build #%d"
                 % (b["habilidade_id"], dex))
        hab_nome_build = hab_nome[b["habilidade_id"]]
        habs_esp = [esp["hab1"], esp["hab2"], esp["hab_oculta"]]
        if hab_nome_build not in habs_esp:
            # Casos conhecidos (ver README.md):
            # - Gengar #94: Levitate era a habilidade na Gen 6; na Gen 7
            #   virou Cursed Body. O build curado usa Levitate (Gen 6).
            # - Landorus #645 forma Therian: Intimidate e a habilidade da
            #   forma Therian; especies.csv so lista as da forma Incarnate.
            aviso("build curado #%d %s: habilidade %s (ID %d) nao esta nas "
                  "habilidades da especie em especies.csv %s — build mantido "
                  "como esta (ver README, limitacoes)."
                  % (dex, esp["nome"], hab_nome_build, b["habilidade_id"],
                     habs_esp))
        if b["forma"] > 0 and dex not in ref["formas"]:
            aviso("build curado #%d %s: forma %d mas especies.csv/formas.csv "
                  "nao lista formas para ele." % (dex, esp["nome"], b["forma"]))
        if b["item_id"] not in ref["item_nome"]:
            erro("item ID %d desconhecido no build #%d"
                 % (b["item_id"], dex))
        item_nome = ref["item_nome"][b["item_id"]]
        status = ref["itens_vitrine"].get(item_nome)
        if status != "injetavel":
            aviso("build curado #%d %s: item %s marcado como %r em "
                  "data/itens.csv." % (dex, esp["nome"], item_nome, status))
        if len(b["golpes_ids"]) != 4:
            erro("build #%d nao tem 4 golpes" % dex)
        for mv in b["golpes_ids"]:
            if mv < 1 or mv > 621 or mv not in ref["move_nome"]:
                erro("golpe ID %d invalido no build #%d" % (mv, dex))
        if len(b["ivs"]) != 6 or any(v < 0 or v > 31 for v in b["ivs"]):
            erro("IVs invalidos no build #%d: %s" % (dex, b["ivs"]))
        if len(b["evs"]) != 6 or any(v < 0 or v > 252 for v in b["evs"]):
            erro("EVs invalidos no build #%d: %s" % (dex, b["evs"]))
        if sum(b["evs"]) > 510:
            erro("EVs somam %d (>510) no build #%d" % (sum(b["evs"]), dex))
        if b["nivel"] != 100:
            aviso("build curado #%d %s: nivel %d (o padrao das listas e 100)."
                  % (dex, esp["nome"], b["nivel"]))
        if b["genero"] == 2 and esp["nome"] in ("Ferrothorn",):
            aviso("build curado #%d Ferrothorn: genero=2 (sem genero), mas "
                  "Ferrothorn tem genero 50%%/50%% — dado mantido como esta "
                  "em listas.c; corrigir para 0 na revisao (ver README)."
                  % dex)
    return vistos


# ---------------------------------------------------------------------------
# Modelo de geracao (builds "gerado")
# ---------------------------------------------------------------------------

def papel_do_pokemon(esp):
    """Classifica o papel do Pokemon pelos base stats.
    Retorna (papel, fisico_bool, rapido_bool, lento_bool) onde papel e um de
    'sweeper', 'wall', 'equilibrado'."""
    atk, spa = esp["atk"], esp["spa"]
    defsoma = esp["def"] + esp["spd"]
    off = max(atk, spa)
    fisico = atk >= spa
    rapido = esp["spe"] >= 90
    lento = esp["spe"] <= 60
    if off >= 90 and defsoma < 190:
        papel = "sweeper"
    elif defsoma >= 180 and off < 110:
        papel = "wall"
    else:
        papel = "equilibrado"
    return papel, fisico, rapido, lento


def escolher_nature(ref, esp, papel, fisico, rapido, lento):
    if papel == "wall":
        if esp["def"] >= esp["spd"]:
            nome = NATURE_WALL_FIS if fisico else NATURE_WALL_FIS_ESP
        else:
            nome = NATURE_WALL_ESP if fisico else NATURE_WALL_ESP_ESP
    elif fisico:
        nome = (NATURE_FIS_RAPIDO if rapido else
                NATURE_FIS_LENTO if lento else NATURE_FIS)
    else:
        nome = (NATURE_ESP_RAPIDO if rapido else
                NATURE_ESP_LENTO if lento else NATURE_ESP)
    if esp["atk"] == esp["spa"] and papel == "equilibrado":
        nome = NATURE_NEUTRA
    nat = ref["natures"][nome]
    # Validacao: o aumenta/diminui da nature precisa bater com o papel.
    if papel == "sweeper" and rapido and nat["aumenta"] != "spe":
        erro("nature %s nao aumenta Spe (papel sweeper rapido)" % nome)
    if papel == "sweeper" and lento and nat["aumenta"] not in ("atk", "spa"):
        erro("nature %s nao aumenta o ataque (papel sweeper lento)" % nome)
    if papel == "wall" and nat["aumenta"] not in ("def", "spd"):
        erro("nature %s nao aumenta defesa (papel wall)" % nome)
    return nome, nat["id"]


def escolher_golpes(ref, esp, papel, fisico, lista):
    """Escolhe 4 golpes (nomes). Regra do modelo:
    - 2 STAB (um por tipo; se tipo unico, 2 do mesmo tipo quando houver);
    - 1 cobertura de tipo diferente;
    - 4o golpe: setup (sweeper competitivo), 2a cobertura (sweeper rapido
      competitivo, que usa Choice item) ou Protect (wall / historia)."""
    tabela = PHYS_POR_TIPO if fisico else SPEC_POR_TIPO
    cobertura = COBERTURA_FIS if fisico else COBERTURA_ESP
    tipos = [esp["tipo1"]] + ([esp["tipo2"]] if esp["tipo2"] else [])
    golpes = []

    def pegar_da_tabela(tipo, ja_usados):
        for nome in tabela.get(tipo, []):
            if nome not in ja_usados:
                return nome
        return None

    def pegar_cobertura(ja_usados, tipos_usados):
        for nome, tipo in cobertura:
            if nome not in ja_usados and tipo not in tipos_usados:
                return nome, tipo
        return None, None

    stab1 = pegar_da_tabela(tipos[0], golpes)
    if stab1:
        golpes.append(stab1)
    if len(tipos) > 1:
        stab2 = pegar_da_tabela(tipos[1], golpes)
        if stab2:
            golpes.append(stab2)
    else:
        stab2 = pegar_da_tabela(tipos[0], golpes)
        if stab2:
            golpes.append(stab2)
    tipos_usados = set(tipos)
    cob, ctipo = pegar_cobertura(golpes, tipos_usados)
    if cob:
        golpes.append(cob)
        tipos_usados.add(ctipo)
    # Quarto golpe.
    rapido = esp["spe"] >= 90
    if lista == "competitiva" and papel == "sweeper" and rapido:
        cob2, _ = pegar_cobertura(golpes, tipos_usados)
        golpes.append(cob2 if cob2 else UTIL_PROTECT)
    elif lista == "competitiva" and papel == "sweeper":
        if fisico:
            setup = (SETUP_FIS_DRAGAO if "dragon" in tipos else SETUP_FIS)
        else:
            setup = (SETUP_ESP_CALM if esp["def"] + esp["spd"] >= 160
                     else SETUP_ESP)
        golpes.append(setup)
    elif papel == "wall":
        golpes.append(UTIL_TOXIC)
    else:
        golpes.append(UTIL_PROTECT)
    # Completa com cobertura ate ter 4 golpes distintos.
    while len(golpes) < 4:
        cob, ctipo = pegar_cobertura(golpes, tipos_usados)
        if cob:
            golpes.append(cob)
            tipos_usados.add(ctipo)
        else:
            golpes.append(UTIL_PROTECT if UTIL_PROTECT not in golpes
                          else UTIL_TOXIC)
    if len(set(golpes)) != 4:
        erro("modelo gerou golpes repetidos para #%d %s: %s"
             % (esp["dex"], esp["nome"], golpes))
    return golpes


def escolher_evs(esp, papel, fisico, lista):
    """EVs na ordem HP, Atk, Def, Spe, SpA, SpD. Total sempre <= 510."""
    off_idx = 1 if fisico else 4  # Atk ou SpA
    evs = [0, 0, 0, 0, 0, 0]
    if papel == "wall":
        evs[0] = 252
        # 252 na defesa mais baixa (equilibra o wall), 4 na mais alta.
        if esp["def"] <= esp["spd"]:
            evs[2] = 252  # Def
            evs[5] = 4    # SpD
        else:
            evs[5] = 252
            evs[2] = 4
    elif lista == "historia":
        evs[off_idx] = 252
        evs[0] = 252
        evs[3] = 4
    elif esp["spe"] <= 60:  # sweeper/equilibrado lento: HP em vez de Spe
        evs[off_idx] = 252
        evs[0] = 252
        evs[2] = 4
    else:
        evs[off_idx] = 252
        evs[3] = 252
        evs[0] = 4
    assert sum(evs) <= 510, evs
    return evs


def escolher_item(ref, esp, papel, fisico, golpes, lista):
    if papel == "wall":
        nome = ITEM_LEFTOVERS
    elif lista == "historia":
        nome = ITEM_LIFE_ORB if papel == "sweeper" else ITEM_SITRUS
    elif papel == "sweeper" and esp["spe"] >= 90:
        nome = ITEM_CHOICE_SCARF if fisico else ITEM_CHOICE_SPECS
    elif papel == "sweeper" and esp["spe"] <= 60:
        nome = ITEM_CHOICE_BAND if fisico else ITEM_LIFE_ORB
    else:
        nome = ITEM_LIFE_ORB
    # Choice item nunca vai com golpe de setup (o Pokemon ficaria travado).
    if nome.startswith("Choice") and any(
            g in (SETUP_FIS, SETUP_FIS_DRAGAO, SETUP_ESP, SETUP_ESP_CALM)
            for g in golpes):
        nome = ITEM_LIFE_ORB
    iid = resolver_item(ref, nome)
    status = ref["itens_vitrine"].get(nome)
    if status != "injetavel":
        erro("item do modelo %r marcado como %r em data/itens.csv" % (nome, status))
    return nome, iid


def gerar_build(ref, esp, lista):
    """Gera um build 'gerado' para uma especie."""
    papel, fisico, rapido, lento = papel_do_pokemon(esp)
    nature_nome, nature_id = escolher_nature(ref, esp, papel, fisico,
                                              rapido, lento)
    golpes_nomes = escolher_golpes(ref, esp, papel, fisico, lista)
    golpes_ids = [resolver_golpe(ref, g) for g in golpes_nomes]
    item_nome, item_id = escolher_item(ref, esp, papel, fisico,
                                       golpes_nomes, lista)
    evs = escolher_evs(esp, papel, fisico, lista)
    hab_nome = esp["hab1"] or esp["hab2"] or esp["hab_oculta"]
    if not hab_nome:
        erro("especie #%d %s nao tem nenhuma habilidade em especies.csv"
             % (esp["dex"], esp["nome"]))
    hab_id = resolver_habilidade(ref, hab_nome)
    off_txt = ("Atk %d" % esp["atk"]) if fisico else ("SpA %d" % esp["spa"])
    desc = ("Gerado por modelo: %s %s (%s, Spe %d, HP %d). "
            "Golpes genericos por tipo/papel, nao e learnset real — "
            "revisar antes de usar em torneio."
            % ({"sweeper": "atacante", "wall": "defensivo",
                "equilibrado": "equilibrado"}[papel],
               "fisico" if fisico else "especial",
               off_txt, esp["spe"], esp["hp"]))
    return {
        "dex": esp["dex"], "forma": 0, "nivel": 100,
        "nature_id": nature_id, "nature_nome": nature_nome,
        "habilidade_id": hab_id, "habilidade_nome": hab_nome,
        "habilidade_slot": 1, "item_id": item_id, "item_nome": item_nome,
        "golpes_ids": golpes_ids, "golpes_nomes": golpes_nomes,
        "ivs": [31, 31, 31, 31, 31, 31], "evs": evs,
        "shiny": 0, "genero": -1,  # -1 = o script nao define genero
        "nome_exibicao": esp["nome"], "descricao": desc,
        "origem": "gerado", "papel": papel,
    }


# ---------------------------------------------------------------------------
# 5 variacoes competitivas (uma por papel). Cada especie tem 5 builds
# competitivos, um por papel; os 30 curados ocupam o papel correspondente
# a eles (classificacao deterministica em classificar_curado) e os demais
# papeis daquelas especies sao gerados. A lista HISTORIA nao usa isto:
# ela continua com 1 build por especie, gerado por gerar_build() acima
# (modelo antigo, inalterado), para a lista de historia nao mudar.
#
# Por que um script por (geracao, variacao) e nao um script so com as 5
# variacoes juntas: nao ha limite confirmado de tamanho de script picoC
# na wiki nem no codigo do PKSM (pesquisa em 2026-12-04 — ver README,
# "Limites de tamanho dos scripts"), mas o picoC interpreta o arquivo
# inteiro na RAM do 3DS antes de rodar o main. Um script unico com as 5
# variacoes teria ~550 KB (5x os ~110 KB atuais). Dividir por variacao
# mantem cada script no mesmo tamanho dos scripts atuais (721/807 builds,
# ~105-117 KB), que e a ordem de grandeza ja usada pelo pacote — nenhum
# script novo estoura nada que os antigos ja nao tivessem.
# ---------------------------------------------------------------------------

# variacao -> (papel, slug, rotulo). O slug vai no nome do script; o
# rotulo e o texto de exibicao (ASCII, sem acento — os scripts .c sao
# ASCII puro e o CSV usa os mesmos valores).
# Papeis 1-5: os mesmos do pacote do fork PKSM (os 30 curados ocupam o
# papel correspondente a eles). Papeis 6-10: so gerados, em todas as
# especies — nao ha build curado neles. Regras de cada papel (ver tambem
# o README do projeto):
#  6 Scarf ...... Choice Scarf sempre; nature +Spe; 2 STAB + 1 cobertura
#                 + 1 pivot (U-turn fisico / Volt Switch especial).
#  7 Trick Room . Nature -Spe (Brave/Quiet); IV de Spe = 0; Trick Room +
#                 2 STAB + 1 cobertura; Life Orb.
#  8 Clima ...... Habilidade de clima da especie (setter, ou a que se
#                 beneficia do clima) + golpes do clima + pedra do clima
#                 (Heat/Damp/Smooth/Icy Rock); sem habilidade de clima,
#                 usa o golpe que invoca o clima do seu tipo.
#  9 Misto ...... Atacante misto: nature +Spe neutra no ataque (Naive/
#                 Hasty); 1 STAB fisico + 1 STAB especial + 1 cobertura
#                 fisica + 1 cobertura especial; EVs divididos.
# 10 Duplas ..... VGC/duplas: Protect + 1 golpe em area (STAB se houver,
#                 senao cobertura) + 1 STAB + 1 suporte de dupla
#                 (Fake Out, Helping Hand, Tailwind...); Sitrus Berry.
PAPEIS = {
    1: ("Fisico", "fisico", "Atacante Fisico"),
    2: ("Especial", "especial", "Atacante Especial"),
    3: ("Defensor", "defensor", "Defensor"),
    4: ("Suporte", "suporte", "Suporte"),
    5: ("Setup", "setup", "Setup"),
    6: ("Scarf", "scarf", "Scarf"),
    7: ("TrickRoom", "trickroom", "Trick Room"),
    8: ("Clima", "clima", "Clima"),
    9: ("Misto", "misto", "Misto"),
    10: ("Duplas", "duplas", "Duplas"),
}

# Golpes de setup (usados pelo papel 5 e pela classificacao dos curados).
SETUP_MOVES = {
    "Swords Dance", "Dragon Dance", "Nasty Plot", "Calm Mind",
    "Bulk Up", "Quiver Dance", "Shell Smash", "Growth", "Coil",
    "Hone Claws", "Work Up", "Curse",
}

# Golpes de suporte de time (classificacao dos curados; o papel 4 usa a
# lista UTIL_SUPORTE abaixo, que e maior).
SUPORTE_MOVES = {
    "Wish", "Heal Bell", "Taunt", "Light Screen", "Reflect",
    "Aromatherapy", "Tailwind", "Trick Room", "Helping Hand",
    "Encore", "Memento", "Healing Wish", "Lunar Dance",
}

# Utilidade generica do papel Suporte (ordem = preferencia). Todos os
# nomes precisam existir em referencia/moves.csv (IDs 1-621) — o gerador
# aborta se algum faltar (resolver_golpe).
UTIL_SUPORTE = [
    "Toxic", "Protect", "Thunder Wave", "Will-O-Wisp", "Taunt",
    "Substitute", "Roost", "Recover", "Wish", "Heal Bell",
    "Stealth Rock", "Light Screen", "Reflect", "Encore", "Yawn",
    "Confuse Ray", "Defog", "Rapid Spin", "Trick",
]
# Utilidade condicional por tipo (tentada antes da lista generica).
UTIL_POR_TIPO = {
    "grass": ["Leech Seed", "Sleep Powder", "Spore", "Stun Spore"],
    "fire": ["Will-O-Wisp"],
    "ghost": ["Will-O-Wisp", "Confuse Ray"],
    "electric": ["Thunder Wave"],
    "flying": ["Roost"],
    "poison": ["Toxic Spikes", "Stun Spore"],
    "water": ["Aqua Ring"],
    "normal": ["Sing", "Yawn"],
    "psychic": ["Hypnosis", "Light Screen", "Reflect"],
}

# ---------------------------------------------------------------------------
# Papel 6 — Scarf. Golpe de pivot (o revenge killer entra, bate e sai).
# ---------------------------------------------------------------------------
PIVOT_FIS = "U-turn"
PIVOT_ESP = "Volt Switch"

# ---------------------------------------------------------------------------
# Papel 8 — Clima.
# ---------------------------------------------------------------------------
# Habilidades que INVOCAM o clima (setter) e as que se BENEFICIAM dele.
# A escolha e nesta ordem: setter primeiro (hab1, hab2, oculta); depois
# beneficiaria; se a especie nao tem nenhuma, o clima vem do tipo dela
# (CLIMA_POR_TIPO) ou, sem tipo mapeado, chuva (padrao do modelo).
CLIMA_SETTER = {
    "Drought": "sol", "Drizzle": "chuva",
    "Sand Stream": "areia", "Snow Warning": "neve",
}
CLIMA_BENEFICIO = {
    "Swift Swim": "chuva", "Rain Dish": "chuva", "Dry Skin": "chuva",
    "Chlorophyll": "sol", "Solar Power": "sol",
    "Sand Rush": "areia", "Sand Force": "areia", "Sand Veil": "areia",
    "Slush Rush": "neve", "Snow Cloak": "neve", "Ice Body": "neve",
}
# Habilidades que DOBRAM a Speed no clima (o build usa nature +Spe).
CLIMA_ACELERA = {"Swift Swim", "Chlorophyll", "Sand Rush", "Slush Rush"}
# Clima padrao pelo tipo da especie (quando ela nao tem habilidade de clima).
CLIMA_POR_TIPO = {
    "fire": "sol", "grass": "sol",
    "water": "chuva", "electric": "chuva",
    "rock": "areia", "ground": "areia", "steel": "areia",
    "ice": "neve",
}
CLIMA_MOVIMENTO = {  # golpe que invoca o clima (quando nao ha setter)
    "sol": "Sunny Day", "chuva": "Rain Dance",
    "areia": "Sandstorm", "neve": "Hail",
}
CLIMA_ITEM = {  # pedra que estende o clima (sempre injetavel, ver itens.csv)
    "sol": "Heat Rock", "chuva": "Damp Rock",
    "areia": "Smooth Rock", "neve": "Icy Rock",
}
# Golpes do clima, por lado (ordem = preferencia). Todos existem em
# referencia/moves.csv (IDs 1-621) — o gerador aborta se algum faltar.
CLIMA_GOLPES = {
    "sol": {"fis": ["Flare Blitz", "Leaf Blade", "Wood Hammer"],
            "esp": ["Solar Beam", "Flamethrower", "Fire Blast",
                    "Leaf Storm"]},
    "chuva": {"fis": ["Waterfall", "Aqua Tail"],
              "esp": ["Hydro Pump", "Surf", "Thunder", "Hurricane"]},
    "areia": {"fis": ["Stone Edge", "Earthquake", "Rock Slide"],
              "esp": ["Earth Power", "Power Gem", "Flash Cannon"]},
    "neve": {"fis": ["Icicle Crash", "Ice Punch", "Ice Shard"],
             "esp": ["Blizzard", "Ice Beam", "Freeze-Dry"]},
}


def escolher_clima(esp):
    """Escolhe o clima do papel 8 para uma especie.
    Retorna (clima, habilidade_nome, habilidade_slot, setter, acelera):
    - clima: 'sol', 'chuva', 'areia' ou 'neve';
    - habilidade_slot: 1 (hab1), 2 (hab2) ou 3 (oculta);
    - setter: True se a habilidade invoca o clima (o build usa Weather
      Ball); False se ela so se beneficia dele ou se nao ha habilidade
      de clima (o build usa o golpe que invoca o clima);
    - acelera: True se a habilidade dobra a Speed no clima."""
    habs = [(esp["hab1"], 1), (esp["hab2"], 2), (esp["hab_oculta"], 3)]
    for nome, slot in habs:
        if nome and nome in CLIMA_SETTER:
            return CLIMA_SETTER[nome], nome, slot, True, False
    for nome, slot in habs:
        if nome and nome in CLIMA_BENEFICIO:
            return (CLIMA_BENEFICIO[nome], nome, slot, False,
                    nome in CLIMA_ACELERA)
    for tipo in (esp["tipo1"], esp["tipo2"]):
        if tipo and tipo in CLIMA_POR_TIPO:
            clima = CLIMA_POR_TIPO[tipo]
            hab = esp["hab1"] or esp["hab2"] or esp["hab_oculta"]
            return clima, hab, 1, False, False
    hab = esp["hab1"] or esp["hab2"] or esp["hab_oculta"]
    return "chuva", hab, 1, False, False

# ---------------------------------------------------------------------------
# Papel 10 — Duplas (VGC). Golpes em area (atingem os dois adversarios)
# por tipo e golpes de suporte de dupla.
# ---------------------------------------------------------------------------
SPREAD_POR_TIPO = {
    "normal": ["Hyper Voice"],
    "fire": ["Heat Wave"],
    "water": ["Surf", "Muddy Water"],
    "electric": ["Discharge", "Electroweb"],
    "grass": ["Petal Blizzard"],
    "ice": ["Blizzard"],
    "poison": ["Sludge Wave"],
    "ground": ["Earthquake", "Bulldoze"],
    "rock": ["Rock Slide"],
    "dark": ["Snarl"],
    "fairy": ["Dazzling Gleam"],
}
# Cobertura em area (quando o tipo da especie nao tem golpe em area).
SPREAD_COBERTURA = [
    "Earthquake", "Rock Slide", "Surf", "Heat Wave", "Discharge",
    "Dazzling Gleam", "Blizzard", "Hyper Voice", "Sludge Wave",
    "Bulldoze", "Icy Wind", "Snarl",
]
# Suporte de dupla (ordem = preferencia).
SUPORTE_DUPLAS = [
    "Fake Out", "Helping Hand", "Tailwind", "Follow Me", "Wide Guard",
    "Rage Powder", "Ally Switch", "Quick Guard",
]


def classificar_curado(ref, b):
    """Classifica um build curado competitivo num dos 5 papeis (variacao).
    Regras deterministicas, nesta ordem — o build NAO e alterado, so
    recebe o numero do papel. Conferido a mao nos 30 curados (ver o
    relatorio de verificacao do gerador): Fisico 7, Especial 9,
    Defensor 4, Suporte 0, Setup 10. Nenhum curado e Suporte — o papel
    Suporte e 100% gerado nas 1025 especies."""
    esp = ref["especies"][b["dex"]]
    nomes = [ref["move_nome"][m] for m in b["golpes_ids"]]
    nature_nome = {v["id"]: k for k, v in ref["natures"].items()}[b["nature_id"]]
    evs = b["evs"]  # HP, Atk, Def, Spe, SpA, SpD
    # 1. Golpe de setup -> Setup (5).
    if any(m in SETUP_MOVES for m in nomes):
        return 5
    # 2. Defensor: 252 HP + 252 numa defesa + nature defensiva.
    def_nature = nature_nome in ("Impish", "Bold", "Careful", "Calm",
                                 "Relaxed", "Sassy")
    if evs[0] == 252 and (evs[2] == 252 or evs[5] == 252) and def_nature:
        return 3
    # 3. Defensor: 252 HP + Leftovers + defesas altas (ex.: Ferrothorn).
    if (evs[0] == 252
            and ref["item_nome"][b["item_id"]] == "Leftovers"
            and (evs[2] + evs[5]) >= 200):
        return 3
    # 4. Suporte: 2+ golpes de suporte de time.
    if sum(1 for m in nomes if m in SUPORTE_MOVES) >= 2:
        return 4
    # 5. Atacante pela nature / EVs / base stats.
    if nature_nome in ("Adamant", "Jolly", "Brave", "Lonely", "Naughty",
                       "Hasty", "Naive"):
        return 1
    if nature_nome in ("Modest", "Timid", "Quiet", "Mild", "Rash"):
        return 2
    if evs[1] == 252:
        return 1
    if evs[4] == 252:
        return 2
    return 1 if esp["atk"] >= esp["spa"] else 2


def papel_historia_para_csv(ref, esp):
    """Papel (coluna do CSV) de um build de historia, derivado dos stats
    da especie. A historia nao tem variacoes — e so informacao."""
    papel, fisico, _, _ = papel_do_pokemon(esp)
    if papel == "wall":
        return "Defensor"
    return "Fisico" if fisico else "Especial"


def setup_por_papel(esp, fisico):
    tipos = [esp["tipo1"]] + ([esp["tipo2"]] if esp["tipo2"] else [])
    if fisico:
        return SETUP_FIS_DRAGAO if "dragon" in tipos else SETUP_FIS
    return SETUP_ESP_CALM if esp["def"] + esp["spd"] >= 160 else SETUP_ESP


def nature_por_papel(ref, esp, variacao, fisico, acelera=False):
    """Nature do papel. `acelera` so vale para o papel 8 (habilidade que
    dobra a Speed no clima — ai a nature e +Spe)."""
    rapido = esp["spe"] >= 90
    lento = esp["spe"] <= 60
    if variacao == 1:  # Fisico: sempre +Atk.
        nome = (NATURE_FIS_RAPIDO if rapido else
                NATURE_FIS_LENTO if lento else NATURE_FIS)
    elif variacao == 2:  # Especial: sempre +SpA.
        nome = (NATURE_ESP_RAPIDO if rapido else
                NATURE_ESP_LENTO if lento else NATURE_ESP)
    elif variacao == 5:  # Setup: +Atk/+SpA conforme o lado mais forte.
        if fisico:
            nome = (NATURE_FIS_RAPIDO if rapido else
                    NATURE_FIS_LENTO if lento else NATURE_FIS)
        else:
            nome = (NATURE_ESP_RAPIDO if rapido else
                    NATURE_ESP_LENTO if lento else NATURE_ESP)
    elif variacao == 6:  # Scarf: sempre +Spe (o item ja da Speed, mas
        # a nature +Spe e o que faz o revenge killer ser o mais rapido).
        nome = NATURE_FIS_RAPIDO if fisico else NATURE_ESP_RAPIDO
    elif variacao == 7:  # Trick Room: sempre -Spe (quanto mais lento,
        # mais cedo age dentro do Trick Room).
        nome = NATURE_FIS_LENTO if fisico else NATURE_ESP_LENTO
    elif variacao == 8:  # Clima: +Spe se a habilidade dobra a Speed no
        # clima ou a especie ja e rapida; -Spe se e lenta; senao +Atk/+SpA.
        if acelera or rapido:
            nome = NATURE_FIS_RAPIDO if fisico else NATURE_ESP_RAPIDO
        elif lento:
            nome = NATURE_FIS_LENTO if fisico else NATURE_ESP_LENTO
        else:
            nome = NATURE_FIS if fisico else NATURE_ESP
    elif variacao == 9:  # Misto: +Spe sem abaixar nenhum ataque
        # (Naive abaixa SpD, Hasty abaixa Def — abaixa a defesa menor).
        nome = "Naive" if esp["def"] >= esp["spd"] else "Hasty"
    elif variacao == 10:  # Duplas: +Atk/+SpA; +Spe se muito rapido.
        if esp["spe"] >= 110:
            nome = NATURE_FIS_RAPIDO if fisico else NATURE_ESP_RAPIDO
        else:
            nome = NATURE_FIS if fisico else NATURE_ESP
    else:  # 3 Defensor, 4 Suporte: +Def/+SpD, abaixando o ataque nao usado.
        if esp["def"] >= esp["spd"]:
            nome = NATURE_WALL_FIS if fisico else NATURE_WALL_FIS_ESP
        else:
            nome = NATURE_WALL_ESP if fisico else NATURE_WALL_ESP_ESP
    nat = ref["natures"][nome]
    if variacao in (1, 2, 5) and nat["aumenta"] not in ("atk", "spa", "spe"):
        erro("nature %s nao aumenta ataque/Spe (papel %d)" % (nome, variacao))
    if variacao == 6 and nat["aumenta"] != "spe":
        erro("nature %s nao aumenta Spe (papel 6 Scarf)" % nome)
    if variacao == 7 and (nat["aumenta"] not in ("atk", "spa")
                          or nat["diminui"] != "spe"):
        erro("nature %s nao e -Spe (papel 7 Trick Room)" % nome)
    if variacao == 8 and nat["aumenta"] not in ("atk", "spa", "spe"):
        erro("nature %s nao aumenta ataque/Spe (papel 8 Clima)" % nome)
    if variacao == 9 and nat["aumenta"] != "spe":
        erro("nature %s nao aumenta Spe (papel 9 Misto)" % nome)
    if variacao == 10 and nat["aumenta"] not in ("atk", "spa", "spe"):
        erro("nature %s nao aumenta ataque/Spe (papel 10 Duplas)" % nome)
    if variacao in (3, 4) and nat["aumenta"] not in ("def", "spd"):
        erro("nature %s nao aumenta defesa (papel %d)" % (nome, variacao))
    return nome, nat["id"]


def golpes_por_papel(ref, esp, variacao, fisico, clima=None):
    """4 golpes (nomes) do papel. Regras por variacao:
    1/2 atacante: 2 STAB + 2 cobertura (SEM setup — setup e o papel 5);
    3 defensor: 2 STAB + 1 cobertura + Toxic;
    4 suporte: 1 STAB + 3 utilidade;
    5 setup: 1 setup + 2 STAB + 1 cobertura;
    6 scarf: 2 STAB + 1 cobertura + 1 pivot (U-turn fisico /
      Volt Switch especial) — o revenge killer entra, bate e sai;
    7 trick room: Trick Room + 2 STAB + 1 cobertura;
    8 clima: golpe do clima (ou Weather Ball, se a habilidade invoca o
      clima) + 2 golpes do clima + 1 cobertura;
    9 misto: 1 STAB fisico + 1 STAB especial + 1 cobertura fisica +
      1 cobertura especial;
    10 duplas: Protect + 1 golpe em area + 1 STAB + 1 suporte de dupla.
    `clima` so vale para o papel 8: a tupla de escolher_clima().
    Os helpers de escolha sao copias pequenas dos de escolher_golpes()
    (modelo antigo) de proposito: a lista de historia usa o modelo
    antigo e precisa continuar byte-identica."""
    tabela = PHYS_POR_TIPO if fisico else SPEC_POR_TIPO
    cobertura = COBERTURA_FIS if fisico else COBERTURA_ESP
    tipos = [esp["tipo1"]] + ([esp["tipo2"]] if esp["tipo2"] else [])
    golpes = []
    tipos_usados = set(tipos)

    def pegar_stab(tipo, tabela_usar=None):
        tab = tabela_usar if tabela_usar is not None else tabela
        for nome in tab.get(tipo, []):
            if nome not in golpes:
                return nome
        return None

    def pegar_cobertura(cob_usar=None):
        cob = cob_usar if cob_usar is not None else cobertura
        for nome, tipo in cob:
            if nome not in golpes and tipo not in tipos_usados:
                return nome, tipo
        return None, None

    if variacao == 4:
        # Suporte: 1 STAB + 3 utilidade.
        s = pegar_stab(tipos[0]) or pegar_stab(tipos[-1])
        if s:
            golpes.append(s)
        for tipo in tipos:
            for nome in UTIL_POR_TIPO.get(tipo, []):
                if len(golpes) >= 4:
                    break
                if nome not in golpes:
                    golpes.append(nome)
            if len(golpes) >= 4:
                break
        for nome in UTIL_SUPORTE:
            if len(golpes) >= 4:
                break
            if nome not in golpes:
                golpes.append(nome)
    elif variacao == 6:
        # Scarf: 2 STAB + 1 cobertura + 1 pivot.
        s1 = pegar_stab(tipos[0])
        if s1:
            golpes.append(s1)
        s2 = (pegar_stab(tipos[1]) if len(tipos) > 1
              else pegar_stab(tipos[0]))
        if s2:
            golpes.append(s2)
        cob, ctipo = pegar_cobertura()
        if cob:
            golpes.append(cob)
            tipos_usados.add(ctipo)
        pivot = PIVOT_FIS if fisico else PIVOT_ESP
        if pivot not in golpes:
            golpes.append(pivot)
        else:
            cob2, _ = pegar_cobertura()
            golpes.append(cob2 if cob2 else UTIL_PROTECT)
    elif variacao == 7:
        # Trick Room: Trick Room + 2 STAB + 1 cobertura.
        golpes.append("Trick Room")
        s1 = pegar_stab(tipos[0])
        if s1:
            golpes.append(s1)
        s2 = (pegar_stab(tipos[1]) if len(tipos) > 1
              else pegar_stab(tipos[0]))
        if s2:
            golpes.append(s2)
        cob, ctipo = pegar_cobertura()
        if cob:
            golpes.append(cob)
            tipos_usados.add(ctipo)
    elif variacao == 8:
        # Clima: golpe do clima (ou Weather Ball) + 2 golpes do clima
        # + 1 cobertura.
        clima_nome, _hab, _slot, setter, _acel = clima
        golpes.append("Weather Ball" if setter
                      else CLIMA_MOVIMENTO[clima_nome])
        lado = "fis" if fisico else "esp"
        for nome in CLIMA_GOLPES[clima_nome][lado]:
            if len(golpes) >= 3:
                break
            if nome not in golpes:
                golpes.append(nome)
        while len(golpes) < 3:
            s = pegar_stab(tipos[0]) or pegar_stab(tipos[-1])
            if s:
                golpes.append(s)
            else:
                break
        cob, ctipo = pegar_cobertura()
        if cob:
            golpes.append(cob)
            tipos_usados.add(ctipo)
    elif variacao == 9:
        # Misto: 1 STAB fisico + 1 STAB especial + 1 cobertura fisica
        # + 1 cobertura especial.
        s_fis = pegar_stab(tipos[0], PHYS_POR_TIPO)
        if s_fis:
            golpes.append(s_fis)
        s_esp = pegar_stab(tipos[0], SPEC_POR_TIPO)
        if s_esp:
            golpes.append(s_esp)
        if len(golpes) < 2 and len(tipos) > 1:
            for tab in (PHYS_POR_TIPO, SPEC_POR_TIPO):
                s = pegar_stab(tipos[1], tab)
                if s:
                    golpes.append(s)
                    break
        for nome, tipo in COBERTURA_FIS:
            if len(golpes) >= 3:
                break
            if nome not in golpes and tipo not in tipos_usados:
                golpes.append(nome)
                tipos_usados.add(tipo)
                break
        for nome, tipo in COBERTURA_ESP:
            if len(golpes) >= 4:
                break
            if nome not in golpes and tipo not in tipos_usados:
                golpes.append(nome)
                tipos_usados.add(tipo)
                break
    elif variacao == 10:
        # Duplas: Protect + 1 golpe em area + 1 STAB + 1 suporte.
        golpes.append(UTIL_PROTECT)
        spread = None
        for tipo in tipos:
            for nome in SPREAD_POR_TIPO.get(tipo, []):
                if nome not in golpes:
                    spread = nome
                    break
            if spread:
                break
        if not spread:
            for nome in SPREAD_COBERTURA:
                if nome not in golpes:
                    spread = nome
                    break
        if spread:
            golpes.append(spread)
        s = pegar_stab(tipos[0]) or pegar_stab(tipos[-1])
        if s:
            golpes.append(s)
        for nome in SUPORTE_DUPLAS:
            if len(golpes) >= 4:
                break
            if nome not in golpes:
                golpes.append(nome)
    else:
        s1 = pegar_stab(tipos[0])
        if s1:
            golpes.append(s1)
        s2 = (pegar_stab(tipos[1]) if len(tipos) > 1
              else pegar_stab(tipos[0]))
        if s2:
            golpes.append(s2)
        if variacao == 5:
            golpes.insert(0, setup_por_papel(esp, fisico))
        cob, ctipo = pegar_cobertura()
        if cob:
            golpes.append(cob)
            tipos_usados.add(ctipo)
        if variacao == 3:
            golpes.append(UTIL_TOXIC)
        elif variacao in (1, 2):
            cob2, _ = pegar_cobertura()
            golpes.append(cob2 if cob2 else UTIL_PROTECT)
        # Variacao 5 ja tem setup + 2 STAB + 1 cobertura = 4.
    # Completa com cobertura ate ter 4 golpes distintos.
    while len(golpes) < 4:
        cob, ctipo = pegar_cobertura()
        if cob:
            golpes.append(cob)
            tipos_usados.add(ctipo)
        else:
            golpes.append(UTIL_PROTECT if UTIL_PROTECT not in golpes
                          else UTIL_TOXIC)
    if len(set(golpes)) != 4:
        erro("modelo gerou golpes repetidos para #%d %s (papel %d): %s"
             % (esp["dex"], esp["nome"], variacao, golpes))
    return golpes


def evs_por_papel(esp, variacao, fisico):
    """EVs na ordem HP, Atk, Def, Spe, SpA, SpD. Total sempre <= 510."""
    off_idx = 1 if fisico else 4  # Atk ou SpA
    evs = [0, 0, 0, 0, 0, 0]
    if variacao == 3:  # Defensor: 252 HP + 252 na defesa mais baixa + 4.
        evs[0] = 252
        if esp["def"] <= esp["spd"]:
            evs[2] = 252  # Def
            evs[5] = 4    # SpD
        else:
            evs[5] = 252
            evs[2] = 4
    elif variacao == 4:  # Suporte: 252 HP + 252 na defesa mais alta + 4.
        evs[0] = 252
        if esp["def"] >= esp["spd"]:
            evs[2] = 252
            evs[5] = 4
        else:
            evs[5] = 252
            evs[2] = 4
    elif variacao == 6:  # Scarf: 252 ataque + 252 Spe + 4 HP (sempre
        # Spe, mesmo lento — o Scarf e que corrige a Speed).
        evs[off_idx] = 252
        evs[3] = 252
        evs[0] = 4
    elif variacao == 7:  # Trick Room: 252 ataque + 252 HP + 4 na defesa
        # mais baixa (Speed nao recebe nada — o IV de Spe e 0).
        evs[off_idx] = 252
        evs[0] = 252
        if esp["def"] <= esp["spd"]:
            evs[2] = 4
        else:
            evs[5] = 4
    elif variacao == 9:  # Misto: 252 Spe + 128 Atk + 126 SpA + 4 HP.
        evs[3] = 252
        evs[1] = 128
        evs[4] = 126
        evs[0] = 4
    elif variacao == 10:  # Duplas: 252 HP + 252 ataque + 4 Spe (bulk
        # de VGC: sobreviver ao turno duplo vale mais que Speed).
        evs[0] = 252
        evs[off_idx] = 252
        evs[3] = 4
    elif esp["spe"] <= 60:  # atacante lento (1, 2, 5, 8): HP em vez de Spe.
        evs[off_idx] = 252
        evs[0] = 252
        evs[2] = 4
    else:
        evs[off_idx] = 252
        evs[3] = 252
        evs[0] = 4
    assert sum(evs) <= 510, evs
    return evs


def item_por_papel(ref, esp, variacao, fisico, clima=None):
    if variacao == 3:
        nome = ITEM_LEFTOVERS
    elif variacao == 4:
        nome = ITEM_SITRUS
    elif variacao == 5:
        nome = ITEM_LIFE_ORB
    elif variacao == 1:
        nome = (ITEM_CHOICE_SCARF if esp["spe"] >= 90 else
                ITEM_CHOICE_BAND if esp["spe"] <= 60 else ITEM_LIFE_ORB)
    elif variacao == 2:  # 2 Especial
        nome = ITEM_CHOICE_SPECS if esp["spe"] >= 90 else ITEM_LIFE_ORB
    elif variacao == 6:  # Scarf: sempre Choice Scarf.
        nome = ITEM_CHOICE_SCARF
    elif variacao == 7:  # Trick Room: Life Orb (sem Choice, para poder
        # usar o Trick Room e depois atacar com outro golpe).
        nome = ITEM_LIFE_ORB
    elif variacao == 8:  # Clima: a pedra do clima.
        nome = CLIMA_ITEM[clima[0]]
    elif variacao == 9:  # Misto: Life Orb (vale nos dois lados).
        nome = ITEM_LIFE_ORB
    else:  # 10 Duplas: Sitrus Berry (padrao de VGC).
        nome = ITEM_SITRUS
    iid = resolver_item(ref, nome)
    status = ref["itens_vitrine"].get(nome)
    if status != "injetavel":
        erro("item do modelo %r marcado como %r em data/itens.csv"
             % (nome, status))
    return nome, iid


def gerar_build_competitivo(ref, esp, variacao):
    """Gera um build 'gerado' para uma especie num papel (variacao 1-10).
    Papeis 1/2 forcam o lado fisico/especial (mesmo que a especie seja
    melhor no outro lado — e a ideia da variacao); 3/4/5/6/7/8/10 usam o
    lado mais forte da especie (Atk >= SpA -> fisico); o papel 9 (Misto)
    usa os dois lados (a nature e os golpes sao mistos; o lado mais
    forte so decide o desempate). Papel 8 usa a habilidade de clima da
    especie (setter ou beneficiaria) quando ela existe — com o slot
    certo (1, 2 ou 3); sem habilidade de clima, usa a hab1. Papel 7 usa
    IV de Spe = 0; os demais usam 31 em tudo."""
    papel_nome, _, rotulo = PAPEIS[variacao]
    fisico = (True if variacao == 1 else
              False if variacao == 2 else (esp["atk"] >= esp["spa"]))
    clima = escolher_clima(esp) if variacao == 8 else None
    acelera = clima[4] if clima else False
    nature_nome, nature_id = nature_por_papel(ref, esp, variacao, fisico,
                                              acelera)
    golpes_nomes = golpes_por_papel(ref, esp, variacao, fisico, clima)
    golpes_ids = [resolver_golpe(ref, g) for g in golpes_nomes]
    item_nome, item_id = item_por_papel(ref, esp, variacao, fisico, clima)
    evs = evs_por_papel(esp, variacao, fisico)
    if variacao == 8:
        hab_nome, hab_slot = clima[1], clima[2]
    else:
        hab_nome = esp["hab1"] or esp["hab2"] or esp["hab_oculta"]
        hab_slot = 1
    if not hab_nome:
        erro("especie #%d %s nao tem nenhuma habilidade em especies.csv"
             % (esp["dex"], esp["nome"]))
    hab_id = resolver_habilidade(ref, hab_nome)
    ivs = [31, 31, 31, 31, 31, 31]
    if variacao == 7:
        ivs[3] = 0  # Spe 0: o mais lento possivel dentro do Trick Room.
    off_txt = ("Atk %d" % esp["atk"]) if fisico else ("SpA %d" % esp["spa"])
    extra = ""
    if variacao == 8:
        extra = " Clima: %s (habilidade %s)." % (clima[0], hab_nome)
    desc = ("Gerado por modelo: %s (%s, %s, Spe %d, HP %d).%s "
            "Golpes genericos por tipo/papel, nao e learnset real — "
            "revisar antes de usar em torneio."
            % (rotulo, "fisico" if fisico else "especial",
               off_txt, esp["spe"], esp["hp"], extra))
    return {
        "dex": esp["dex"], "forma": 0, "nivel": 100,
        "nature_id": nature_id, "nature_nome": nature_nome,
        "habilidade_id": hab_id, "habilidade_nome": hab_nome,
        "habilidade_slot": hab_slot, "item_id": item_id,
        "item_nome": item_nome,
        "golpes_ids": golpes_ids, "golpes_nomes": golpes_nomes,
        "ivs": ivs, "evs": evs,
        "shiny": 0, "genero": -1,  # -1 = o script nao define genero
        "nome_exibicao": esp["nome"], "descricao": desc,
        "origem": "gerado", "papel": papel_nome, "variacao": variacao,
    }


def completar_build_curado(ref, b):
    """Preenche os campos de exibicao (nomes) de um build curado."""
    esp = ref["especies"][b["dex"]]
    hab_nome = {v: k for k, v in ref["hab_id"].items()}
    natures_inv = {v["id"]: k for k, v in ref["natures"].items()}
    b["nature_nome"] = natures_inv[b["nature_id"]]
    b["habilidade_nome"] = hab_nome[b["habilidade_id"]]
    b["item_nome"] = ref["item_nome"][b["item_id"]]
    b["golpes_nomes"] = [ref["move_nome"][m] for m in b["golpes_ids"]]
    b["papel"] = "curado"
    return b


def jogos_e_vitrine(dex):
    """(injetavel_ou_vitrine, jogos) para a especie no 3DS."""
    if dex <= 721:
        return "injetavel", "XY/ORAS/SM/USUM"
    if dex <= 807:
        return "injetavel", "SM/USUM"
    return "vitrine", "nenhum jogo de 3DS (Gen 8/9) — so vitrine"


# Colunas das listas geradas.
COLUNAS = [
    "dex", "nome", "tipo1", "tipo2", "lista", "variacao", "papel",
    "curado_ou_gerado", "nivel", "forma", "nature", "nature_id",
    "habilidade", "habilidade_id", "habilidade_slot", "item", "item_id",
    "golpes", "golpes_ids", "ivs", "evs", "shiny", "genero",
    "injetavel_ou_vitrine", "jogos", "descricao",
]


def build_para_linha(b, lista):
    esp = None
    vitrine, jogos = jogos_e_vitrine(b["dex"])
    return {
        "dex": b["dex"],
        "nome": b["nome_exibicao"],
        "tipo1": "",
        "tipo2": "",
        "lista": lista,
        "variacao": b["variacao"],
        "papel": b["papel"],
        "curado_ou_gerado": b["origem"],
        "nivel": b["nivel"],
        "forma": b["forma"],
        "nature": b["nature_nome"],
        "nature_id": b["nature_id"],
        "habilidade": b["habilidade_nome"],
        "habilidade_id": b["habilidade_id"],
        "habilidade_slot": b["habilidade_slot"],
        "item": b["item_nome"],
        "item_id": b["item_id"],
        "golpes": ";".join(b["golpes_nomes"]),
        "golpes_ids": ";".join(str(m) for m in b["golpes_ids"]),
        "ivs": ";".join(str(v) for v in b["ivs"]),
        "evs": ";".join(str(v) for v in b["evs"]),
        "shiny": b["shiny"],
        "genero": ("padrao" if b["genero"] == -1 else b["genero"]),
        "injetavel_ou_vitrine": vitrine,
        "jogos": jogos,
        "descricao": b["descricao"],
    }


def escrever_lista_csv(ref, builds, lista, caminho):
    with open(caminho, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=COLUNAS)
        w.writeheader()
        for b in builds:
            linha = build_para_linha(b, lista)
            esp = ref["especies"][b["dex"]]
            linha["tipo1"] = esp["tipo1"]
            linha["tipo2"] = esp["tipo2"]
            # "nome" e o nome de exibicao do build (ex.: Rotom-Wash,
            # Landorus-Therian); a especie base esta na coluna "dex".
            w.writerow(linha)


# ---------------------------------------------------------------------------
# Formas (data/formas_clone.csv)
# ---------------------------------------------------------------------------

COLUNAS_FORMAS_CLONE = [
    "especie_dex", "forma", "jogos", "injetavel_ou_vitrine",
    "variacoes", "deriva", "observacao",
]

# Como os 10 builds de cada forma derivam dos builds da especie base.
# O app aplica a regra no momento da selecao, com os dados da forma
# vindos da PKSM-Core (tipo(s), habilidade(s) e base stats da forma):
# - Mega: o tipo e a habilidade mudam (os da Mega) e o item vira a Mega
#   Stone correspondente; nature/EVs/golpes seguem o papel do build base.
# - Regional (Alola/Galar/Hisui/Paldea): tipo(s), habilidade(s) e base
#   stats sao os da forma regional — os 10 builds sao recalculados.
# - Gigantamax: o build nao muda (o Gigantamax so troca o golpe G-Max
#   dentro do jogo); a forma e so uma opcao visual de clonagem.
# - Paradoxo: sao especies proprias no dex (#984-994, #1005-1006,
#   #1020-1023) — os 10 builds ja estao em lista_clone.csv na propria
#   especie; a linha aqui e so referencia agrupada.
# - Outras (Rotom, Shaymin, etc.): tipo/habilidade/stats da forma
#   aplicados sobre os 10 builds da especie base.
DERIVA_FORMA = {
    "mega": ("Builds da especie base; o app aplica tipo/habilidade/stats "
             "da Mega (PKSM-Core) e troca o item pela Mega Stone "
             "correspondente."),
    "regional": ("Builds da especie base recalculados com tipo(s)/"
                 "habilidade(s)/stats da forma regional (PKSM-Core)."),
    "gigantamax": ("Mesmos 10 builds da especie base; Gigantamax so "
                   "muda o golpe G-Max no jogo, nao o build."),
    "paradoxo": ("Especie propria no dex; os 10 builds estao em "
                 "lista_clone.csv na propria especie — aqui so referencia."),
    "outra": ("Builds da especie base com tipo/habilidade/stats da "
              "forma aplicados pelo app (PKSM-Core)."),
}


def categoria_forma(nome):
    if "Mega" in nome:
        return "mega"
    if any(x in nome for x in ("Alola", "Galar", "Hisui", "Paldea")):
        return "regional"
    if "Gigantamax" in nome or "G-Max" in nome:
        return "gigantamax"
    if "Paradox" in nome:
        return "paradoxo"
    return "outra"


def gerar_formas_clone(ref):
    """Escreve data/formas_clone.csv a partir de data/formas.csv."""
    linhas = ler_csv_sem_comentarios(DATA / "formas.csv")
    out = []
    for r in linhas:
        dex = int(r[0])
        if dex not in ref["especies"]:
            erro("formas.csv: especie #%d inexistente" % dex)
        out.append({
            "especie_dex": dex,
            "forma": r[1],
            "jogos": r[2],
            "injetavel_ou_vitrine": r[3],
            "variacoes": 10,
            "deriva": DERIVA_FORMA[categoria_forma(r[1])],
            "observacao": r[4],
        })
    if len(out) != 290:
        erro("formas_clone.csv deveria ter 290 formas, tem %d" % len(out))
    with open(DATA / "formas_clone.csv", "w", newline="",
              encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=COLUNAS_FORMAS_CLONE)
        w.writeheader()
        for linha in out:
            w.writerow(linha)
    return len(out)


# ---------------------------------------------------------------------------
# Tabelas C do app (source/clone_data.h/.c + clone_data_gen1..9.c)
# ---------------------------------------------------------------------------

def jogos_bitmask(dex):
    """Bitmask JOGO_* da especie: #1-721 (XY/ORAS/SM/USUM) = 0x0F,
    #722-807 (SM/USUM) = 0x0C, #808+ (Gen 8/9) = 0x00 (so vitrine)."""
    if dex <= 721:
        return 0x0F
    if dex <= 807:
        return 0x0C
    return 0x00


# Geracoes do dex nacional (para dividir as tabelas C por geracao).
GERACOES_C = [
    (1, 1, 151), (2, 152, 251), (3, 252, 386), (4, 387, 493),
    (5, 494, 649), (6, 650, 721), (7, 722, 809), (8, 810, 905),
    (9, 906, 1025),
]

CLONE_DATA_H = """\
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
/*__CONTAGENS__*/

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
"""


def gerar_tabelas_c(builds):
    """Escreve source/clone_data.h, source/clone_data.c e
    source/clone_data_gen1.c ... clone_data_gen9.c."""
    SOURCE.mkdir(parents=True, exist_ok=True)
    contagens = "\n".join(
        "#define CLONE_BUILDS_GEN%d_COUNT %d" % (gen, (fim - ini + 1) * 10)
        for gen, ini, fim in GERACOES_C)
    (SOURCE / "clone_data.h").write_text(
        CLONE_DATA_H.replace("/*__CONTAGENS__*/", contagens),
        encoding="utf-8")
    linhas_tabela = []
    for gen, ini, fim in GERACOES_C:
        sel = [b for b in builds if ini <= b["dex"] <= fim]
        if len(sel) != (fim - ini + 1) * 10:
            erro("geracao %d: esperado %d builds, tem %d"
                 % (gen, (fim - ini + 1) * 10, len(sel)))
        nome_arr = "CLONE_BUILDS_GEN%d" % gen
        out = []
        out.append("/* clone_data_gen%d.c — builds de clonagem, especies "
                   "#%d-%d (Gen %d).\n" % (gen, ini, fim, gen))
        out.append(" * GERADO por scripts/gerar_listas.py — "
                   "NAO editar a mao. */\n")
        out.append('#include "clone_data.h"\n\n')
        out.append("const CloneBuild %s[] = {\n" % nome_arr)
        for b in sel:
            vitrine, _jogos = jogos_e_vitrine(b["dex"])
            inj = 1 if vitrine == "injetavel" else 0
            out.append(
                "    {%d, %d, %d, %d, %d, %d, %d, %d, {%s}, {%s}, {%s}, "
                "%d, %d, %d, %d, 0x%02X},\n" % (
                    b["dex"], b["forma"], b["variacao"], b["variacao"],
                    b["nature_id"], b["habilidade_id"],
                    b["habilidade_slot"], b["item_id"],
                    ", ".join(str(m) for m in b["golpes_ids"]),
                    ", ".join(str(v) for v in b["ivs"]),
                    ", ".join(str(v) for v in b["evs"]),
                    b["nivel"], b["shiny"], b["genero"], inj,
                    jogos_bitmask(b["dex"])))
        out.append("};\n")
        (SOURCE / ("clone_data_gen%d.c" % gen)).write_text(
            "".join(out), encoding="utf-8")
        linhas_tabela.append(
            "    {%d, %d, CLONE_BUILDS_GEN%d, CLONE_BUILDS_GEN%d_COUNT},\n"
            % (ini, fim, gen, gen))
    c_src = []
    c_src.append("/* clone_data.c — consulta as tabelas C dos builds de "
                 "clonagem.\n")
    c_src.append(" * GERADO por scripts/gerar_listas.py — "
                 "NAO editar a mao. */\n")
    c_src.append('#include "clone_data.h"\n\n')
    c_src.append("static const struct {\n"
                 "    int inicio;\n"
                 "    int fim;\n"
                 "    const CloneBuild *builds;\n"
                 "    int count;\n"
                 "} CLONE_TABELA[] = {\n")
    c_src.extend(linhas_tabela)
    c_src.append("};\n\n")
    c_src.append("""\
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
""")
    (SOURCE / "clone_data.c").write_text("".join(c_src), encoding="utf-8")
    return len(builds)


# ---------------------------------------------------------------------------
# Scripts PKSM (.c, picoC) — SOMENTE funcoes verificadas em
# docs/api-scripts-pksm.md. Nunca inventar funcao.
# ---------------------------------------------------------------------------

# Funcoes permitidas nos scripts (allowlist da API verificada).
FUNCOES_PERMITIDAS = {
    "gui_choice", "gui_warn", "gui_splash", "gui_numpad",
    "sav_box_decrypt", "sav_box_encrypt", "sav_inject_pkx",
    "sav_check_value", "sav_get_max",
    "pkx_generate", "pkx_set_value", "pkx_box_size", "max_pp",
    "malloc", "free",
}

CABECALHO_SCRIPT = """\
/* Pokemon Cloner - Lista {lista_pt}{variacao_txt} ({gen_label})
 * Homebrew so de clonagem (base PKSM v10.4.2, FlagBrew) - GPL-3.0 - por DarknessMetal7
 * Repositorio: https://github.com/DarknessMetal7/Pokemon-Cloner
 * Fonte: data/lista_{lista_id}.csv (gerada por scripts/gerar_listas.py)
 * Builds curados: revisados (30 da base listas.c). Builds gerados: criados
 * por modelo a partir dos base stats (marcados [gerado] abaixo) - revisar
 * antes de usar em torneio. Nao ha nada aqui alem das listas do pacote.
 * Uso: no PKSM, Menu Principal > Scripts, escolha a caixa de destino
 * (1-{max_caixa}). O script injeta 30 builds (ou menos, na ultima caixa)
 * nos slots da caixa escolhida e NAO apaga o resto do save. Builds de
 * vitrine (especie/golpe/item/habilidade que nao existe no jogo carregado)
 * sao pulados sem escrever nada. Depois de rodar, SALVE o jogo no PKSM
 * (botao de salvar) para gravar as mudancas no save.
 * API usada: docs/api-scripts-pksm.md (sessoes 3.2-3.4). Nao usa
 * pkx_encrypt/pkx_decrypt (nomes trocados no registro do PKSM 10.4.2).
 */
#include <pksm.h>
#include <stdlib.h>

int g_gen;
int g_box;
int g_slot;
int g_slotsPerBox;
int g_inj;
int g_vit;

/* Injeta um build na caixa g_box, slot g_slot. IVs/EVs na ordem do
 * listas.c: HP, Atk, Def, Spe, SpA, SpD. gender -1 = nao definir
 * (deixa o padrao do pkx_generate); form 0 = forma padrao. As formas
 * usadas nas listas (Rotom-Wash 2, Landorus-Therian 1) vem da base
 * curada e sao validas em XY/ORAS/SM/USUM; por isso nao ha checagem
 * de forma aqui (o significado exato de MAX_FORM - contagem ou indice
 * maximo - nao esta confirmado em docs/api-scripts-pksm.md). */
void add_build(int species, int form, int nature, int ability, int item,
               int m1, int m2, int m3, int m4,
               int ivhp, int ivatk, int ivdef, int ivspe, int ivspa, int ivspd,
               int evhp, int evatk, int evdef, int evspe, int evspa, int evspd,
               int shiny, int gender)
{{
    char *data;
    if (g_slot >= g_slotsPerBox) return;
    if (!sav_check_value(SAV_VALUE_SPECIES, species)) {{ g_vit++; return; }}
    if (!sav_check_value(SAV_VALUE_ABILITY, ability)) {{ g_vit++; return; }}
    if (item > 0 && !sav_check_value(SAV_VALUE_ITEM, item)) {{ g_vit++; return; }}
    if (!sav_check_value(SAV_VALUE_MOVE, m1)
        || !sav_check_value(SAV_VALUE_MOVE, m2)
        || !sav_check_value(SAV_VALUE_MOVE, m3)
        || !sav_check_value(SAV_VALUE_MOVE, m4)) {{ g_vit++; return; }}
    data = malloc(pkx_box_size(g_gen));
    pkx_generate(data, species);
    pkx_set_value(data, g_gen, LEVEL, 100);
    pkx_set_value(data, g_gen, NATURE, nature);
    pkx_set_value(data, g_gen, ABILITY, ability);
    if (item > 0) pkx_set_value(data, g_gen, ITEM, item);
    pkx_set_value(data, g_gen, MOVE, 0, m1);
    pkx_set_value(data, g_gen, MOVE, 1, m2);
    pkx_set_value(data, g_gen, MOVE, 2, m3);
    pkx_set_value(data, g_gen, MOVE, 3, m4);
    pkx_set_value(data, g_gen, PP, 0, max_pp(g_gen, m1, 0));
    pkx_set_value(data, g_gen, PP, 1, max_pp(g_gen, m2, 0));
    pkx_set_value(data, g_gen, PP, 2, max_pp(g_gen, m3, 0));
    pkx_set_value(data, g_gen, PP, 3, max_pp(g_gen, m4, 0));
    pkx_set_value(data, g_gen, IV_HP, ivhp);
    pkx_set_value(data, g_gen, IV_ATK, ivatk);
    pkx_set_value(data, g_gen, IV_DEF, ivdef);
    pkx_set_value(data, g_gen, IV_SPEED, ivspe);
    pkx_set_value(data, g_gen, IV_SPATK, ivspa);
    pkx_set_value(data, g_gen, IV_SPDEF, ivspd);
    pkx_set_value(data, g_gen, EV_HP, evhp);
    pkx_set_value(data, g_gen, EV_ATK, evatk);
    pkx_set_value(data, g_gen, EV_DEF, evdef);
    pkx_set_value(data, g_gen, EV_SPEED, evspe);
    pkx_set_value(data, g_gen, EV_SPATK, evspa);
    pkx_set_value(data, g_gen, EV_SPDEF, evspd);
    pkx_set_value(data, g_gen, SHINY, shiny);
    if (form > 0) pkx_set_value(data, g_gen, FORM, form);
    if (gender >= 0) pkx_set_value(data, g_gen, GENDER, gender);
    pkx_set_value(data, g_gen, NICKNAMED, 0);
    sav_inject_pkx(data, g_gen, g_box, g_slot, 0);
    free(data);
    g_slot++;
    g_inj++;
}}

"""


def nome_ascii(nome):
    """Nome seguro para comentario C (ASCII, sem acento/apostrofo)."""
    return "".join(c if 32 <= ord(c) < 127 and c != "'" else " "
                  for c in nome).strip()


def emitir_script(builds, lista_id, lista_pt, gen, caminho,
                  variacao=None, papel_nome=""):
    """Emite um script .c com os builds ate max_dex, em caixas de 30.
    Se variacao for dada (lista competitiva), emite so os builds daquela
    variacao — um script por (geracao, variacao); se for None (historia),
    emite todos os builds (1 por especie)."""
    if gen == 6:
        max_dex, gen_label = 721, "Gen 6: X/Y/ORAS"
        gen_enum, versoes = "GEN_SIX", "24, 25, 26, 27"
        recusar = "Este script so funciona em X/Y/ORAS."
    else:
        max_dex, gen_label = 807, "Gen 7: Sun/Moon/Ultra Sun/Ultra Moon"
        gen_enum, versoes = "GEN_SEVEN", "30, 31, 32, 33"
        recusar = "Este script so funciona em Sun/Moon/USUM."
    sel = [b for b in builds
           if b["dex"] <= max_dex
           and (variacao is None or b["variacao"] == variacao)]
    variacao_txt = ((" - Variacao %d de 10: %s" % (variacao, papel_nome))
                    if variacao is not None else "")
    n_caixas = (len(sel) + 29) // 30
    out = []
    out.append(CABECALHO_SCRIPT.format(
        lista_pt=lista_pt, gen_label=gen_label, lista_id=lista_id,
        max_caixa=n_caixas, variacao_txt=variacao_txt))
    for ci in range(n_caixas):
        bloco = sel[ci * 30:(ci + 1) * 30]
        out.append("/* Caixa %d: especies #%d-#%d */\n" % (
            ci + 1, bloco[0]["dex"], bloco[-1]["dex"]))
        out.append("void caixa%02d()\n{\n" % (ci + 1))
        for b in bloco:
            iv = b["ivs"]
            ev = b["evs"]
            m = b["golpes_ids"]
            out.append(
                "    add_build(%d, %d, %d, %d, %d, %d, %d, %d, %d, "
                "%d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d);"
                " /* #%d %s [%s] */\n" % (
                    b["dex"], b["forma"], b["nature_id"], b["habilidade_id"],
                    b["item_id"], m[0], m[1], m[2], m[3],
                    iv[0], iv[1], iv[2], iv[3], iv[4], iv[5],
                    ev[0], ev[1], ev[2], ev[3], ev[4], ev[5],
                    b["shiny"], b["genero"],
                    b["dex"], nome_ascii(b["nome_exibicao"]), b["origem"]))
        out.append("}\n\n")
    # main()
    casos = "\n".join("        case %d: caixa%02d(); break;"
                      % (i + 1, i + 1) for i in range(n_caixas))
    main = """\
int main(int argc, char **argv)
{
    unsigned char version = *argv[0];
    unsigned int box = 0;

    if (version == %s)
        g_gen = %s;
    else {
        gui_warn("%s");
        return 1;
    }

    gui_numpad(&box, "Caixa de destino (1-%d):", 2);
    if (box < 1 || box > (unsigned int)sav_get_max(MAX_BOXES)
        || box > %d) {
        gui_warn("Caixa invalida para esta lista.");
        return 1;
    }
    if (!gui_choice("Injetar nesta caixa? Os slots usados serao sobrescritos!"))
        return 0;

    g_box = (int)box - 1;
    g_slot = 0;
    g_slotsPerBox = sav_get_max(MAX_SLOTS) / sav_get_max(MAX_BOXES);
    g_inj = 0;
    g_vit = 0;
    gui_splash("Injetando a lista...");
    sav_box_decrypt();
    switch (box) {
%s
        default: break;
    }
    sav_box_encrypt();
    if (g_vit > 0)
        gui_warn("Alguns Pokemon sao vitrine neste jogo e foram pulados.");
    gui_warn("Pronto! Salve o jogo no PKSM (botao de salvar).");
    return 0;
}
""" % (versoes.replace(", ", " || version == "), gen_enum, recusar,
       n_caixas, n_caixas, casos)
    out.append(main)
    caminho.parent.mkdir(parents=True, exist_ok=True)
    caminho.write_text("".join(out), encoding="utf-8")
    return len(sel), n_caixas


# ---------------------------------------------------------------------------
# Autoverificacao dos scripts gerados
# ---------------------------------------------------------------------------

RE_CHAMADA = re.compile(r"\b([A-Za-z_][A-Za-z0-9_]*)\s*\(")


def verificar_script(caminho):
    texto = caminho.read_text(encoding="utf-8")
    if any(ord(c) > 127 for c in texto):
        erro("script %s contem caracteres nao-ASCII" % caminho)
    # Remove comentarios /* ... */ e strings "..." antes de analisar as
    # chamadas, para nao confundir palavras do texto (ex.: "pkx_decrypt"
    # citado no cabecalho, ou "PKSM (" dentro de uma mensagem) com
    # chamadas reais.
    codigo = re.sub(r"/\*.*?\*/", " ", texto, flags=re.S)
    codigo = re.sub(r"//.*", " ", codigo)
    codigo = re.sub(r'"(?:\\.|[^"\\])*"', '""', codigo)
    chamadas = set(RE_CHAMADA.findall(codigo))
    # Palavras-chave de controle que parecem chamadas: ignorar.
    ignorar = {"if", "for", "while", "switch", "return", "sizeof"}
    desconhecidas = sorted(c for c in chamadas - ignorar
                           if c not in FUNCOES_PERMITIDAS
                           and not c.startswith("caixa")
                           and c != "add_build" and c != "main")
    if desconhecidas:
        erro("script %s usa funcoes fora da API verificada: %s"
             % (caminho, desconhecidas))
    if re.search(r"\bpkx_(en|de)crypt\s*\(", codigo):
        erro("script %s chama pkx_encrypt/pkx_decrypt (proibido)" % caminho)
    n_builds = codigo.count("add_build(") - 1  # -1 = a definicao
    return n_builds


# ---------------------------------------------------------------------------
# main
# ---------------------------------------------------------------------------

def main(argv):
    listas_c = Path(argv[1]) if len(argv) > 1 else DEFAULT_LISTAS_C
    if not listas_c.is_file():
        erro("listas.c nao encontrado: %s (passe o caminho como argumento)"
             % listas_c)
    ref = carregar_referencias()
    curados = parse_listas_c(listas_c, ref)
    if len(curados["competitiva"]) != 30 or len(curados["historia"]) != 30:
        erro("listas.c deveria ter 30+30 builds curados, tem %d+%d"
             % (len(curados["competitiva"]), len(curados["historia"])))
    for nome in ("competitiva", "historia"):
        validar_curado(ref, curados[nome], nome)

    listas_finais = {}
    # Lista CLONE: 10 variacoes por especie (10250 builds). Os 30
    # curados ocupam o papel correspondente a eles (classificar_curado,
    # papeis 1-5); os papeis 6-10 sao 100% gerados em todas as especies.
    cur_comp = {}
    for b in curados["competitiva"]:
        b = completar_build_curado(ref, b)
        b["variacao"] = classificar_curado(ref, b)
        b["papel"] = PAPEIS[b["variacao"]][0]
        cur_comp[b["dex"]] = b
    final_clone = []
    for dex in range(1, 1026):
        for variacao in range(1, 11):
            if dex in cur_comp and cur_comp[dex]["variacao"] == variacao:
                b = cur_comp[dex]
                # Na lista CLONE a forma e sempre 0 (especie base); a
                # forma e aplicada pelo app a partir de formas_clone.csv.
                if b["forma"] != 0:
                    aviso("build curado #%d %s: forma %d zerada na lista "
                          "clone (a forma passa a ser aplicada pelo app, "
                          "ver formas_clone.csv) — nome/descricao mantidos."
                          % (dex, b["nome_exibicao"], b["forma"]))
                    b["forma"] = 0
                final_clone.append(b)
            else:
                final_clone.append(gerar_build_competitivo(
                    ref, ref["especies"][dex], variacao))
    listas_finais["clone"] = final_clone

    # Lista HISTORIA: 1 build por especie, modelo antigo, sem variacoes.
    cur_hist = {}
    for b in curados["historia"]:
        b = completar_build_curado(ref, b)
        b["variacao"] = 1
        b["papel"] = papel_historia_para_csv(ref, ref["especies"][b["dex"]])
        cur_hist[b["dex"]] = b
    final_hist = []
    for dex in range(1, 1026):
        if dex in cur_hist:
            final_hist.append(cur_hist[dex])
        else:
            b = gerar_build(ref, ref["especies"][dex], "historia")
            b["variacao"] = 1
            b["papel"] = papel_historia_para_csv(
                ref, ref["especies"][dex])
            final_hist.append(b)
    listas_finais["historia"] = final_hist

    # Escreve as listas CSV.
    for nome in ("clone", "historia"):
        escrever_lista_csv(ref, listas_finais[nome], nome,
                           DATA / ("lista_%s.csv" % nome))

    # Formas (data/formas_clone.csv) e tabelas C do app (source/).
    n_formas = gerar_formas_clone(ref)
    n_tabelas = gerar_tabelas_c(listas_finais["clone"])

    # Emite os scripts PKSM: clone = 1 script por (geracao, variacao)
    # — 20 arquivos; historia = 1 por geracao — 2 arquivos.
    resumo_scripts = {}
    for gen in (6, 7):
        for variacao in range(1, 11):
            papel_nome, papel_slug, _ = PAPEIS[variacao]
            caminho = SCRIPTS_DIR / ("gen%d" % gen) / (
                "competitiva_gen%d_v%d_%s.c" % (gen, variacao, papel_slug))
            n, n_caixas = emitir_script(
                listas_finais["clone"], "clone",
                "Clone (10 variacoes)", gen, caminho,
                variacao=variacao, papel_nome=papel_nome)
            resumo_scripts[str(caminho.relative_to(PKG))] = (n, n_caixas)
    for gen in (6, 7):
        caminho = SCRIPTS_DIR / ("gen%d" % gen) / ("historia_gen%d.c" % gen)
        n, n_caixas = emitir_script(listas_finais["historia"], "historia",
                                    "Historia/Pos-game", gen, caminho)
        resumo_scripts[str(caminho.relative_to(PKG))] = (n, n_caixas)

    # Autoverificacao: re-le as listas CSV e confere os scripts.
    # Indices das colunas (COLUNAS): 0 dex, 5 variacao, 6 papel,
    # 7 curado_ou_gerado, 19 ivs, 20 evs.
    esperados = {"clone": (10250, 30, 10220),
                 "historia": (1025, 30, 995)}
    for nome in ("clone", "historia"):
        n_linhas, n_cur_esp, n_ger_esp = esperados[nome]
        linhas = ler_csv_sem_comentarios(DATA / ("lista_%s.csv" % nome))
        cabecalho, linhas = linhas[0], linhas[1:]
        if cabecalho != COLUNAS:
            erro("cabecalho inesperado em lista_%s.csv" % nome)
        if len(linhas) != n_linhas:
            erro("lista_%s.csv deveria ter %d linhas, tem %d"
                 % (nome, n_linhas, len(linhas)))
        if nome == "clone":
            vistos = {}
            for r in linhas:
                vistos.setdefault(int(r[0]), []).append(int(r[5]))
            for dex in range(1, 1026):
                if sorted(vistos.get(dex, [])) != list(range(1, 11)):
                    erro("lista_clone.csv #%d nao tem as 10 variacoes: %s"
                         % (dex, vistos.get(dex)))
            # Nenhuma especie com duas variacoes iguais (nature, habilidade,
            # item, golpes, IVs e EVs — colunas 11, 13, 14, 16, 18, 19, 20).
            for dex in range(1, 1026):
                assinaturas = set()
                for r in linhas:
                    if int(r[0]) != dex:
                        continue
                    assinatura = (r[11], r[13], r[14], r[16], r[18],
                                  r[19], r[20])
                    if assinatura in assinaturas:
                        erro("lista_clone.csv #%d tem duas variacoes "
                             "iguais: %s" % (dex, assinatura))
                    assinaturas.add(assinatura)
            # Forma 0 em todas as linhas da lista clone.
            if any(r[9] != "0" for r in linhas):
                erro("lista_clone.csv tem linha com forma != 0")
        else:
            dexes = [int(r[0]) for r in linhas]
            if dexes != list(range(1, 1026)):
                erro("lista_%s.csv nao cobre #1-1025 em ordem" % nome)
            if any(int(r[5]) != 1 for r in linhas):
                erro("lista_historia.csv tem variacao != 1")
        n_cur = sum(1 for r in linhas if r[7] == "curado")
        n_ger = sum(1 for r in linhas if r[7] == "gerado")
        if n_cur != n_cur_esp or n_ger != n_ger_esp:
            erro("lista_%s.csv: %d curados + %d gerados (esperado %d+%d)"
                 % (nome, n_cur, n_ger, n_cur_esp, n_ger_esp))
        for r in linhas:
            evs = [int(x) for x in r[20].split(";")]
            ivs = [int(x) for x in r[19].split(";")]
            if sum(evs) > 510 or any(v > 252 for v in evs):
                erro("EVs invalidos em lista_%s.csv #%s v%s"
                     % (nome, r[0], r[5]))
            if any(v > 31 for v in ivs):
                erro("IVs invalidos em lista_%s.csv #%s v%s"
                     % (nome, r[0], r[5]))
    for rel, (n_esp, n_cx) in resumo_scripts.items():
        n_script = verificar_script(PKG / rel)
        if n_script != n_esp:
            erro("script %s tem %d builds, esperado %d"
                 % (rel, n_script, n_esp))

    print()
    print("OK — listas, formas, tabelas C e scripts gerados:")
    print("  data/lista_clone.csv: 10250 builds "
          "(1025 especies x 10 variacoes; 30 curados + 10220 gerados)")
    print("  data/lista_historia.csv: 1025 builds (30 curados + 995 gerados)")
    print("  data/formas_clone.csv: %d formas" % n_formas)
    print("  source/clone_data.h + clone_data.c + clone_data_gen1..9.c: "
          "%d builds" % n_tabelas)
    for rel, (n_esp, n_cx) in sorted(resumo_scripts.items()):
        print("  %s: %d builds em %d caixas" % (rel, n_esp, n_cx))
    print()
    if AVISOS:
        print("Avisos (%d) — builds mantidos como estao, ver README.md:" % len(AVISOS))
        for a in AVISOS:
            print("  - " + a)
    else:
        print("Sem avisos.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
