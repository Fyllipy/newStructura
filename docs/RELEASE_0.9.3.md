# Release 0.9.3 beta — o que foi gerado e como publicar (sem afetar as versões anteriores)

Gerado em 30/11/2026. Coexiste com a 0.9.2, 0.9.1, 0.9.0 e anteriores: o servidor guarda **um manifesto por versão**.
Versões de manifesto: **8 = Comercial 0.9.3**, **9 = Demo 0.9.3** (a Demo tem manifesto próprio). **As versões 6 e 7 (0.9.2) não foram reaproveitadas.**

> **AVISO — não distribuir a 0.9.2.** A 0.9.2 tem **defeitos de cálculo nas ligações** que esta versão corrige (metal-base do filete contado em dobro, aço de peça errado no filete barra–chapa, perfil que não é I/H tratado como I/H, geometria inválida aparecendo como reprovação com razão 10⁹, campos fora do domínio substituídos em silêncio). Os instaladores 0.9.2 não devem ser entregues a ninguém; quem já os recebeu deve atualizar para a 0.9.3. A decisão de revogar o manifesto 6/7 é do responsável pela publicação (não foi feita aqui).

## O que mudou em relação à 0.9.2

### Correções de cálculo das ligações (F1–F8) e decisões
- **F7 — metal-base do filete peça por peça** (NBR 8800:2024, 6.2.5.1, Tabela 9 e 6.5): o filete que solda duas faces da mesma peça passa a dividir a área do metal-base só nessa peça; cisalhamento (6.5.5) para a componente paralela e tração (6.5.3) para a normal. Aplicado a chapa de extremidade, base de pilar, momento, flexível, nó de treliça e apoio. Mudou **só** o metal-base; nenhuma verificação passou a reprovar nas referências.
- **F8 — aço de cada peça** no filete barra–chapa do nó de treliça (aba da barra com o aço da barra; chapa com o aço da chapa).
- **F6 — perfil que não é I/H** deixa de ser tratado como I/H (a família do perfil decide); **F1** — campos fora do domínio bloqueiam a verificação (o valor gravado é preservado e sinalizado); **F3** — geometria inválida vira NÃO VERIFICÁVEL (não "reprovação 10⁹"); **F2/F4/F5** — substituir ligação, chapa de cisalhamento (tipo 0) e seletor "requerido × resultado".
- **Decisão 2** (furo que não cabe = NÃO VERIFICÁVEL; mínimo violado = reprovação) e **decisão 5** (divergência com a seção do modelo = NÃO VERIFICÁVEL até "Usar as dimensões do modelo"; vale também para fy/fu).
- Categoria real do NÃO VERIFICÁVEL (perfil incompatível, divergência com o modelo, fora do domínio, dados ausentes, peça que não cabe, limite do método).
- **Junta flangeada (147):** lista de peças com 2 chapas, 2 filetes e os parafusos da descrição (só quantidades; nenhuma razão mudou).

### Proposta C — a ligação como objeto de engenharia (Fases 1 e 2)
- **Estado único da ligação** (`ConnectionStateService`): resistência, resposta mecânica, requerido e atualização por impressão digital das entradas; nada é persistido. Vocabulário único: símbolo + cor + palavra (✔ ▲ ✖ ⊘ ○ ⟳ ⁇).
- **Gerenciador de ligações** (filtros, lote com progresso e cancelamento, relatório, desfazer) e **ficha da ligação** (visão geral, geometria, resposta mecânica com gráfico M–θ, verificações, classificação; edição com Aplicar/Reverter/Desfazer e a regra "o modelo mudou").
- **Resistência e requerido separados** no memorial, no relatório e na lista: "aprovada" só quando os dois atendem.
- **Selos no 3D** com símbolo, dica, clique e duplo clique; legenda.
- O **diálogo antigo de ligações foi retirado da interface** (o código permanece, sem acesso). "Ligações" abre o gerenciador.
- **Verificar todas** calcula resistência, requerido e resposta mecânica de todas, mantendo o que continua válido pela impressão digital.

