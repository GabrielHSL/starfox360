# Marco 11 — Preparação (teste físico no Xbox 360)

Pré-condição: pacote com `default.xex`, `sys/`, `files/`, `saves/` validado no host
(`tools/validate_xbox360_release.py`). Log do título em `game:\default.log`
(nome deriva do XEX; `xsdk_log_open()` é chamado no entrypoint — sem ele o log
se perde). Heartbeat `vi: retrace N heartbeat` a cada 600 retraces localiza
a última fase viva antes de um hang. Botão-guia (Xbox) em qualquer controle
durante `VIWaitForRetrace` encerra o título (`ExTerminateThread`).

## 1. Ordem de boot esperada (diagnóstico por fases em `game_boot_diag.c`)

1. `OSInit` → 2. `DVDInit` (root `files/`, log `dvd_fs: root ...`) → 3. `VIInit`
→ 4. `PADInit` → 5. `mmInit` → 6. retorno de `init()` → 7. `gameLoop`.
Primeira fase ausente no log = ponto do crash/hang.

## 2. Inventário GX no-op (70 em `gx_stub.c`, contados em 2026-12-13)

- **Display lists/FIFO (7):** `GXBeginDisplayList`, `GXCallDisplayList`,
  `GXEndDisplayList` (retorna 0), `GXGetFifoPtrs`, `GXInitFifoBase`,
  `GXSetCPUFifo`, `GXSetGPFifo` — se o jogo montar cena por display list,
  nada desenha (falha visual silenciosa, sem crash). Hardening aplicado:
  `GXInit` retorna FIFO estático válido (não NULL) e `GXGetFifoPtrs` zera
  as saídas — `GXFlush_` guardava `fifo_put` não-inicializado na fila de flip.
- **TEV/indirect (14):** `GXSetTev*`, `GXSetNumIndStages`, `GXSetIndTex*` —
  cores/shaders fixos atuais ignoram estágios TEV; esperar artefato de cor.
- **Iluminação/canais (12):** `GXInitLight*`, `GXLoadLightObjImm`,
  `GXSetChanAmbColor`, `GXSetChanMatColor` — cena sem luz dinâmica.
- **Cópia de tela/textura (8):** `GXCopyTex`, `GXSetCopyFilter`,
  `GXSetDispCopy*`, `GXSetTexCopy*`, `GXPeekZ` — Vídeo: sem copy-filter;
  previews/minimaps por cópia ficam vazios.
- **Vértices imediatos curtos (7):** `GXPosition1x8/1x16`, `GXTexCoord1x8/1x16`,
  `GXTexCoord2s16`, `GXColor1x16`, `GXNormal3s8` — só afetam se o jogo usar
  esses formatos diretos (arrays indexados passam por outro caminho).
- **Estado diverso (19):** fog (`GXSetFog`), scissor, alpha compare/update,
  pixel fmt, field mode, line/point size, dither, viewport jitter, syncs —
  efeitos ausentes, sem crash esperado.
- **Corrigido nesta preparação:** `GXGetTexBufferSize` retornava 0 com
  alocação em `textureAlloc` (overflow de heap) — implementado pela fórmula
  do Aurora; `GXGetTexObjFmt/Width/Height` leem `dummy[1..2]` gravados por
  `fhGXTextureCreate`. Retornos errados restantes dignos de nota:
  `GXEndDisplayList`=0 (consistente com DL no-op).

## 3. Roteiro de teste (30 min)

1. Boot: log completo das 7 fases; sem restart do console.
2. Logo/título: PAD responde (4 portas), saída de áudio sem underrun audível.
3. Nova partida: mapa carrega (DVD), texturas/músicas aparecem — anotar
   glitches por categoria do inventário acima.
4. Troca de estado: menu→jogo→pause, save (criar), reiniciar o XEX, load.
5. Cutscene/attract (THP): áudio DMA + vídeo sincronizados, sem deadlock.
6. 30 min contínuos: vazamento de heap (arena 64 MiB bump, sem reuso de
   buracos), streams `.adp`, sem hang de thread.

## 4. Critério de saída do Marco 11

Boot completo + partida iniciada + save/load persistente + 30 min sem crash,
com crashes por fase corrigidos e pendências físicas dos Marcos 4–10
reclassificadas (corrigidas ou aceitas como limitação documentada).
