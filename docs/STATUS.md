# Estado Atual do Projeto (`starfox360`)

- **Última atualização:** 2026-12-13
- **Roadmap original:** 12 marcos (Marcos 1–5 com código integrado em nível técnico; Marcos 6–12 no backlog).
- **Marco atual:** Marco 10 (Compatibilidade e Conteúdo) — próximo a iniciar. Marcos 6–9 implementados/validados no host (DVD robusto, ADP/THP áudio, heaps/threads reais, CARD/autosave/config); validações físicas de todos os marcos permanecem no Marco 11.
- **Próxima ação imediata (Marco 10):** confirmar mappings de assets GSAE01 rev. 0 no runtime final (case-insensitive, offsets), isolar recursos desktop inexistentes e registrar a decisão sobre USA 1.1/Japão/Europa e DLC/mods (fora do alvo inicial, salvo decisão contrária).
- **Ambiente:** Linux Mint; toolchain `~/xsdk-gcc`; SDK `~/tools/x360-sdk`; branch `main`.
- **Build XSDK:**
  ```bash
  cd foxhollow-1.0.30
  cmake -S . -B build-xsdk -DCMAKE_TOOLCHAIN_FILE=$HOME/tools/x360-sdk/cmake/xsdk.cmake
  cmake --build build-xsdk
  ```
- **Validação atual:** build XSDK e linkcheck whole-archive passam; 0 símbolos indefinidos (`link ok`, ~25 MB ELF, `.xex` gerado).
- **Próxima ação recomendada para a nova sessão:** Iniciar formalmente o **Marco 6** (Disco e Assets), revisando streams de áudio/dados, cancelamento de reads e alinhamento de blocos no runtime XSDK, mantendo o teste físico em paralelo quando o hardware estiver disponível.
- **Legenda:** `[x]` concluída; `[~]` parcial; `[ ]` pendente; `[→]` adiada, com motivo indicado.

## Marco 1 — CMake + Build Base

### Previstas
- Criar ramo CMake isolado para XSDK, evitar dependências/downloads de host e gerar o primeiro `.xex` de diagnóstico.

### Concluídas
- `[x]` Ramo `if (XSDK)` antecipado; configuração sem rede e primeiro `.xex` via `xsdk_add_xex`.
- `[x]` Toolchain PowerPC, endianness e estatísticas básicas registradas.

### Pendentes ou adiadas
- Nenhuma pendência bloqueante registrada. `xenia_scan` apontou instruções newlib não suportadas, sem impacto observado no empacotamento; não foi transformado em tarefa de runtime.

## Marco 2 — Núcleo + Endianness + FS/ISO / link XSDK

### Previstas
- Integrar `game`, `musyx` com SDL desligado e `port`; tratar endianness PPC; fechar compilação e link completo.

### Concluídas
- `[x]` `libgame.a` e `foxhollow_port` compilam; swaps são identidade no PPC big-endian.
- `[x]` Linkcheck whole-archive chegou a 0 símbolos indefinidos.

### Pendentes ou adiadas
- `[→]` Implementações reais de vários dispositivos ficaram para marcos posteriores: primeiro foram usados stubs para fechar build/link. O diagnóstico inicial encontrou 265 símbolos de runtime Aurora indefinidos; os subsistemas foram então separados por etapa.

## Marco 3 — Inicialização e Runtime / Deploy

### Previstas (backlog original)
- Estabilizar `init()` dentro de `gameMain`:
  - Acionar `OSInit`, `DVDInit`, `VIInit`, `PADInit`, `videoInit` e `mmInit`.
  - Confirmar progresso por etapas em `game:\foxhollow.log`.
  - Tratar falhas de subsistema sem travar o console.
- Completar o ciclo de execução:
  - Validar `gameLoop()` e `waitNextFrame()`.
  - Encerrar o título corretamente e confirmar que o `.xex` não termina prematuramente.
- Extrair a ISO no host e gerar pasta lançável; não abrir ISO no runtime do console.

