# Release 0.9.4 beta — rascunho de notas de lançamento

> **RASCUNHO — não publicado.** Nenhum manifesto (10/11), tag ou instalador foi gerado por esta rotina. A geração dos instaladores, dos manifestos 10 (Comercial) e 11 (Demo), da tag `v0.9.4` e a publicação no servidor ficam sob responsabilidade do dono do projeto.

---

## O que mudou em relação à 0.9.3

### 1. Proposta C — Interface fiel aos mockups (Fase 3A: U0–U7 e fechamento)
- **Estilo visual unificado (`ConnectionStyle.h`, `_shared/proto.css`):** chips arredondados com borda e cor por estado, cabeçalhos em azul, cartões KPI, tabelas com separadores e destaque de seleção, botão primário azul aplicados de forma consistente em todas as telas de ligações.
- **Gerenciador de ligações (`01_inicial.html`):**
  - área de trabalho no topo do splitter (mantendo o modelo 3D visível e interativo embaixo, com altura lembrada por página);
  - tabela de 9 colunas na ordem do mockup (`ID`, `Nó`, `Par`, `Tipologia`, `Requerido`, `Resistência`, `Resposta mecânica`, `Ao requerido`, `Alterada`);
  - busca sem distinção de caixa/acentos, filtros salvos com contagens em uma linha, agrupamento (`Nenhum`, `Nó`, `Tipologia`, `Pórtico/nível`), painel de resumo com selo ao lado do título e rolagem interna (sem corte em 1366×768), exportação CSV (UTF-8 com BOM) e destaque no 3D;
  - **regra única de pares aplicáveis (`ConnectionPairRules.h`):** gerenciador e tela do nó usam a mesma regra de pares viga → pilar aplicáveis e cobertura (nunca propõe o pilar como viga, o inverso de um par já coberto ou pares viga–viga `"não aplicável"`);
  - correção da causa redundante no resumo, exibição explícita de `"⊘ não verificado: dados ausentes"` no requerido quando há dados ausentes, e eliminação da marcação espúria `⟳ desatualizada` na primeira rodada de verificação.
- **Tela do nó (`02_no.html` — `"Nó N — análise do requisito"`):**
  - acessível pelo botão **`Analisar nó`** (na ribbon e no gerenciador), pelo **duplo clique em linhas "proposta"** ou por `"Nova ligação"` / `"Editar a partir do nó"` em nó sem ligação;
  - exibe barras do nó, Declarações do projeto (Sistema estrutural e Contraventamento, com aviso de continuidade implícita), pares do nó com meta de rigidez e cobertura exata, e botões `"Criar ligação para X → Y"`, `"Criar para os N pares viga–pilar"` e `"Localizar nós semelhantes"`.
- **Escolha de tipologia (`03_tipologia.html`):**
  - lista agrupada nos 3 grupos de capacidade mecânica (*Com resposta mecânica completa*, *Somente resistência — sem rigidez* e *Sem modelo mecânico*), filtro `"Aplicáveis a todos os pares"`, desenho, compatibilidade geométrica por par e botão `"Aplicar aos N e abrir L-xxx"`.
- **Ficha da ligação (`04_configuracao.html`, `05_resultados.html`, `06_classificacao.html`):**
  - **Geometria:** campos sempre visíveis e editáveis em grupos recolhíveis, largura limitada (~140–220 px) em 2 colunas quando há espaço, rótulo `"modelo: X mm"` nos campos divergentes (P12), e **desenho 2D em elevação com cotas ao vivo** para as tipologias `147`, `7`, `0` e `1`;
  - **Verificações:** tabela com barra de razão ordenada pelo aproveitamento e memorial expansível;
  - **Resposta mecânica (`05_resultados.html`):** 4 cartões KPI (`Sj,ini (+/−)`, `Mj,Rd (+/−)`, `Meta rígida`, `Componente que limita`), gráfico M–θ com limites rígido/rotulado, sobreposição de outra ligação do mesmo nó, desenho com componente limitante destacado e tabela agrupada de componentes;
  - **Classificação (`06_classificacao.html`):** cartões de veredito (Resistência e Comportamento requerido sem corte no selo), régua logarítmica `Rotulada`–`Semirrígida`–`Rígida`, caixa `"Por que não atende"`, tabela direcional com larguras pelo conteúdo (sem vão central) e bloco **`Comparação entre versões`** ativo.
