#!/bin/sh
# Gera a biblioteca, o esquemático e o PDF dele, roda o ERC e confere as ligações. Uso: sh gerador/gerar.sh
set -e
export KICAD="${KICAD:-C:/Users/$USERNAME/AppData/Local/Programs/KiCad/10.0}"
cd "$(dirname "$0")"
export PYTHONDONTWRITEBYTECODE=1
python -X utf8 biblioteca.py
python -X utf8 esquematico.py
cd ..
"$KICAD/bin/kicad-cli.exe" sch erc --severity-all --exit-code-violations -o erc.rpt colmeia.kicad_sch >/dev/null
grep "ERC messages" erc.rpt
"$KICAD/bin/kicad-cli.exe" sch export netlist -o colmeia.net colmeia.kicad_sch >/dev/null
python -X utf8 gerador/conferir.py colmeia.net "$KICAD"
"$KICAD/bin/kicad-cli.exe" sch export pdf -o esquematico.pdf colmeia.kicad_sch >/dev/null
