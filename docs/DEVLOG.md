# Devlog — Star Fox Adventures Xbox 360 Port

## [2026-12-12] Setup inicial do ambiente e estrutura de continuidade
- **Ferramentas:** GCC 15.3.0 (`powerpc-xsdk-elf-gcc`), `openpak/x360-sdk`, Gemini CLI e OpenCode.
- **Decisões tomadas:**
  - Repositório configurado em `/home/gabriel/Documentos/starfox360` com `.gitignore` excluindo ISOs e artefatos de build.
  - Link simbólico `GEMINI.md -> AGENTS.md` criado para manter regras únicas entre Gemini CLI e OpenCode.
  - Criados `docs/STATUS.md` (estado vivo de curto prazo) e `docs/DEVLOG.md` (histórico técnico) para permitir alternância de modelos sem perda de contexto.

## [2026-12-12] Diagnóstico da Primeira Etapa e Compilação da `libxsdk.a`
- **Validação da Toolchain & SDK:**
  - Compilador `powerpc-xsdk-elf-gcc` v15.3.0 verificado em `~/xsdk-gcc/bin/`.
  - Biblioteca estática `~/tools/x360-sdk/build/libxsdk.a` compilada com sucesso (`make -C /home/gabriel/tools/x360-sdk build/libxsdk.a`), gerando um arquivo de ~3.0MB com primitivas de kernel, GPU, áudio XAudio2/render driver, threads e filesystem (`game:\`, `cache:\`).
- **Mapeamento de Headers do SDK:**
  - `xsdk/gpu.h`, `xsdk/kernel.h`, `xsdk/display.h`, `xsdk/thread.h`, `xsdk/log.h`, `xsdk/shader.h`, `xsdk/texture.h`, `xsdk/present.h`, `xsdk/splash.h`, `xsdk/xsc.h`.
- **Análise da Base Foxhollow (`foxhollow-1.0.30`):**
  - Inspecionados `CMakeLists.txt`, `src/main.c` e subsistemas em `extern/aurora` e `extern/musyx`.
  - Identificados pontos de adaptação obrigatórios para `__XSDK__`: substituição/isolamento de `CURL`, SDL3 (`SDL_video`, `SDL_filesystem`), backend gráfico Dawn/WebGPU do Aurora e inicialização do jogo voltada ao ambiente bare-metal PowerPC Big-Endian do Xbox 360.

## [2026-12-12] Marco 1 — Build CMake XSDK e primeiro `.xex`
- **Diagnóstico do configure:**
  - `cmake` com `xsdk.cmake` sem ramo dedicado tentava baixar/depender de abseil, xxhash, fmt, zlib, libpng, Freetype, imgui, sqlite3, zstd, Dawn/glslang e Tracy via `FetchContent` (host), incompatível com cross-compile e com `CMAKE_FIND_ROOT_PATH_MODE_* = ONLY`.
- **Decisão técnica:**
  - Adicionado desvio antecipado em `CMakeLists.txt`: `if (XSDK)` cria um alvo de bring-up e faz `return()` antes de `add_subdirectory`/`find_package` de host. O caminho `NOT XSDK` permanece intacto.
  - Criado `src/xsdk_main.c` (diagóstico): grava em `game:\foxhollow.log` versão, data/hora de build, tamanho de ponteiro, endianness, `ExLoadedImageName`, estatísticas de memória (`MmQueryStatistics`) e presença da ISO; dorme 1s e sai.
- **Resultado de build (Linux Mint):**
  - `cmake -S . -B build-xsdk -DCMAKE_TOOLCHAIN_FILE=$HOME/tools/x360-sdk/cmake/xsdk.cmake` configura sem rede.
  - `cmake --build build-xsdk` gera `build-xsdk/foxhollow.xex` (528 KB, XEX2, ELF32 PowerPC Big-Endian, `xsdk_add_xex` empacotado).
  - `xenia_scan` reportou 3 instruções não suportadas em `_dtoa_r`/`plan_values` (newlib), sem impacto no empacotamento.
- **Próximo marco:** integrar `game`/`port`/`musyx` sob `__XSDK__`, portando os backends Aurora para `libxsdk.a`.
