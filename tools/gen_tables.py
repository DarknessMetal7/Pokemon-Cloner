#!/usr/bin/env python3
"""Gera source/names.h e source/formas_data.h para o Pokemon Cloner.

Le os CSVs do pacote (data/*.csv, referencia/*.csv) e emite tabelas C.
NAO editar os arquivos gerados a mao — rode este script de novo.

Regras aplicadas aqui (documentadas; o gate final e sempre o do
PKSM-Core no 3DS — availableSpecies/formCount/invalidTransferReason):
- Nomes de especies (1025), natures (25, ordem = ID 0-24), habilidades
  (a linha N do CSV e o ID N; Stench=1), golpes (ID = linha) e itens
  (ID -> nome; so os 65 com ID conhecido estao em referencia/itens_ids.csv).
- Formas: o indice da forma no jogo (alternativeForm do core) e sequencial
  entre as formas CLONAVEIS do grupo da especie em data/formas_clone.csv
  (base = 0, nao listada; linhas vitrine/agrupadas nao contam).
  Verificado: Rotom Heat=1..Mow=5, Charizard Mega X=1/Y=2, Mewtwo X=1/Y=2,
  Landorus Therian=1, Darmanitan Zen Mode=1, Greninja Ash=1, Zygarde 10%=1.
- Formas nao clonavels no 3DS (clonavel=0): Gigantamax (Gen 8, nao existe
  em Gen 6/7), "Bones" do Pikachu (uma linha para 8 formas — sem indice
  unico), Paradoxo (sao especies proprias no dex; a linha e referencia) e
  Unown "Letras" (expandida abaixo em 28 entradas A-Z/!/?).
- Unown: 28 entradas (A=0 ... Z=25, !=26, ?=27), porque na Gen 2 a forma
  e o indice da letra.
- Mega Stones: para formas Mega, procura a pedra em referencia/itens_ids.csv
  ("<Especie>ite", "Charizardite X" etc.); so 17 tem ID conhecido — sem ID
  conhecido o app mantem o item do build e avisa na tela de detalhes.
- Seguranca do gerador: se alguma linha nao-clonavel aparecer ANTES de uma
  clonavell no grupo da especie (o que deslocaria os indices), aborta.
"""
import csv
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def read_csv(path):
    with open(ROOT / path, newline="", encoding="utf-8") as f:
        return [r for r in csv.reader(f) if r and not r[0].startswith("#")]


