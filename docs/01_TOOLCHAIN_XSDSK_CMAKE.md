# 01 — Toolchain x360-sdk e Integração com CMake

## Visão geral do `xsdk.cmake`
O arquivo `~/tools/x360-sdk/cmake/xsdk.cmake` configura:
- `CMAKE_SYSTEM_NAME = Generic` e `CMAKE_SYSTEM_PROCESSOR = powerpc`
- `XSDK = TRUE`
- Compiladores em `$ENV{HOME}/xsdk-gcc/bin/powerpc-xsdk-elf-{gcc,g++,ar,ranlib,objdump}`
- Flags iniciais: `-mcpu=cell -fno-pic` (e `-Wa,-mregnames` no assembler)
- Linker: `-static -nostdlib -T ${XSDK_ROOT}/src/xsdk.ld` com `${XSDK_ROOT}/build/libxsdk.a -lstdc++ -lc -lm -lgcc`
- `CMAKE_HAVE_LIBC_PTHREAD = 1`
- `CMAKE_FIND_ROOT_PATH_MODE_{LIBRARY,INCLUDE,PACKAGE} = ONLY` apontando para `${XSDK_TOOLCHAIN}/powerpc-xsdk-elf` e `${XSDK_ROOT}/include`.

## Empacotamento `.xex` com `xsdk_add_xex(target)`
Após criar o executável alvo (ex.: `add_executable(starfox360 ...)`), chame `xsdk_add_xex(starfox360)` quando `XSDK` estiver ativo.
A macro automaticamente:
1. Adiciona `libxsdk.a` e `xsdk.ld` em `LINK_DEPENDS`.
2. Executa `objdump -d` passando pelo `xenia_scan.py` (aviso do que o Xenia ignoraria).
3. Executa `elf2xex.py` gerando `<dir>/starfox360.xex`.

## Diretrizes para o `CMakeLists.txt` do FoxHollow sob `if (XSDK)`
- Não invoque `AuroraCopyRuntimeDLLs.cmake` nem geração de `.def` com `llvm-nm` (`WIN32`).
- Não exija `CURL` quando `XSDK` estiver ativo.
- Garanta que `extern/musyx` use `MUSYX_ENABLE_SDL=OFF` no target `XSDK`.
- Inspecione `~/tools/x360-sdk/include/xsdk/` e `~/tools/x360-sdk/src/` para usar exatamente os símbolos, macros e funções fornecidos pela `libxsdk.a` (nunca invente funções que não existam nos headers do `x360-sdk`).