### Concluídas
- `[x]` Entrypoint XSDK chama `gameMain`; diagnóstico registra marcos de inicialização.
- `[x]` DVD final lê arquivos extraídos em `files/`; scripts extraem, empacotam e validam `default.xex`, `sys/`, `files/` e `saves/`.
- `[x]` Erros de disponibilidade de GPU/apresentação/disco têm caminhos de saída e cleanup no bootstrap.

### Pendentes ou adiadas
- `[~]` O ciclo completo de jogo e a execução prolongada não foram validados no hardware.
- `[→]` A confirmação do boot completo e dos crashes por fase foi transferida para o Marco 11, pois exige Xbox físico; build/link não substituem essa execução.
- `[→]` GX real foi deslocado ao Marco 4: o backend Aurora original depende de C++/WebGPU, inadequado ao caminho XSDK, então o port adotou PM4 incremental.

## Marco 4 — Vídeo e GX

### Previstas (backlog original)
- Substituir `gx_stub.c`:
  - Vertex e formatos de vértice; matrizes de posição/normal/textura.
  - Viewport, projeção, culling, TEV color/alpha/blend/swap.
  - Texturas, mipmaps, wraps, fog, alpha compare e z-mode.
  - Display lists e FIFO.
- Implementar backend GX→PM4:
  - Reservar command buffer e gerar packets PM4.
  - Sincronizar draws com `xsdk_gpu_fence()`.
  - Resolver framebuffer e integrar `xsdk_present_begin()`/`xsdk_present_end()`.
- Ligar VI: 480p/720p, retrace, flip, progressive/interlaced, copy filter/display copy.

### Concluídas
- `[x]` Apresentação 720p, viewport/cull/z/blend, captura de vértices, matrizes, atributos/streams e mapeamento de primitivas (quads expandidos).
- `[x]` Caminhos fixos de vertex-color/textured e upload básico de CMPR/I/RGB5A3/RGB565.
- `[x]` Pipeline PM4 demonstrado por triângulo estático no hardware; isso prova apresentação básica, não render completo do jogo.
- `[~]` VI espera vblank via `xsdk_present_stats` e chama callbacks pre/post-retrace.

### Pendentes ou adiadas
- `[ ]` TEV completo e formatos tiled restantes; ficaram como compatibilidade após o marco fechar em nível técnico, não como equivalência GX integral.
- `[ ]` Display lists/FIFO e demais símbolos que continuam no-op, além de efeitos/formatos ainda não portados.
- `[ ]` VI: scan/field mode, flip/semântica de framebuffer, filtros e validação física.
- `[→]` A implementação foi incremental porque o backend Aurora original usa C++/WebGPU; o caminho XSDK requer PM4 e APIs próprias.

## Marco 5 — Entrada e UI

### Previstas (backlog original)
- Implementar PAD no XSDK: enumerar controles, mapear sticks/gatilhos e botões, vibração se disponível, remapeamento mínimo.
- Integrar menus/OSD: exibição de erros, debug overlay, estatísticas de GPU/apresentação e status de DVD/áudio.

### Concluídas
- `[x]` `PADRead` consulta XamInput nos quatro índices, mapeia botões/sticks/triggers, retorna máscara de portas e registra hotplug.
- `[x]` Clamp Aurora, calibração por offsets, chamadas de rumble e armazenamento das tabelas de bindings.

### Pendentes ou adiadas
- `[ ]` Teste físico de quatro controles e confirmação de rumble/remapeamento no Xbox.
- `[ ]` Menus/OSD e estatísticas de estado do jogo/dispositivos ainda não estão validados como experiência integrada.
- `[→]` Teclado não é emulado no XSDK; as tabelas de key bindings ficam armazenadas por compatibilidade, mas não produzem eventos de teclado.
- `[→]` Não foi realizado teste físico nesta etapa; é necessário o console e não há emulador disponível/suportado como substituto.

## Marco 6 — Disco e Assets