- **Ribbon de ligações (`Ligações e mistas`):** `Gerenciador`, `Nova`, `Analisar nó`, `Replicar` e `Verificar todas`.

### 2. Histórico e versões de ligações (Fase 4 — C6)
- **Aba `Histórico` habilitada na ficha:** lista todas as versões da ligação (mais recente no topo) com `Versão` (`v3 (atual)`), `Data/hora`, `Origem`, `Tipologia`, `Resistência na época`, `Requerido na época` (vereditos separados, com símbolo + palavra + cor) e `Observação`.
- **Ações no histórico:** `Comparar com a atual`, `Comparar duas selecionadas`, `Editar observação`, `Fixar marco` e `Restaurar como nova versão…` (com confirmação, criando `v(N+1)` com origem `"Restauração de vK"`, sem nunca apagar o histórico anterior).
- **Bloco `Comparação entre versões` na aba `Classificação`:** seletores `Versão A × Versão B` recalculados **sobre o modelo atual**, exibindo apenas os parâmetros alterados com rótulo legível e unidade (ignorando chaves derivadas/visuais), indicadores de resistência/rigidez/requerido, curva M–θ sobreposta, aviso com resumo registrado na época quando o modelo mudou, e `⊘ "não verificável — versão incompatível com o modelo atual"` se a versão antiga não se aplica mais ao modelo atual.
- **Versão visível e desfazer global:** cabeçalho da ficha e memorial exibem `L-001 · vN` (com indicação de rascunho não aplicado na barra de título durante edição); rascunho não cria versão; `Aplicar`, `Substituir tipologia`, `Usar dimensões do modelo` (individual ou lote — 1 versão por ligação afetada), `Replicar` (`v1`, `"Réplica de L-xxx"`) e `Restaurar` marcam o projeto como modificado e integram-se a `Ctrl+Z` / `Ctrl+Y`.
- **Persistência sem limite automático de retenção:** gravada na seção `[CONNECTION_HISTORY]` do `.dat` usando o mesmo serializador de `[CONNECTIONS]`. Projetos sem histórico abrem com `v1` implícita em memória sem gravar nada até a primeira edição real.

### 3. Mudanças de cálculo e validação de engenharia (Fase 3B e Fase 5.1)
- **P1/P11 (chaves obrigatórias e avisos de presumidos):** regras ativas para tipos legados (`0–7`) e catálogo (`101–192`), `weldFw` tratado como material com aviso visível e ação explícita `"Preencher com o valor padrão para eu revisar"` (desfazível).
- **P4(a) — Fileiras (`rows`) sem clamp silencioso:** removido o ajuste silencioso que forçava `rows = 2` em vigas rasas nos catálogos (`102`, `107`, `145` e variantes). *Efeito visível:* ligações com `rows` fora do domínio `[2; 12]` agora aparecem explicitamente bloqueadas como `NÃO VERIFICÁVEL — FORA DO DOMÍNIO` em vez de gerar mais fileiras do que o solicitado.
- **P8(a) — Ruptura do metal-base na solda de filete barra–chapa (NBR 8800:2024, 6.5.5):** acrescentada a verificação de ruptura com `0,60·fu/γa2` junto ao escoamento `0,60·fy/γa1` no metal-base do filete barra–chapa no nó de treliça. *Efeito visível:* o memorial passa a refletir a resistência real do metal-base considerando `fu/γa2` (sem alterar projetos em aço MR250/A36 onde o escoamento governa).
- **P7(b) — Nó de treliça soldado direto no banzo (tipo 121, modo `Direct`):** o programa não aprova mais em silêncio uma ligação cujo banzo não foi verificado como peça. *Efeito visível:* o tipo `121` no modo direto reporta `NÃO VERIFICÁVEL` com a verificação `"Banzo no nó (modo direto)"` e referência `"6.2.5 (modo direto: banzo não verificado)"`.
- **P9(b) — Esbeltez da mesa do perfil de apoio (limite de aplicação adotado):** mesas de apoio com `bf/(2·tf) > 0,56·√(E/fy)` deixam de ser verificadas como mesa compacta. *Efeito visível:* perfis de apoio com mesa esbelta reportam `NÃO VERIFICÁVEL` rotulado como `"limite de aplicação adotado pelo programa (referência: Tabela F.1)"` (0 mudanças nos perfis laminados padrão dos projetos de referência).
- **P12:** rótulo do campo divergente na aba Geometria exibe `"modelo: X mm"` atualizado ao vivo.
- **I-1..I-3 (fadiga e atrito sem dados geométricos):** com fadiga ou atrito ligados e sem `db`, `plateB`, `holeD` ou `plateT`, o programa bloqueia como `NÃO VERIFICÁVEL` em vez de presumir valores fixos.
- **I-4..I-9 (criação sem fallbacks de geometria):** removidos os valores substitutos em `makeDefaultRaw` (`legT=6.35`, `b=60`, `bf=150`, `t=2.0`, `colBf=150`) quando a seção da barra não informa a dimensão correspondente. *Efeito visível:* ligações criadas sobre seções sem geometria completa nascem como `⊘ Dados ausentes` até o engenheiro informar as dimensões.
- **I-10 (fadiga sem número de ciclos):** com fadiga ligada (`fatOn != 0`) e `fatCycles` ausente ou ≤ 0, o programa bloqueia como `NÃO VERIFICÁVEL ("número de ciclos não informado")` em vez de presumir `2×10⁶`.
- **Aviso de desenho/3D com dimensões presumidas (classe ii):** quando houver chaves ausentes, o preview 2D/3D da ficha declara explicitamente que o desenho utiliza valores substitutos, sem alterar o cálculo.

