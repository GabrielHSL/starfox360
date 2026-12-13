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

## [2026-12-12] Marco 3 — DVD/ISO real no XSDK
- **Contexto:** os stubs de DVD retornavam 0, impedindo qualquer leitura de asset. Aurora usa `nod` (C++) para o FST, inviável no ramo XSDK.
- **Implementacao:** `port/src/xsdk/dvd_iso.c` (C, newlib stdio):
  - Abertura da ISO por `FOXHOLLOW_ISO` (env) → `game:\foxhollow_iso.txt` (primeira linha) → candidatos `game:\Star Fox Adventures (USA) (v1.00).iso` / `game:\foxhollow.iso` / nomes relativos.
  - `DVDInit` lê `DVDBB2` em `0x420`: `FSTPosition` (`+4`) e `FSTLength` (`+8`); carrega FST e valida contagem.
  - Layout do FST (confirmado na ISO GSAE01): raiz de 12 bytes em `0`, `entryCount` no word `+8`; entradas de 12 bytes em `0xC + (i-1)*12`; nomes em `0xC + (entryCount-1)*12 + nameOffset`. Arquivo = `name/type`, `offset`, `length`; diretório = `name/type`, `parent`, `next`.
  - `DVDConvertPathToEntrynum` percorre componentes case-insensitive, aceita `/` e `\`, `.` e `..`; `DVDFastOpen` grava `startAddr`/`length`; leitura usa `startAddr + offset`.
  - Mapa `entry→parent` pré-computado (o FST não guarda parent de arquivo) para `DVDConvertEntrynumToPath`.
  - Callback assíncrono é enfileirado e drenado em `DVDGetDriveStatus`/`DVDGetCommandBlockStatus`; `DVDRead` do jogo já chama `dvdCheckError` no loop interno. Resultado do callback = bytes lidos (positivo), compatível com o comportamento observado no Aurora e no `DvdRead_Callback`.
- **Validacao de host:** `tools/xsdk_dvd_hosttest.sh` compila `tools/dvd_host_test.c` com `-DTARGET_PC -DAURORA -DFH_DVD_HOST_TEST`; abre e lê `/animtest/animcurv.bin`, `animtest/ANIMCURV.bin`, `/arwing/ANIM.BIN`, `/audio/data/Music.bin`, `/audio/starfoxm.sam`; confere dados contra leitura direta da ISO, callback adiado, sync/async e roundtrip entrynum→path. Resultado: `ALL OK`.
- **Bring-up:** `src/xsdk_main.c` chama `DVDInit` e abre `/animtest/animcurv.bin`, registrando offset/len/bytes no log do console.
- **Validacao XSDK:** `cmake --build build-xsdk` OK; `tools/xsdk_linkcheck.sh` mantém 0 símbolos indefinidos; `.xex` continua em 528 KB.
- **Integração do `gameMain` no XSDK:** atualizado `src/xsdk_main.c` para registrar argc/argv, chamar `gameMain(argc, argv)` após o probe de DVD bem-sucedido e manter bypass opcional via `game:\\foxhollow_probe.txt`. Compilação e linkagem (`linkcheck`) validadas com sucesso (0 símbolos indefinidos); `.xex` completo ~73.9 MB.
- **Bootstrap gráfico XSDK:** adicionado `xsdk_gpu_open()` seguido por `xsdk_present_open(XSDK_DISPLAY_720P, 2, 1, ...)`, com log de 720p e cleanup de apresentação/GPU em todos os caminhos de saída. `gameMain` só inicia quando GPU e apresentação são adquiridas.
- **Formato final de distribuição:** a referência de port Xbox 360 confirmou que a entrega não usa ISO no console. O build final deverá extrair o FST da ISO no host e produzir uma pasta com `default.xex`, `sys/`, `files/` e `saves/`, lançável por Aurora/FSD. O runtime atual `dvd_iso.c` será substituído por `dvd_fs.c`, que lerá arquivos extraídos. GOD/CON/PIRS não são gerados pelo SDK atual e ficam fora da entrega inicial.
- **Extração/pacote no host:** criado `tools/extract_gcn_iso.py` baseado no DVDBB2/FST GSAE01; a ISO revisada foi extraída para 3410 arquivos com 3583 entradas FST. Criados `tools/package_xbox360.py` e `tools/validate_xbox360_release.py`; um pacote temporário com `default.xex` (~73.9 MB), `sys/`, `files/` e `saves/` passou na validação.
- **Runtime por arquivos extraídos:** criado `port/src/xsdk/dvd_fs.c` e substituído `dvd_iso.c` no ramo XSDK. O backend resolve componentes case-insensitivamente em `files/`, usa `fseek/fread` para sync/async, mantém `DVD_STATE_END`/callbacks positivos e passou em harness host. Build XSDK e linkcheck continuam com 0 indefinidos.
- **Pósfácio de distribuição registrado:** após todo o port estar funcional, a release poderá publicar código-fonte e scripts Linux para que cada usuário extraia sua própria ISO, compile o XEX e gere `default.xex` + `sys/` + `files/` + `saves/`. Assets proprietários não serão incluídos ou distribuídos.
- **Diagnóstico de inicialização:** criado `port/src/xsdk/game_boot_diag.c` e integrado ao `gameMain`/`init`. Ele registra marcos XSDK após `OSInit`, `DVDInit`, `VIInit`, `PADInit`, `mmInit`, retorno de `init()` e conclusão, permitindo localizar a primeira parada física sem alterar o caminho de host.
- **GX frame bridge mínimo:** criado `port/src/xsdk/gx_frame.c` e ligado aos GX `GXSetCopyClear`, `GXSetViewport`, `GXCopyDisp` e `GXFlush`. O bridge abre target, resolve o framebuffer e chama o swap XSDK; vértices, texturas e TEV continuam no-op nesta etapa.
- **GX state bridge:** criado `port/src/xsdk/gx_state.c` e ligado aos GX `GXSetViewport`, `GXSetCullMode`, `GXSetZMode` e `GXSetBlendMode`, mapeando viewport, raster, depth/stencil e blend para o XSDK; build/linkcheck passaram.
- **GX vertex capture:** criado `port/src/xsdk/gx_capture.c` para capturar posição XYZ, cor RGBA, UV, contagem de vértices/primitivas e logs por `GXFlush`; o draw PM4 ainda será implementado no próximo incremento.
- **GX matrix capture:** criado `port/src/xsdk/gx_matrix.c` para guardar até 16 matrizes de posição, a matriz current e projection, aplicando grupos of constants em `GXFlush`; shaders PM4 ainda não estão carregados.
- **GX vertex attributes:** criado `port/src/xsdk/gx_attributes.c` para capturar `GXSetVtxDesc`, `GXSetVtxAttrFmt` e `GXSetArray`; o bridge registra direct/indexed attributes por format e passa no build/linkcheck.
- **GX PM4 test draw:** criado `port/src/xsdk/gx_pm4_demo.c` carregando os shaders oficiais de triângulo do SDK, layout position/color, buffer GPU e `xsdk_gpu_draw`, resolvendo o frame no back buffer. Esta é uma prova de pipeline, não o render completo GX; build/linkcheck passam.
- **Marco 4 concluído em nível técnico:** 720p presentation, viewport/cull/z/blend, vertex capture/matrix/attributes/streams, primitive mapping with quad expansion, vertex-color/textured fixed shader paths, basic texture/CMPR/I uploads and build/link validation; remaining full TEV synthesis and exhaustive tiled formats are compatibility work.
- **Hardware crash fix v2:** the first console log reached `xsdk_gpu_draw` after `gx_frame` had resolved and left target_undone; `GXFlush` now calls `xsdk_gpu_set_target(1280,720)` before captured/array draws. Preliminary package v2 built.
- **Preliminary hardware package:** built `foxhollow-1.0.30/Builds/test-preliminar/` from the current XEX and extracted GSAE01 files; validation passed with 3410 files and default.xex ~75.5 MB; package is not intended as a completed release.
- **GX vertex stream:** criado `port/src/xsdk/gx_vertex_stream.c` para alocar vertex buffers no GPU, copiar dados, sincronizar caches e configurar `xsdk_gpu_set_vertices`/`xsdk_gpu_draw`; integrado ao shutdown do título.
- **Marco 4 iniciado:** GX/PM4 real, vertex streams, draws de primitivas, TEV/textures e apresentação integrada ao jogo.
- **PAD/XSDK input:** `PADInit` now checks `XamInputGetState`; `PADRead` maps D-pad, A/B/X/Y, Start/Back, shoulders, triggers and sticks; `PADControlMotor` maps rumble through `XamInputSetState`.
- **Marco 3 concluído em nível técnico:** entrypoint chama `gameMain`, bootstrap GPU/apresentação ocorre antes do jogo, DVD usa arquivos extraídos, boot phases são logadas, linkcheck tem 0 indefinidos e a pasta de release é validada. Execução física no console não foi realizada nesta etapa.
- **Hardware diagnostic result:** the preliminary build displayed a static triangle, confirming PM4/presentation reached the console, but no controller input and no generated log were observed; console required restart. This is consistent with PAD/XAudio/VI stubs and the missing flush/log path.
- **Marco 5 backlog prepared:** implement XSDK VI presentation/retrace, real PAD mapping validation, MusyX/AI over XAudio render driver, CARD/save persistence, ZLB decompression and THP stream decode; run hardware test after each subsystem.

2026-12-13 — VI/XSDK: `VIWaitForRetrace` sincroniza com `xsdk_present_stats().vblanks`, entrega callbacks pre/post-retrace e usa `KeDelayExecutionThread` entre consultas. Build XSDK concluído sem erros/avisos filtrados. Scan/field mode, framebuffer e teste físico continuam pendentes.

2026-12-13 — Áudio/XSDK: runtime registra cliente XAudio, gera 256 amostras/quadros de MusyX em 48 kHz/6 canais, converte PCM interleaved para float planar em memória física e submete no callback. AI DMA legado segue stub; validação física pendente. `cmake --build build-xsdk` passou e `scripts/build_errors.sh` não filtrou erros/avisos.

2026-12-13 — PAD/XSDK: `PADRead` consulta XamInput nos quatro índices, retorna a máscara de portas e registra mudanças de hotplug; mapeia controles, aplica clamp Aurora e usa offsets calibráveis. `PADReset` não apaga os offsets, pois o jogo recalibra antes de chamá-lo. Tabelas de key bindings ficam armazenadas por compatibilidade; teclado não é emulado no XSDK. Build passou; teste físico das quatro portas pendente.

2026-12-13 — CARD/XSDK: arquivos CARD armazenados como `game:\\saves\\<nome>`; nomes limitados a basename seguro, criação prealoca arquivo, leituras/escritas verificam faixa e fazem flush. Handles por slot, mount/check, delete, serial estável e probe com setor 0x2000. Metadados de imagem são virtualizados; build passou, teste de persistência e teste físico pendentes.

2026-12-13 — CARD/XSDK: linkcheck whole-archive reexecutado após backend de arquivos (`link ok`, sem símbolos indefinidos). Não há execução de filesystem XSDK no host; validar persistência exige gravação, reinício e leitura no Xbox físico.

2026-12-13 — ZLB/XSDK: substituído o stub por decoder zlib/DEFLATE sem zlib externo (blocos stored, fixed e dynamic). Respeita a capacidade fornecida, rejeita fluxos truncados/inválidos e confere Adler-32. Harness C temporário no host passou 5 casos dirigidos e 60 fluxos determinísticos; build XSDK passou. Teste dos assets reais segue pendente no console.

2026-12-13 — THP/XSDK: adicionados `THPAudio.cpp` e `THPDec.cpp` do Aurora como objetos XSDK e incorporados a `foxhollow_port`; stubs THP do runtime são renomeados somente nessa TU. Compatibilidade de compilação gerada no build para os tipos fmt usados pelo header Aurora; os decoders não usam o logger. Build XSDK e linkcheck whole-archive passaram. Cutscenes/streaming ainda precisam teste físico.

## [2026-12-13] Revisão de Gate (Marcos 1–5) e Handoff para Sessão com Outro Modelo
- **Estado Técnico Conquistado:**
  - Build XSDK limpo e linkcheck whole-archive com **0 símbolos indefinidos**.
  - Marcos 3, 4 e 5 avançados em código além do planejado: VI retrace sincronizado, áudio XAudio (MusyX 6 canais 48 kHz), PAD completo (4 portas, hotplug, clamp, calibração), CARD por arquivos em `game:\saves\`, decoder ZLB (DEFLATE stored/fixed/dynamic + Adler-32) e decoders THP (áudio ADPCM e vídeo JPEG) integrados.
- **Pendências de Hardware (deixadas para o Marco 11 / testes físicos):**
  - Execução no Xbox 360 físico para validar inicialização completa do jogo (`init()`), persistência real de saves, estabilidade de áudio/vídeo e cutscenes.
- **Próximo Passo Handoff:**
  - Iniciar a execução estruturada do **Marco 6** (Disco e Assets: streams assíncronos, cache/alinhamento de blocos e robustez de leitura) ou focar nos testes físicos de estabilização.

2026-12-13 — Marco 6 / DVD: `DVDCancel`, `DVDCancelAsync`, `DVDCancelAll` e `DVDCancelAllAsync` em `dvd_fs.c` deixam de ser no-op/parcial e passam a remover callbacks enfileirados do bloco, marcar `DVD_STATE_CANCELED` e notificar o callback de cancelamento (`DVD_RESULT_GOOD`, ou `DVD_RESULT_CANCELED` no cancel-all, como no Aurora). Antes, o callback original ainda disparava no próximo flush. Harness host temporário (2 opens, cancel seletivo, cancel-all, NULL) passou; build XSDK limpo. Streams de áudio e validação física continuam pendentes.

2026-12-13 — Marco 6 / DVD streams: `DVDCancelStreamAsync`/`DVDCancelStream` agora marcam `DVD_STATE_CANCELED`, descartam callbacks pendentes do bloco e reportam `DVD_RESULT_CANCELED` (semântica Aurora); adicionadas variantes síncronas ausentes. `DVDStopStreamAtEnd{,Async}` marca `DVD_STATE_END`. `DVDPrepareStreamAsync` rejeita fileInfo nulo/sem handle e região fora do arquivo (antes ignorava tudo e sempre retornava TRUE em callback imediato). Harness host temporário passou nos dois harnesses (cancel + stream); build XSDK limpo.

2026-12-13 — Marco 6 / DVD callbacks: fila pendente de `dvd_fs.c` não é mais zerada ao encher (perdia callbacks); agora descarrega antes de enfileirar e, no caso reentrante durante flush, descarta somente a entrada mais antiga. Harness host temporário enfileirando 20 reads passou (16 no flush da fila cheia + 4 no flush final); harnesses de cancel/stream reexecutados sem regressão; build XSDK limpo.

2026-12-13 — Marco 6 / DVD seek: `DVDSeek{,Async}Prio` validam limites e registram `cb.offset` (antes ignoravam offset e `DVDSeekPrio` retornava sucesso até para `NULL`). `DVDFastOpen` retorna `FALSE` em vez de montar um handle vazio que só falharia na leitura — este backend não tem tabela FST/entrynum real, e nenhum chamador do jogo o usa. `DVDOpen` retorna `FALSE` se o `malloc` do caminho falhar. Harness host temporário de seek passou; harnesses de cancel/stream/fila recompilados sem regressão; build XSDK limpo.

2026-12-13 — Marco 6 / DVD EOF: leitura curta por fim de arquivo retorna os bytes parciais restantes; offset no/além do EOF retorna 0 (async completa com result 0/`DVD_STATE_END`, sem bait de retry); erro real de I/O detectado via `ferror` vira `DVD_RESULT_FATAL_ERROR` em vez de sucesso parcial. `fh_file_size` rejeita `st_size > UINT32_MAX` em vez de truncar para `u32`. Harness host temporário de EOF passou; harnesses de cancel/stream/fila/seek recompilados sem regressão; build XSDK limpo.

2026-12-13 — Marco 6 / DVD cache+assets: `dvd_fs.c` mantém handle aberto por `DVDFileInfo` (`FhOpenFile`), reutilizado com `fseek` a cada leitura em vez de abrir/fechar por operação; `DVDClose` fecha e libera. Harness host com arquivo esparso de 200 MiB, leituras não-alinhadas de offset/endereço/tamanho e intercaladas passou; suíte temporária (cancel/stream/fila/seek/EOF) sem regressão. Assets `.zlb` reais GSAE01 (`linke.romlist.zlb`, `mod57.zlb.bin`, `arwing/mod3.zlb.bin`) descompressaram pelo decoder do repo com tamanhos exatos. Build XSDK + linkcheck limpos. Restam streaming de áudio contínuo e validação no Xbox (Marco 11).

2026-12-13 — Marco 7 (prep) / AI: `runtime_stub.c` deixa de descartar estado AI — play state, volumes L/R, taxa DSP, DMA addr/len/enable e callback DMA (com retorno do anterior) são armazenados e expostos por getters. `fhAIGetDMAStartAddr` retorna o último `AIInitDMA` em vez de 0 (fonte usada pelo mix de áudio do THP). `fhAIPrepareStream` valida como o shim host (não-nulo, length>0 e múltiplo de 32) e retorna sucesso com log; antes retornava 0 sempre e o jogo abortava todo stream `.adp`. Decode ADP/DSP para o XAudio continua pendente (stream fica silencioso). Build XSDK + linkcheck limpos.

2026-12-13 — Marco 7 / ADP: `fhAIPrepareStream` carrega o `.adp` completo para memória; mixer executado no callback XAudio decodifica blocos DSP-ADPCM de 32 bytes (28 frames, coeficientes/histograma idênticos ao `ai_shim.c` host), aplica volumes AI L/R e clamp, somando nos canais FL/FR do frame 48 kHz. Fim do stream marca `AI_STREAM_STOP`; `AIRegisterStreamCallback`/trigger/sample-count implementados. Equivalência numérica com o decoder host: 20.000 casos comparados sem divergência; `vfp709.adp` real decodificou com pico 31849/RMS 4737. Build XSDK + linkcheck limpos. Validação audível/underrun no Xbox continua pendente.

2026-12-13 — Marco 7 / DVD play-addr: `DVDGetStreamPlayAddrAsync` retornava sempre 0; `AudioStream_PlayAddrCallback` interpreta byte baixo 0 como stream parado e cortava a reprodução. Agora responde `AIGetStreamPlayState()` (como o Aurora), com variante síncrona `DVDGetStreamPlayAddr`. Harness host com stub de estado AI passou nos estados START/STOP; build XSDK + linkcheck limpos.

2026-12-13 — Marco 7 / THP DMA: `AttractMovieAudio_Init(2)` falhava no XSDK porque nenhum DMA callback era registrado pelo caminho MusyX→XAudio (`oldCb==0` ⇒ retorno 0). `fhMusyxStartOutput` agora registra um shim de DMA e liga `AIStartDMA` (`fhMusyxStopOutput` desfaz ambos). O callback XAudio consome o buffer DMA corrente com reamostragem linear 32→48 kHz, chama o DMA callback do jogo ao esgotar o buffer para este preencher o próximo via `AIInitDMA` (limite de 4 refills por frame) e não bombeia quando o callback ativo é o próprio shim. Build XSDK + linkcheck limpos; comportamento em hardware (ordem da cadeia, DCFlush no callback) pendente de validação.

2026-12-13 — Marco 8 / heaps: allocator XSDK passa a ter até 8 heaps independentes com handles reais (antes `OSAllocFromHeap` ignorava o heap e `OSCreateHeap` resetava a posição global). `OSFreeToHeap` libera o último bloco (rewind), frees fora de ordem são no-op documentado; adicionados `OSDestroyHeap`, `OSAddToHeap`, `OSCheckHeap`, `OSReferentSize` e `OSAllocFixed`; tamanhos com overflow são rejeitados. Sem header por alocação de propósito: o `mmInit` do jogo dimensiona a arena com folga mínima (~0x1a0) sobre as alocações sequenciais. Harness host extraindo a seção do allocator passou (multi-heap, free-last, destroy, add-to-heap, bounds); build XSDK + linkcheck limpos.

2026-12-13 — Marco 8 / threads: `OSCreateThread` no XSDK cria threads reais via `xsdk_thread_create` (pool estático de 8, `OSThread` inicializado, estado RUNNING→MORIBUND, retorno em `val`) em vez do stub que nunca iniciava a função — as threads THP de leitura/decode/áudio dependem disso. `OSExitThread` usa `ExTerminateThread`. O shim cooperativo do host permanece intacto atrás de `#else`. Filas (`os_msg_shim.c`): `OS_MESSAGE_BLOCK` em envio/recebimento agora aguarda com `xsdk_thread_sleep(1)` no XSDK em vez de descartar a mensagem ou retornar fila vazia. Busca no jogo: nenhum uso de semáforos/mutexes/alarms/stopwatches. Build XSDK + linkcheck limpos; deadlock/ordenação em hardware pendentes.