## Compatibilidade de arquivos
- **`NEXT_ID` em `[CONNECTIONS]`** (novo): contador de ids de ligação; um id excluído nunca é reutilizado. Gravado mesmo sem ligações. Ao abrir: `max(NEXT_ID, maior id + 1)`.
- **Arquivos antigos abrem normalmente** (sem a linha: maior id + 1).
- **Uma versão anterior que salvar um arquivo da 0.9.3 descarta a linha `NEXT_ID`** (e a seção inteira, se não houver ligações); o contador volta a "maior id + 1" e ids de ligações excluídas podem ser reutilizados.
- **Chaves não conhecidas são preservadas** (a Comercial e a Demonstrativa regravam o que não interpretam). Chaves de dimensionamento ausentes continuam sem valor presumido onde a regra de validação exige (pendência de engenharia registrada em `docs/architecture/joint_engine/PENDENCIAS_POS_FASE1.md`).
- O aço padrão do projeto passa a ser lembrado quando declarado (`DEFAULT_STEEL`, mesmo sendo o MR250); o programa avisa ao abrir quando o projeto tem ligações e não o declara.

## Solvers e servidor
- **Solvers inalterados:** `rds.enc`/`mefs.enc` e a chave dos solvers são os mesmos da 0.9.2. **`dll_key.txt` é segredo: nunca vai para o Git nem para relatório.**
- Nenhum manifesto foi publicado no servidor e nenhum instalador foi distribuído por esta rotina: isso fica com o responsável (ver o roteiro da 0.9.2, `docs/RELEASE_0.9.2.md`, com as versões 8 e 9 no lugar de 6 e 7).

## Validação
- `ctest` do build-dev (Release, mesmas fontes): **56/56**.
- `ctest` no build de release (`build/`, solvers cifrados com a chave de produção): **47/56**. Os **9 que falham**: `TestProjectIoAndSolver` (8), `TestDesign` (12, saída 0xc0000409), `TestGoldenNumerics` (19), `TestShell` (21), `TestShellCoupling` (23), `TestShellUi` (25), `TestShellLoads` (29), `TestJointClassification` (31) e `TestTowerModel` (32). Todos dependem dos solvers cifrados: os testes carregam a chave de DESENVOLVIMENTO (`STRUCTURA_TEST_DLL_KEY` fixa no CMake), que não decifra os solvers de produção. Os mesmos testes passam no build-dev (56/56), que usa os solvers de desenvolvimento.
- **Teste de fumaça do build de release: feito pelo responsável, na tela.** A chave de produção (`dll_key.txt`) fica fora do alcance do fluxo de desenvolvimento; o `ctest` do release com a chave de produção **não** foi executado.
- **Primeiro ciclo de geração (manifesto 8 sobrescrito):** o primeiro `build_release.bat` gerou a Comercial e falhou ao ligar a Demo; foi refeito do zero (`manifest_version.txt` voltou a 7) e o manifesto 8 foi sobrescrito **no banco local** do `.bat`. Nenhum instalador do primeiro ciclo foi copiado para fora de `dist/installers` e nada foi enviado ao servidor de produção (o único envio foi `git push` de `implantacao_dll` e da tag; `dist/` é ignorado pelo Git).
- Edição Demonstrativa: pontos de entrada vazios dos novos recursos (a Demo não compila os arquivos de ligação).

## Arquivos
| O quê | Onde | SHA-256 |
|---|---|---|
| Instalador Comercial | `dist/installers/Structura-Metalicas-Setup-0.9.3beta.exe` | `f963130dc9f5711a102e9911ec3ec21f05ae268c8a7a97de000c874b80b56baa` |
| Instalador Demo | `dist/installers/Structura-Metalicas-Demo-Setup-0.9.3beta.exe` | `1fc76a7c8ecd15896ddc2f2d5f234815d28a8cecda04d709f207dc10ea98cd71` |

Manifestos: Comercial `version 8` (`dist/Structura-Metalicas/manifest.txt`), Demo `version 9` (`dist/Structura-Metalicas-Demo/manifest.txt`).
