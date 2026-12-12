#!/bin/sh
# Monta o modelo 3D (caixa-e-placa.html, abre no navegador) e tira as fotos de ../imagens. Antes: npm install.
# Uso: sh montar.sh [vistas]
set -e
cd "$(dirname "$0")"
CHROME="${CHROME:-/c/Program Files/Google/Chrome/Application/chrome.exe}"
AQUI="$(pwd -W 2>/dev/null || pwd)"
npx esbuild cena.js --bundle --loader:.svg=text --minify --format=iife --outfile=pacote.js --log-level=error
node -e "const f=require('fs');const h=f.readFileSync('modelo.html','utf8').split('/*CODIGO*/');f.writeFileSync('caixa-e-placa.html',h[0]+f.readFileSync('pacote.js','utf8').replace(/<\/script/g,'<\\\\/script')+h[1])"
for v in ${*:-tras painel fusiveis conjunto aberta placa}; do
    "$CHROME" --headless=new --use-angle=swiftshader --enable-unsafe-swiftshader --user-data-dir="$AQUI/perfil" \
        --window-size=1600,1000 --virtual-time-budget=6000 --screenshot="$AQUI/../imagens/$v.png" \
        "file:///$AQUI/caixa-e-placa.html?v=$v" 2>/dev/null
done