2026-12-13 — Marco 8 / GPU audit: `gx_vertex_stream.c` alocava `sStream` uma única vez com a contagem do primeiro upload; uploads seguintes maiores transbordavam a alocação GPU. Adicionado `fhEnsureStream` com capacidade rastreada: realoca (com `xsdk_gpu_free` do buffer anterior) somente quando a contagem excede a capacidade, nos três caminhos de upload (direto, arrays e captura). Build XSDK + linkcheck limpos.

2026-12-13 — Marco 8 / thread queues: `OSInitThreadQueue`/`OSSleepThread`/`OSWakeupThread` deixam de ser no-op. Sleep enfileira a thread corrente (FIFO head/tail, estado `WAITING`) e bombeia `VIWaitForRetrace` até o wakeup desenfileirar a cabeça (estado `RUNNING`); wakeup em fila vazia é no-op e fila nula mantém o comportamento anterior de um retrace. Isso cobre o fluxo real da fila de flip de vídeo (`gVideoFlipWaitQueue`, acordada pelo callback pre-retrace). Harness host compilando o shim real passou (acordar após 3 retraces simulados, estado/fila conferidos); build XSDK + linkcheck limpos.

2026-12-13 — Marco 8 / suspend-resume: `OSSuspendThread`/`OSResumeThread` deixam de ser stubs log-once e passam a manter contador por thread (retornam o valor anterior, com piso em 0). No XSDK, a auto-suspensão estaciona a thread atual com sleep de 1 ms até o resume, e os pontos de espera (`OSSleepThread` após wakeup e loops `OS_MESSAGE_BLOCK` de envio/recebimento) também respeitam o contador — é o padrão das threads THP (reader/video/áudio se suspendem, a principal retoma). No host o contador é mantido sem estacionar, preservando o modelo cooperativo. Harness host de contadores passou; build XSDK + linkcheck limpos.

