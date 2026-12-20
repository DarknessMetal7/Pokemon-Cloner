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
         source/bgm.c; do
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
PYEOF
echo "OK"
