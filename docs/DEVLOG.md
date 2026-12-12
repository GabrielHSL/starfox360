# Devlog — Star Fox Adventures Xbox 360 Port

## [2026-12-12] Setup inicial do ambiente e estrutura de continuidade
- **Ferramentas:** GCC 15.3.0 (`powerpc-xsdk-elf-gcc`), `openpak/x360-sdk`, Gemini CLI e OpenCode.
- **Decisões tomadas:**
  - Repositório configurado em `/home/gabriel/Documentos/starfox360` com `.gitignore` excluindo ISOs e artefatos de build.
  - Link simbólico `GEMINI.md -> AGENTS.md` criado para manter regras únicas entre Gemini CLI e OpenCode.
  - Criados `docs/STATUS.md` (estado vivo de curto prazo) e `docs/DEVLOG.md` (histórico técnico) para permitir alternância de modelos sem perda de contexto.