2026-12-13 — Marco 8 / cancel+yield: `OSCancelThread` (usado no encerramento das threads THP de leitura/decode/áudio) deixa de ser no-op: marca a thread como `OS_THREAD_STATE_MORIBUND`, desenfileira de `OSThreadQueue` se estiver dormindo e, tratando-se da thread corrente, encerra via `ExTerminateThread`. Como o SDK não expõe terminar outra thread, os pontos de espera cooperativos (suspend, `OSSleepThread`, filas `OS_MESSAGE_BLOCK`) verificam `MORIBUND` e se encerram. `OSYieldThread` usa `NtYieldExecution` no XSDK (host mantém bombeamento por retrace). Harness host de cancelamento passou; suíte de threads sem regressão; build XSDK + linkcheck limpos.

2026-12-13 — Marco 8 / thread misc: adicionados `OSYieldThread` (já no item anterior), `OSIsThreadSuspended`, `OSIsThreadTerminated`, `OSSetThreadPriority`/`OSGetThreadPriority`, `OSJoinThread` (espera via `NtWaitForSingleObjectEx` no handle do slot; retorno lido de `thread->val`) e `OSDetachThread` (marca `OS_THREAD_ATTR_DETACH` e fecha o handle). Harnesses host de thread (queue/cancel/suspend) recompilados sem regressão; build XSDK + linkcheck limpos.

