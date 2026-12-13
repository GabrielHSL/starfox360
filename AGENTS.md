# AGENTS.md — StarFox360 (FoxHollow 1.0.30 -> Xbox 360 via openpak/x360-sdk)

## 1. Regras de autoria e estilo (FoxHollow + XSDK)
- Siga a diretriz original do FoxHollow para textos voltados a humanos: não escreva prosa gerada por IA destinada a leitura humana em mensagens de commit, descrições de PR ou comentários de código; mantenha comentários de código mínimos ou inexistentes quando não estritamente necessários para invariantes técnicas.
- Toda a lógica do port deve ser projetada para o ambiente real do usuário em Linux Mint: toolchain `~/xsdk-gcc` (`powerpc-xsdk-elf-gcc` / `g++`), SDK `~/tools/x360-sdk` (`libxsdk.a`, `xsdk.ld`, `cmake/xsdk.cmake`), CMake com `-DCMAKE_TOOLCHAIN_FILE=~/tools/x360-sdk/cmake/xsdk.cmake` e `xsdk_add_xex(...)`.
- Não dependa de emulador (Xenia é opcional/indisponível no host); priorize compilação limpa no Linux, testes unitários/de host quando aplicável e execução/logs no Xbox 360 físico (`game:\*.log`).

## 2. Sinais de compilação do x360-sdk
- Em CMake (`xsdk.cmake`): a variável `XSDK` é `TRUE`, `CMAKE_SYSTEM_NAME` é `Generic`, `CMAKE_SYSTEM_PROCESSOR` é `powerpc`, e `BUILD_SHARED_LIBS` é `OFF`.
- Em C/C++: o compilador define `__XSDK__` e compila com `-mcpu=cell -fno-pic` (PowerPC Big-Endian) e `-static -nostdlib -T .../src/xsdk.ld` linkando `libxsdk.a`, `-lstdc++`, `-lc`, `-lm`, `-lgcc`.
- Headers do SDK ficam em `~/tools/x360-sdk/include` (incluindo `xsdk/`, `sys/`, `netinet/`, `arpa/`, `poll.h`, `netdb.h`).

## 3. Arquitetura real do foxhollow-1.0.30 e o que adaptar para XSDK
- **Descompilação (`game/src/`, `game/include/`, `port/compiling.txt`):** Código C (`-std=gnu11 -fsigned-char -fcommon`) para `VERSION_GSAE01` / `BUILD_VERSION=0`. Evite reescrever a lógica do jogo; mantenha-a coesa com `port/include/foxhollow_compat.h`.
- **Endianness (`port/include/foxhollow_compat.h`, `port/src/game_endian.c`):** GameCube e Xbox 360 são ambos PowerPC Big-Endian. Quando `defined(__XSDK__)` (ou Big-Endian), rotinas de swap entre formato Big-Endian do jogo/disco e CPU devem ser neutralizadas/identidade para não inverter dados já em Big-Endian.
- **Áudio (`extern/musyx`, `port/src/musyx_output.c`):** O FoxHollow usa MusyX com `MUSYX_ENABLE_SDL=OFF` disponível no `CMakeLists.txt`. Conecte a saída PCM em `port/src/musyx_output.c` à API de áudio exposta em `~/tools/x360-sdk/include/xsdk/`.
- **Rede (`port/src/net/`):** Em builds de host Linux/Windows/macOS há dependências como `CURL` / `winhttp` / `NSURLSession`. No target `XSDK`, isole/substitua por stubs sem dependência de `libcurl` externo.
- **Aurora e Dependências (`extern/aurora`, `extern/borealis`, `CMakeLists.txt`):** No target `XSDK`, evite dependências desktop/mobile como Dawn/WebGPU, SDL3 runtime DLLs, `llvm-nm` `.def` exports ou `FetchContent` de fontes externas que exijam rede/host.
- **ISO e entrega do jogo:** O usuário possui `Star Fox Adventures (USA) (v1.00).iso` (`revision 0`). Use-a no host para extrair o FST em `sys/` e `files/`. O runtime XSDK final não deve abrir ISO no console: a pasta lançável contém `default.xex`, `sys/`, `files/` e `saves/`.

## 4. Documentação de apoio
Consulte os guias em `docs/` antes de alterar cada subsistema:
- `docs/01_TOOLCHAIN_XSDSK_CMAKE.md`
- `docs/02_FOXHOLLOW_SUBSISTEMAS_E_ENDIANNESS.md`
- `docs/03_MCPS_E_FLUXO_OPENCODE.md`

## Continuidade e Handoff entre Sessões (Obrigatório)
1. Sempre leia `docs/STATUS.md` antes de iniciar qualquer alteração de código ou build.
2. Ao concluir uma etapa, resolver um erro de compilação/linker ou antes de encerrar a sessão, atualize `docs/STATUS.md` com o estado atual (o que compila, erro atual e próxima ação) e registre a decisão técnica em `docs/DEVLOG.md`.

## Economia de Contexto e Uso de MCP
- Use o MCP `memory` para registrar fatos estaveis e decisoes ja fechadas (ex.: caminhos do `~/xsdk-gcc` e `~/tools/x360-sdk`, stubs criados, regras de endianness) em vez de reler os mesmos arquivos inteiros repetidamente.
- Evite abrir arquivos grandes completos quando uma busca direcionada ou leitura de trecho resolver.
- Para saidas longas de compilacao/linkagem, salve em `/tmp/starfox360_build.log` e use `./scripts/build_errors.sh` para inspecionar apenas os erros relevantes.
