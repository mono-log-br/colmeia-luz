#!/bin/sh
# Monta o modelo 3D da caixa com a placa dentro (caixa.html; teclas 1, 2 e 3 trocam a vista) e tira as imagens. Antes:
# npm install, node caixa.mjs e posicionar.py.
set -e
cd "$(dirname "$0")"
CHROME="${CHROME:-/c/Program Files/Google/Chrome/Application/chrome.exe}"
KICAD="${KICAD:-/c/Users/$USERNAME/AppData/Local/Programs/KiCad/10.0}"
AQUI="$(pwd -W 2>/dev/null || pwd)"
"$KICAD/bin/kicad-cli" pcb export vrml --force --units mm --user-origin 50x50mm -o placa.wrl ../4-canais/colmeia.kicad_pcb >/dev/null
npx esbuild cena.js --bundle --loader:.stl=binary --loader:.wrl=text --minify --format=iife --outfile=pacote.js --log-level=error
node -e "const f=require('fs');f.writeFileSync('caixa.html','<!DOCTYPE html><meta charset=utf-8><title>Caixa da placa de 4 canais</title><style>body{margin:0;overflow:hidden}</style><body><script>'+f.readFileSync('pacote.js','utf8').replace(/<\/script/g,'<\\\\/script')+'</script>')"
for v in fechada fundo aberta; do
    "$CHROME" --headless=new --use-angle=swiftshader --enable-unsafe-swiftshader --user-data-dir="$AQUI/perfil" \
        --window-size=1500,950 --virtual-time-budget=8000 --screenshot="$AQUI/../imagens/caixa-$v.png" \
        "file:///$AQUI/caixa.html?v=$v" 2>/dev/null
done
