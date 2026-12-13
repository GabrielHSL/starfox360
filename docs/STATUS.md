# Estado Atual do Projeto (`starfox360`)

- **Ultima atualizacao:** 2026-12-12
- **Marco atual:** Marco 1 — Analise da base Foxhollow, adaptacao de build e primeiro `.xex`
- **Ambiente:**
  - Toolchain PowerPC (`~/xsdk-gcc/bin/powerpc-xsdk-elf-gcc` v15.3.0): Compilada e validada
  - SDK (`~/tools/x360-sdk`): Clonado (verificar/gerar `build/libxsdk.a` antes do link)
  - OpenCode: `.opencode/opencode.json` configurado com MCP `memory` (`@modelcontextprotocol/server-memory`)
  - Script utilitario: `scripts/build_errors.sh` criado para filtrar logs de build
  - Repositorio Git: Sincronizado via SSH em `git@github.com:GabrielHSL/starfox360.git` (`main`)
- **Status do Codigo:** Base `foxhollow-1.0.30` intacta; nenhuma alteracao de codigo-fonte aplicada ainda.
- **Proxima acao imediata:**
  1. Confirmar se `~/tools/x360-sdk/build/libxsdk.a` existe (rodar `make` em `~/tools/x360-sdk` se precisar).
  2. Executar a Primeira Etapa de `PROMPT_INICIAL_OPENCODE.txt`: mapear headers do `x360-sdk`, listar dependencias incompativeis (`CURL`, backend Aurora/MusyX, endianness) e definir o plano do primeiro `.xex`.
