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

## [2026-12-12] Marco 2 — Integração endianness, port, musyx e `libgame.a` sob XSDK
- **Endianness:**
  - PPC/XSDK define `__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__` (verificado com `powerpc-xsdk-elf-gcc -dM -E`). `fhSwap16/32/64` e `fhSwapU16/U32Array` passam a ser identidade nesse caso; host little-endian mantém `__builtin_bswap*`.
- **CMake (ramo XSDK):**
  - `foxhollow_port` (STATIC) agrega shims de `port/` já portáveis; `AURORA`/`TARGET_PC` para reutilizar os headers `dolphin/*` do Aurora.
  - `add_subdirectory(extern/musyx EXCLUDE_FROM_ALL)` com `MUSYX_ENABLE_SDL=OFF` e `MUSYX_ENABLE_DEBUGGER=OFF`.
  - `game` (STATIC) compila cada caminho de `port/compiling.txt` (793 TUs) com `-std=gnu11 -fsigned-char -fcommon -w`, `BUILD_VERSION=0`, `VERSION_GSAE01`, `NDEBUG=1`.
- **zlib:**
  - `main/zlb.c` é o único usuário de zlib. Excluído do alvo e substituído por `port/src/xsdk/zlb_stub.c` (retorna 0, loga indisponibilidade).
- **Resultado de build:**
  - `libgame.a`: 794 objetos, ~47MB, sem warnings/erros.
  - Link de diagnóstico (`--whole-archive`): 265 símbolos indefinidos, todos de runtime Aurora (GX, DVD, CARD, AI, VI, PAD, OS, AR/ARQ, THP, MAT/VEC, debugger MusyX). Define a ordem dos próximos shims.
- **Próximo passo:** shims de runtime XSDK e MAT/VEC do Aurora para fechar o link completo.

## [2026-12-12] Marco 2 — Link completo do jogo sob XSDK
- **MAT/VEC:** adicionados `extern/aurora/lib/dolphin/mtx/{mtx,mtx44,mtxstack,mtxvec,quat,vec}.c` (C puro) ao `foxhollow_port`; resolve `C_MTX*`, `C_VEC*`, `PSVEC*`.
- **GX:** como o backend Aurora usa C++/WebGPU e a plataforma usa `TARGET_PC`, foi criado `port/src/xsdk/gx_stub.c` com 113 símbolos GX no-op (assinaturas extraídas dos headers `dolphin/gx/*.h`) e `GXNtsc480IntDf`. `port/src/gx_shim.c` (draw sync, `GXNtsc480Prog`, cull swap) continua ativo.
- **Runtime:** criado `port/src/xsdk/runtime_stub.c`:
  - Alocador: arena estática de 64 MiB em `.bss` + bump allocator ligado a `OSGetArenaHi/Lo`, `OSInitAlloc`, `OSCreateHeap`, `OSAllocFromHeap`, `OSSetCurrentHeap`, `__OSCurrHeap`.
  - `OSDisable/Enable/RestoreInterrupts` por contador; `VIWaitForRetrace` incrementa contador; `OSGetTime/OSGetTick` via `KeQuerySystemTime` (evita busy-wait infinito).
  - Stubs `return 0`/no-op para DVD, CARD, AI, AR/ARQ, VI (exceto retrace), PAD, THP, `fhAIGetDMAStartAddr`, `fhAIPrepareStream`, `fhControls*`, `fhMusyx*`, `fhNoteMapLoaded` e `musyxDebugger*`.
- **Descoberta:** `dolphin/gx/GXLighting.h` do `port/include` sombreia o do Aurora e declara `GXGetLightAttnK(GXLightObj*, ...)` (não-const); stub ajustado. `ARQRequest`/`ARQCallback` vêm de `<dolphin/arq.h>`.
- **Validação:** `tools/xsdk_linkcheck.sh` faz link `--whole-archive` de `libgame.a` + `foxhollow_port` + `musyx` + `libxsdk.a`; resultado **0 símbolos indefinidos** (`build-xsdk/linkcheck`, ~25 MB ELF). O `.xex` de bring-up segue em 528 KB.
- **Próximo passo (Marco 3):** entrypoint XSDK chamando `gameMain`, DVD/ISO real, GX→PM4 e áudio XAudio.

## [2026-12-12] Reconciliacao do STATUS e seed do MCP memory
- **Problema:** o commit `9b66314` sobrescreveu `docs/STATUS.md` com um estado antigo ("Marco 1", "nenhuma alteracao"), contradizendo o historico (commits `2c1fd2a`/`2d96fc6`) e o `docs/DEVLOG.md`.
- **Acao:** `docs/STATUS.md` restaurado para o estado real (Marco 2 concluido, link completo com 0 simbolos indefinidos) e acrescentado das notas de ambiente (MCP `memory`, `scripts/build_errors.sh`).
- **Validacao:** `foxhollow-1.0.30/tools/xsdk_linkcheck.sh` reexecutado com sucesso (`build-xsdk/linkcheck`, 0 indefinidos).
- **MCP memory:** criadas 8 entidades (Projeto, Toolchain, Build, Endianness, Stubs, Marco 2, Proximo marco 3, Config MCP) e 9 relacoes em `.opencode/memory.json` (ignorado no Git), para reduzir releitura de arquivos grandes nas proximas sessoes.

## [2026-12-12] Configuracao de MCP e economia de tokens para OpenCode
- **Arquivos criados/atualizados:** `.opencode/opencode.json`, `scripts/build_errors.sh`, `.gitignore`, `AGENTS.md`, `docs/STATUS.md`.
- **Decisoes tomadas:**
  - Adicionado apenas o MCP `memory` com arquivo local em `.opencode/memory.json` (ignorado no Git) para nao sobrecarregar o contexto com dezenas de schemas de ferramentas de outros MCPs.
  - Criado `scripts/build_errors.sh` para reduzir o volume de saida de `make`/`powerpc-xsdk-elf-gcc` durante o ciclo de compilacao e linkagem.