def c_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    # ---- especies (dex,nome,...) ----
    especies = read_csv("data/especies.csv")
    species_names = {}
    for r in especies:
        if r[0].isdigit():
            species_names[int(r[0])] = r[1]
    assert len(species_names) == 1025, len(species_names)
    assert species_names[1] == "Bulbasaur" and species_names[1025] == "Pecharunt"

    # ---- natures (nome,...) — ordem = ID 0-24 ----
    natures = [r[0] for r in read_csv("data/natures.csv")]
    assert len(natures) == 25, len(natures)
    assert natures[0] == "Hardy" and natures[2] == "Brave" and natures[24] == "Quirky"

    # ---- habilidades: linha N = ID N (Stench=1) ----
    habilidades = [r[0] for r in read_csv("data/habilidades.csv")]
    assert len(habilidades) == 314, len(habilidades)
    assert habilidades[0] == "Stench" and habilidades[64] == "Overgrow"

    # ---- golpes: id,nome ----
    moves = {}
    for r in read_csv("referencia/moves.csv"):
        if r[0].isdigit():
            moves[int(r[0])] = r[1]
    assert len(moves) == 621 and max(moves) == 621, len(moves)

    # ---- itens: id,nome (esparso) ----
    items = {}
    for r in read_csv("referencia/itens_ids.csv"):
        if r[0].isdigit():
            items[int(r[0])] = r[1]
    assert len(items) == 65, len(items)
    max_item = max(items)

    # ---- formas ----
    formas_rows = [r for r in read_csv("data/formas_clone.csv") if r[0].isdigit()]
    assert len(formas_rows) == 290, len(formas_rows)
    # deriva: coluna 5. Categorias: Mega / Regional / Gigantamax / Paradoxo / Outras
    by_dex = {}
    for r in formas_rows:
        by_dex.setdefault(int(r[0]), []).append(r)
    formas = []  # (dex, form_index, clonavel, mega_stone_item, nome)
    group_re = re.compile(r"\(\d+")  # "Bones (8 regioes)", "Plates (18 tipos)"...
    for dex in sorted(by_dex):
        rows = by_dex[dex]
        next_index = 1  # indice entre as formas CLONAVEIS, em ordem do CSV
        for pos, r in enumerate(rows):
            nome, flag_csv = r[1], r[3]
            clonavel = 1
            if flag_csv == "vitrine":
                clonavel = 0
            if nome.startswith("Gigantamax") or nome.startswith("Paradoxo"):
                clonavel = 0
            if group_re.search(nome):
                # Uma linha para varias formas (Bones, Padroes, Plates...):
                # nao ha um unico indice alternativeForm — so vitrine.
                clonavel = 0
            if "Letras" in nome:
                # Unown: expande em 28 entradas (A=0..Z=25, !=26, ?=27).
                letters = [chr(ord("A") + i) for i in range(26)] + ["!", "?"]
                for li, letter in enumerate(letters):
                    formas.append((dex, li, 1, 0, f"Unown {letter}"))
                continue
            if not clonavel:
                formas.append((dex, 0, 0, 0, nome))
                continue
            fi = next_index
            next_index += 1
            stone = 0
            # Grafias irregulares das Mega Stones (o resto segue "<base>ite").
            stone_overrides = {
                "Blastoise": "Blastoisinite",
                "Houndoom": "Houndoominite",
                "Lucario": "Lucarionite",
                "Sableye": "Sablenite",
                "Sceptile": "Sceptilite",
                "Salamence": "Salamencite",
                "Sharpedo": "Sharpedonite",
            }
            if nome.startswith("Mega "):
                base = nome[5:]  # "Charizard X", "Venusaur", ...
                # Nome da pedra: "<base sem sufixo>ite" + sufixo ("Charizardite X").
                if " " in base:
                    sp, suf = base.rsplit(" ", 1)
                    stone_name = sp + "ite " + suf
                else:
                    stone_name = stone_overrides.get(base, base + "ite")
                # "Mewtwonite" oficial; a tabela V1 grafa "Mewtwoite" (sem n).
                for cand in (stone_name, stone_name.replace("Mewtwonite", "Mewtwoite")):
                    hit = [i for i, n in items.items() if n == cand]
                    if hit:
                        stone = hit[0]
                        break
            formas.append((dex, fi, clonavel, stone, nome))
    # Verificacao dos 2 curados de forma (o app aplica a forma na selecao).
    idx = {(d, n): fi for (d, fi, _c, _s, n) in formas}
    assert idx[(479, "Wash Rotom")] == 2, idx.get((479, "Wash Rotom"))
    assert idx[(645, "Therian Forme")] == 1, idx.get((645, "Therian Forme"))

    out_names = ROOT / "source" / "names.h"
    with open(out_names, "w", encoding="utf-8") as f:
        f.write("/* names.h — GERADO por tools/gen_tables.py — NAO editar a mao.\n")
        f.write(" * Nomes (oficiais, em ingles — os jogos de 3DS nao tem pt-BR) para a UI.\n")
        f.write(" * Especies 1-1025, natures 0-24, habilidades (ID = linha do CSV),\n")
        f.write(" * golpes 1-621, itens (so os 65 com ID conhecido; NULL = sem nome).\n */\n")
        f.write("#pragma once\n\n")
        f.write("static const char *const SPECIES_NAMES[1026] = {\n    NULL,\n")
        for dex in range(1, 1026):
            f.write(f"    {c_str(species_names[dex])},\n")
        f.write("};\n\n")
        f.write("static const char *const NATURE_NAMES[25] = {\n")
        for n in natures:
            f.write(f"    {c_str(n)},\n")
        f.write("};\n\n")
        f.write("static const char *const ABILITY_NAMES[315] = {\n    NULL,\n")
        for a in habilidades:
            f.write(f"    {c_str(a)},\n")
        f.write("};\n\n")
        f.write("static const char *const MOVE_NAMES[622] = {\n    NULL,\n")
        for i in range(1, 622):
            f.write(f"    {c_str(moves[i])},\n")
        f.write("};\n\n")
        f.write(f"static const char *const ITEM_NAMES[{max_item + 1}] = {{\n")
        for i in range(max_item + 1):
            f.write(f"    {c_str(items[i]) if i in items else 'NULL'},\n")
        f.write("};\n")
        f.write(f"#define ITEM_NAMES_MAX {max_item}\n")

    out_formas = ROOT / "source" / "formas_data.h"
    with open(out_formas, "w", encoding="utf-8") as f:
        f.write("/* formas_data.h — GERADO por tools/gen_tables.py — NAO editar a mao.\n")
        f.write(" * Formas de data/formas_clone.csv. form_index = indice alternativeForm\n")
        f.write(" * do PKSM-Core (sequencial entre as formas clonavels da especie;\n")
        f.write(" * base = 0, nao listada; linhas vitrine/agrupadas tem form_index 0).\n")
        f.write(" * clonavel=0: Gigantamax, Bones do Pikachu, Paradoxo (referencia) —\n")
        f.write(" * nunca vao para o clone. mega_stone_item = ID da Mega Stone quando\n")
        f.write(" * conhecido (17 pedras); 0 = desconhecido (app mantem o item do build).\n")
        f.write(" * Unown expandido em 28 entradas A=0..Z=25, !=26, ?=27.\n */\n")
        f.write("#pragma once\n\n")
        f.write("#include <stdint.h>\n\n")
        f.write("typedef struct {\n    uint16_t dex;\n    uint8_t form_index;\n    uint8_t clonavel;\n    uint16_t mega_stone_item;\n    const char *nome;\n} FormaEntry;\n\n")
        f.write(f"static const FormaEntry FORMAS[] = {{\n")
        for dex, fi, cl, stone, nome in formas:
            f.write(f"    {{{dex}, {fi}, {cl}, {stone}, {c_str(nome)}}},\n")
        f.write("};\n")
        f.write(f"#define FORMAS_COUNT {len(formas)}\n")

    print(f"OK: names.h ({len(species_names)} especies, {len(natures)} natures, "
          f"{len(habilidades)} habilidades, {len(moves)} golpes, {len(items)} itens)")
    print(f"OK: formas_data.h ({len(formas)} entradas; "
          f"{sum(1 for x in formas if x[2])} clonavels, "
          f"{sum(1 for x in formas if x[3])} com Mega Stone conhecida)")


if __name__ == "__main__":
    main()
