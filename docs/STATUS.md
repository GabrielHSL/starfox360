# Estado Atual do Projeto (`starfox360`)

- **Última atualização:** 2026-12-13
- **Marco atual:** Marco 11 (Estabilização no Console) — preparação concluída no host; execução física pendente de hardware.
- **Próxima ação (Marco 11/4):** spike GX — clonar xenosworks/xsdk em `refs/` e diffar headers vs openpak para dimensionar o drift (vulkan4xenon parou em `XSDK_XSC_VERTEX_BASE` ausente no nosso xsdk). Alpha-18 sem imagem (PPM só clear, z já D3D correto): PM4 segue como andaime válido (boot/input/save provados).
- **Ambiente:** Linux Mint; toolchain `~/xsdk-gcc`; SDK `~/tools/x360-sdk`; branch `main`.
- **Build XSDK:** `cd foxhollow-1.0.30 && cmake -S . -B build-xsdk -DCMAKE_TOOLCHAIN_FILE=$HOME/tools/x360-sdk/cmake/xsdk.cmake && cmake --build build-xsdk`
- **Validação:** build XSDK e linkcheck whole-archive passam; 0 símbolos indefinidos (`link ok`, ~25 MB ELF, `.xex` gerado).
- **Legenda:** `[x]` concluída; `[~]` parcial; `[ ]` pendente; `[→]` adiada, com motivo. Histórico detalhado em `docs/DEVLOG.md`.
## Marco 1 — CMake + Build Base `[x]`
- Ramo `if (XSDK)` antecipado; configure sem rede; primeiro `.xex` via `xsdk_add_xex`. `xenia_scan` apontou instruções newlib não suportadas, sem impacto no empacotamento.

## Marco 2 — Núcleo + Endianness + FS/ISO / link XSDK `[x]`
- `libgame.a` e `foxhollow_port` compilam; swaps são identidade no PPC big-endian; linkcheck whole-archive com 0 indefinidos.

## Marco 3 — Inicialização e Runtime / Deploy `[~]`
- `[x]` Entrypoint chama `gameMain`; bootstrap GPU/720p antes do jogo; DVD lê `files/` extraídos; diagnóstico por fases em `game:\foxhollow.log`; pasta lançável `default.xex`+`sys/`+`files/`+`saves/` validada.
- `[ ]` Boot completo, ciclo `gameLoop()`/`waitNextFrame()` e execução prolongada no hardware (Marco 11).

## Marco 4 — Vídeo e GX `[~]`
- `[x]` Apresentação 720p, viewport/cull/z/blend, captura de vértices/matrizes/atributos/streams, primitivas (quads expandidos), vertex-color/textured fixos, upload básico CMPR/I/RGB5A3/RGB565; triângulo PM4 demonstrado no hardware.
- `[ ]` TEV completo e formatos tiled restantes; display lists/FIFO e símbolos no-op restantes. **Decisão 2026-12-13:** PM4 atual é andaime de validação (provou boot/áudio/input/save); após o veredito da alpha-18, migrar o backend GX para aurora-xenon/vulkan4xenon (spike em `refs/`, padrão dusklight no mesmo xsdk) em vez de completar o PM4.
- `[ ]` VI: scan/field mode, flip/semântica de framebuffer, filtros; validação física.

## Marco 5 — Entrada e UI `[~]`
- `[x]` `PADRead` via XamInput (4 portas), sticks/triggers/botões, máscara de portas, hotplug, clamp Aurora, calibração, rumble, tabelas de bindings armazenadas.
- `[ ]` Teste físico (4 controles, rumble, remapeamento); menus/OSD e estatísticas integradas não validados.
- `[→]` Teclado não emulado no XSDK (bindings só armazenados).

