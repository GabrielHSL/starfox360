# Estado Atual do Projeto (`starfox360`)

- **Última atualização:** 2026-12-14
- **Marco atual:** Marco 4 (nova operação GX) — spike de migração aurora-xenon/vulkan4xenon iniciado.
- **Próxima ação (Marco 4C):** alpha51 gerada (zip `860a2057…`, XEX `c858c154…`): a sonda de textura foi para o ponto real de conversão (`gfx::new_static_texture_2d`), porque o port substitui `GXInitTexObjLOD` e o worker de pré-conversão da Aurora nunca roda aqui. No log físico, ler `tex probe fmt N … avg R,G,B alpha A max R,G,B; g-only of T` (ou `uploads as format N`): formato que decodifica só em G aponta o decoder; nenhum aponta TEV/shader. Performance na alpha50: fps 11-25 no jogo, `render` 5-38 ms, `fifo` 4-48 ms, `gpu` 3-14 ms por present, record 38-43 µs/draw.
- **Ritmo de builds (decisão 2026-12-14, após alpha30):** fim do incremental 1-fix-1-build. Atacar várias frentes do subsistema corrente no host (auditorias/guards/integração), commitar o lote com log separado por frente no DEVLOG, e só então gerar build única p/ teste físico. `[dbg]` em refs mantido até a 1ª imagem; reverter ao final.
- **Ambiente:** Linux Mint; toolchain `~/xsdk-gcc`; SDK ativo `~/tools/x360-sdk-xen` (xenosworks `9e6de98`, lado a lado; openpak `~/tools/x360-sdk` preservado p/ reconstruir alpha18); branch `main`; referências em `refs/` (gitignored).
- **Build XSDK:** `cd foxhollow-1.0.30 && cmake -S . -B build-xsdk-xen -DCMAKE_TOOLCHAIN_FILE=$HOME/tools/x360-sdk-xen/cmake/xsdk.cmake && cmake --build build-xsdk-xen` (fallback openpak: `build-xsdk` + `FH_BUILD_DIR=build-xsdk XSDK_DIR=$HOME/tools/x360-sdk tools/xsdk_linkcheck.sh`)
- **Validação:** PM4 vs SDK xen e linkcheck passam (XEX 4,1 MB, `SFAX`); **build Aurora integrada passa** (`build-xsdk-aurora`, XEX 14,5 MB md5 `0e03886f…`, pacote alpha19 validado, 3410 arquivos); pacote alpha47 validado (3410 arquivos, XEX md5 `60333d94…`, zip md5 `5f6b8937…` após corrigir a pasta aninhada do zip); pacote alpha51 validado (3410 arquivos, XEX md5 `c858c154…`, zip md5 `860a2057…`); XEX openpak alpha18 intacto (`build-xsdk`, md5 `8329a00d…`). Imagem no hardware: pendente (4C).
- **Legenda:** `[x]` concluída; `[~]` parcial; `[ ]` pendente; `[→]` adiada, com motivo. Histórico detalhado em `docs/DEVLOG.md`. Logs físicos em `foxhollow-1.0.30/Builds/logs/alpha<N>/`.

## Marco 1 — CMake + Build Base `[x]`
- Ramo `if (XSDK)` antecipado; configure sem rede; `.xex` via empacotamento próprio com `--title-id` (desde alpha-05).

## Marco 2 — Núcleo + Endianness + Link XSDK `[x]`
- `libgame.a` e `foxhollow_port` compilam; swaps são identidade no PPC big-endian; linkcheck whole-archive 0 indefinidos.

## Marco 3 — Inicialização e Runtime / Deploy `[~]`
- `[x]` Entrypoint chama `gameMain`; bootstrap GPU/720p; DVD sobre `files/`; boot completo confirmado no hardware (alpha-11: `init-complete`); pasta lançável `default.xex`+`sys/`+`files/`+`saves/` validada; log único em `game:\default.log`.
- `[ ]` Execução prolongada/estabilidade de sessão (Marco 11).

## Marco 4 — Vídeo e GX: MIGRAÇÃO para aurora-xenon/vulkan4xenon `[~]` (nova operação)
- Contexto: o backend PM4 manual (captura→vertex stream→shaders do demo) provou boot/present/fences mas **não rasteriza o jogo** após 18 builds (draw-sync, ARQ, resolve, tile, transform e z corrigidos um a um; PPM segue só cor de clear). Decisão 2026-12-13: aposentar o PM4 como andaime e migrar para o Aurora GX completo via vulkan4xenon (padrão dusklight, mesmo xsdk; refs em `refs/dusklight-xenon`).
- **4A — Spike/toolchain `[x]`:** base xenosworks lado a lado (`~/tools/x360-sdk-xen`); `libxsdk.a`, `libvulkan4xenon.a`, SDL-xenon, glslang-xenon (via CMake) e `aurora_gx`/`aurora_vi` isolados compilam (gate `doloop`/bdnz contornado no build local — só performance).
- **4B — Integração `[~]`:** opção CMake `FOXHOLLOW_AURORA_GX` (default OFF = PM4 intacto): exclui os 11 TUs PM4, `gx_shim` cede `GXSetDrawSync`/`GXReadDrawSync`, `runtime_stub` cede `VIInit`/`VIConfigure`/`VIFlush`/`VIGetTvFormat` ao `aurora::vi`, `xsdk_main` não abre gpu/present (swapchain vulkan é dono). Áudio/DVD/input/saves/threads intocados. Build+link limpos; comportamento em runtime só no hardware.
- **4C — Primeira imagem (título) `[~]` (build alpha51 pronta):** boot completo, vídeo de abertura, memory card e menu desenham via Aurora; piscada preta resolvida na alpha45. Restam glitches verdes e framerate baixo. A alpha49 subiu de ~2 fps para 15-45 (log por draw cortado) e a alpha50/51 ficam em 11-25 fps no jogo: `render` 5-38 ms, `fifo` 4-48 ms, `gpu` 3-14 ms por present; layout 16-20 µs/draw (keying ~8; decode 6-10) e record 38-43 µs/draw, quase todo fora das calls Vulkan. O verde tem região ~x330-790, y0-575 com muitos runs e picos de G em 255 e 63. A sonda de textura agora vive em `gfx::new_static_texture_2d` (o worker de pré-conversão nunca roda porque o port stuba `GXInitTexObjLOD`). Falta o teste físico do usuário.
- **4D — Fidelidade de cena:** formatos tiled restantes, EFB/MSAA se aplicável, pack de shaders pré-compilados no PC (evitar compilação no console), widescreen/modo de exibição real.
- Pendente fora da migração: VI scan/field mode, flip semântica e filtros finos (absorvidos pelo Aurora onde aplicável).