2026-12-13 — Marco 9 / autosave: o autosave nunca rodava no XSDK por três motivos — a TU não estava no alvo, o path vinha só de `FOXHOLLOW_AUTOSAVE` (ambiente inexistente no console) e nada chamava `fhAutosaveUpdate`. Agora: TU incluída em `foxhollow_port`; path padrão `game:\saves\autosave.bin` sob `__XSDK__` (validado em harness host compilando `foxhollow_config.c`); `VIWaitForRetrace` chama `fhAutosaveUpdate`; intervalo por contador de chamadas (1800 retraces ≈ 30 s) em vez de `time()`, que congelaria a checagem no newlib do XSDK. Build XSDK + linkcheck limpos; escrita real do snapshot continua dependente de hardware.

2026-12-13 — Marco 9 / config file: no XSDK, `foxhollow_config.c` lê `game:\foxhollow.cfg` (linhas `CHAVE=VALOR`, mesmas chaves `FOXHOLLOW_*` usadas via ambiente no host) na primeira consulta, com precedência sobre `getenv`. O host mantém apenas ambiente (`#else` define o accessor como `getenv`). Harness host compilando o arquivo real com `__XSDK__` pegou e corrigiu um bug de trim de `\r\n` no valor (fim calculado sobre a chave); após o fix, `FOXHOLLOW_FRAME_LIMIT=17` e path de autosave customizado foram lidos corretamente. Build XSDK + linkcheck limpos.

