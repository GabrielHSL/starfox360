# Estado Atual do Projeto (`starfox360`)

- **Última atualização:** 2026-12-12
- **Marco atual:** Marco 1 — Análise da base Foxhollow, adaptação de build e primeiro `.xex`
- **Ambiente:**
  - Toolchain PowerPC (`~/xsdk-gcc/bin/powerpc-xsdk-elf-gcc` v15.3.0): Compilada e validada
  - SDK (`~/tools/x360-sdk`): Clonado (verificar/gerar `build/libxsdk.a` antes do link)
  - Repositório Git: Sincronizado via SSH em `git@github.com:GabrielHSL/starfox360.git` (`main`)
  - Agentes configurados: Gemini CLI (`GEMINI.md` -> `AGENTS.md`) e OpenCode
- **Status do Código:** Base `foxhollow-1.0.30` intacta; nenhuma alteração de código-fonte aplicada ainda.
- **Próxima ação imediata:**
  1. Verificar se `~/tools/x360-sdk/build/libxsdk.a` existe (rodar `make` em `~/tools/x360-sdk` se necessário).
  2. Executar a Primeira Etapa definida em `PROMPT_INICIAL_OPENCODE.txt`: mapear headers do `x360-sdk`, levantar dependências incompatíveis do Foxhollow (`CURL`, backend Aurora/SDL, MusyX, endianness) e estruturar o plano de build para gerar o primeiro `.xex`.
