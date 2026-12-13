# Estado Atual do Projeto (`starfox360`)

- **Última atualização:** 2026-12-12
- **Marco atual:** Marco 2 — Integração de `game`/`port` sob `__XSDK__` (em andamento)
- **Ambiente:**
  - Toolchain PowerPC (`~/xsdk-gcc/bin/powerpc-xsdk-elf-gcc` v15.3.0): Validada
  - SDK (`~/tools/x360-sdk`): Compilado (`build/libxsdk.a`, ~3.0MB)
  - Headers do SDK (`~/tools/x360-sdk/include/xsdk/`): Mapeados (`gpu.h`, `kernel.h`, `display.h`, `thread.h`, `log.h`, etc.)
  - Repositório Git: Sincronizado via SSH (`main`)
- **Status do Código:**
  - Caminho de host (`NOT XSDK`) permanece inalterado.
  - `CMakeLists.txt`: ramo `if (XSDK)` monta `foxhollow_port`, `musyx` (SDL/debugger OFF) e `game` antes de qualquer dependência de host.
  - Endianness: `fhSwap16/32/64` e `fhSwapU16/U32Array` em `foxhollow_compat.h` viram identidade em Big-Endian (`__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__`, caso do PPC/XSDK).
  - `foxhollow_port` (13 fontes): `aram/cache/config/menu/quit/data_gen/endian/math/os_font/os_msg/os_stopwatch/os_thread/ppc` compilam sob XSDK.
  - `musyx` compila sob XSDK (`MUSYX_ENABLE_SDL=OFF`, `MUSYX_ENABLE_DEBUGGER=OFF`).
  - `game`: 793 TUs de `port/compiling.txt` + `port/src/xsdk/zlb_stub.c` compilam limpas (794 objetos, `libgame.a` ~47MB, 0 warnings).
  - `zlb.c` (único usuário de zlib) substituído por stub XSDK; descompressão ainda indisponível.
  - Bring-up: `build-xsdk/foxhollow.xex` (528 KB, XEX2, ELF32 PPC MSB) gera logs em `game:\foxhollow.log`.
- **Link completo (diagnóstico `--whole-archive`):**
  - `libgame.a` inteira + `foxhollow_port` + `musyx` + `libxsdk.a`: **265 símbolos indefinidos**, todos de runtime Aurora ainda não portado.
  - Grupos: GX (~150), MAT/VEC (`C_MTX*`/`C_VEC*`/`PSVEC*`), DVD (15), CARD (17), AI (11), AR/ARQ, OS, PAD, VI, THP, debugger MusyX.
- **Próxima ação imediata:**
  1. Adicionar `extern/aurora/lib/dolphin/mtx/*.c` (C puro) ao alvo XSDK para resolver `C_MTX*`/`C_VEC*`/`PSVEC*`.
  2. Criar shims XSDK de runtime (`port/src/xsdk/`) para DVD/CARD/AI/VI/PAD/OS/AR/THP e GX, com stubs logados, até o link completo fechar sem símbolos indefinidos.
  3. Conectar `gameMain` a um entrypoint XSDK e depois portar GX→`xsdk/gpu.h` (PM4) e DVD→leitura da ISO.
  4. Conectar `port/src/musyx_output.c` à API de áudio do SDK (`XAudioRegisterRenderDriverClient`/`XAudioSubmitRenderDriverFrame`).
