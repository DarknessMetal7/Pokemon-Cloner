#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Mapeia cada forma do Cloner (source/formas_data.h, 317 entradas)
para o sprite de forma da Pokedex (romfs/sprites/formas/%03d.png,
indice global em POKE_FORMAS, 297 formas / 289 sprites) e para a
geracao em que a forma passou a existir.

Uso: python3 tools/mapear_sprites_formas.py [caminho-da-pokedex]
     (padrao: ../pokedex-3ds-edition)
Gera source/formas_sprite_data.h (arrays paralelos a FORMAS) e
imprime o relatorio de cobertura. Sem sprite proprio (forma
agrupada, ex.: "Padroes (20)", ou fora da base da Pokedex, ex.:
letras do Unown): indice -1 e o app mostra o sprite da especie
base com aviso na tela. NUNCA inventar sprite de outra forma.
"""
import os
import re
import sys
import zipfile

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
POKEDEX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
    RAIZ, "..", "pokedex-3ds-edition")

# Overrides explicitos (dex, nome no Cloner) -> indice global na
# Pokedex. So os casos em que a regra generica nao acerta (nomes
# em ingles x portugues, ordem diferente, duplicados na Pokedex).
OVERRIDES = {
    (128, "Paldean (Combat Breed)"): 56,   # Tauros de Paldea (Combate)
    (128, "Paldean (Blaze Breed)"): 57,    # Tauros de Paldea (Fogo)
    (128, "Paldean (Aqua Breed)"): 55,     # Tauros de Paldea (Agua)
    (386, "Attack Forme"): 113,
    (386, "Defense Forme"): 114,
    (386, "Speed Forme"): 115,
    (413, "Sandy Cloak"): 117,
    (413, "Trash Cloak"): 118,
    (479, "Heat Rotom"): 128,
    (479, "Wash Rotom"): 131,
    (479, "Frost Rotom"): 130,
    (479, "Fan Rotom"): 132,
    (479, "Mow Rotom"): 129,
    (487, "Origin Forme"): 136,
    (492, "Sky Forme"): 138,
    (550, "Blue-Striped"): 145,
    (550, "White-Striped"): 146,
    (555, "Galarian"): 148,                # Darmanitan (Galar Standard)
    (555, "Zen Mode"): 149,
    (641, "Therian Forme"): 161,
    (642, "Therian Forme"): 162,
    (645, "Therian Forme"): 163,
    (646, "Black Kyurem"): 165,
    (646, "White Kyurem"): 164,
    (647, "Resolute Forme"): 166,
    (648, "Pirouette Forme"): 167,
    (658, "Mega Greninja"): 172,
    (658, "Ash-Greninja"): 171,
    (670, "Mega Floette (Eternal)"): 175,
    (681, "Blade Forme"): 179,
    (710, "Small Size"): 187,
    (710, "Large Size"): 186,
    (710, "Super Size"): 188,
    (711, "Small Size"): 190,
    (711, "Large Size"): 189,
    (711, "Super Size"): 191,
    (718, "Mega Zygarde"): 197,
    (718, "10% Forme"): 194,
    (718, "Complete Forme"): 196,
    (720, "Unbound"): 199,
    (744, "Own Tempo"): 205,
    (745, "Midnight Forme"): 207,
    (745, "Dusk Forme"): 206,
    (746, "School Forme"): 208,
    (778, "Busted Forme"): 223,
    (800, "Dusk Mane"): 226,
    (800, "Dawn Wings"): 225,
    (800, "Ultra Necrozma"): 227,
    (801, "Mega Magearna"): 230,
    (845, "Gulping Forme"): 244,           # Forma Engolindo
    (845, "Gorging Forme"): 243,           # Forma Devorando
    (849, "Gigantamax"): 246,              # 246/247 duplicados na Pokedex
    (849, "Low Key Forme"): 245,
    (875, "Noice Face"): 252,
    (876, "Female"): 253,
    (877, "Hangry Mode"): 254,
    (888, "Crowned Sword"): 257,
    (889, "Crowned Shield"): 258,
    (890, "Eternamax"): 259,
    (892, "Gigantamax (Single Strike)"): 261,  # 261/262 duplicados
    (892, "Gigantamax (Rapid Strike)"): 262,
    (892, "Rapid Strike Style"): 260,
    (898, "Ice Rider"): 264,
    (898, "Shadow Rider"): 263,
    (901, "Bloodmoon Forme"): 265,
    (902, "Female"): 266,
    (905, "Therian Forme"): 267,
    (916, "Female"): 268,
    (925, "Family of Three"): 269,
    (964, "Hero Forme"): 274,
    (978, "Droopy Forme"): 276,
    (978, "Stretchy Forme"): 279,
    (982, "Three-Segment Forme"): 281,
    (999, "Roaming Forme"): 283,
    (1017, "Wellspring Mask"): 294,        # Mascara do Poco (agua)
    (1017, "Hearthflame Mask"): 292,       # Mascara do Chama (fogo)
    (1017, "Cornerstone Mask"): 293,       # Mascara do Pedra
    (1024, "Terastal Forme"): 296,
    (1024, "Stellar Forme"): 295,
}

# Correcoes de geracao: a Pokedex usa a geracao da especie em
# algumas formas; estas so existem a partir da geracao indicada.
GEN_OVERRIDES = {
    (718, "10% Forme"): 7,        # Zygarde 10% e de Sun/Moon
    (718, "Complete Forme"): 7,   # idem
    (201, "Unown !"): 3,          # ! e ? entraram na Gen 3
    (201, "Unown ?"): 3,
    (550, "White-Striped"): 8,    # Basculin listra branca e de Hisui
}

# Geracao da forma quando nao ha sprite/entrada na Pokedex (ou a
# forma e agrupada). 0 = desconhecida (nao bloqueia por geracao;
# quem decide e o clonavel + o gate do core).
GEN_SEM_SPRITE = [
    (re.compile(r"Gigantamax"), 8),
    (re.compile(r"^Mega "), 6),       # Megas novas Z-A: clonavel=0
    (re.compile(r"Alolan|de Alola"), 7),
    (re.compile(r"Galarian|Hisuian"), 8),
    (re.compile(r"Paldean|Paradoxo"), 9),
    (re.compile(r"^Unown "), 2),
    (re.compile(r"Sunny/Rainy"), 3),                # Castform (Gen 3)
    (re.compile(r"Sunshine|East/West"), 4),         # Cherrim/Shellos
    (re.compile(r"Plates"), 4), (re.compile(r"Drives"), 5),
    (re.compile(r"Padr|Cortes"), 6),             # Vivillon/Furfrou
    (re.compile(r"Mem|N.cl"), 7),            # Silvally/Minior
    (re.compile(r"Bon"), 7),                      # Pikachu de bone
    (re.compile(r"Antique|Sabores|Dada"), 8),
    (re.compile(r"Plumagens"), 9),
]


def ler_cloner():
    txt = open(os.path.join(RAIZ, "source/formas_data.h"),
               encoding="utf-8").read()
    return [(int(d), int(clo), nome) for d, _fi, clo, _ms, nome in
            re.findall(r'\{(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*"([^"]*)"\}',
                       txt)]


def ler_pokedex():
    """[(dex, nome, gen)] na ordem de POKE_FORMAS (indice global)."""
    txt = open(os.path.join(POKEDEX, "source/formas.c"),
               encoding="utf-8").read()
    formas = []
    for linha in txt.splitlines():
        m = re.match(r'\{(\d+),"([^"]+)"', linha)
        if not m:
            continue
        # gen = inteiro depois dos 6 stats e da lista de golpes
        g = re.search(r',\d+,\d+,\d+,\d+,\d+,\d+,\{[^}]*\},(\d+),"', linha)
        formas.append((int(m.group(1)), m.group(2),
                       int(g.group(1)) if g else 0))
    return formas


def mapear(dex, nome, pokedex):
    if (dex, nome) in OVERRIDES:
        return OVERRIDES[(dex, nome)]
    candidatas = [(i, n) for i, (d, n, _g) in enumerate(pokedex) if d == dex]
    if nome == "Gigantamax":
        for i, n in candidatas:
            if n.endswith(" Gigantamax"):
                return i
    if nome in ("Alolan", "Galarian", "Hisuian", "Paldean"):
        sufixo = {"Alolan": " de Alola", "Galarian": " de Galar",
                  "Hisuian": " de Hisui", "Paldean": " de Paldea"}[nome]
        for i, n in candidatas:
            if n.endswith(sufixo):
                return i
    if nome.startswith("Mega "):
        # "Mega Charizard X" -> "... Mega X"; "Mega Absol Z" idem;
        # "Mega Venusaur" -> "... Mega" (sem casar "... Mega Z").
        resto = nome[5:]
        sufixo = " Mega"
        if resto.rsplit(" ", 1)[-1] in ("X", "Y", "Z"):
            sufixo = " Mega " + resto.rsplit(" ", 1)[-1]
        for i, n in candidatas:
            if n.endswith(sufixo):
                return i
    return -1


def main():
    cloner = ler_cloner()
    pokedex = ler_pokedex()
    assert len(pokedex) == 297, len(pokedex)
    # Sprites de forma que existem de verdade no zip da Pokedex.
    z = zipfile.ZipFile(os.path.join(POKEDEX, "tools/sprites.zip"))
    com_sprite = {int(n.split("/")[-1][:-4]) for n in z.namelist()
                  if n.startswith("sprites/formas/")}
    assert len(com_sprite) == 289, len(com_sprite)

    linhas, sem, usados = [], [], {}
    for idx, (dex, clonavel, nome) in enumerate(cloner):
        sprite = mapear(dex, nome, pokedex)
        if sprite >= 0:
            assert pokedex[sprite][0] == dex, (idx, dex, nome, sprite)
            assert sprite in com_sprite, (idx, dex, nome, sprite)
            gen = GEN_OVERRIDES.get((dex, nome), pokedex[sprite][2])
            usados.setdefault(sprite, []).append(idx)
        else:
            gen = 0
            gen = GEN_OVERRIDES.get((dex, nome), 0)
            for rx, g in GEN_SEM_SPRITE:
                if gen == 0 and rx.search(nome):
                    gen = g
                    break
            sem.append((idx, dex, nome, clonavel))
        linhas.append((sprite, gen))

    dup = {s: v for s, v in usados.items() if len(v) > 1}
    print("formas do Cloner: %d | com sprite proprio: %d | "
          "sprite da base (aviso): %d" %
          (len(cloner), len(cloner) - len(sem), len(sem)))
    print("sprites da Pokedex usados: %d de 289 | duplicados: %s" %
          (len(usados), dup or "nenhum"))
    print("sem sprite proprio:")
    for idx, dex, nome, clonavel in sem:
        print("  %3d dex %4d clonavel=%d %s" % (idx, dex, clonavel, nome))

    out = []
    out.append("/* formas_sprite_data.h — GERADO por "
               "tools/mapear_sprites_formas.py — NAO editar a mao.")
    out.append(" * Arrays paralelos a FORMAS (formas_data.h), mesmo indice.")
    out.append(" * FORMA_SPRITE[i] = indice do sprite embutido em")
    out.append(" * romfs:/sprites/formas/%03d.png (mesma numeracao da")
    out.append(" * Pokedex, 289/297 formas com sprite proprio), ou -1")
    out.append(" * quando a forma nao tem sprite proprio (agrupada ou")
    out.append(" * fora da base): o app mostra o sprite da especie base")
    out.append(" * e avisa na tela. FORMA_GEN[i] = geracao em que a forma")
    out.append(" * passou a existir (0 = desconhecida): forma de geracao")
    out.append(" * maior que a do jogo do contexto nao injeta e ganha")
    out.append(" * contorno vermelho na pagina, igual a especie")
    out.append(" * incompativel. */")
    out.append("#pragma once")
    out.append("")
    out.append("#include <stdint.h>")
    out.append("")
    out.append("static const int16_t FORMA_SPRITE[%d] = {" % len(linhas))
    for i in range(0, len(linhas), 12):
        out.append("    " + " ".join("%4d," % s for s, _g in linhas[i:i + 12]))
    out.append("};")
    out.append("")
    out.append("static const uint8_t FORMA_GEN[%d] = {" % len(linhas))
    for i in range(0, len(linhas), 16):
        out.append("    " + " ".join("%d," % g for _s, g in linhas[i:i + 16]))
    out.append("};")
    out.append("")
    destino = os.path.join(RAIZ, "source/formas_sprite_data.h")
    open(destino, "w", encoding="utf-8").write("\n".join(out))
    print("gerado:", destino)


if __name__ == "__main__":
    main()
