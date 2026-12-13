# 02 — Subsistemas do FoxHollow, Endianness e Compatibilidade

## Pontos críticos no código do FoxHollow 1.0.30
1. **Macro `__XSDK__` e Big-Endian:**
   - Tanto o GameCube quanto o Xbox 360 usam arquitetura PowerPC Big-Endian.
   - Revise `port/include/foxhollow_compat.h`, `port/src/game_endian.c` e leitores de dados/ISO para que conversões entre Big-Endian do jogo e CPU não façam byte-swap indevido sob `__XSDK__`.
   - Mantenha funções de leitura explícita em Big-Endian (`fhReadBE16`, `fhReadBE32`, `fhReadBE64`, `fhReadBEF32`) coerentes com a ordem de bytes na memória.

2. **Entrada do programa (`src/main.c` e entrypoint XSDK):**
   - Verifique como `libxsdk.a` inicia a execução e passa `argc`/`argv` ou inicializa dispositivos/filesystem (`game:\`, logs, etc.).
   - No desenvolvimento host, use a ISO `Star Fox Adventures (USA) (v1.00).iso`, revisão `0`, para extrair o FST e criar a árvore `sys/`/`files/`. No console, use apenas os arquivos extraídos; o runtime final não deve abrir ISO.

3. **Gráficos e Aurora (`extern/aurora`):**
   - O FoxHollow 1.0.30 usa Aurora (`aurora::core`, `aurora::gx`, `aurora::dvd`, `aurora::os`, `aurora::pad`, `aurora::vi`, etc.).
   - Verifique os backends disponíveis no `x360-sdk` (`~/tools/x360-sdk/include/xsdk/`) e adapte os backends de vídeo, input, filesystem e logging de forma modular, preservando a compilação do host quando `NOT XSDK`.

4. **Áudio (`extern/musyx` + `port/src/musyx_output.c`):**
   - Com `MUSYX_ENABLE_SDL=OFF`, implemente a saída de áudio em `port/src/musyx_output.c` usando as primitivas de áudio do `x360-sdk` (ou stub seguro durante os primeiros marcos de compilação).

5. **Rede e Crash Handler (`port/src/net/`, `port/src/crash_handler.cpp`):**
   - Substitua ou isole implementações baseadas em `CURL` / `winhttp` / `NSURLSession` no bloco `if (XSDK)` / `#ifdef __XSDK__`.
   - Direcione logs e diagnósticos de falha para `game:\starfox360.log` e/ou saída de console do SDK.