2026-12-13 — Marco 9 / CARD host validation: seção CARD real de `runtime_stub.c` extraída para harness host temporário passou create (com EXIST na duplicata), escrita em duas metades, bounds (escrita/leitura além do arquivo = IOERROR), close duplo, unmount/remount com leitura idêntica dos 32 bytes, serial estável, rejeição de `../` e de subdiretório, abertura de save pré-existente em `saves/` e delete. Uma divergência inicial era bug do harness (segunda escrita repetia o buffer), não do backend. Sem mudanças de código neste item; resta apenas a confirmação física no Xbox.

2026-12-13 — Marco 9 encerrado (executável) e transição para o Marco 10: lógica CARD validada no host; autosave e `foxhollow.cfg` ligados no XSDK. Pendências físicas de todos os marcos (6–9) concentradas no Marco 11. Marco 10 (Compatibilidade e Conteúdo) é o próximo: mappings/offsets GSAE01 rev. 0, isolamento de recursos desktop e decisão registrada sobre outras revisões/DLC (fora do alvo inicial).

2026-12-13 — STATUS reconciliado: removidas as contradições das linhas 4/15 (Marcos 6–12 "no backlog"/"iniciar Marco 6", já fechados no host) e o arquivo reescrito compacto (<80 linhas, regras do AGENTS.md); histórico preservado neste DEVLOG.

