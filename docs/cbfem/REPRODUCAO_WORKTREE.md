# Reproduzir um worktree do zero (build de desenvolvimento e testes)

Objetivo: sair de um clone ou worktree recém-criado até o `ctest` completo sem copiar DLL, `.enc`, `.lib` ou modelo `.dat` de outra pasta.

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
git worktree add ..\meu-worktree <branch>
cd ..\meu-worktree
powershell -ExecutionPolicy Bypass -File tools\preparar_worktree.ps1 `
  -QtPrefix D:\Qt\6.9.3\msvc2022_64 -VtkDir D:\src\VTK\build\lib\cmake\vtk-9.5
```

O script:

1. espelha `Structuradll`, `Femdll`, `cmake` e `tools` em `build-dev\_solvers\src` (os `CMakeLists.txt` dos solvers fixam a saída ao lado do fonte);
2. compila `rds.dll` e `mefs.dll` com `STRUCTURA_DEV_BUILD=ON` e com os eventos pós-build desligados: **não roda `protect_pe.py` e não copia nada para a raiz**; as DLLs ficam em `build-dev\_solvers\bin`;
3. configura `build-dev` com `STRUCTURA_DEV_SOLVER_DIR` apontando para essa pasta;
4. compila e roda `ctest -j 2`.

A raiz do repositório tem `rds.*` e `mefs.*` **versionados** (os solvers de release). Este roteiro não os usa nem os altera: os testes carregam as DLLs compiladas do fonte.

`-SemTestes` pula o passo 4. Tudo o que o script gera fica em `build-dev\` (ignorado pelo git).

O `lote_10_ligacoes.dat`, antes lido de uma pasta local, é gerado pelo próprio teste em pasta temporária (`src/tests/GridModelFixture.h`).

## Dois modos de build

| | `STRUCTURA_DEV_BUILD=ON` (este roteiro) | `OFF` (protegido, o do release) |
|---|---|---|
| Solver | DLL em claro de desenvolvimento | só `.enc` com sessão licenciada |
| `ctest` | 71 testes; é o portão obrigatório de todo commit | 72 registrados: 9 aparecem como **não executados** (label `requer-build-de-desenvolvimento`), 2 funções do `TestConnectionManager` são puladas (label `...-parcial`) e há 1 teste a mais, que prova a recusa da chave de teste |

Um teste "não executado" no `OFF` não é um teste aprovado.

## O que não fazer

- Não rodar `build_solvers.bat` para desenvolver: ele é o caminho do release (protege, copia para a raiz e cifra).
- Não copiar `rds.*`/`mefs.*` de outro checkout para a raiz, nem commitar os da raiz fora de um release.

## Prova (08/12/2026)

Worktree novo, sem arquivo ignorado e **com os `rds.*`/`mefs.*` da raiz apagados**, roteiro acima do começo ao fim: 71/71 no `ctest`. Nos nove testes que usam solver, os únicos saltos são alheios a ele (catálogo embutido no executável, dumps de desenvolvimento, limite da Demo, capturas de tela).

Os testes que carregam o solver pelo caminho usam `STRUCTURA_TEST_SOLVER_DIR`, a mesma pasta de `STRUCTURA_DEV_SOLVER_DIR`. Antes apontavam para a raiz e, com ela presente, carregavam a DLL de release versionada. No `ctest`, um salto conta como aprovado: ao mexer nisso, conferir os saltos rodando o executável com `-o saida.txt,txt`.
