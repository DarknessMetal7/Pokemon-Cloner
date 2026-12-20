#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Renders de RESULTADO da pagina com sprite de forma (preview/),
replicando geometria/cores de source/main.c (desenharPaginaTopo/
Baixo) e usando os PNGs reais de tools/sprites.zip. Nao e mockup
de exemplo: sprite, contorno vermelho e textos sao os do app.
Os cards mostram rotulos neutros (o conteudo 3+3 vem da base)."""
import io
import os
import zipfile

from PIL import Image, ImageDraw, ImageFont

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
Z = zipfile.ZipFile(os.path.join(RAIZ, "tools/sprites.zip"))
BG = (7, 5, 18); PANEL = (18, 13, 38); PANEL2 = (27, 18, 54)
LINE = (91, 55, 160); PURPLE = (147, 82, 255); RED = (255, 40, 40)
WHITE = (248, 246, 255); GRAY = (190, 181, 220); CYAN = (72, 224, 255)
GREEN = (82, 230, 142); YELLOW = (255, 214, 64)


def fonte(tam, negrito=False):
    nome = "DejaVuSans-Bold.ttf" if negrito else "DejaVuSans.ttf"
    for base in ("/usr/share/fonts/truetype/dejavu/", "/usr/share/fonts/"):
        p = os.path.join(base, nome)
        if os.path.exists(p):
            return ImageFont.truetype(p, tam)
    return ImageFont.load_default()


def sprite(caminho, tamanho):
    img = Image.open(io.BytesIO(Z.read(caminho))).convert("RGBA")
    img.thumbnail((tamanho, tamanho), Image.LANCZOS)
    return img


def texto(d, xy, s, tam, cor, ancora="la", negrito=False):
    d.text(xy, s, font=fonte(tam, negrito), fill=cor, anchor=ancora)


def painel(d, x, y, w, h, fundo, borda, largura=1):
    d.rectangle([x, y, x + w - 1, y + h - 1], fill=fundo,
                outline=borda, width=largura)


def render(dex, especie, forma, sprite_forma, jogo, compativel,
           arquivo, aviso_base=False):
    # Tela de cima 400x240 + tela de baixo 320x240 (centrada).
    img = Image.new("RGB", (400, 488), BG)
    d = ImageDraw.Draw(img)
    texto(d, (10, 6), "#%04d  %s" % (dex, especie), 17, WHITE, negrito=True)
    texto(d, (390, 10), jogo, 12, GRAY, ancora="ra")
    d.line([0, 34, 400, 34], fill=PURPLE, width=2)
    borda = PURPLE if compativel else RED
    painel(d, 10, 44, 132, 164, PANEL, borda, 1 if compativel else 3)
    d.ellipse([76 - 49, 101 - 49, 76 + 49, 101 + 49], fill=(43, 26, 84))
    caminho = ("sprites/formas/%03d.png" % sprite_forma
               if sprite_forma is not None else "sprites/%04d.png" % dex)
    sp = sprite(caminho, 92)
    img.paste(sp, (76 - sp.width // 2, 101 - sp.height // 2), sp)
    rotulo = "Forma: %s" % forma
    tam = 13
    while tam > 8 and d.textlength(rotulo, font=fonte(tam)) > 124:
        tam -= 1
    texto(d, (76, 156), rotulo, tam, CYAN, ancora="ma")
    if aviso_base:
        texto(d, (76, 176), "(sprite da especie base)", 10, GRAY, ancora="ma")
    texto(d, (76, 192), "X: trocar forma", 12, GRAY, ancora="ma")
    painel(d, 152, 44, 238, 164, PANEL, LINE)
    texto(d, (165, 54), "Competitivo 1", 15, WHITE, negrito=True)
    texto(d, (165, 82), "Variacao pronta p/ este jogo", 12, GRAY)
    texto(d, (165, 104), "da base 3+3 (3 Competitivo +", 12, GRAY)
    texto(d, (165, 122), "3 Historia), forma aplicada", 12, GRAY)
    texto(d, (165, 140), "por cima com o gate do core.", 12, GRAY)
    rodape = ("A: CLONAR (2x)   L/R: card   X: forma   B: voltar"
              if compativel else
              "Contorno vermelho: nao injeta neste jogo. B: voltar")
    d.rectangle([0, 218, 400, 240], fill=(11, 7, 27))
    d.line([0, 218, 400, 218], fill=LINE)
    texto(d, (200, 223), rodape, 11, GRAY, ancora="ma")
    # Tela de baixo.
    ox, oy = 40, 248
    d.rectangle([ox, oy, ox + 320, oy + 240], fill=BG)
    d.rectangle([ox, oy, ox + 320, oy + 24], fill=(13, 8, 31))
    d.line([ox, oy + 24, ox + 320, oy + 24], fill=PURPLE, width=2)
    texto(d, (ox + 8, oy + 4), "Variacoes prontas", 14, WHITE, negrito=True)
    texto(d, (ox + 312, oy + 6), jogo.split(" (")[0], 11, GRAY, ancora="ra")
    texto(d, (ox + 8, oy + 28), "Competitivo", 13, CYAN, negrito=True)
    texto(d, (ox + 8, oy + 110), "Historia", 13, GREEN, negrito=True)
    for v in range(6):
        x = ox + 6 + (v % 3) * 104
        y = oy + (46 if v < 3 else 128)
        painel(d, x, y, 100, 56, PANEL if v == 0 else PANEL2,
               LINE if compativel else RED, 1 if compativel else 2)
        if v == 0:
            d.rectangle([x - 2, y - 2, x + 101, y + 57],
                        outline=CYAN, width=3)
        texto(d, (x + 50, y + 6), "%d. Variacao" % (v % 3 + 1), 13,
              WHITE, ancora="ma", negrito=True)
        texto(d, (x + 50, y + 28), "da base 3+3", 11, GRAY, ancora="ma")
    painel(d, ox + 6, oy + 192, 100, 26, PANEL2, LINE)
    texto(d, (ox + 56, oy + 198), "Voltar (B)", 12, WHITE, ancora="ma")
    painel(d, ox + 110, oy + 192, 204, 26, PANEL2, LINE)
    texto(d, (ox + 212, oy + 198), "Clonar (A)", 12, WHITE, ancora="ma")
    destino = os.path.join(RAIZ, "preview", arquivo)
    img.save(destino)
    print(destino)


if __name__ == "__main__":
    # Mega Charizard X (sprite de forma 003) no X/Y: injeta, sem vermelho.
    render(6, "Charizard", "Mega Charizard X", 3,
           "Pokemon X/Y (save)", True,
           "pagina-forma-mega-charizard-x-xy.png")
    # Rattata de Alola (010) no Black 2 (Gen 5): forma Gen 7, vermelho.
    render(19, "Rattata", "Alolan", 10,
           "Pokemon Black 2 (save)", False,
           "pagina-forma-alolan-black2-contorno-vermelho.png")
    # Charizard Gigantamax (002) no Ultra Sun/Moon: nao clonavel, vermelho.
    render(6, "Charizard", "Gigantamax", 2,
           "Pokemon Ultra Sun/Moon (save)", False,
           "pagina-forma-gigantamax-usum-contorno-vermelho.png")
    # Unown ? sem sprite proprio: base + aviso, vermelho na Gen 2.
    render(201, "Unown", "Unown ?", None,
           "Pokemon Crystal (save)", False,
           "pagina-forma-unown-sem-sprite-proprio.png", aviso_base=True)