## Marco 6 — Disco e Assets `[~]` (host validado)
- `[x]` `dvd_fs.c` sobre `files/`: sync/async, callback, cancel/stream, fila sem perda, seek validado, EOF parcial vs erro fatal, cache de handle por arquivo, leituras não-alinhadas e arquivo esparso 200 MiB (harness host).
- `[x]` Decoder ZLB (stored/fixed/dynamic + Adler-32); assets reais `.zlb` GSAE01 descompressados com tamanho/Adler conferidos.
- `[x]` Decoders THP (Aurora) integrados ao alvo XSDK.
- `[ ]` THP com frames reais/sync A/V, streaming de áudio contínuo e desempenho no runtime/Xbox; assets `.zlb` no jogo/Xbox (Marco 11).
- `[→]` Runtime final usa `files/`, não ISO no console (formato do Marco 3).

## Marco 7 — Áudio `[~]` (host validado)
- `[x]` Cliente XAudio: MusyX 48 kHz/6 canais via `sndPCRender`, float planar em memória física.
- `[x]` ADP/DSP: `fhAIPrepareStream` carrega `.adp`, mixer decodifica blocos 32 B/28 frames (equivalência host em 20.000 comparações); `DVDGetStreamPlayAddr{,Async}` retorna estado AI real.
- `[~]` THP DMA: shim de callback + enable destrava `AttractMovieAudio_Init(2)`; frame XAudio consome buffer DMA (32→48 kHz), refills/máx. 4 por frame.
- `[ ]` Validar música/streaming, underruns, ordem de cadeia/pitch no Xbox. Pitch 48043→48000 Hz ignorado (0,09%).
- `[→]` Saída via renderer PC MusyX 48 kHz/6ch, não PCM stereo 32 kHz do backlog original.

## Marco 8 — Memória e Arquitetura `[~]` (host validado)
- `[x]` Arena 64 MiB/bump; `[~]` heaps: até 8 independentes (`OSDestroyHeap`/`OSAddToHeap`/`OSCheckHeap`/`OSReferentSize`/`OSAllocFixed`), free só do último bloco (rewind), sem header por alocação.
- `[~]` GPU audit: `gx_vertex_stream.c` realoca com capacidade rastreada (`xsdk_gpu_free`/`xsdk_gpu_alloc`).
- `[~]` Threads OS reais via `xsdk_thread_create` (pool 8): create/exit, filas `OS_MESSAGE_BLOCK` com espera, `OSThreadQueue` (sleep/wakeup por retrace), suspend/resume por contador, cancel cooperativo, yield/priority/join/detach.
- `[ ]` Validar limites/corrupção/vazamentos, alinhamento/tiled GPU restantes e threads (deadlocks THP) no hardware.
- `[→]` Semáforos/mutexes/alarms/stopwatches não usados pelo jogo (busca sem chamadas); seguem não implementados.

## Marco 9 — Save e Persistência `[~]` (host validado)
- `[x]` CARD por arquivos em `game:\saves\`: mount/create/open/read/write/close/delete, bounds, serial estável, anti-traversal; lógica validada no host extraindo a seção real.
- `[~]` Autosave ligado (`game:\saves\autosave.bin`, intervalo por retraces); config persistente `game:\foxhollow.cfg` (`CHAVE=VALOR`, precedência sobre ambiente).
- `[ ]` Confirmação física (criar, reiniciar, reabrir) — Marco 11.
- `[~]` Metadados de imagem/status virtualizados; não lê imagem de cartão GameCube.

## Marco 10 — Compatibilidade e Conteúdo `[~]` (host concluído; hardware no Marco 11)
- `[x]` Build `VERSION_GSAE01`/`BUILD_VERSION=0` (CMake ll.135/175); `extract_gcn_iso.py` exige header exato `GSAE01`; DiskID hardcoded `GSAE01` rev. 0 em `dvd_fs.c` (ll.179–182).
- `[x]` Mappings auditados no host: `dvd_fs.c` resolve cada componente case-insensitive (`stat` exato primeiro, fallback `opendir`+`fh_component_equal`); validador do pacote (3410 arquivos, `default.xex` presente) passa. Offsets/lengths vêm do FS extraído (`fseek` por arquivo), não da ISO; offsets FST (`0x420`) só no legado `dvd_iso.c`, fora do alvo.
- `[x]` Isolamento desktop: ramo `if (XSDK)` (CMake ll.50–144) retorna antes de Aurora/borealis/ZLIB host; MusyX `MUSYX_ENABLE_SDL=OFF`; SDL/rede/gallery/mods só no host; `dvd_iso.c` fora do alvo; `getenv(FOXHOLLOW_DATA)` de `dvd_fs.c` sob `#ifndef __XSDK__` (env host/harness apenas). `game/src` auditado: únicos `getenv` são debug inertes (`FOXHOLLOW_DUMP_NEAR`, input record/replay em `objlib.c`/`pad.c`), sem SDL/`time()`/`system()`/`fork()`. Sem SDL/CURL/Dawn no XSDK.
- `[ ]` Confirmar em hardware: comportamento case-insensitive do FS XSDK, custo do `opendir` por componente e compatibilidade completa (depende do jogo rodando — Marco 11).
- `[~]` `DVDConvertPathToEntrynum`/`DVDConvertEntrynumToPath` usam entrynums fictícios (1/2) e `DVDFastOpen` retorna FALSE; busca em `game/` não encontrou chamadores dessas APIs — inerte hoje, gap registrado.
- `[→]` USA 1.1/Japão/Europa e DLC/mods fora do alvo inicial (decisão registrada aqui); não suportados.

