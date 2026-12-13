# Estado Atual do Projeto (`starfox360`)

- **Última atualização:** 2026-12-12
- **Marco atual:** Marco 5 — runtime físico: áudio, VI, PAD, saves e ZLB (planejado; Marco 4 concluído em nível técnico)
- **Ambiente:**
  - Toolchain PowerPC (`~/xsdk-gcc/bin/powerpc-xsdk-elf-gcc` v15.3.0): Validada
  - SDK (`~/tools/x360-sdk`): Compilado (`build/libxsdk.a`, ~3.0MB); headers em `include/xsdk/`
  - OpenCode: MCP `memory` configurado em `.opencode/opencode.json` (grafo local em `.opencode/memory.json`, ignorado no Git)
  - Build filter: `scripts/build_errors.sh` filtra logs de compilação/linkagem
  - Repositório Git: `git@github.com:GabrielHSL/starfox360.git` (`main`)
- **Build (Linux Mint):**
  ```bash
  cd foxhollow-1.0.30
  cmake -S . -B build-xsdk -DCMAKE_TOOLCHAIN_FILE=$HOME/tools/x360-sdk/cmake/xsdk.cmake
  cmake --build build-xsdk
  ```
  Gera `build-xsdk/foxhollow.xex` com o código completo de `libgame.a` (~73.9 MB). O caminho de host (`NOT XSDK`) permanece inalterado.

## Status do Código (Marco 4 — concluído em nível técnico)

### Marco 5 — preparação

