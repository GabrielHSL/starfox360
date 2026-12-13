# Estado Atual do Projeto (`starfox360`)

- **Última atualização:** 2026-12-12
- **Marco atual:** Marco 2 — Integração `game`/`port`/`musyx` sob `__XSDK__` e link completo do jogo (concluído)
- **Ambiente:**
  - Toolchain PowerPC (`~/xsdk-gcc/bin/powerpc-xsdk-elf-gcc` v15.3.0): Validada
  - SDK (`~/tools/x360-sdk`): Compilado (`build/libxsdk.a`, ~3.0MB)
  - Headers do SDK (`~/tools/x360-sdk/include/xsdk/`): Mapeados (`gpu.h`, `kernel.h`, `display.h`, `thread.h`, `log.h`, etc.)
  - Repositório Git: Sincronizado via SSH (`main`)
- **Build (Linux Mint):**
  ```bash
  cd foxhollow-1.0.30
  cmake -S . -B build-xsdk -DCMAKE_TOOLCHAIN_FILE=$HOME/tools/x360-sdk/cmake/xsdk.cmake
  cmake --build build-xsdk
  ```
  Gera `build-xsdk/foxhollow.xex` (bring-up, 528 KB). O caminho de host (`NOT XSDK`) permanece inalterado.

## Status do Código (Marco 2)

- **Endianness:** `port/include/foxhollow_compat.h`
  - `fhSwap16/32/64` e `fhSwapU16/U32Array` viram identidade quando `__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__` (PPC/XSDK). Host little-endian mantém `__builtin_bswap*`.
- **CMake (`CMakeLists.txt`), ramo `if (XSDK)`:**
  - `foxhollow_port` (STATIC): shims de `port/` + MAT/VEC do Aurora + stubs XSDK.
  - `musyx` via `add_subdirectory` com `MUSYX_ENABLE_SDL=OFF` e `MUSYX_ENABLE_DEBUGGER=OFF`.
  - `game` (STATIC): 793 TUs de `port/compiling.txt` (`-std=gnu11 -fsigned-char -fcommon -w`, `BUILD_VERSION=0`, `VERSION_GSAE01`, `NDEBUG=1`, `AURORA`, `TARGET_PC`).
- **zlib:** `main/zlb.c` é o único usuário; excluído do alvo e substituído por `port/src/xsdk/zlb_stub.c` (retorna 0, loga indisponibilidade de descompressão).
- **Arquivos XSDK novos:**
  - `port/src/xsdk/zlb_stub.c`: stub de descompressão.
  - `port/src/xsdk/gx_stub.c`: 113 símbolos GX sem efeito (no-op) + `GXNtsc480IntDf`; permite link antes do backend GX→PM4.
  - `port/src/xsdk/runtime_stub.c`: stubs de DVD/CARD/AI/AR/ARQ/VI/PAD/THP/OS e `fh*`/`musyxDebugger*`.
    - Arena estática de 64 MiB + alocador bump (`OSGetArenaHi/Lo`, `OSInitAlloc`, `OSCreateHeap`, `OSAllocFromHeap`, `OSSetCurrentHeap`, `__OSCurrHeap`).
    - Interrupções por contador; `VIWaitForRetrace` apenas incrementa contador.
    - `OSGetTime/OSGetTick` via `KeQuerySystemTime`.
  - `tools/xsdk_linkcheck.sh`: valida o link completo (whole-archive) e lista símbolos indefinidos.

## Resultado de validação

- `libgame.a`: 794 objetos, ~47 MB, sem warnings/erros.
- `libfoxhollow_port.a`: ~403 KB.
- **Link completo (whole-archive) OK:** `./tools/xsdk_linkcheck.sh` → `build-xsdk/linkcheck` (~25 MB ELF), **0 símbolos indefinidos**.
  - Cobre `libgame.a` inteira + `foxhollow_port` + `musyx` + `libxsdk.a` + libstdc++/libc/libm/libgcc.
- O `.xex` de bring-up continua pequeno porque só `src/xsdk_main.c` referencia `foxhollow_port`; as TU de stub/jogo só entram quando forem referenciadas.

## Limitações conhecidas

- `gx_stub.c` não renderiza: todo o GX é no-op. Falta o backend GX→`xsdk/gpu.h` (PM4).
- DVD/CARD/AI/PAD/THP são stubs: nenhum asset é lido da ISO; sem áudio, input ou save.
- `zlb` não descomprime.
- `src/xsdk_main.c` ainda é o bring-up; **`gameMain` não é chamado** (jogo não roda de fato).

## Próxima ação imediata (Marco 3)

1. Criar entrypoint XSDK equivalente a `src/main.c` que chama `gameMain(argc, argv)` e `fpSplash`/config sem Aurora/SDL.
2. Implementar DVD/ISO (`DVDOpen`/`DVDReadPrio`/`DVDFastOpen` etc.) lendo `Star Fox Adventures (USA) (v1.00).iso` (`GSAE01`, revision 0) e o FST.
3. Portar GX para `xsdk/gpu.h` (PM4): começar por vertex/tev/estado e um present simples (`xsdk/display.h`/`present.h`).
4. Conectar `port/src/musyx_output.c` a `XAudioRegisterRenderDriverClient`/`XAudioSubmitRenderDriverFrame`.
5. Ligar PAD ao input do SDK e VI à apresentação; medir desempenho no console físico (`game:\foxhollow.log`).