### 4. Desempenho em escala e aposentadoria do diálogo legado (Fase 5.2 e 5.3)
- **Aposentadoria definitiva de `NodeConnectionsDialog` (Fase 5.2):** todas as referências ativas removidas do código, dos testes e do `CMakeLists.txt` (`pickConnectionType` consolidado em `TypologySelectionDialog`; `onCheckConnections()` redirecionado para o Gerenciador).
- **Desempenho em lote (`Verificar todas` e cálculo em segundo plano) — conferido em tela (02/12/2026, `lote_1000_ligacoes.dat`):**
  - em projetos com **mais de 50 ligações**, `Verificar todas` executa em **modo rápido de resistência** (**705 ms** medidos na tela para 1.000 ligações) e informa explicitamente no resumo: `"requerido e curva calculados ao abrir a ligação (projeto com mais de 50 ligações)"`;
  - para calcular resposta mecânica e requerido de todas as ligações de uma vez em projetos grandes, o gerenciador oferece o botão **`"Calcular requerido e curva de todas"`**, executado em segundo plano real (`QThread`) com barra de progresso, tabela responsiva e **`Cancelar`** (conferido em tela: cancelado em `699 de 1000 ligações calculadas (7459 ms)`);
  - se todas as ligações já estiverem atualizadas, um novo clique em `Verificar todas` não recalcula nada e exibe `"Nada a reverificar: todas as N ligações já estão atualizadas."` na barra de status e no resumo.
- **Chapa de extremidade (`kEndPlate`, tipo 7) e limite de 1 fileira tracionada:**
  - o limite de 1 fileira tracionada na alavanca da mesa do pilar é uma **escolha do programa** (a NBR 8800:2024 `6.3.5.4` não impõe esse limite), adotada por falta de validação MEF independente da interação entre fileiras (planejada na Fase 6);
  - `ConnectionService::makeDefault(kEndPlate)` mantém `tRows = 2` (golden intacto com 20 de 21 verificações), enquanto a criação interativa usa `ConnectionService::interactiveDefaults(...)` com `tRows = 1`, fazendo novas chapas de extremidade nascerem **verificáveis imediatamente**;
  - na ficha, quando a chapa de extremidade tiver `2+` fileiras, a causa de `"⊘ LIMITE DO MÉTODO"` explica em linguagem clara (*"alavanca na mesa do pilar validada pelo programa só para 1 fileira tracionada; a norma não impõe esse limite"*) e oferece a ação **`"Usar 1 fileira tracionada"`** (avisando que a capacidade dos parafusos tracionados diminui).
