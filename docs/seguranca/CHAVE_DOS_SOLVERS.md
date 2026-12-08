# Chave que cifra os solvers (`rds.enc`, `mefs.enc`)

Estado em 08/12/2026. Este documento não contém nenhuma chave e nenhum passo dele deve imprimir uma.

## Situação

- A chave que cifra os `.enc` atuais é derivada da semente de desenvolvimento do servidor (versão 2) e esteve escrita em quatro arquivos do repositório. **Está exposta para quem tem acesso ao repositório ou ao histórico.**
- Os fontes atuais não contêm mais chave nenhuma (teste `noSolverKeyIsWrittenInTheSources`). O histórico do git continua contendo, e reescrevê-lo não desfaz cópias já feitas.
- Os instaladores já distribuídos continuam decifráveis com ela.
- Decisão do dono: **trocar no próximo release**. Nada foi gerado, cifrado ou publicado nesta preparação.

## Teste e desenvolvimento (implementado)

- Cada pasta de build sorteia a própria chave de teste em `<build>/test_dll_key.txt` (ignorada pelo git) e cifra com ela as fixtures `<build>/test_fixtures/*.enc`, usando a rotina do cliente (`src/tests/make_test_fixtures.cpp`).
- O app de desenvolvimento sorteia um valor a cada execução: serve apenas para marcar o modo offline de testes.
- Nenhum dos dois tem relação com a semente do servidor nem abre arquivo distribuído.

## Solver de release não sai de pasta de desenvolvimento (implementado)

- `build_solvers.bat` passa `STRUCTURA_DEV_BUILD=OFF` (e, no `Femdll`, `STRUCTURA_FEM_PROTECT=ON`) e **para com erro, antes de compilar**, se o `CMakeCache.txt` de `Structuradll\build` ou `Femdll\build` tiver sido configurado com `STRUCTURA_DEV_BUILD=ON` ou `STRUCTURA_FEM_PROTECT=OFF`.
- `STRUCTURA_FEM_PROTECT` (D11) é `ON` por padrão. `OFF` só é aceito junto com `STRUCTURA_DEV_BUILD=ON`.

Prova de que o release continua protegendo (08/12/2026, cópia isolada, build limpo a cada vez):

| Configuração da `mefs.dll` | SHA-256 (início) | Proteção | Cópia para a raiz |
|---|---|---|---|
| antes da mudança, padrão (duas vezes) | `2E890B13ADAD548B` | sim | sim |
| depois, padrão | `2E890B13ADAD548B` | sim | sim |
| depois, `DEV_BUILD=OFF` e `FEM_PROTECT=ON` explícitos | `2E890B13ADAD548B` | sim | sim |
| depois, `FEM_PROTECT=OFF` sem build de dev | configuração recusada | – | – |
| depois, `DEV_BUILD=ON` e `FEM_PROTECT=OFF` | `E69EBA4A136597EF` | não | não |

Trava do `.bat`, testada com um `cmake` de mentira (nada compilado nem cifrado): três caches de desenvolvimento param com a mensagem de erro sem chamar o `cmake`; o cache limpo passa e chama o `cmake` com `STRUCTURA_DEV_BUILD=OFF`.

## Release: gerar e guardar a chave (procedimento do dono)

1. Escolha uma pasta **fora do repositório**, com acesso restrito e cópia de segurança cifrada. Exemplo: `D:\segredos\structura\`.
2. Gere 32 bytes aleatórios. Não derive de semente alguma:
   ```powershell
   python -c "import secrets,sys; open(sys.argv[1],'x').write(secrets.token_hex(32))" D:\segredos\structura\solver_2027.key
   ```
   O modo `'x'` recusa sobrescrever uma chave existente.
3. Anote apenas o identificador (não é a chave), para conferir depois:
   ```powershell
   python -c "import hashlib,sys; print(hashlib.sha256(bytes.fromhex(open(sys.argv[1]).read().strip())).hexdigest()[:16])" D:\segredos\structura\solver_2027.key
   ```
4. Cifre passando **sempre** o arquivo. O `encrypt_dll.py` imprime o `key_id`: tem de ser o do passo 3.
   ```powershell
   python server\tools\encrypt_dll.py --version <N> --out-dir . --key-file D:\segredos\structura\solver_2027.key
   ```
5. No servidor, publique cada manifesto que usa esses solvers com a chave explícita, lida do arquivo (assim o valor não fica no histórico do terminal):
   ```powershell
   python -m app.manifest_cli publish --text manifest.txt --sig manifest.sig --status current --dll-key (Get-Content -Raw <arquivo>).Trim()
   ```

Use uma chave nova a cada troca e mantenha as antigas enquanto houver versão instalada que dependa delas.

## O que os scripts atuais ainda não fazem (resolver no M6/M7, antes do release)

| Onde | Hoje | Risco com chave aleatória |
|---|---|---|
| `build_solvers.bat` | cifra com `--version 2`, sem `--key-file`: usa o banco local ou **deriva** | gera `.enc` com a chave antiga e os copia para `dist\`; é preciso refazer o passo 4 e a cópia |
| `server/deploy/export_bundle.py` | lê a chave do banco local ou deriva; não aceita arquivo | a trava dele recusa os `.enc` novos e o `build_release.bat` para |
| `build_release.bat` | publica no banco local sem `--dll-key` (derivada) | o banco local fica com chave que não abre os solvers |
| `server/app/integrity.py` | sem `--dll-key`, deriva da semente; com semente vazia, de um texto fixo do código | esquecer o parâmetro volta, em silêncio, a uma chave derivável |

Sugestão para decisão: `export_bundle.py` e `build_solvers.bat` aceitarem o arquivo por variável de ambiente, e o `publish` passar a **recusar** publicação sem `--dll-key`.

## Solvers em claro no repositório

`rds.dll`, `mefs.dll` e os `.lib` da raiz são versionados (desde o release 0.9.1). São as DLLs de release, protegidas pelo `protect_pe.py`, mas **não cifradas**: quem tem acesso ao repositório não precisa de chave para obtê-las. Trocar a chave não muda isso. Retirá-las do versionamento é decisão do dono e afeta o fluxo de release atual.
