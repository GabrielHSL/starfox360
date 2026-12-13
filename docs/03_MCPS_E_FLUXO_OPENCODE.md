# 03 — MCPs e Fluxo de Trabalho com OpenCode e Gemini CLI

## Servidores MCP úteis no Linux Mint
- **`filesystem` (`@modelcontextprotocol/server-filesystem`):** Aponte para `/home/gabriel/Documentos/starfox360` e `/home/gabriel/tools/x360-sdk` para inspecionar headers em `include/xsdk/`, `src/` e `tools/` do SDK sem suposições.
- **`sequential-thinking` (`@modelcontextprotocol/server-sequential-thinking`):** Útil para planejar mudanças em `CMakeLists.txt`, `extern/aurora` e `port/` em etapas pequenas e verificáveis.
- **`github` (`@modelcontextprotocol/server-github`):** Opcional, para consultar referências como `openpak/x360-sdk`, `JackPriceBurns/foxhollow` ou `xenosworks/dusklight-xenon`.

## Fluxo de trabalho recomendado (sem emulador)
1. **Inspecionar SDK e Árvore:** Listar headers em `~/tools/x360-sdk/include/xsdk/` e checar o status de `~/xsdk-gcc` e `~/tools/x360-sdk/build/libxsdk.a`.
2. **Marco 1 (CMake + Build Base):** Configurar build fora da árvore com `-DCMAKE_TOOLCHAIN_FILE=~/tools/x360-sdk/cmake/xsdk.cmake` e alcançar a geração de `.xex` via `xsdk_add_xex`.
3. **Marco 2 (Núcleo + Endianness + FS/ISO):** Integrar `game`, `musyx` (`MUSYX_ENABLE_SDL=OFF`) e `port` sob `__XSDK__`, resolvendo símbolos da `libxsdk.a`.
4. **Marco 3 (Deploy no Console Físico):** Extraia a ISO no host, gere uma pasta com `default.xex`, `sys/` e `files/`, lance pela Aurora/FSD no Xbox 360 RGH e analise `game:\*.log`. A ISO não acompanha o título no console.
