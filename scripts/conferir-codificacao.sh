#!/usr/bin/env bash
# Confere que todo arquivo de texto do repositório é UTF-8 sem BOM e com LF (o .editorconfig). Sai com erro e
# lista os que não forem.
set -euo pipefail
cd "$(dirname "$0")/.."

erros=0
while IFS= read -r -d '' arquivo; do
    # Só texto (o grep -I pula binários).
    grep -Iq . "$arquivo" || continue
    if head -c 3 "$arquivo" | grep -q $'\xEF\xBB\xBF'; then
        echo "com BOM: $arquivo"
        erros=1
    fi
    if grep -q $'\r' "$arquivo"; then
        echo "com CR (use LF): $arquivo"
        erros=1
    fi
    if ! iconv -f UTF-8 -t UTF-8 "$arquivo" > /dev/null 2>&1; then
        echo "não é UTF-8: $arquivo"
        erros=1
    fi
done < <(git ls-files -z --cached --others --exclude-standard)
exit "$erros"
