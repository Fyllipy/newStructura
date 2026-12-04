# Roteiro de Conferência de Tela — Candidata 0.9.4 (`M0`, `M2–M7`)

> **Escopo:** passos manuais `M0` e `M2–M7` adaptados **100% ao fluxo atual** (Gerenciador de ligações + Tela do nó + Escolha de tipologia + Ficha da ligação, sem o diálogo antigo removido na Fase 5.2).
>
> **Executável:** `build-dev\Release\Structura.exe`
> **Arquivos de partida:**
> - `docs\architecture\joint_engine\visual\ref_perfis_W.dat` (modelo de referência original, sem edição — para `M0`)
> - `build-dev\tmp\lote_10_ligacoes.dat` (pórtico pequeno com 10 ligações, análise rápida)
> - `build-dev\tmp\ref_perfis_W_teste_c6.dat` (modelo de referência com perfis W e histórico C6)
> - `build-dev\tmp\lote_1000_ligacoes.dat` (escala 1.000 ligações — já conferido em 02/12/2026: `705 ms` / 2º clique `"Nada a reverificar"` / `Cancelar` em segundo plano)
>
> *(Se precisar regenerar os `.dat` de `build-dev\tmp\`, execute `$env:STRUCTURA_GENERATE_TMP_DATS="1"; ctest --test-dir build-dev -C Release -R TestDatPreservation`.)*

---

## M0 — Vereditos de referência (`ref_perfis_W.dat`) — ✅ Confirmado em tela (02/12/2026)

- **Status:** **Confirmado em tela (02/12/2026)** — `L-1` (tipo `147`, nó `10`, `14 → 18`): `✔ atende` / `✖ não atende ao requerido` / `semirrígida`.

- **Arquivo de partida:** `docs\architecture\joint_engine\visual\ref_perfis_W.dat` (original, sem editar)
- **Passos exatos:**
  1. Abrir `docs\architecture\joint_engine\visual\ref_perfis_W.dat` (`Ctrl+O`) e rodar a análise (`F5`).
  2. Abrir `Cálculo` → **`Gerenciador`** e clicar em **`Verificar todas`**.
  3. Conferir as duas linhas da tabela e abrir a ficha de cada uma na aba **`Classificação`**.
- **Resultado esperado:**
  - **Ligação 1** (tipo `147`, nó `10`, par `14 → 18`):
    - Resistência: **`✔ atende`**;
    - Ao requerido: **`✖ não atende ao requerido`** *(nunca `⁇ indeterminado`)*;
    - Classificação: **`semirrígida`** (`Si+ ≈ 10.370 kN·m/rad`, meta rígida **`≥ 320.411 kN·m/rad`**).
  - **Ligação 2** (tipo `0`, nó `10`, par `1228 → 18`):
    - Resistência: **`✔ atende`**;
    - Ao requerido: **`⁇ indeterminado`** (chapa de cisalhamento sem modelo mecânico de rigidez).

---

## M2 — Excluir ligação e desfazer (`Ctrl+Z` / Desfazer exclusão) — ✅ Confirmado em tela (02/12/2026)

- **Status:** **Confirmado em tela (02/12/2026)** — excluir `L-001` → `11 de 11`, `L-009` do mesmo nó `⟳ desatualizada`; `Desfazer exclusão` → `L-001` volta com o mesmo ID (`não calculada`).

- **Arquivo de partida:** `build-dev\tmp\lote_10_ligacoes.dat`
- **Passos exatos:**
  1. Abrir `build-dev\tmp\lote_10_ligacoes.dat` (`Ctrl+O`) e rodar a análise (`F5`).
  2. Abrir `Cálculo` → **`Gerenciador`** e clicar em **`Verificar todas`**.
  3. Anotar o ID da primeira ligação (ex.: `L-001`) e o total exibido no resumo (`10 de 10 ligações`).
  4. Selecionar `L-001`, clicar em **`Excluir…`** e confirmar em **`Sim`**.
  5. Conferir que o resumo passa para `9 de 9 ligações`, `L-001` desaparece da tabela e a marca 3D correspondente some do modelo.
  6. Clicar em **`Desfazer exclusão`** (ou pressionar `Ctrl+Z`).
- **Resultado esperado:**
  - `L-001` retorna à tabela **com o mesmo ID (`L-001`)**, mesma geometria e mesma marca 3D;
  - o resumo volta para `10 de 10 ligações`;
  - o botão `Desfazer exclusão` (e `Ctrl+Y`) continua consistente e sem crash.

---

## M3 — Criar `"Nova ligação"` do zero (chapa de extremidade com 1 fileira nascendo verificável) — ✅ Confirmado em tela (02/12/2026)

- **Status:** **Confirmado em tela (02/12/2026)** — `ref_perfis_W_teste_c6.dat`, proposta `48 → 18` → chapa de extremidade nasce verificável com 1 fileira; com 2 fileiras, `⊘ LIMITE DO MÉTODO` com causa clara e botão `"Usar 1 fileira tracionada"` funcionando.

- **Arquivo de partida:** `build-dev\tmp\ref_perfis_W_teste_c6.dat` (proposta **`48 → 18`** no nó `10`) — *(alternativamente `build-dev\tmp\lote_10_ligacoes.dat`, proposta **`19 → 6`** no nó `12`)*
- **Passos exatos:**
  1. Abrir `build-dev\tmp\ref_perfis_W_teste_c6.dat` (`Ctrl+O`) e rodar a análise (`F5`).
  2. Abrir `Cálculo` → **`Gerenciador`** e clicar em **`Verificar todas`**.
  3. Localizar a linha de proposta descoberta no nó 10 (**`48 → 18`**) e dar **duplo clique** (ou selecioná-la e clicar em **`Analisar nó`**).
  4. Na tela `"Nó 10 — análise do requisito"`, clicar em **`Criar ligação para 48 → 18`**.
  5. Na janela **`Escolher tipologia da ligação`**, selecionar **`Ligação rígida viga–pilar (chapa de extremidade)`** (`kEndPlate`, grupo *"Com resposta mecânica completa"*) e clicar em **`Aplicar ao 1 e abrir L-…`**.
  6. Na ficha aberta automaticamente na aba **`Geometria`**:
     - conferir que o pilar `18` foi lido corretamente do modelo (`d = 310 mm`, `bf = 165 mm`, `tf = 9,7 mm`, `tw = 5,8 mm` — **sem** erro *"perfil de apoio não é I/H"*);
     - conferir que o campo **`Fileiras tracionadas (2 parafusos cada)`** nasce em **`1`** (via `interactiveDefaults`);
     - conferir que o estado de resistência **NÃO** é `⊘ LIMITE DO MÉTODO` nem `⊘ DADOS INSUFICIENTES` (a ligação nasce **verificável** imediatamente).
  7. *(Conferência complementar da decisão do tipo 7)*: alterar **`Fileiras tracionadas`** para **`2`**:
     - conferir que o estado passa para **`⊘ LIMITE DO MÉTODO`** com causa clara: *"alavanca na mesa do pilar validada pelo programa só para 1 fileira tracionada; a norma não impõe esse limite"*;
     - conferir que aparece o aviso com alerta de redução da capacidade dos parafusos tracionados e o botão **`Usar 1 fileira tracionada`**;
     - clicar em **`Usar 1 fileira tracionada`** e confirmar que volta para `1` fileira e volta a ser verificável.
  8. Clicar em **`Aplicar`** (ou **`Reverter`** se não quiser alterar o arquivo).
- **Resultado esperado:**
  - Chapa de extremidade criada interativamente nasce com `tRows = 1`, verificável de imediato;
  - Ao alterar para `2` fileiras, a causa deixa explícito que o limite é escolha do programa (não da norma) e o botão `"Usar 1 fileira tracionada"` funciona em 1 clique.

---

## M4 — Descartar rascunho sem criar versão no histórico — ✅ Confirmado em tela (02/12/2026)

- **Status:** **Confirmado em tela (02/12/2026)** — confirmação `Sim/Não` ao sair com rascunho; histórico permanece só com `v1`.

- **Arquivo de partida:** `build-dev\tmp\ref_perfis_W_teste_c6.dat`
- **Passos exatos:**
  1. Abrir `build-dev\tmp\ref_perfis_W_teste_c6.dat` (`Ctrl+O`), ir ao **`Gerenciador`** e abrir a ficha da `L-001` (anotar a versão atual no cabeçalho, ex.: `L-001 · v3`).
  2. Na aba **`Geometria`**, alterar qualquer campo (ex.: `Espaçamento entre parafusos` de `70` para `85 mm`) **sem clicar em `Aplicar`**.
  3. Conferir que o título da ficha mostra o indicador de rascunho não aplicado (`•`).
  4. Clicar em **`‹ Gerenciador`** (ou tentar navegar para a ligação vizinha).
  5. Na caixa de diálogo de confirmação em pt-BR (`Descartar alterações?`), clicar em **`Descartar`** / **`Sim`**.
  6. Reabrir a ficha de `L-001` e abrir a aba **`Histórico`**.
- **Resultado esperado:**
  - O campo voltou ao valor anterior (`70 mm`);
  - **Nenhuma nova versão** foi criada no histórico (continua `v3`);
  - O projeto não ficou sujo por causa do rascunho descartado.

---

## M5 — Mudança no modelo durante edição na ficha (bloqueio explícito de `Aplicar`) — ✅ Confirmado em tela (02/12/2026)

- **Status:** **Confirmado em tela (02/12/2026)** — `build-dev\tmp\ref_perfis_W_teste_c6.dat`: faixa `"Rascunho não aplicado na L-001"` + `"Voltar ao rascunho"` (A1), aviso `"O modelo mudou durante a edição"`, `Aplicar` bloqueado, `"Recarregar do modelo"` e `"Continuar com o rascunho"` confirmados. Declaração do nó (`Sistema estrutural` / `Contraventamento`) agora passa pelo `StateGuard` (põe `•` no título, entra no `Ctrl+Z`/`Ctrl+Y`, grava `[DESIGN_SETTINGS]` no `.dat` e pergunta ao fechar sem salvar).

- **Arquivo de partida:** `build-dev\tmp\ref_perfis_W_teste_c6.dat` (ou `build-dev\tmp\lote_10_ligacoes.dat`)
- **Passos exatos:**
  1. Abrir o projeto (`Ctrl+O`), rodar análise (`F5`), abrir o **`Gerenciador`** e abrir a ficha de `L-003` (ou `L-001`).
  2. Na aba **`Geometria`**, iniciar um rascunho alterando um campo (ex.: `Espaçamento entre fileiras` de `70` para `80`, ou espessura da chapa `+2 mm`), **sem clicar em `Aplicar`**.
  3. Clicar em **`Analisar nó`** na barra superior → alterar **`Sistema estrutural`** de `"Não declarado"` para `"Pórtico de vigas e pilares"` → fechar a tela do nó.
  4. No gerenciador, confirmar que a faixa **`Rascunho não aplicado na L-003`** está visível com o botão **`Voltar ao rascunho`** (e que clicar em **`Abrir ficha`** na mesma `L-003` também volta direto ao rascunho sem perguntar nem descartar).
  5. Voltar ao rascunho e observar o topo da ficha.
- **Resultado esperado:**
  - Aparece o banner explícito avisando que **o modelo mudou durante a edição**;
  - O botão **`Aplicar`** fica **bloqueado** (nenhuma gravação silenciosa sobre dado obsoleto);
  - As ações explícitas de recarregar/reavaliar com o modelo atual ficam disponíveis no banner.

---

## M6 — Escalas de DPI (`150%` e `200%`, sem mudar a escala do Windows)

- **Arquivo de partida:** `build-dev\tmp\lote_10_ligacoes.dat`
- **Passos exatos:**
  1. Abrir um terminal na raiz do repositório e lançar o executável com escala **150%** (sem alterar a configuração do Windows):
     - **PowerShell:**
       ```powershell
       $env:QT_SCALE_FACTOR="1.5"; .\build-dev\Release\Structura.exe
       ```
     - **Prompt (`cmd.exe`):**
       ```bat
       set QT_SCALE_FACTOR=1.5 && build-dev\Release\Structura.exe
       ```
  2. Abrir `build-dev\tmp\lote_10_ligacoes.dat`, rodar `F5`, abrir o **`Gerenciador`** e clicar em **`Verificar todas`**.
  3. Abrir a ficha de `L-001` e percorrer todas as 5 abas (**`Geometria`**, **`Verificações`**, **`Resposta mecânica`**, **`Classificação`**, **`Histórico`**), além de **`Analisar nó`** e **`Escolher tipologia`**.
  4. Fechar o programa e repetir os passos 1–3 com **`QT_SCALE_FACTOR=2.0`** (200%).
- **Resultado esperado:**
  - Nenhum texto cortado ou sobreposto (cabeçalhos, selos de veredito, filtros salvos, cartões KPI, régua logarítmica, tabela de histórico);
  - Botões do rodapé da ficha (`Aplicar`, `Reverter`, `Desfazer`) permanecem visíveis e clicáveis;
  - Painéis permitem rolagem suave quando o conteúdo excede a altura disponível.

---

## M7 — Resolução `1366×768`

- **Arquivo de partida:** `build-dev\tmp\lote_10_ligacoes.dat`
- **Passos exatos:**
  1. Redimensionar a janela principal do Structura para aproximadamente **`1366×768`** (ou usar monitor nessa resolução).
  2. Abrir `build-dev\tmp\lote_10_ligacoes.dat`, rodar `F5`, abrir o **`Gerenciador`** e clicar em **`Verificar todas`**.
  3. Conferir no Gerenciador: barra de botões, filtros salvos em uma linha, tabela com as 9 colunas, painel de resumo com selo ao lado do título e modelo 3D visível na parte inferior do splitter.
  4. Abrir a ficha de `L-001` e percorrer **`Geometria`**, **`Verificações`**, **`Resposta mecânica`**, **`Classificação`** e **`Histórico`**.
- **Resultado esperado:**
  - A janela cabe sem estourar horizontalmente `1366 px`;
  - Nenhuma sobreposição entre selo e título no painel de resumo;
  - Na aba `Classificação`, cartões `Resistência` e `Comportamento requerido` sem corte no selo e tabela direcional sem vão central artificial;
  - Modelo 3D permanece visível e interativo abaixo do splitter.