## Marco 11 — Estabilização no Console `[ ]`
- `[x]` Diagnóstico de boot por fases; `[~]` triângulo PM4 exibido no hardware.
- `[ ]` Boot completo/`init()`/game loop, crashes por fase (DVD/MM/GPU/áudio/PAD/ZLB), teste 30 min, mapas, save/load, streams. **Testes físicos (logs em `Builds/logs/alpha1`, `alpha2`, `raiz`, `alpha3`):** boot passa até `init-mmInit`; alpha-02 trava após ~4 `GXFlush` (`flips`=1, `missed`~36, heartbeats de retrace 600/1200, `init-complete` nunca emitido — espera dentro do `init()`); alpha-03 tela preta (shaders não bindados sem o demo). alpha-04 corrige bind no submit + log único. Preparação/inventário GX: `docs/04_MARCO11_PREP.md`; refs cruzadas em `refs/` (dusklight: TITLE_ID próprio, threads no hw1, captura PPM; Luigi's: sms_gx completo) — gaps no DEVLOG.

## Marco 12 — Otimização e Release `[~]`
- `[x]` Scripts de extração/empacotamento/validação; build XEX reproduzível no host. Builds alpha numeradas no nome do zip; atual = **alpha-18**: `Builds/alpha-test/` (`default.xex` 8,1 MB md5 `8329a00d…`, z GL→D3D no transform + bind de cor forçado, TITLE_ID `0x53464158` "SFAX" + `sys/`+`files/` 3410+`saves/`+`foxhollow.cfg`+`README_ALPHA.txt`) e `Builds/starfox360-alpha18.zip` (525 MB, md5 `1b8fb3eb…`); histórico: 01 `c5737972…`, 02 `493126d0…`, 03 `54b73438…`, 04 `65e06baf…`, 05 `155de541…`, 06 `354da586…`, 07 `96a907f8…`, 08 `5f404be3…`, 09 `f3e12c82…`, 10 `56356f80…`, 11 `76e2fc4b…`, 12 `69565822…`, 13 `574aba1d…`, 14 `49100fae…`, 15 `7d43cbad…`, 16 `f32c32bb…`, 17 `c52e86db…`. Não é release final (pende Marco 11). Boot completo na alpha-11; input/botão-guia OK na alpha-12; zero falhas de textura na alpha-14.
- `[ ]` Perfil/otimização no console; release final documentada.
- `[→]` Não distribuir assets proprietários; sem GOD/CON/PIRS no SDK atual (pasta lançável por Aurora/FSD).

## Critérios de conclusão do roadmap
- `[x]` Build/link reproduzíveis no Linux/XSDK.
- `[~]` `.xex`/triângulo PM4 no hardware; boot completo não confirmado.
- `[ ]` Ler GSAE01, renderizar, controlar, MusyX, mapas/texturas/modelos, partida iniciada.
- `[ ]` Salvar/carregar e operar prolongado sem crashes conhecidos.
- `[ ]` Validação física e release documentada.
