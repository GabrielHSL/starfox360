# AGENTS.md — StarFox360 (FoxHollow 1.0.30 -> Xbox 360 via openpak/x360-sdk)

## 1. Regras de autoria e estilo (FoxHollow + XSDK)
- Siga a diretriz original do FoxHollow para textos voltados a humanos: não escreva prosa gerada por IA destinada a leitura humana em mensagens de commit, descrições de PR ou comentários de código; mantenha comentários de código mínimos ou inexistentes quando não estritamente necessários para invariantes técnicas.
- Toda a lógica do port deve ser projetada para o ambiente real do usuário em Linux Mint: toolchain `~/xsdk-gcc` (`powerpc-xsdk-elf-gcc` / `g++`), SDK ativo `~/tools/x360-sdk-xen` (xenosworks; openpak `~/tools/x360-sdk` preservado como fallback — ver `docs/STATUS.md`), CMake com `-DCMAKE_TOOLCHAIN_FILE=~/tools/x360-sdk-xen/cmake/xsdk.cmake` e `xsdk_add_xex(...)`.
- Não dependa de emulador (Xenia é opcional/indisponível no host); priorize compilação limpa no Linux, testes unitários/de host quando aplicável e execução/logs no Xbox 360 físico (`game:\*.log`).

## 2. Sinais de compilação do x360-sdk
- Em CMake (`xsdk.cmake`): a variável `XSDK` é `TRUE`, `CMAKE_SYSTEM_NAME` é `Generic`, `CMAKE_SYSTEM_PROCESSOR` é `powerpc`, e `BUILD_SHARED_LIBS` é `OFF`.
- Em C/C++: o compilador define `__XSDK__` e compila com `-mcpu=cell -fno-pic` (PowerPC Big-Endian) e `-static -nostdlib -T .../src/xsdk.ld` linkando `libxsdk.a`, `-lstdc++`, `-lc`, `-lm`, `-lgcc`.
- Headers do SDK ativo ficam em `~/tools/x360-sdk-xen/include` (incluindo `xsdk/`, `sys/`, `netinet/`, `arpa/`, `poll.h`, `netdb.h`).

## 3. Arquitetura real do foxhollow-1.0.30 e o que adaptar para XSDK
- **Descompilação (`game/src/`, `game/include/`, `port/compiling.txt`):** Código C (`-std=gnu11 -fsigned-char -fcommon`) para `VERSION_GSAE01` / `BUILD_VERSION=0`. Evite reescrever a lógica do jogo; mantenha-a coesa com `port/include/foxhollow_compat.h`.
- **Endianness (`port/include/foxhollow_compat.h`, `port/src/game_endian.c`):** GameCube e Xbox 360 são ambos PowerPC Big-Endian. Quando `defined(__XSDK__)` (ou Big-Endian), rotinas de swap entre formato Big-Endian do jogo/disco e CPU devem ser neutralizadas/identidade para não inverter dados já em Big-Endian.
- **Áudio (`extern/musyx`, `port/src/musyx_output.c`):** O FoxHollow usa MusyX com `MUSYX_ENABLE_SDL=OFF` disponível no `CMakeLists.txt`. Conecte a saída PCM em `port/src/musyx_output.c` à API de áudio exposta em `~/tools/x360-sdk-xen/include/xsdk/`.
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
- Use o MCP `memory` para registrar fatos estaveis e decisoes ja fechadas (ex.: caminhos do `~/xsdk-gcc` e `~/tools/x360-sdk-xen`, stubs criados, regras de endianness) em vez de reler os mesmos arquivos inteiros repetidamente.
- Evite abrir arquivos grandes completos quando uma busca direcionada ou leitura de trecho resolver.
- Para saidas longas de compilacao/linkagem, salve em `/tmp/starfox360_build.log` e use `./scripts/build_errors.sh` para inspecionar apenas os erros relevantes.

## Regras Estritas de Economia de Tokens
- **PROIBIDO** listar recursivamente a árvore completa do código (`find`, `tree`, `ls -R`) ou ler arquivos `.c`/`.h` inteiros com mais de 200 linhas.
- Use **sempre** busca por padrão (`grep` / `ripgrep`) com limite de resultados (`head -n 30`) e leia apenas intervalos específicos de linhas (ex.: linhas 1 a 80).
- **PROIBIDO** ler múltiplos headers do `x360-sdk` de uma vez; consulte apenas o header exato citado em um erro de compilação.
- Mantenha `docs/STATUS.md` abaixo de 80 linhas (sobrescreva seções antigas; histórico vai para `docs/DEVLOG.md`).
- Trabalhe em **micro-tarefas de 1 arquivo ou 1 erro por turno**.

## Regras Estritas de Limite de Contexto (Obrigatório)
1. Nunca execute `find`, `tree` ou `ls -R` na pasta do código-fonte do jogo.
2. Nunca leia arquivos `.c`/`.h` inteiros acima de 200 linhas — use `grep -rn` e leia apenas fatias pontuais de linhas.
3. Corrija no máximo 1 subsistema ou 1 lote pequeno de erros por turno e atualize `docs/STATUS.md` (máx. 80 linhas).
4. Se o contexto passar de 80k tokens, pare, salve o estado em `docs/STATUS.md` e peça ao usuário para abrir nova sessão (`/clear` ou `/new`).