### Previstas (backlog original)
- Completar DVD/ISO: paths de kernel, streams assíncronos, cancelamento, streaming de áudio, cache/alinhamento e tratamento de arquivos ausentes.
- Reativar arquivos compactados: integrar/portar zlib, implementar `zlbDecompress`, testar `.zlb` e validar assets críticos no console.
- Completar MM/DVD: leituras alinhadas a 32 bytes, arquivos grandes, callbacks sem perda de estado e sem retries após EOF.

### Concluídas
- `[x]` Backend DVD final em `dvd_fs.c` lê os arquivos extraídos; teste host valida 5 arquivos, sync/async, callback e roundtrip de path.
- `[x]` Decoder ZLB zlib/DEFLATE para blocos stored/fixed/dynamic, limite de saída e Adler-32; harness temporário host passou 5 casos dirigidos e 60 fluxos determinísticos.
- `[x]` **Adicionado após o backlog original:** decoders THP Aurora de áudio/vídeo integrados ao alvo XSDK.

### Pendentes ou adiadas
- `[x]` Assets `.zlb` reais validados no host contra o decoder do repo: `linke.romlist.zlb` (6072 B), `mod57.zlb.bin` (5664 B) e `arwing/mod3.zlb.bin` (448 B) descompressaram com tamanho/Adler conferidos. Falta validar no jogo/Xbox (Marco 11).
- `[ ]` Validar THP com frames reais, buffers e sincronização áudio/vídeo em cutscenes/atração (trabalho adicionado após o backlog original); requer execução no Xbox.
- `[x]` Cancelamento de reads em `dvd_fs.c`: `DVDCancel`/`DVDCancelAsync`/`DVDCancelAll{,Async}` removem callbacks pendentes do bloco, marcam `DVD_STATE_CANCELED` e disparam o callback de cancelamento (semântica Aurora); harness temporário host passou.
- `[x]` Streams em `dvd_fs.c`: `DVDCancelStream{,Async}` (estado/`DVD_RESULT_CANCELED`/drop de pendente), `DVDStopStreamAtEnd{,Async}` (estado `DVD_STATE_END`) e `DVDPrepareStreamAsync` com validação de limites; harness temporário host passou. `DVDGetStreamPlayAddrAsync`/`DVDGetStreamPlayAddr` retornam o estado AI real (antes sempre 0, o que fazia o jogo cortar o stream no callback de play-addr).
- `[x]` Cache de handle por arquivo aberto em `dvd_fs.c` (`FhOpenFile{path,handle}`): leituras reutilizam o `FILE*` com `fseek` por leitura, sem `fopen`/`fclose` por operação; fechamento no `DVDClose`. Leituras não-alinhadas (offset/endereço/tamanho) e arquivo esparso de 200 MiB validados em harness host; harnesses anteriores sem regressão.
- `[ ]` Streaming de áudio contínuo e confirmação de desempenho/alinhamento no runtime final/Xbox continuam pendentes (sem ganho funcional pendente no backend de arquivos).
- `[x]` Fila de callbacks pendentes não perde mais entradas silenciosamente: ao encher (16), descarrega antes de enfileirar (fallback reentrante descarta só o mais antigo); harness host com 20 reads passou.
- `[x]` Seek/open honestos em `dvd_fs.c`: seek valida `0 <= offset <= length`, registra `cb.offset` e retorna erro/falso em inválido/`NULL`; `DVDFastOpen` não finge sucesso (sem tabela FST neste backend, retorna `FALSE`); `DVDOpen` falha se o `malloc` do path falhar. Nenhum chamador do jogo usa `DVDFastOpen`.
- `[x]` EOF vs erro em `dvd_fs.c`: leitura parcial no fim do arquivo retorna os bytes finais, além do EOF retorna 0 com estado `END`, e erro de I/O (`ferror`) vira `DVD_RESULT_FATAL_ERROR`; `fh_file_size` rejeita arquivos > 4 GiB em vez de truncar. Harness host temporário passou.
- `[ ]` Confirmar callbacks assíncronos e tratamento de EOF/falha no console.
- `[→]` O runtime final usa `files/`, não ISO montada no Xbox, conforme formato de entrega definido no Marco 3.

