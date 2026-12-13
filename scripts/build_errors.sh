#!/usr/bin/env bash
set -euo pipefail

LOG_FILE="${1:-/tmp/starfox360_build.log}"
MAX_LINES="${2:-45}"

if [ ! -f "$LOG_FILE" ]; then
  echo "Arquivo de log nao encontrado: $LOG_FILE"
  exit 1
fi

echo "=== Resumo de erros/undefined references ($LOG_FILE) ==="
grep -E "(error:|undefined reference to|fatal error:|warning:.*endian|warning:.*cast)" "$LOG_FILE" | head -n "$MAX_LINES" || echo "Nenhum erro/aviso filtrado encontrado."