2026-12-13 — Marco 10 (auditoria de mappings): build `VERSION_GSAE01`/`BUILD_VERSION=0`; `extract_gcn_iso.py` rejeita header != `GSAE01` (USA 1.0); DiskID GSAE01 rev. 0 hardcoded em `dvd_fs.c`; resolução de path case-insensitive por componente via `opendir` (offsets/lengths do FS extraído, sem ISO no runtime); ramo CMake `if (XSDK)` retorna antes das deps desktop (Aurora/borealis/ZLIB), MusyX sem SDL. Validador do pacote preliminar reexecutado: `ok` (3410 arquivos). Gaps inertes registrados: entrynums fictícios em `DVDConvert*` e `DVDFastOpen`=FALSE sem chamadores em `game/`. Pendente: comportamento/perf do FS case-insensitive no Xbox (Marco 11). Decisão registrada: USA 1.1/Japão/Europa e DLC/mods fora do alvo inicial.

2026-12-13 — Marco 10 / isolamento desktop: busca por `getenv`/`SDL_`/`curl`/`/tmp` em `port/src` — SDL (musyx_output/debug_overlay/gallery_ui/splash), rede/mods/controls/gallery são host-only (ramo CMake pós-`return()`); `dvd_iso.c` não entra no alvo XSDK; roots `/tmp` de `dvd_fs.c` só sob `FH_DVD_HOST_TEST`. Único resíduo no alvo: `getenv("FOXHOLLOW_DATA")` sem guarda em `dvd_fs.c` — envolvido em `#ifndef __XSDK__` (host/harness mantêm o comportamento; no XSDK valem as raízes `game:\`). `foxhollow_config.c` mantém fallback `getenv` após `game:\foxhollow.cfg` (inerte no console, precedência do arquivo preservada). Build XSDK limpo; harness host do DVD `ALL OK`.

2026-12-13 — Marco 10 / auditoria `game/src`: únicos `getenv` são debug-only e inertes no XSDK (`FOXHOLLOW_DUMP_NEAR` em `objlib.c`, `FOXHOLLOW_INPUT_RECORD`/`REPLAY` em `pad.c` — sem env no newlib ficam desabilitados); sem SDL, `time()`, `system()`/`popen`/`fork`/`exec` no jogo; únicos `fopen` diretos em `game/src/main` são os traces de input acima (todo o resto passa pela abstração DVD/CARD). Guardas `__XSDK__` já existem em `gameloop_main.c`. Sem edição do código descompilado nesta auditoria.

2026-12-13 — Marco 10 / mapping perf: `fh_resolve_component` ganhou caminho rápido — `stat` do componente exato antes do `opendir`+scan case-insensitive (fallback preserva a semântica; em colisão de caixa-prefixed com o nome exato, o exato vence). Offsets de ISO/FST (`0x420`) confinados ao `dvd_iso.c` legado fora do alvo; `dvd_fs.c` usa `fseek` por arquivo. Build XSDK limpo, linkcheck `link ok`, harness host do DVD `ALL OK` (paths exatos e case-variant).

2026-12-13 — Marco 11 (preparação) / inventário GX: contados 70 corpos vazios em `gx_stub.c`, categorizados em `docs/04_MARCO11_PREP.md` (display lists/FIFO 7, TEV 14, iluminação 12, cópias 8, vértices curtos 7, estado diverso 19 — maioria falha visual silenciosa, sem crash). Bug acionável encontrado: `GXGetTexBufferSize` retornava 0 e `textureAlloc` aloca `sizeof(Texture)+GXGetTexBufferSize(...)` — overflow de heap certo ao copiar dados de textura; `GXGetTexObjFmt` retornava 0 (I4) sempre. Correção: fórmula de tamanho de bloco/mips copiada do Aurora (`GXTexture.cpp`), getters leem `dummy[1]=format`, `dummy[2]=w|h<<16` gravados por `fhGXTextureCreate` (GXTexObj opaco sob `TARGET_PC`). Tamanhos conferidos contra blocos GC (CMPR/I4 8x8=32, RGBA8 4x4=64, mip 16x16 CMPR=192). Build XSDK limpo, linkcheck `link ok`.

2026-12-13 — Marco 11 (preparação) / hardening FIFO: `GXInit` retornava NULL e `GXGetFifoPtrs` era no-op; `GXFlush_` (pi_videoinit.c) guardava `fifo_put` não-inicializado no item da fila de flip de vídeo. Agora `GXInit` retorna endereço de `GXFifoObj` estático e `GXGetFifoPtrs` zera `*readPtr`/`*writePtr` (consumidores GXInitFifoLimits/GXEnableBreakPt ignoram o ponteiro). Build XSDK limpo, linkcheck `link ok`.

2026-12-13 — Verificação Marcos 1–10: build XSDK limpo, linkcheck whole-archive `link ok`, harness host do DVD `ALL OK`, validador do pacote `ok`. Único item defasado encontrado: `Builds/test-preliminar/default.xex` anterior aos fixes do dia (md5 divergente) — pacote regenerado com `package_xbox360.py` (75530240 B, 3410 arquivos, md5 confere com `build-xsdk/foxhollow.xex`). Restante por marco é físico (Marco 11) ou limitação aceita/documentada (TEV/DL/FIFO no-op inventariados, teclado não emulado, renderer PC MusyX, free de heap só do último bloco, metadados CARD virtualizados, entrynums fictícios sem chamadores, outras regiões/DLC fora do alvo).

2026-12-13 — Build alpha de teste: pacote lançável `foxhollow-1.0.30/Builds/alpha-test/` gerado com o `default.xex` atual (75530240 B, md5 confere com o build), `sys/` (boot.bin), `files/` (3410 assets GSAE01), `saves/`, `files.manifest.tsv`, mais `foxhollow.cfg` padrão (VSYNC=1, FRAME_LIMIT=60) e `README_ALPHA.txt` (instalação/roteiro/limitações). Validador `ok`. Arquivo final `Builds/starfox360-alpha.zip` (525 MB, 3591 entradas, md5 `c5737972dc38be57a711627ec5c9763f` — prefixo truncado no STATUS). Build de teste, não release: boot completo e demais validações físicas seguem no Marco 11.

2026-12-13 — Fechamento da sessão: Marco 10 encerrado no host (mappings/isolation/decisões registrados) e Marco 11 preparado (`docs/04_MARCO11_PREP.md`, inventário GX, correções de `GXGetTexBufferSize`/FIFO). Verificação 1–10 reexecutada (build/linkcheck/harness/validador limpos) e pacote alpha gerado. STATUS atualizado: marco atual = 11 (preparação concluída, execução física pendente). Próxima ação: instalar o alpha no Xbox e seguir o roteiro de 30 min, registrando `game:\*.log` por fase.

2026-12-13 — Marco 11 / teste físico 1 (triângulo estático, sem controles): reproduzido o sintoma do teste preliminar. Causas no código: (1) ninguém chamava `xsdk_log_open()` — `xsdk_log_write` só ia para `DbgPrint`, nenhum log em `game:\` era gerado (por isso a fase do hang era invisível); (2) sem saída pelo botão-guia — nada lia `INPUT_GAMEPAD_GUIDE` fora do `PADRead` do loop (que não é alcançado se o boot travar antes). Correções: `xsdk_main` abre o log no entrypoint (arquivo `game:\default.log`, nome derivado do XEX); `VIWaitForRetrace` faz poll de `INPUT_GAMEPAD_GUIDE` em qualquer porta (encerra via `ExTerminateThread`) e emite heartbeat a cada 600 retraces. `vblanks` avança por IRQ do kernel (present.c), logo o hang não é no retrace — a fase exata virá do `default.log` do próximo teste. Build/linkcheck limpos; alpha regenerado (`starfox360-alpha.zip` md5 `493126d0f8556113b71a9fa9e0b72705`).

2026-12-13 — Marco 11 / teste físico 2 (log alpha1, 85 linhas): boot completo até `init-mmInit` (PAD conectado mask 0x80000000, XAudio ativo, texturas 64x64), frames do jogo chegam a `GXFlush` (capturas de 10/14 vértices) e `GXCopyDisp`, mas `present flips` congela em 1 com `missed` subindo (0→35→37) e o log morre após o 4º flush, sem heartbeat — fence de present nunca concluído a partir do 2º frame. Suspeita principal: o triângulo demo (`fhGXPM4DemoDraw`: draw+resolve) executado a cada `GXCopyDisp` disputava a sequência de fences/submissões com os draws do jogo via vertex stream. Correção: removido o demo draw do caminho por frame em `fhGXFrameClearPresent` (restam `present_begin`/`set_target`/`present_end` sobre os draws do jogo). Build/linkcheck limpos; alpha regenerado (zip md5 `54b734384e30465f3bf9841b8bc3c753`, XEX interno confere com o build). Se flips continuarem congelados, o próximo suspeito é o submit do vertex stream (`fhGXVertexStreamSet`).