## Marco 5 — Entrada e UI `[~]`
- `[x]` `PADRead` XamInput 4 portas, hotplug, clamp, calibração, rumble; botão-guia sai para a home sem reiniciar (alpha-12).
- `[ ]` Menus/OSD e estatísticas integradas validadas no hardware; input lag percebido (medir após GX migrado, fps baixo distorce a sensação).
- `[→]` Teclado não emulado no XSDK.

## Marco 6 — Disco e Assets `[~]` (host validado)
- `[x]` `dvd_fs.c` sobre `files/`: sync/async/cancel/stream/EOF/cache de handle; decoder ZLB com assets reais conferidos; decoders THP integrados.
- `[ ]` Hardware: THP frames reais/sync A/V, streaming contínuo e assets `.zlb` sob carga de gameplay (Marco 11).

## Marco 7 — Áudio `[~]` (host + boot validados)
- `[x]` MusyX via renderer PC no callback do XAudio render-driver (48 kHz/6ch; **não** é XAudio2 — API inexistente no openpak); ADP/DSP decodificado no mixer (equivalência host 20k); **ARQ emulado síncrono** com backing-store de 16 MiB destravou o `audioInit` (causa-raiz do hang das builds 01–10).
- `[ ]` Hardware: música/SFX audíveis, underruns, fade, sync THP DMA (ordem de cadeia/pitch).
- `[→]` Saída via render-driver direto, não o PCM stereo 32 kHz do backlog original.

## Marco 8 — Memória e Arquitetura `[~]`
- `[x]` Arena dinâmica 128 MiB via `malloc` no `OSInit`; heaps multi-heap; telemetria `heap-peak` no heartbeat; threads OS reais pinadas no hardware thread 1 (padrão dusklight).
- `[ ]` Dimensionar pools pela medição real (lição dusklight: MEM1/pools por cena medida) sob o backend Aurora; validar limites/corrupção e threads (deadlocks THP) no hardware.
- `[→]` Semáforos/mutexes/alarms não usados pelo jogo; free de heap só do último bloco (bump).

## Marco 9 — Save e Persistência `[~]` (host validado)
- `[x]` CARD por arquivos em `game:\saves\` (bounds, serial estável, anti-traversal); autosave por retraces; config `game:\foxhollow.cfg`.
- `[ ]` Confirmação física: criar save, reiniciar, reabrir (bloqueante apenas por hardware, já destravado pelo boot).

## Marco 10 — Compatibilidade e Conteúdo `[~]` (host concluído)
- `[x]` VERSION_GSAE01 rev. 0 travada (build, extrator, DiskID, TITLE_ID SFAX); mappings case-insensitive auditados; isolamento desktop completo; decisão registrada: USA 1.1/Japão/Europa e DLC/mods fora do alvo.
- `[ ]` Hardware: FS case-insensitive/perf sob o backend migrado (Marco 11).

## Marco 11 — Estabilização no Console `[~]`
- `[x]` Boot completo + `gameMain-init-return` (alpha-11); frames apresentam; input/guia OK (alpha-12); logs 4 MB/28k linhas arquivados por build em `Builds/logs/alpha<N>/`.
- `[ ]` Primeira imagem do jogo (Marco 4C); gameplay loop sob carga; teste de 30 min com mapas/saves/streams (roteiro em `docs/04_MARCO11_PREP.md`).

## Marco 12 — Otimização e Release `[~]`
- `[x]` Scripts de extração/pacote/validação; builds alpha numeradas no nome do zip (atual alpha-18, md5 no DEVLOG); XEX reproduzível de 8,1 MB.
- `[ ]` Perfil/otimização no console (fps/GPU/DMA sob Aurora), pack de shaders, checklist e release documentada.
- `[→]` Não distribuir assets proprietários; sem GOD/CON/PIRS no SDK atual (pasta lançável por Aurora/FSD).

## Critérios de conclusão do roadmap
- `[x]` Build/link reproduzíveis; boot completo no hardware; input/guia/home sem reinício.
- `[ ]` Primeira imagem do jogo via backend migrado; partida iniciada com som; salvar/carregar no hardware.
- `[ ]` 30 min estáveis; validação física fechada; release alpha documentada (assets do usuário, sem redistribuição).
