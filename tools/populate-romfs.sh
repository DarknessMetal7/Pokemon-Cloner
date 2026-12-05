#!/bin/sh
# Popula romfs/personal/ com as tabelas Personal do PKSM-Core.
# Uso (na raiz do repo, com o submódulo clonado):
#   ./tools/populate-romfs.sh
# O GitHub Actions faz o mesmo passo no workflow
# (.github/workflows/build.yml, "Copiar dados personal do core
# p/ romfs"), sempre ANTES do make.
set -e
cd "$(dirname "$0")/.."
if [ ! -d core/personals ]; then
  echo "ERRO: submódulo core/ não clonado."
  echo "Clone com: git clone --recursive <url-do-repo>"
  echo "Ou, num clone existente: git submodule update --init --recursive"
  exit 1
fi
mkdir -p romfs/personal
cp core/personals/* romfs/personal/
echo "OK: $(ls romfs/personal | wc -l) arquivos em romfs/personal/:"
ls romfs/personal