## Marco 7 — Áudio

### Previstas (backlog original)
- Conectar MusyX ao XAudio; criar `XAUDIO_RENDER_DRIVER_CLIENT`; gerar PCM e submeter por `XAudioSubmitRenderDriverFrame`.
- Submeter buffers compatíveis e sincronizar MusyX com callback.
- Implementar AI: callback DMA, start/stop, volume e streaming.
- Validar música, efeitos, `.adp/.sdt` e ausência de underruns/crashes no hardware.

### Concluídas
- `[x]` Cliente XAudio registra callback; `sndPCRender` produz 256 amostras a 48 kHz/6 canais, convertido para float planar em memória física e submetido ao driver.

### Pendentes ou adiadas
- `[ ]` Validar música, efeitos e streams reais, underruns e estabilidade no Xbox.
- `[~]` Preparação AI em `runtime_stub.c`: estado de play/volume/taxa DSP e DMA (addr/len/enable/callback com retorno do anterior) passaram a ser armazenados; getters adicionados. `fhAIGetDMAStartAddr` retorna o último `AIInitDMA` (fonte de mix do THP). `fhAIPrepareStream` valida como o host (length>0, múltiplo de 32) e retorna 1 com log — antes retornava 0 sempre, abortando qualquer stream `.adp` no jogo.
- `[x]` Decode ADP/DSP no XSDK: `fhAIPrepareStream` carrega o stream inteiro (`malloc` + `DVDReadPrio`) e o mixer no callback XAudio decodifica blocos de 32 B/28 frames (mesmo algoritmo do shim host), soma em FL/FR com volume AI e clamp. Equivalência com o decoder host provada em 20.000 comparações; `.adp` real (`vfp709.adp`) decodifica com pico/RMS audíveis.
- `[ ]` Validar música/streaming, fade por volume, underruns e sincronização no Xbox; diferença 48043→48000 Hz é ignorada (0,09% de pitch).
- `[~]` Áudio THP/attract: `fhMusyxStartOutput` registra shim de DMA callback e liga o enable DMA, destravando `AttractMovieAudio_Init(2)` (exigia callback prévio); o frame XAudio consome o buffer DMA ativo (32 kHz, reamostrado linear p/ 48 kHz), invoca o callback do jogo ao esgotar o buffer (máx. 4 refills/frame) e ignora o shim quando ele é o callback ativo. Ordem de cadeia/pitch no hardware ainda não validados.
- `[→]` A saída atual usa o renderer PC do MusyX diretamente no callback XAudio, em formato 48 kHz/6 canais esperado pelo XAudio, em vez do PCM stereo 32 kHz previsto inicialmente. Reavaliar AI DMA se algum caminho do jogo depender dele.

## Marco 8 — Memória e Arquitetura

### Previstas (backlog original)
- Revisar MM/heaps, substituir arena fixa se necessário, validar limites, corrupções/vazamentos e mapas grandes.
- Mapear memória física para GPU, validar alinhamento, `xsdk_gpu_alloc`, tiled layouts e endianness de estruturas GPU.
- Completar OS thread/time: semáforos, mensagens, threads, stopwatches e reset/pause.

### Concluídas
- `[x]` Há arena estática de 64 MiB e bump allocator básico; `OSGetTime/OSGetTick` usam `KeQuerySystemTime`.
- `[~]` Vertex streams/texturas usam buffers XSDK e sincronização de cache no caminho gráfico implementado.