- **PAD/XSDK:** `PADInit`, `PADRead` e `PADControlMotor` já mapeiam `XamInputGetState`/`XamInputSetState`; falta clamp, hotplug, calibração, bindings e teste de 4 portas.
- **Áudio/MusyX:** `AIInitDMA`, `AIRegisterDMACallback`, `AIStartDMA`, `fhMusyxConfigure/StartOutput/StopOutput` continuam stubs; falta registrar `XAUDIO_RENDER_DRIVER_CLIENT` e enviar PCM float via `XAudioSubmitRenderDriverFrame`.
- **VI:** `VIInit`, `VIConfigure`, `VIFlush`, `VIWaitForRetrace`, black/copy/filter seguem mínimos; falta retrace real sincronizado ao `xsdk_present_*`, scan mode, field mode e frame pacing.
- **CARD/saves:** `CARDInit`, mount/open/read/write/close são stubs; falta persistência em `game:\saves\` ou arquivo host equivalente, configuração de imagem e autosave.
- **ZLB:** `zlbDecompress` é stub e bloqueia assets compactados; falta implementar o formato `.zlb`/descompressor com tamanho/CRC/heap.
- **THP:** `THPInit`, audio/video decode são stubs; falta streaming de atração/cutscenes e buffers decodificados.
- **OS/thread:** semáforos, mutex, message queues, alarms e heap need host validation; `OSAllocFromHeap`/arena is 64 MiB and bump-only, not freeable.

### Marco 3 — concluído em nível técnico

### DVD/ISO (concluído)

- `port/src/xsdk/dvd_iso.c` implementa o backend legado de leitura direta da ISO:
  - Abre a ISO com `fopen`/`fseek`/`fread` do newlib (caminhos do kernel `game:\...`).
  - Ordem de resolução: `FOXHOLLOW_ISO` (env) → primeira linha de `game:\foxhollow_iso.txt` → candidatos `game:\Star Fox Adventures (USA) (v1.00).iso`, `game:\foxhollow.iso`, e os mesmos nomes sem prefixo (host).
  - Lê o `DVDBB2` em `0x420` (FST position/length), carrega o FST e valida `entryCount`.
  - FST: raiz em `0`, entradas de 12 bytes a partir de `0xC`, tabela de nomes em `0xC + (entryCount-1)*12`; `DVDOpen` resolve por componente com comparação case-insensitive (aceita `/` e `\`, `.` e `..`).
  - `DVDFastOpen` preenche `startAddr`/`length`; `DVDReadAsyncPrio`/`DVDReadPrio` leem em `startAddr + offset` e retornam bytes lidos.
  - Callback assíncrono é enfileirado e executado no próximo `DVDGetDriveStatus`/`DVDGetCommandBlockStatus` (o loop de `DVDRead` do jogo chama `dvdCheckError` → `DVDGetDriveStatus`). Resultado positivo = bytes lidos (compatível com `DvdRead_Callback`).
  - `DVDGetDriveStatus` retorna `DVD_STATE_END`; `DVDCheckDisk` reflete o FST carregado.
- `src/xsdk_main.c` faz um probe de disco: `DVDInit`, abre `/animtest/animcurv.bin`, lê 32 bytes e registra offset/len/bytes em `game:\...log`.
- Teste de host reproduzível: `./foxhollow-1.0.30/tools/xsdk_dvd_hosttest.sh` (usa `FOXHOLLOW_ISO` ou a ISO no diretório pai); valida 5 arquivos (case-insensitive, `audio/data/Music.bin`, `audio/starfoxm.sam`), leitura sync/async, callback adiado e roundtrip entrynum→path.

### Integração XSDK (Marco 2 — concluído)

- **Endianness:** `port/include/foxhollow_compat.h`
  - `fhSwap16/32/64` e `fhSwapU16/U32Array` viram identidade quando `__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__` (PPC/XSDK). Host little-endian mantém `__builtin_bswap*`.
- **CMake (`CMakeLists.txt`), ramo `if (XSDK)`:**
  - `foxhollow_port` (STATIC): shims de `port/` + MAT/VEC do Aurora + stubs XSDK.
  - `musyx` via `add_subdirectory` com `MUSYX_ENABLE_SDL=OFF` e `MUSYX_ENABLE_DEBUGGER=OFF`.
  - `game` (STATIC): 793 TUs de `port/compiling.txt` (`-std=gnu11 -fsigned-char -fcommon -w`, `BUILD_VERSION=0`, `VERSION_GSAE01`, `NDEBUG=1`, `AURORA`, `TARGET_PC`).
- **zlib:** `main/zlb.c` é o único usuário; excluído do alvo e substituído por `port/src/xsdk/zlb_stub.c` (retorna 0, loga indisponibilidade de descompressão).
- **Arquivos XSDK:**
  - `port/src/xsdk/zlb_stub.c`: stub de descompressão.
  - `port/src/xsdk/gx_stub.c`: 113 símbolos GX no-op + `GXNtsc480IntDf`; permite link antes do backend GX→PM4.
  - `port/src/xsdk/runtime_stub.c`: stubs de CARD/AI/AR/ARQ/VI/PAD/THP/OS e `fh*`/`musyxDebugger*` (DVD saiu daqui).
    - Arena estática de 64 MiB + allocator bump (`OSGetArenaHi/Lo`, `OSInitAlloc`, `OSCreateHeap`, `OSAllocFromHeap`, `OSSetCurrentHeap`, `__OSCurrHeap`).
    - Interrupções por contador; `VIWaitForRetrace` apenas incrementa contador.
    - `OSGetTime/OSGetTick` via `KeQuerySystemTime`.
  - `tools/xsdk_linkcheck.sh`: valida o link completo (whole-archive) e lista símbolos indefinidos.

## Resultado de validação

- `libgame.a`: 794 objetos, ~47 MB, sem warnings/erros.
- `libfoxhollow_port.a`: ~403 KB (com `dvd_iso.c`).
- **Link completo (whole-archive) OK:** `./foxhollow-1.0.30/tools/xsdk_linkcheck.sh` → `build-xsdk/linkcheck` (~25 MB ELF), **0 símbolos indefinidos**.
  - Cobre `libgame.a` inteira + `foxhollow_port` + `musyx` + `libxsdk.a` + libstdc++/libc/libm/libgcc.
- **DVD/ISO:** teste de host passou em todos os 5 arquivos e no roundtrip de path; `.xex` inclui `DVDInit`/`DVDOpen`/`DVDReadPrio`, o probe e o link completo de `gameMain`.
- **Diagnóstico de boot:** `fhGameBootDiag` registra no log XSDK `gameMain-enter`, retorno de `init()` e marcos após `OSInit`, `DVDInit`, `VIInit`, `PADInit`, `mmInit` e `init-complete`.
- `port/src/xsdk/dvd_fs.c` implementa o backend final por arquivos extraídos: resolve caminhos case-insensitivamente em `files/`, lê por `fseek/fread`, mantém a API DVD e callbacks positivos.
- **Formato final definido:** a ISO não deve ser usada no console. O build de release extrairá o FST da ISO no host e produzirá uma pasta lançável pela dashboard contendo `default.xex`, `sys/`, `files/` e `saves/`.
- **Extração/pacote implementados:** `tools/extract_gcn_iso.py` extrai 3410 arquivos GSAE01 em uma árvore `sys/`/`files/`/`saves/`; `tools/package_xbox360.py` gera `default.xex` nessa pasta; `tools/validate_xbox360_release.py` valida os arquivos críticos.
- **Pasta preliminar criada:** `foxhollow-1.0.30/Builds/test-preliminar/` (~853 MB), contendo `default.xex` (~75.5 MB), `sys/`, `files/` e `saves/`. É destinada a boot/GPU/log no hardware físico e não a uma versão completa.

## Limitações conhecidas

- Marco 4 concluído em nível técnico: 720p presentation, viewport/cull/z/blend, vertex capture/matrix/attributes/streams, primitive mapping (incluindo quads→triangles), vertex-color/textured fixed shader paths, basic texture upload and CMPR/I formats. Full TEV synthesis and remaining tiled format coverage remain compatibility work.
- CARD/AI/THP continuam stubs: sem save ou vídeo THP. PAD usa XamInputGetState/XamInputSetState com mapping de D-pad, sticks, triggers e botões.
- `zlb` não descomprime (assets `.zlb` ainda não abrem).
- `src/xsdk_main.c` integrado: executa probe de disco e de DVD, registra argc/argv e chama `gameMain(argc, argv)` quando a ISO está presente (ou pode ser bypassado via `game:\\foxhollow_probe.txt`).
- Bootstrap gráfico XSDK: `xsdk_gpu_open()` antes da apresentação e `xsdk_present_open(XSDK_DISPLAY_720P, 2, 1, ...)`; apresentação/GPU são fechadas em todos os caminhos de saída.
- Inicialização runtime: `OSInit`, `DVDInit`, `VIInit`, `PADInit` e `mmInit` possuem marcos de log em `game:oxhollow.log`; `VIWaitForRetrace` registra retraces e `PADInit` informa que o controlador ainda não foi portado.
- O executável completo (`build-xsdk/foxhollow.xex`, ~73.9 MB) linka `libgame.a`, `foxhollow_port`, `musyx` e `libxsdk.a` (linkcheck com 0 símbolos indefinidos).
- O runtime XSDK final usa `dvd_fs.c`; `dvd_iso.c` permanece disponível somente como backend legado de teste/host.
- GOD/CON/PIRS não são gerados pelo SDK atual; a entrega inicial será uma pasta com `default.xex` lançável por Aurora/FSD.
- **Pósfácio de distribuição (depois da conclusão técnica):** criar uma release com código-fonte, scripts de extração e compilação e instruções para que usuários Linux forneçam sua própria ISO, gerem o XEX e montem a pasta lançável. Nenhum asset da ISO será distribuído pelo repositório.

## Próxima ação imediata (Marco 5)

1. Implementar VI real e retrace sincronizado ao `xsdk_present_*`.
2. Conectar MusyX/AI a `XAudioRegisterRenderDriverClient` e `XAudioSubmitRenderDriverFrame`.
3. Completar PAD: clamp, hotplug, calibração, bindings e teste de 4 portas.
4. Implementar CARD/save em `game:\saves\`, incluindo open/read/write/close e testes de persistência.
5. Implementar ZLB e descompressão antes de habilitar assets compactados.
6. Portar THP de vídeo/áudio para os buffers XSDK e medir atratores/cutscenes.
7. Executar hardware test v4/v5, copiar `default.log` e resolver crashes por fase.
