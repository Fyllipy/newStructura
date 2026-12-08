# Reproduzir o ambiente do zero (build e testes do módulo)

Objetivo: sair da pasta principal, de um clone ou de um worktree até o `ctest` completo sem copiar DLL, `.enc`, `.lib` ou modelo `.dat` de outra pasta, e **sem tocar nas pastas de build de ninguém**.

## Pré-requisitos (instalados na máquina, fora do repositório)

| Item | Observação |
|---|---|
| Visual Studio (C++, x64) e CMake | os mesmos de `build_dev.bat` |
| Python no PATH | usado pelos `CMakeLists.txt` dos solvers |
| Qt 6 (kit msvc) | parâmetro `-QtPrefix` ou variável `STRUCTURA_QT_PREFIX` |
| VTK 9 compilado | parâmetro `-VtkDir` ou variável `STRUCTURA_VTK_DIR` |
| 6 GB de memória livre | o script espera até 10 minutos antes de cada compilação e desiste |

## Passo a passo

```powershell
# desenvolvimento (ON)
powershell -ExecutionPolicy Bypass -File tools\preparar_worktree.ps1 `
  -QtPrefix D:\Qt\6.9.3\msvc2022_64 -VtkDir D:\src\VTK\build\lib\cmake\vtk-9.5
# protegido (OFF)
powershell -ExecutionPolicy Bypass -File tools\preparar_worktree.ps1 -Protegido `
  -QtPrefix D:\Qt\6.9.3\msvc2022_64 -VtkDir D:\src\VTK\build\lib\cmake\vtk-9.5
```

O script (o nome ficou da fase em que o módulo tinha worktree próprio):

1. espelha `Structuradll`, `Femdll`, `cmake` e `tools` em `build-cbfem\solvers\src` (os `CMakeLists.txt` dos solvers fixam a saída ao lado do fonte);
2. compila `rds.dll` e `mefs.dll` com `STRUCTURA_DEV_BUILD=ON` e com os eventos pós-build desligados: **não roda `protect_pe.py` e não copia nada para a raiz**; as DLLs ficam em `build-cbfem\solvers\bin`;
3. configura `build-cbfem\on` com `STRUCTURA_DEV_SOLVER_DIR` apontando para essa pasta (ou `build-cbfem\off`, com `-Protegido`);
4. compila e roda `ctest -j 2`.

Antes de cada passo o script confere se há `cl`, `link`, `cmake` ou `ctest` em execução e, se houver, **não começa** (um build ou teste por vez no computador; nenhum processo é encerrado).

`-SemTestes` pula o passo 4. Tudo o que o script gera fica em `build-cbfem\`, que contém o próprio `.gitignore` (o da raiz não é alterado).

A pasta de distribuição (`STRUCTURA_DIST_DIR`) fica dentro de `build-cbfem\`: o passo de distribuição **apaga** o destino antes de copiar, e o padrão do projeto aponta para `dist\`.

A raiz do repositório tem `rds.*` e `mefs.*` **versionados** (os solvers de release, protegidos). Este roteiro não os usa nem os altera: os testes carregam as DLLs compiladas do fonte.

O `lote_10_ligacoes.dat`, antes lido de uma pasta local, é gerado pelo próprio teste em pasta temporária (`src/tests/GridModelFixture.h`).

## Testes do núcleo CBFEM

Ficam no projeto `Femdll`, fora do `ctest` do aplicativo:

```powershell
cmake --build build-cbfem\solvers\src\Femdll\build --config Release --target cbfem_tests
build-cbfem\solvers\src\Femdll\build\bin\Release\cbfem_tests.exe
```

## Dois modos de build

| | `STRUCTURA_DEV_BUILD=ON` | `OFF` (protegido, o do release) |
|---|---|---|
| Solver | DLL em claro de desenvolvimento | só `.enc` com sessão licenciada |
| `ctest` | 71 testes; é o portão obrigatório de todo commit | 72 registrados: 9 aparecem como **não executados** (label `requer-build-de-desenvolvimento`), 2 funções do `TestConnectionManager` são puladas (label `...-parcial`) e há 1 teste a mais, que prova a recusa da chave de teste |

Um teste "não executado" no `OFF` não é um teste aprovado.

## O que não fazer

- Não rodar `build_solvers.bat` para desenvolver: ele é o caminho do release (protege, copia para a raiz e cifra).
- Não copiar `rds.*`/`mefs.*` de outro checkout para a raiz, nem commitar os da raiz fora de um release.

## Nota sobre a verificação dos saltos

Os testes que carregam o solver pelo caminho usam `STRUCTURA_TEST_SOLVER_DIR`, a mesma pasta de `STRUCTURA_DEV_SOLVER_DIR`. No `ctest`, um salto conta como aprovado: ao mexer nisso, conferir os saltos rodando o executável com `-o saida.txt,txt`.