### Pendentes ou adiadas
- `[~]` Heaps em `runtime_stub.c`: até 8 heaps independentes (antes o handle era ignorado e criar um heap clobberava o anterior), `OSFreeToHeap` libera o último bloco, `OSDestroyHeap`/`OSAddToHeap`/`OSCheckHeap`/`OSReferentSize`/`OSAllocFixed` implementados e overflow de tamanho barrado. Sem headers por alocação (o `mmInit` calcula a arena com folga de ~0x1a0 bytes); frees fora de ordem continuam vazando porque o bump allocator não reutiliza buracos.
- `[ ]` Validar limites/mapas grandes e detectar corrupção/vazamentos no console.
- `[~]` Auditoria GPU: `gx_vertex_stream.c` alocava o buffer uma vez com o tamanho do primeiro upload e uploads maiores copiavam por cima (overflow); agora há rastreio de capacidade com realocação via `xsdk_gpu_free`/`xsdk_gpu_alloc` quando necessário. Texturas usam buffers CPU `malloc` temporários nos caminhos vistos.
- `[ ]` Completar auditoria de alinhamento/memória física/tiled/endianness para todos os recursos e validar no hardware.
- `[~]` Threads OS no XSDK: `OSCreateThread` cria thread real via `xsdk_thread_create` (pool de 8 slots, campos do `OSThread` inicializados, wrapper marca RUNNING/MORIBUND e guarda o retorno em `val`); `OSExitThread` termina via `ExTerminateThread`. Filas de mensagem com `OS_MESSAGE_BLOCK` aguardam com sleep de 1 ms em vez de descartar/retornar vazio, para produtores/consumidores THP reais. `OSThreadQueue` tem semântica real: init limpa head/tail, `OSSleepThread` enfileira (estado WAITING) e bombeia retraces até `OSWakeupThread` desenfileirar a cabeça (estado RUNNING) — fluxo usado pela fila de flip de vídeo. `OSSuspendThread`/`OSResumeThread` usam contador de suspensão real; no XSDK, auto-suspensão e esperas (sleep de thread e filas `OS_MESSAGE_BLOCK`) estacionam a thread enquanto o contador > 0 — padrão usado pelas threads THP, que se suspendem e são retomadas pela principal. `OSCancelThread` cooperativo (SDK sem terminate de outra thread): marca `MORIBUND`, desenfileira e os pontos de espera se encerram via `ExTerminateThread(i)`. `OSYieldThread` usa `NtYieldExecution` no XSDK. Semáforos/mutexes/alarms/stopwatches não são usados pelo jogo (busca sem chamadas) e seguem não implementados.
- `[x]` Restante de OS/thread: `OSYieldThread`, `OSIsThreadSuspended`/`OSIsThreadTerminated`, prioridade get/set, `OSJoinThread` (espera no handle da thread no XSDK) e `OSDetachThread` (marca detach e fecha o handle).
- `[ ]` Validar threads/filas no hardware (deadlocks THP, ordem de escalonamento).
- `[→]` O backlog original não registra motivo específico para esse grupo ter ficado depois dos marcos de boot/GX; permanece sem validação host/console.

## Marco 9 — Save e Persistência