- **Correções de regressão e usabilidade na candidata 0.9.4:**
  - **Conversão de unidade de `E` (MPa) na sessão pré-indexada (`SectionPropertiesService::stressToMPaFactor`):** corrigida a regressão onde o módulo de elasticidade chegava em `kN/m²` (`2×10⁸`) em vez de `MPa` (`200.000`). *Efeito visível:* a rigidez inicial `Sj,ini`, a classificação (`semirrígida` / `rígida`) e o veredito `Ao requerido` voltam a refletir exatamente o comportamento real da ligação (ex.: `L-1` de `ref_perfis_W.dat` volta a `✖ não atende ao requerido` / `semirrígida`, sem falso `⁇ indeterminado`).
  - **Leitura automática do perfil do pilar em `"Nova ligação"` (`applyModelDimensions`):** ao criar uma ligação nova (pela tela do nó ou pelo gerenciador), as dimensões e o tipo do perfil do pilar de apoio (`supType`, `supD`, `supBf`, `supTf`, `supTw`, `supFy`, `supFu`) são preenchidos a partir da seção real do modelo (nunca ao abrir ou verificar um `.dat` existente). *Efeito visível:* chapas de extremidade criadas em pilares W/I nascem verificáveis de imediato, sem o erro espúrio *"perfil de apoio não é I/H"*.
  - **Rascunho sempre alcançável e notificação de mudança de declaração do nó:** ao alternar para o gerenciador ou `"Analisar nó"` com rascunho ativo na ficha, o gerenciador exibe a faixa `"Rascunho não aplicado na L-xxx"` com botão `"Voltar ao rascunho"`, e reabrir a mesma ligação retorna direto ao rascunho sem perguntar; alterar `"Sistema estrutural"` ou `"Contraventamento"` na tela do nó (ou em Propriedades de dimensionamento) passa pelo `StateGuard` (marca o projeto como modificado com `•` no título, entra no `Ctrl+Z`/`Ctrl+Y`, grava `STRUCTURAL_SYSTEM`/`BRACING_CONDITION` em `[DESIGN_SETTINGS]` no `.dat`, pergunta ao fechar sem salvar) e notifica a ficha imediatamente (`o modelo mudou durante a edição` + bloqueio de `Aplicar`).
  - **Tela do nó sem par descoberto e rótulo unificado de verificações:** quando todos os pares viga–pilar do nó já têm ligação, o botão principal fica desativado como `"Nenhum par viga–pilar sem ligação"` (nunca propõe pares viga–viga `"não aplicável"`); na tabela de verificações, linhas `NÃO VERIFICÁVEL` usam a mesma categoria do selo (`LIMITE DO MÉTODO`, `DADOS AUSENTES`, etc.) e a mesma causa.

---

## Compatibilidade de arquivos
- **Compatibilidade com a v0.9.3:**
  - arquivos salvos na `0.9.3` abrem normalmente na `0.9.4` (ligações sem `modifiedAt` exibem `"—"` na coluna `Alterada`; ligações sem `[CONNECTION_HISTORY]` exibem `v1` implícita sem gravar nada até a primeira edição);
  - **atenção (`I-4..I-9`):** ligações cujas seções não possuem geometria paramétrica completa agora abrem como `⊘ Dados ausentes` (não verificáveis) em vez de presumir dimensões padrão;
  - arquivos salvos na `0.9.4` com `[CONNECTION_HISTORY]` **podem ser abertos e salvos na `0.9.3` preservando intacta a seção `[CONNECTION_HISTORY]`** (mecanismo `Section::Preserved` já presente na `0.9.3`), porém edições de ligação feitas na `0.9.3` não criam novas entradas no histórico.
- **Edição Demonstrativa:** preserva `[CONNECTION_HISTORY]` intacto sem interpretá-lo (mesma política de `[CONNECTIONS]`), mantendo stubs atualizados para as ações da ribbon.

---

## Validação e lista de verificação de release (antes de publicar a 0.9.4)

