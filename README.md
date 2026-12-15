# StarFox360

Port nativo de **Star Fox Adventures** (GameCube, USA v1.00) para **Xbox 360**
(RGH/JTAG), construído sobre a decompilação **FoxHollow 1.0.30** e o SDK homebrew
**xsdk**.

Não é emulador: o código do jogo é compilado para o PowerPC do Xbox 360. GameCube
e Xbox 360 são ambos PowerPC big-endian, o que simplifica a ordem de bytes.

> Este repositório não contém assets do jogo. Você precisa da sua própria ISO de
> Star Fox Adventures (USA, v1.00, revision 0).

## Estado

- Marco atual: **Marco 4C** (primeira imagem do jogo via Aurora GX/vulkan4xenon).
- Última build: **alpha53** (XEX `e06fca80…`, zip `2ac4c701…`), aguardando teste físico.
- Estado vivo em [`docs/STATUS.md`](docs/STATUS.md); histórico em [`docs/DEVLOG.md`](docs/DEVLOG.md).

## Requisitos

- Linux Mint (host de desenvolvimento).
- Toolchain `~/xsdk-gcc` (`powerpc-xsdk-elf-gcc`/`g++`).
- SDK `~/tools/x360-sdk-xen` (xenosworks); `~/tools/x360-sdk` (openpak) como fallback.
- ISO `Star Fox Adventures (USA) (v1.00).iso` para extrair `sys/` e `files/`.
- Xbox 360 com RGH/JTAG (Aurora/FSD) para executar o pacote.

## Build

```sh
cd foxhollow-1.0.30
cmake -S . -B build-xsdk-xen \
  -DCMAKE_TOOLCHAIN_FILE=$HOME/tools/x360-sdk-xen/cmake/xsdk.cmake
cmake --build build-xsdk-xen
```

Variante com Aurora integrada: `build-xsdk-aurora` (`FOXHOLLOW_AURORA_GX=ON`).

Fallback openpak:

```sh
FH_BUILD_DIR=build-xsdk XSDK_DIR=$HOME/tools/x360-sdk tools/xsdk_linkcheck.sh
```

## Executar no console

A pasta lançável contém `default.xex`, `sys/`, `files/` e `saves/`, copiada para o
console (Aurora/FSD). O log do título fica em `game:\default.log`.

## Estrutura

```
AGENTS.md              regras de trabalho (lidas por todos os agentes)
docs/                  documentação: guias, STATUS (curto) e DEVLOG (histórico)
foxhollow-1.0.30/      upstream FoxHollow + adaptações do port para XSDK
refs/                  projetos de referência (não versionado)
scripts/               utilitários (ex.: build_errors.sh)
```

A ISO e as referências não são versionadas.

## Documentação

- [`docs/README.md`](docs/README.md): índice dos documentos.
- [`docs/STATUS.md`](docs/STATUS.md): estado atual.
- [`docs/DEVLOG.md`](docs/DEVLOG.md): histórico técnico.
- [`AGENTS.md`](AGENTS.md): regras do projeto.

## Licença

FoxHollow 1.0.30: CC0 1.0 (`foxhollow-1.0.30/LICENSE`).