### Previstas (backlog original)
- Implementar CARD ou substituto: leitura/escrita segura, `game:\`, compatibilidade com saves FoxHollow e autosave.
- Persistir idioma, vídeo, áudio, controllers e caminho da ISO.

### Concluídas
- `[x]` Backend de arquivos em `game:\saves\`: mount/check, create/open/read/write/close/delete e serial estável.

### Pendentes ou adiadas
- `[x]` Lógica create/write/close/reabrir/delete validada no host extraindo a seção CARD real de `runtime_stub.c` (inclui abrir save pré-existente colocado em `saves/`, bounds, serial estável e rejeição de traversal). Resta só a confirmação no Xbox físico (criar, reiniciar, reabrir).
- `[~]` Autosave ligado no XSDK: `foxhollow_autosave.c` entrou no alvo, path padrão `game:\saves\autosave.bin` sem variável de ambiente, intervalo por contador de retraces (1800) em vez de `time()` e chamada a cada `VIWaitForRetrace` a partir do retorno. Compatibilidade de saves existentes: o backend CARD em arquivos não lê imagem de cartão GameCube — saves antigos FoxHollow (formato de arquivo cru) são lidos como arquivos em `game:\saves\` somente se já estiverem nesse formato.
- `[~]` Configuração persistente no XSDK: `game:\foxhollow.cfg` no formato `CHAVE=VALOR` (mesmas chaves `FOXHOLLOW_*` do host: idioma, estilo de tela, frame limit, paths etc.) é lido na primeira consulta e tem precedência sobre o ambiente; host mantém só variáveis de ambiente. Escrita do arquivo não é gerada pelo jogo — usuário edita manualmente.
- `[~]` Metadados de imagem/status são virtualizados; não é uma emulação completa de cartão GameCube.
- `[→]` Foi escolhido armazenamento em arquivos porque o pacote final usa `saves/`; persistência ainda requer teste físico, não executável pelo filesystem XSDK no host.

## Marco 10 — Compatibilidade e Conteúdo

### Previstas (backlog original)
- Suportar USA 1.0: confirmar `GSAE01` revision 0, mappings de assets, offsets e nomes case-sensitive.
- Considerar USA 1.1, Japão e Europa.
- Definir suporte a DLC/mods no Xbox 360 e isolar recursos desktop inexistentes.

### Concluídas
- `[x]` Build configurado para `VERSION_GSAE01`, `BUILD_VERSION=0`; ferramentas de extração usam a ISO USA 1.00/revision 0.
- `[x]` Extração e validação do pacote GSAE01 concluídas no host.

### Pendentes ou adiadas
- `[ ]` Compatibilidade em hardware e correção de mappings/offsets restantes ainda dependem do jogo rodando.
- `[→]` USA 1.1/Japão/Europa e DLC/mods não fazem parte do alvo inicial documentado; não há decisão de suporte registrada.

## Marco 11 — Estabilização no Console

### Previstas (backlog original)
- Primeira execução física: confirmar log de boot, leitura de disco, entrada em `gameMain` e `init()`.
- Diagnosticar por fase DVD/MM/GPU/áudio/PAD/ZLB.
- Corrigir invalid opcode, alignment, null pointer, GPU/heap/stack hangs/overflows.
- Teste de 30 minutos, mudanças de mapa, save/load, audio streams e trocas de estado.

### Concluídas
- `[x]` Diagnóstico de boot por fases integrado.
- `[~]` Pacote preliminar exibiu triângulo estático, confirmando GPU/apresentação PM4 básica.

### Pendentes ou adiadas
- `[ ]` Boot completo do jogo, log integral e execução de `init()`/game loop no Xbox ainda não foram confirmados.
- `[ ]` Testar fases, corrigir crashes e rodar estabilidade longa com mapas, saves, áudio e estados.
- `[→]` Testes não podem ser substituídos por build/link nem por emulador; requerem Xbox 360 físico e logs `game:\*.log`.

## Marco 12 — Otimização e Release

### Previstas (backlog original)
- Perfilar PowerPC 3-core: CPU, DMA, PM4, disco e GPU.
- Otimizar render calls, cópias, cache/invalidação, alinhamento e tamanho de build.
- Publicar `.xex`, documentação da ISO/toolchain, log/config padrão, requisitos físicos e checklist de execução.

### Concluídas
- `[x]` Scripts de extração/empacotamento/validação e pacote preliminar existem.
- `[~]` Build XEX e link XSDK são reproduzíveis no host.

### Pendentes ou adiadas
- `[ ]` Perfil/otimização de desempenho e tamanho no console.
- `[ ]` Release final, instruções e checklist após conclusão técnica e teste físico.
- `[→]` A distribuição foi explicitamente colocada depois da conclusão técnica; não distribuir assets proprietários.
- `[→]` SDK atual não gera GOD/CON/PIRS; formato previsto é pasta lançável por Aurora/FSD.

## Critérios originais de conclusão do roadmap

- `[x]` Build/link reproduzíveis no Linux/XSDK.
- `[~]` `.xex` e triângulo PM4 testados no hardware; boot completo do jogo ainda não confirmado.
- `[ ]` Ler GSAE01, renderizar cenas do jogo, receber controle, reproduzir MusyX, carregar mapas/texturas/modelos e iniciar partida.
- `[ ]` Salvar/carregar e operar por tempo prolongado sem crashes conhecidos.
- `[ ]` Fechar validação física e release documentada.
