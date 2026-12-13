# Estado Atual do Projeto (`starfox360`)

- **Última atualização:** 2026-12-12
- **Marco atual:** Marco 1 — Análise da base Foxhollow, adaptação de build e primeiro `.xex` (concluído para o bring-up)
- **Ambiente:**
  - Toolchain PowerPC (`~/xsdk-gcc/bin/powerpc-xsdk-elf-gcc` v15.3.0): Validada
  - SDK (`~/tools/x360-sdk`): Compilado (`build/libxsdk.a`, ~3.0MB)
  - Headers do SDK (`~/tools/x360-sdk/include/xsdk/`): Mapeados (`gpu.h`, `kernel.h`, `display.h`, `thread.h`, `log.h`, etc.)
  - Repositório Git: Sincronizado via SSH (`main`)
- **Status do Código:**
  - Base `foxhollow-1.0.30` analisada (`CMakeLists.txt`, `src/main.c`, `extern/aurora`, `extern/musyx`).
  - `CMakeLists.txt` agora detecta `XSDK` e desvia do caminho de host (Aurora/Dawn, SDL3, CURL, ZLIB, borealis, musyx, splash) antes de qualquer `FetchContent`.
  - Criado `src/xsdk_main.c`: bring-up de diagnóstico que grava em `game:\foxhollow.log` (versão, build, endianness, memória, presença da ISO) e encerra.
  - Build validado: `cmake -S . -B build-xsdk -DCMAKE_TOOLCHAIN_FILE=$HOME/tools/x360-sdk/cmake/xsdk.cmake && cmake --build build-xsdk` gera `build-xsdk/foxhollow.xex` (ELF32 PowerPC MSB, XEX2).
  - Caminho de host (`NOT XSDK`) permanece inalterado.
- **Próxima ação imediata (Marco 2):**
  1. Integrar `game` e `port` sob `__XSDK__` (começar por `game_endian.c` e `foxhollow_compat.h`, garantindo identidade em Big-Endian).
  2. Definir/portar backends do Aurora (`aurora::core`, `dvd`, `os`, `pad`, `vi`, `gx`) sobre `libxsdk.a`, ou stub modular sob `if (XSDK)`.
  3. Conectar `port/src/musyx_output.c` à API de áudio do SDK (`XAudioRegisterRenderDriverClient`/`XAudioSubmitRenderDriverFrame`).
