#!/bin/sh
# Checagem de sintaxe no PC (stubs em tools/stubs/, mesmos da Pokedex).
# Os stubs NAO sao as headers reais do devkitARM e NAO compilam o app
# de verdade - o build real e o GitHub Actions (build.yml).
# pksmcore_wrap.cpp fica fora (precisa do PKSM-Core); a interface C
# dele (pksmcore_wrap.h) e conferida via savefile.c/main.c.
set -e
cd "$(dirname "$0")/.."
echo "== sintaxe (gcc -fsyntax-only, stubs) =="
for f in source/main.c source/builds_db.c source/sprite.c \
         source/lodepng.c source/savefile.c source/clone_data.c \
         source/bgm.c source/logo_som.c; do
    echo "--- $f"
    gcc -fsyntax-only -std=gnu11 -Wall -Wextra -I tools/stubs -I source "$f"
done
echo "== sprites embutidos (zip) =="
python3 - <<'PY'
import zipfile
z = zipfile.ZipFile("tools/sprites.zip")
nomes = z.namelist()
base = [n for n in nomes if n.startswith("sprites/") and "/formas/" not in n]
formas = [n for n in nomes if n.startswith("sprites/formas/")]
assert len(base) == 1025 and base[0] == "sprites/0001.png" \
    and base[-1] == "sprites/1025.png", len(base)
assert len(formas) == 289, len(formas)
print("sprites.zip: 1025 base + 289 formas OK")
PY
echo "== base 3+3 (builds.bin) =="
python3 - <<'PY'
import hashlib, struct, zlib
b = open("romfs/builds/builds.bin", "rb").read()
assert b[:4] == b"PKVB" and len(b) == 1123980, len(b)
off_dic, off_rec, crc = struct.unpack("<III", b[24:36])
assert zlib.crc32(b[off_rec:] + b[off_dic:off_rec]) & 0xFFFFFFFF == crc
print("builds.bin: %d bytes, CRC %08x OK" % (len(b), crc))
print("sha256", hashlib.sha256(b).hexdigest())
PY
echo "== regressao (ordem de saida) =="
python3 - <<'PYEOF'
main = open("source/main.c").read()
fim = main[main.rindex("builds_db_fechar();"):]
assert fim.index("bgm_exit();") < fim.index("C2D_Fini();"), "bgm antes do citro"
assert fim.index("romfsExit();") < fim.index("C2D_Fini();"), "romfs antes do citro"
print("OK: bgm/romfs desligam antes do citro2d/citro3d")
save = open("source/savefile.c").read()
assert save.count("rename(tmp,") == 2  # escrita do save + copia backup/restore
print("OK: escrita e copia backup/restore via tmp+rename")
# Splash logo Team Darkness Metal: logo AO FIM do .t3s (indice 2,
# sem deslocar top=0/bottom=1), antes da BGM/UI, ~144 quadros,
# nao pulavel, HOME via aptMainLoop, falha da logo nao impede o app.
t3s = [l.strip() for l in open("gfx/sprites.t3s") if l.strip()
       and not l.startswith("--")]
assert t3s == ["top.png", "bottom.png", "logo_team.png"], t3s
assert main.index("sair = splashLogoTeam();") < main.index("bgm_init();")
assert main.index("sair = splashLogoTeam();") < main.index("drawUI();\n    }")
splash = main[main.index("static int splashLogoTeam"):
              main.index("int main(")]
assert "frame < 144" in splash and "aptMainLoop()" in splash
assert "hidKeysDown()" in splash and "if (!logoOk" in splash
print("OK: splash logo_team indice 2, antes de BGM/UI, 144 quadros")
PYEOF
# Som oficial da logo (riff aprovado 2026-12-29): embutido
# 22050 Hz, toca na logo, para antes da BGM, falha silenciosa.
python3 -c "
main=open('source/main.c').read(); som=open('source/logo_som.c').read(); dados=open('source/logo_som_data.h').read()
assert 'logo_som_tocar();' in main and 'logo_som_parar();' in main
assert main.index('logo_som_tocar();') < main.index('logo_som_parar();')
assert 'LOGO_SOM_VOLUME 0.55f' in som and 'ndspExit();' in som
assert 'dspfirm.cdc' in som and '22050 Hz' in dados
efeito=open('source/logo_efeito.h').read()
assert 'logo_efeito_escala' in main and 'logo_efeito_alfa' in main and 'logo_efeito_brilho' in main
assert '0.958f' in efeito and 'escala > 1.0f ? 1.0f' in efeito
print('  ok som/efeito da logo: riff, fade/zoom/brilho, parar antes da BGM')
"
echo "OK"

# Intro desenvolvedora (2026-12-30): etapa "Team Darkness Metal
# Apresenta" (90 quadros) antes da logo com riff; intro inteira
# NAO pulavel (botao/toque consumido), HOME via aptMainLoop.
python3 -c "
main=open('source/main.c').read(); efeito=open('source/logo_efeito.h').read()
assert 'LOGO_APRESENTA_QUADROS 90' in efeito and 'logo_apresenta_alfa' in main
assert main.index('\"Apresenta\"') < main.index('logo_som_tocar();')
assert 'hidKeysDown() != 0) break' not in main and 'para pular' not in main
print('  ok intro: Apresenta 90q + logo 144q nao pulavel, riff depois do texto')
"
