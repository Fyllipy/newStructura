# Auditoria de prontidão comercial do módulo de ligações

Auditoria **somente de leitura** feita em 04/12 sobre a árvore de trabalho (branch `fase3-pendencias`, HEAD `ad87586` com as mudanças ainda não commitadas). Nada de produto, teste, golden ou documento existente foi alterado.

**Como foi medido**
- Um executável auxiliar (`build-dev\tmp\auditoria_prontidao\probe\`), ligado nas bibliotecas já compiladas, despejou as 58 tipologias com valores iniciais do programa, viga W310x38,7, pilar W310x117 e diagonais genéricas nas de nó (`tipologias.json`).
- O mesmo auxiliar capturou as telas em modo offscreen com uma **cópia** de `ref_perfis_W.dat`. Os arquivos `01_…` a `05_…` estão na altura normal da faixa; os `06_ficha_alta_…` mostram cada aba inteira.
- O 3D principal aparece vazio nas capturas (offscreen não tem OpenGL); **isso não é um achado**.
- Matriz completa por tipologia: `AUDITORIA_MATRIZ_TIPOLOGIAS.csv` (separador `;`).

**Limites desta auditoria**
- "Verificação que falta" é o que **não aparece** nas verificações executadas nem no golden e que procurei no código indicado. Não é uma conferência item a item da NBR 8800:2024; essa conferência é um item do backlog (IM-19).
- A lista de verificações de cada tipologia vem de um caso padrão. Verificações que só aparecem com opções ligadas (atrito, fadiga, enrijecedores) podem não constar.
- As prancha/DXF/PDF de detalhamento e o DSTV foram conferidos só no código, não abertos.

---

## Parte 1: matriz de capacidade por tipologia

Total real: **58 tipologias** (8 legadas: 0–7; 50 de catálogo: 101–192).

| Método dos componentes | Qtde | Tipologias |
|---|---:|---|
| Completo (Sj,ini, Mj,Rd, curva M–θ, classe) | **6** | 7, 135, 144, 145, 146, 147 |
| Só Mj,Rd (pela NBR, sem rigidez) | **1** | 143 |
| Ausente | **51** | todas as demais |

Regra de decisão: `JointComponentService::isSupported` / `hasResistanceOnlyModel` (`src/app/services/JointComponentService.cpp:138-147`) e `JointTopologyAdapter::mechanicalCapability` (`JointTopologyAdapter.cpp:372-432`). Componentes EN existentes: k1, k2, k3, k4, k5 e k10 (`src/design/JointComponents.cpp:181-262`). Não existem k6, k11/k12 e k13–k16.

**O que o usuário vê quando falta o modelo.** A comparação com o requerido fica **⁇ indeterminado** ("a ligação definida não tem resposta M–θ calculada", `src/design/jointengine/RealVsRequired.cpp:124-136`); nunca aprovado nem reprovado. Conferido: `ref_perfis_W` L-2 (chapa de cisalhamento) mostra "⁇ indeterminado" (`01_gerenciador_painel.png`).

**Consequência.** Isso vale também quando o nó **pede rotulada**. As ligações flexíveis, as mais comuns de um projeto (0, 1, 101–116, 152), **nunca** chegam a "✔ atende (resistência e requerido)" (item BL-3).

### Resumo por família

| Família (tipos) | Resistência: o que é verificado (itens da NBR 8800:2024) | O que falta | Domínio e limite (norma ou escolha) | Cotas na ficha | Situação |
|---|---|---|---|---|---|
| Cisalhamento (0, 1, 152) | parafusos 6.3.3, furação 6.3.9–6.3.12, chapa/cantoneira 6.5.5–6.5.6, solda 6.2, apoio 5.7.2–5.7.4, alavanca 6.3.5.4 (cantoneira) | recorte da viga; capacidade de rotação | `rows` [1;12] (formulário) | sim em 0 e 1, esquemática | com restrições |
| Talas e chapa flexível (101–108, 111–116) | idem + alma da viga 5.4.3 | recorte (só a profundidade é limitada); rotação | `rows` [2;12], `lines` [1;2] (formulário) | não (cotas na prancha) | com restrições |
| Chapa de extremidade (7, 147) | parafusos 6.3, alavanca 6.3.5.4, soldas, apoio 5.7, painel 5.7.7.1, enrijecedores 5.7.9 (opção) | solda dos enrijecedores ("a conferir", `src/design/EndPlateConnection.cpp:199`) | **alavanca da mesa do pilar com 1 fileira: escolha do programa** (`docs/RELEASE_0.9.4.md:55`) | sim, **esquemática e errada** (IM-3) | com restrições |
| Emenda com chapa de topo (135) | idem sem pilar | idem | `tRows`/`sRows` [1;3] | não | com restrições |
| Momento soldada, talas, T (143–146) | binário das mesas, T, talas, soldas, apoio e painel | solda dos enrijecedores; rigidez do T (143) | `rows` [2;12] (143, 145, 146) | não | com restrições |
| Emendas de viga/pilar (3, 131, 136, 148) | talas 5.2, 5.3, 5.4, bloco 6.5.6, atrito 6.3.4 (opção) | contato por apoio em emenda de pilar (não encontrado) | formulário | não | com restrições |
| Emendas à tração (132–134, 137) | barra e cobrejuntas 5.2, furação | não identificado | `lines` [1;3] | não | com restrições |
| Base de pilar (4, 172, 173) | 6.7 (placa, chumbador à tração, atrito, concreto), NBR 6118 21.2.1, nervuras | **ancoragem no concreto: não verificada e não declarada** (`src/design/BasePlate.cpp`, sem nenhuma menção) | NBR 8800 6.7 | não | **incompleta** |
| Gusset (2) | parafusos, bloco 6.5.6, Whitmore, solda | flambagem da chapa (método complementar AISC, nunca conformidade NBR) | formulário | não | com restrições |
| Nós de treliça (121–125) | soldas, gousset, parafusos, apoio 5.7 | banzo como peça; 121 fica **sempre** ⊘ "banzo não verificado" | P7 (escolha) | não | 121 **incompleta**; 122–125 com restrições |
| Tubulares (5, 181–186) | faixas de validade e modos do **CIDECT DG1** (não é NBR) | critério NBR; sem diagonal no modelo o resultado é ⊘ | CIDECT | não | com restrições |
| Formado a frio (6) | NBR 14762 10.x | demais modos não conferidos | NBR 14762 | não | com restrições |
| Mistas (161–167) | Anexo O (laje, armadura, conectores), apoio, chapa | classificação/rigidez (o Anexo O dá rigidez que o programa calcula e não usa na curva) | Anexo O | não | com restrições |
| Pino (191, 192) | 5.2.6 e 6.4/6.6 | não identificado | 5.2.6 | não | com restrições |

### Transversal

- **Chaves obrigatórias (P1):** ligadas para todas, exceto tubulares (regra própria). Contagem por tipologia no CSV. Neutras com aviso: `thread`, `cFour`, `panelStiff`, `weldFw` (padrão 485 MPa).
- **Solicitação mínima de 45 kN (6.1.5.2):** aplicada (`ConnectionService.h`, `kMinimumDesignForce`).
- **"Propor mais leve":** existe em 12 tipologias; **não existe em 46**, entre elas 7 (chapa de extremidade), as talas e as de momento (`ConnectionService.cpp:619-625`).
- **Sólido 3D:** detalhado, exceto os tubulares (1 sólido genérico).
- **Memorial:** texto com fórmulas por verificação ("Copiar memorial") e capítulo no relatório; sem croqui.
- **Testes:** as 58 tipologias têm bloco no golden `numerics.txt`; testes de regressão em `TestConnectionCatalog`, `TestConnectionFamilyGate`, `TestRequiredKeys`, `TestJointClassification`.
- **Casos `.dat` de referência:** só `ref_perfis_W` (tipos 147 e 0), `inc6_t143` e `inc6_t147` (bloqueados de propósito).
- **Validação independente:** componentes do método EN contra SCI P398 (`src/tests/TestTStub.cpp:61,98`; `TestJointClassification.cpp:963`); T-stub contra ensaios (`docs/validacao_alavanca/relatorio_validacao_alavanca.md`: 1 fileira atende; 2 fileiras não atende em S690; mesa de pilar não validada). Para as demais famílias **não encontrei** validação independente (procurei em `src/tests` por CBCA, AISC, SCI, exemplos e em `docs/validacao_*`).

---

## Parte 2: interface × mockups

Legenda: ✔ igual · ~ diferente · ✖ ausente.

### 01 — Gerenciador (`01_gerenciador_*.png`)

| Elemento do mockup | Onde está | Situação |
|---|---|---|
| Faixa "Ligações": Gerenciador, Nova, Replicar, Verificar todas | aba Cálculo; botões do painel | ~ a captura abre na aba Geometria; as ações principais ficam em botões abaixo da tabela, com "Mais ações" |
| Filtros salvos com contagem | `ConnectionManagerPanel.cpp` (lista `savedFilters`) | ~ ordem e nomes diferentes (tem Atendem, Não calculadas etc.) |
| "Agrupar por" como lista lateral | combo no topo | ~ |
| Busca e "Exportar quadro" | topo do painel (`:107`) | ✔ (CSV) |
| 9 colunas | tabela | ✔ ordem igual |
| ID "L-001" | coluna ID | ~ mostra "1" |
| Chip de resistência com razão ("✓ 1,000") | coluna Resistência | ~ "✔ atende", sem η e sem borda; L-2 em laranja (cor do requerido indeterminado) |
| "Alterada" (hoje/ontem) | coluna | ✔ ("—" sem registro) |
| Linhas "proposta" | tabela | ✔ |
| Resumo com **desenho** (elevação e chapa) | painel direito | ✖ só selo de estado |
| Estado, Causa principal | painel direito | ~ a causa é genérica ("nenhum dos dois sentidos atende"), sem o número "Si = … abaixo da meta" |
| Abrir ficha / Mostrar no modelo | painel direito | ✔ |
| Modelo sincronizado com a linha | 3D embaixo | ✔ (conferir na tela) |

### 02 — Nó, análise do requisito (`02_no.png`)

| Elemento | Onde está | Situação |
|---|---|---|
| Título e subtítulo | `NodeRequirementPanel.h` / diálogo | ✔ |
| Miniatura do modelo com o nó destacado | — | ✖ |
| Tabela de barras (Barra, Papel, Perfil, L, Rotação) | diálogo | ✔ (perfil "Secao 1" vem do arquivo) |
| Declarações do projeto e aviso | diálogo | ✔ |
| Pares do nó (6 colunas) | diálogo | ✔; "Rígido" onde o mockup diz "Rígida" |
| 3 botões | rodapé | ✔ |
| Filtros salvos ao lado (tela na área de trabalho) | — | ~ é uma janela modal 980×620, não a área de trabalho |

### 03 — Escolha de tipologia (`03_tipologia.png`)

| Elemento | Onde está | Situação |
|---|---|---|
| Título com os pares | `TypologySelectionDialog` | ✔ |
| Busca, "Aplicáveis a todos os pares", "Todas" | topo | ✔ |
| 3 grupos por capacidade | lista | ✔ |
| Colunas Tipologia / Resistência / Rigidez e curva (chips) | Norma, Resposta mecânica, Capacidades, Compatibilidade | ~ colunas diferentes, texto sem chips |
| Nomes inteiros | coluna Tipologia | ~ cortados com "…" |
| Desenho: elevação e vista frontal cotadas | miniatura 3D | ✖ |
| Compatibilidade geométrica por par | painel direito | ✔ |
| "Aplicar aos N e abrir L-xxx" | "Aplicar tipologia" | ~ |

### 04 — Geometria (`05_…aba2`, `06_ficha_alta_L1_aba2.png`)

| Elemento | Onde está | Situação |
|---|---|---|
| Cabeçalho: ◂ Gerenciador, título, linha de contexto, chips, ◂ ▸ | `ConnectionSheet` | ~ "L-001 · v1"; botões "Anterior/Próxima" sem o ID; chips sem a razão |
| Bloco "Viga — dados usados no cálculo" no topo | grupo "Viga", no meio do formulário | ~ |
| Grupos recolhíveis | formulário | ✔, com **campos duplicados** (IM-4) |
| Aviso de perfil incompatível junto aos campos | aviso da ficha | ~ |
| Elevação com cotas | `ConnectionPreview.cpp:229-352` | ~ **esquemática, não representa a geometria** (IM-3) |
| Chapa vista de frente com F1/F2/F3, g, 30, hp | idem | ✖ sem rótulos de fileira, sem `hp` e sem distância de borda |
| Cotas puladas por falta de chave | `PLANO_FASE3.md:210` | `plateExtTop`, `plateExtBot`, `edgeH` (tipos 7/147) |
| Legenda | `ConnectionSheet.cpp:223-228` | ~ na altura normal **escreve por cima do desenho** (IM-5) |
| Tabela de verificações com barra | `ConnectionChecksTable` | ✔; números com ponto e nomes sem acento |
| Rodapé Reverter/Aplicar | rodapé | ✔ (também Editar, Desfazer, Mais) |

### 05 — Resposta mecânica (`06_ficha_alta_L1_aba3.png`)

| Elemento | Situação |
|---|---|
| 4 cartões (Sj,ini, Mj,Rd, meta, componente que limita) | ✔ |
| Gráfico M–θ no 1º quadrante, positivo × negativo, com legenda | ~ desenha os dois sentidos em quadrantes opostos; sem legenda |
| Eixos graduados e títulos (mrad, kN·m) | ✖ só os extremos, em rad e com ponto |
| Linhas "limite rígida" e "limite rotulada" rotuladas, ponto 2/3 Mj,Rd rotulado | ~ áreas sombreadas sem rótulo |
| Desenho com o componente limitante destacado | ~ só uma etiqueta cortada, sem destaque na peça |
| "Sobrepor com outra ligação" | ✔ |
| Tabela de componentes agrupada, k, participação, F,Rd | ✔ agrupada; **F,Rd sempre "—"** |
| Tudo visível sem rolagem | ✖ na faixa normal o gráfico fica cortado |

### 06 — Visão geral / classificação (`06_ficha_alta_L1_aba5.png`)

| Elemento | Onde está | Situação |
|---|---|---|
| Aba "Visão geral" com os cartões | está na aba **Classificação**; "Visão geral" é 3D + texto | ~ |
| Cartões Resistência e Requerido | aba Classificação | ✔ |
| Régua logarítmica com marcador | `StiffnessRulerWidget.h` | ✔ |
| "Por que não atende" em 1 frase, com % da meta | caixa amarela | ~ texto longo, repetido por sentido, com "3.2041e+05" |
| Tabela por sentido | tabela | ✔ |
| Comparação entre versões | abaixo | ✔ (diferente: dois seletores e gráfico) |
| Histórico ao lado | aba "Histórico" separada | ~ |

**Não conferido na tela:** M6 (150 % e 200 %) e M7 (1366×768), pendentes do responsável (`docs/RELEASE_0.9.4.md:92-97`). A captura 1366×768 offscreen está em `01_gerenciador_janela_1366x768.png` e não substitui a conferência.

---

## Parte 3: prontidão comercial

### Memorial e relatório
- **Por ligação:** texto ("Copiar memorial", `ConnectionService::memorialText`), com situação separada de resistência e requerido, e itens da norma.
- **Por projeto:** capítulo "Ligações" no relatório, exportável em **Word (.docx) e PDF** (`src/ui/ReportDialogs.cpp:51,74,194`).
- **Problemas no capítulo** (`src/app/services/ReportServiceDesign.cpp`):
  - `:655` afirma que "efeito alavanca e o apoio (alma/mesa do pilar ou do banzo) **não verificados**, exceto na ligação tubular". **É falso**: as duas verificações existem e aparecem na própria tabela (BL-1).
  - `:668` e `:700` pintam "não verificável" com a cor de **reprovação** (IM-1).
  - `:679` diz que o comportamento requerido "não é avaliado neste relatório" (IM-2).
  - Não há croqui nem desenho cotado no memorial.
- **Quadro de ligações:** "Exportar quadro" em CSV.

### Detalhamento para fabricação
- Pranchas com detalhes de ligação e lista de materiais, em **PDF e DXF** (`src/ui/DrawingDialog.cpp:1170,1207`; `src/ui/MainWindowDrawings.cpp:111-144`; `SheetBuilder`).
- **DSTV (.nc1)** das chapas (`src/ui/MainWindowFabrication.cpp:24-40`), com aviso para validar na máquina.
- IFC só de perfis; quantitativos incluem ligações (`MainWindowDocs.cpp:53`).
- **Não conferido:** conteúdo das pranchas, cotas das tipologias legadas nas pranchas, soldas na lista de materiais.

### Fluxo de projeto real
- Existe: lote por pares, replicar, "Usar dimensões do modelo", detecção de mudança do modelo, histórico, desfazer, salvar e reabrir.
- Compatibilidade com 0.9.3: seção `[CONNECTION_HISTORY]` preservada (`PLANO_FASE4_C6.md:33-37`).
- **Migração:** ligação antiga sem as chaves obrigatórias passa a "Dados ausentes" (`visual/ref_perfis_W_sem_chaves_obrigatorias.dat`). "Preencher com o padrão para revisar" é por ficha, **sem ação em lote** (IM-11).
- Desempenho: 1.000 ligações em 705 ms no modo rápido (`docs/RELEASE_0.9.4.md:51`).
- Robustez: só 3 amostras versionadas e arquivos sintéticos; **nenhum projeto real de cliente** no repositório.

### Edição Demonstrativa
- `src/demo/DemoStubs.cpp:22-59`: todas as ações de ligações (gerenciador, nova, analisar nó, verificar, replicar, momento-rotação, comportamento do nó, DSTV, IFC, pranchas) ficam **desabilitadas** com "Disponível na versão paga".
- `build-demo` **não foi compilado nem testado** nesta fase (IM-16).

### Textos e ajuda
- Nomes de verificações **sem acentos** ("Distancia minima furo-borda", "Pressao de contato": `src/design/Connections.cpp:343,370,389`).
- Separador decimal misto: ponto em `ConnectionChecksTable.cpp:69,114`, na lista de peças e no gráfico; vírgula no gerenciador e na tela do nó.
- Textos residuais "estará disponível na Fase 4" (`src/ui/ConnectionSheet.cpp:445,535,539`).
- **Não encontrei** manual nem ajuda do módulo (procurei `src/ui/*Help*`, `docs/*anual*`, `docs/*help*`).

### O que precisa ser declarado ao usuário (no programa e no manual)
1. Alavanca da mesa do pilar: só 1 fileira tracionada (escolha do programa).
2. Sem capacidade de rotação (EN 6.4) em nenhuma tipologia.
3. Sem rigidez em 52 tipologias: o requerido fica ⁇.
4. Tubulares pelo CIDECT, gusset por método complementar AISC.
5. P2 (banzo 2L/T), P3 (torção em viga U), P6 (chapas de enchimento), P10 (compressão por 6.5.3): mantidos como bloqueio ou conservadorismo.
6. Validação MEF não cobre S690 nem mesa de pilar.
7. F9 (aviso de material com `fy`/`fu` diferentes do aço usado): decidido, mas **não encontrei implementação** (busca em `src/` por "material … diferente").

### Testes que exigem chave de produção
Os 9 (`docs/RELEASE_0.9.3.md`): `TestProjectIoAndSolver` (persistência e avaliação de ligações, apoio compartilhado), `TestDesign`, `TestGoldenNumerics` (**as 58 tipologias**), `TestShell`, `TestShellCoupling`, `TestShellUi`, `TestShellLoads`, `TestJointClassification` (método dos componentes e classificação), `TestTowerModel`. Rodam com a chave de desenvolvimento no `build-dev`; no build de release ficam com o responsável.

---

## Parte 4: backlog priorizado

Esforço: P (até 2 dias), M (até 2 semanas), G (mais que isso).

### Bloqueantes para venda

| ID | Descrição | Evidência | Impacto | Esf. | Depende de | Fase |
|---|---|---|---|---|---|---|
| BL-1 | Relatório afirma que alavanca e apoio não são verificados | `ReportServiceDesign.cpp:655` | documento entregue ao cliente com informação falsa | P | — | 7 |
| BL-2 | Base de pilar pode sair "atende" sem verificar nem declarar a ancoragem dos chumbadores no concreto | `BasePlate.cpp` (nenhuma menção); matriz, tipos 4/172/173 | aprovação potencialmente insegura | M | Q1 | 8 |
| BL-3 | Ligações sem curva nunca atendem ao requerido, nem quando o nó pede rotulada | `RealVsRequired.cpp:124-136`; L-2 do `ref_perfis_W` | a comparação anunciada não funciona nas ligações mais comuns | M | Q2 | 10 |

### Importantes

| ID | Descrição | Evidência | Impacto | Esf. | Depende de | Fase |
|---|---|---|---|---|---|---|
| IM-1 | "Não verificável" com cor de reprovação no relatório | `ReportServiceDesign.cpp:668,700` | leitor entende que reprovou | P | — | 7 |
| IM-2 | Relatório sem comportamento requerido e sem croqui | `:679` | memorial incompleto | M | — | 7 |
| IM-3 | Elevação "cotada" não representa a geometria: parafusos a passo fixo, só `tRows`, chapa com a altura da viga | `ConnectionPreview.cpp:262-335`; tipo 147 mostra 4 parafusos, a lista de peças diz 6 e chapa de 530 mm | desenho enganoso | M | — | 7 |
| IM-4 | Campos duplicados na ficha: fadiga (135, 147, 161–165), `plateFy/Fu` (143), `weldFw` (147), `db` (125) | `P1_LISTA_CHAVES_OBRIGATORIAS.md` (chaves repetidas); `06_ficha_alta_L1_aba2.png`; `ConnectionService.cpp:654` | dois controles para o mesmo valor | P | — | 7 |
| IM-5 | Legenda da geometria sobre o desenho | `ConnectionSheet.cpp:223-228`; `05_ficha_L1_aba2.png` | ilegível | P | — | 7 |
| IM-6 | Gráfico M–θ sem eixos, limites rotulados nem legenda; cortado | `MechanicalCurveWidget.h`; `06_ficha_alta_L1_aba3.png` | não serve para relatório nem conferência | M | — | 9 |
| IM-7 | Nomes de verificações sem acentos | `Connections.cpp:343,370,389` | aparência de produto inacabado (muda texto do golden) | M | autorização do golden | 7 |
| IM-8 | Separador decimal misto | `ConnectionChecksTable.cpp:69,114` | confusão de leitura | P | — | 7 |
| IM-9 | Alavanca com 2 ou mais fileiras: ⊘ | `ColumnFlangeLever.cpp`; Fase 6 parada | a chapa de extremidade usual não é verificável | G | Q3, Q4 | 11 |
| IM-10 | "Propor mais leve" ausente em 46 tipologias, inclusive a 7 | `ConnectionService.cpp:619-625` | dimensionamento manual | G | — | 8 |
| IM-11 | Migração de arquivos antigos sem ação em lote | `ref_perfis_W_sem_chaves_obrigatorias.dat` | abrir projeto antigo gera muitos ⊘ | P | Q6 | 7 |
| IM-12 | Sem manual nem ajuda do módulo; limites não declarados num só lugar | Parte 3 | suporte e responsabilidade técnica | M | — | 12 |
| IM-13 | F9: aviso de material divergente não encontrado | Parte 3, item 7 | resultado com aço diferente do material, sem aviso | P | — | 8 |
| IM-14 | Solda dos enrijecedores do pilar não verificada | `EndPlateConnection.cpp:199` | aprovação com item "a conferir" só no memorial | M | — | 8 |
| IM-15 | Telas 02 e 03 longe do mockup (miniatura do nó, desenho cotado, colunas, chips) e resumo do gerenciador sem desenho | Parte 2 | difere do prometido | M | — | 9 |
| IM-16 | Edição Demonstrativa não compilada nem testada | `DemoStubs.cpp` | risco de a Demo não gerar | P | Q8 | 12 |
| IM-17 | Sem rigidez para emendas, bases e mistas | `JointTopologyAdapter.cpp:397-432` | requerido ⁇ | G | Q5, fontes | 10 |
| IM-18 | Recorte da viga e contato em emenda de pilar não verificados | matriz | casos comuns fora da verificação | M | conferência normativa | 8 |
| IM-19 | Conferência item a item da NBR 8800:2024 por família e validação independente com exemplos publicados | Parte 1 | credibilidade comercial | G | livros e manuais | 8 e 12 |
| IM-20 | Detalhamento não conferido (pranchas, DSTV, soldas na lista de materiais) | Parte 3 | pode sair errado para a fábrica | M | máquina ou visualizador | 12 |
| IM-21 | Conferência M6/M7 e projetos reais de teste | `RELEASE_0.9.4.md:92-97` | risco de tela cortada e de falhas em modelos reais | P | responsável | 7 |

### Desejáveis

| ID | Descrição | Evidência | Esf. | Fase |
|---|---|---|---|---|
| DE-1 | IDs "L-001" no gerenciador e nos botões anterior/próxima; η no chip | mockups 01 e 04 | P | 9 |
| DE-2 | "Visão geral" como no mockup 06; "Por que não atende" em uma frase, sem notação "e+05" | `06_ficha_alta_L1_aba5.png` | P | 9 |
| DE-3 | Retirar textos "Fase 4"; "Rígida" em vez de "Rígido" | `ConnectionSheet.cpp:445-539` | P | 7 |
| DE-4 | Exportar quadro em XLSX | CSV hoje | P | 12 |
| DE-5 | Capacidade de rotação (EN 6.4) | `ConnectionMechanicalResponseService.cpp:169` | G | 11 |
| DE-6 | Ligações em situação de incêndio (NBR 14323) | não encontrado nos serviços de ligação | G | 12 |
| DE-7 | F,Rd por componente na tabela | `06_ficha_alta_L1_aba3.png` | M | 9 |

**Totais: 3 bloqueantes, 21 importantes, 7 desejáveis.**

### Proposta de fases
- **Fase 7 — correções para vender o que já existe:** BL-1, IM-1 a IM-5, IM-7, IM-8, IM-11, IM-21, DE-3.
- **Fase 8 — resistência:** BL-2, IM-10, IM-13, IM-14, IM-18, IM-19 (parte).
- **Fase 9 — interface fiel aos mockups:** IM-6, IM-15, DE-1, DE-2, DE-7.
- **Fase 10 — comparação com o requerido:** BL-3, IM-17.
- **Fase 11 — alavanca e rotação:** IM-9, DE-5.
- **Fase 12 — produto:** IM-12, IM-16, IM-19 (resto), IM-20, DE-4, DE-6.

### Decisões de engenharia que dependem de você
1. **Q1 (base):** verificar a ancoragem dos chumbadores (por qual norma: NBR 6118, ACI 318, EN 1992-4) ou declarar ⊘ "ancoragem não verificada" até lá?
2. **Q2 (ligações flexíveis):** aceitar classificar como "nominalmente rotulada" pelo detalhamento (com quais critérios e item da norma) ou manter ⁇?
3. **Q3 (calibração):** o critério de ±10 % vale só para S235–S355, ou o S690 também precisa passar?
4. **Q4 (mesa de pilar):** autoriza depurar o modelo MEF `column_plate`? Há ensaio publicado de mesa de pilar que você possa fornecer?
5. **Q5 (escopo de venda):** a versão comercial oferece as 58 tipologias ou um recorte (e quais)?
6. **Q6 (migração):** pode haver "preencher com o padrão para revisar" em lote para arquivos antigos?
7. **Q7 (tubulares):** vender com critério CIDECT declarado é aceitável?
8. **Q8 (Demonstrativa):** ela será distribuída junto com a 0.9.4?