### 1. Concluído e conferido
- [x] **Fase 4 (C6) conferida em tela (01/12/2026):** `F4-1..F4-6`, `A1`, `A2` e `B1–B5` confirmados.
- [x] **Fase 5.3 (escala 1.000 ligações) conferida em tela (02/12/2026):** `705 ms` no 1º clique, 2º clique `"Nada a reverificar"`, aviso `> 50 ligações` e `Cancelar` em segundo plano (`699/1000`, `7.459 ms`).
- [x] **Fase 5.1/5.2 e decisão do tipo 7 concluídas:** `I-1..I-10`, remoção definitiva de `NodeConnectionsDialog`, mapeamento dos 45 casos de `TestConnectionUiDefects` (B1) com 3 provas de mutação, `interactiveDefaults` + aviso claro na ficha.
- [x] **Conferência de tela `M0`, `M2`, `M3`, `M4`, `M5` e `A1` (02/12/2026):**
  - `M0`: `ref_perfis_W.dat` `L-1` = `✔ atende` / `✖ não atende ao requerido` / `semirrígida`;
  - `M2`: excluir `L-001` e `Desfazer exclusão` (mesmo ID);
  - `M3`: criar chapa de extremidade com 1 fileira nascendo verificável + aviso de 2 fileiras e botão `"Usar 1 fileira tracionada"`;
  - `M4`: descartar rascunho na ficha sem criar versão;
  - `M5` + `A1`: faixa `"Rascunho não aplicado na L-xxx — Voltar ao rascunho"`, aviso `"O modelo mudou durante a edição"`, `Aplicar` bloqueado, `"Recarregar do modelo"` / `"Continuar com o rascunho"`, e `StateGuard` nas declarações do nó (`•` no título, `Ctrl+Z`/`Ctrl+Y`, `[DESIGN_SETTINGS]` no `.dat`).
- [x] **Provas automatizadas:** `ctest --test-dir build-dev -C Release --output-on-failure` (**59/59** aprovados, 0 falhas), teste diferencial `B2` (`4 arquivos, 16 ligações`, 100% igualdade campo a campo), `B3` (`applyModelDimensions` nunca muta `.dat` ao abrir/verificar), `StructuraDatAudit` nas 3 amostras coerente com `M0`.
- [x] **Golden intocado (`src/tests/golden/`):** 0 alterações.
- *(Nada pendente do agente.)*

### 2. Itens restantes — somente do dono do projeto (comandos exatos)
- [ ] **`M6` — Conferência de tela em DPI `150%` e `200%`** (`build-dev\tmp\lote_10_ligacoes.dat`, sem alterar a escala do Windows):
  ```powershell
  $env:QT_SCALE_FACTOR="1.5"; .\build-dev\Release\Structura.exe
  $env:QT_SCALE_FACTOR="2"; .\build-dev\Release\Structura.exe
  ```
- [ ] **`M7` — Conferência de tela em resolução `1366×768`** (`build-dev\tmp\lote_10_ligacoes.dat` — redimensionar a janela para `1366×768` e conferir Gerenciador + Ficha sem corte):
  ```powershell
  Remove-Item Env:QT_SCALE_FACTOR -ErrorAction SilentlyContinue
  .\build-dev\Release\Structura.exe
  ```
- [ ] **`build-demo` — Compilar e testar a Edição Demonstrativa:**
  ```powershell
  cmake --build build-demo --config Release
  ctest --test-dir build-demo -C Release --output-on-failure
  ```
- [ ] **9 testes que exigem chave de produção (`build/` Release):**
  ```powershell
  cmake --build build --config Release
  $env:STRUCTURA_TEST_DLL_KEY = (Get-Content -Raw dll_key.txt).Trim()
  ctest --test-dir build -C Release --output-on-failure
  ```
- [ ] **Instaladores, manifests (10/11) e tag `v0.9.4` (SOMENTE quando o dono do projeto decidir publicar):**
  1. Gerar os instaladores finais (Comercial e Demo) a partir de `build/` e `build-demo/`;
  2. Atualizar `server/deploy/manifest_version.txt` e os manifestos finais (**Comercial = versão 10**, **Demo = versão 11**; neste rascunho permanece em `9`);
  3. Criar e publicar a tag `v0.9.4`:
     ```powershell
     git tag -a v0.9.4 -m "Release 0.9.4 beta"
     git push origin v0.9.4
     ```
