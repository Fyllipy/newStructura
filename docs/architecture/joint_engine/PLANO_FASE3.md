# Plano da Fase 3 — interface fiel aos mockups da Proposta C (3A) e pendências de cálculo (3B)

Branch: `fase3-pendencias` (a partir de `implantacao_dll`, tag `v0.9.3`). Referência de interface (somente leitura, fora do commit): `docs/architecture/joint_engine/ux_audit/proposals/proposal_C_connection_object/` (HTML 01–06 e `preview/`). Valores dos mockups são ilustrativos: copiar estrutura, hierarquia, textos e comportamento; nunca os números. Estilo visual do Structura. **Nenhum número de cálculo muda (golden intocado)**; um commit por item; teste que falhe antes; ctest antes de cada commit.

## Estado de partida (v0.9.3)

Gerenciador = painel flutuante pequeno (`ConnectionManagerPanel`); ficha = janela de ~430×380 (`ConnectionSheet`) com abas e edição por "Editar"; selos 3D (`ConnectionMarks`); estado único (`ConnectionStateService`); diálogo antigo retirado da interface (código mantido).

## 3A — Interface

### Decisão da A1 — vista 3D do gerenciador (spike concluído)
O mockup 01 mostra o **modelo inteiro** com os selos e a ligação selecionada destacada. **Solução adotada:** a área central da janela principal passa a ser um `QSplitter` vertical **criado na construção**: topo = gerenciador/ficha (oculto por padrão, `QStackedWidget`), base = o **widget VTK atual, sem mover e sem recriar o contexto**.
- **Spike (`TestWorkAreaSplitter`)**: com um `QVTKOpenGLNativeWidget` real num splitter vertical, 6 ciclos de abrir/fechar o topo e redimensionar a janela (1366×700 → 1600×900): o widget mantém o pai e a janela de render, volta a ocupar a área toda ao fechar o topo e acompanha o redimensionamento. **Identidade do contexto OpenGL**: na plataforma `offscreen` do ctest não há OpenGL (o teste faz SKIP); rodado com `QT_QPA_PLATFORM=windows` (OpenGL real) o `QOpenGLContext` é **o mesmo** depois de 5 ciclos. Isso comprova o contrato; o que ainda é da conferência na tela: piscada, câmera e selos após redimensionar com o modelo real.
- **Ficha:** usa o mesmo espaço do topo (alterna com o gerenciador no `QStackedWidget`); o modelo continua visível embaixo quando a ficha ocupa até ~65 % da altura e a ficha pode ser expandida ("Ampliar") até cobrir a área superior inteira (o splitter permite arrastar). Justificativa: a ficha precisa de altura (formulário + desenho + verificações), mas a conferência com o modelo ao lado é útil na edição; o usuário escolhe a divisão e ela é lembrada.
- Rejeitadas: segundo widget VTK (não foi necessário), miniatura 2D.

### Itens

| # | Item | Arquivos | Testes | Critério de aceite |
|---|---|---|---|---|
| A1 | Gerenciador como área de trabalho central: busca; tabela (ID, Nó, Par, Tipologia, Requerido, Resistência, Resposta mecânica, Ao requerido, Alterada); filtros salvos com contagens; "Agrupar por" (Nenhum, Nó, Tipologia, Pórtico/nível); linhas "proposta" para pares sem ligação; vista 3D da selecionada; resumo à direita (imagem, estado, causa principal, "Abrir ficha", "Mostrar no modelo"); "Exportar quadro"; todas as ações atuais | `ConnectionManagerPanel.*` (conteúdo reaproveitado em widget central), `MainWindow*.cpp` (QStackedWidget na área central), novo `ConnectionManagerModel` (filtro/agrupamento/proposta) | busca, filtros salvos e contagens, agrupamento, linhas "proposta", exportar (CSV), seleção sincronizada | cabe em 1366×768 sem cortes; ações do painel atual preservadas; estados iguais aos da lista |
| A2 | Ficha em área de trabalho com cabeçalho (título; "nó · barra → apoio · requerido"; chips Resistência e Ao requerido), "◂ Gerenciador", ◂ anterior / próxima ▸; aba Histórico desabilitada ("disponível na Fase 4") | `ConnectionSheet.*` | navegação anterior/próxima na ordem do gerenciador; chips = estado C0; Histórico desabilitada | sem janela flutuante; rascunho preservado ao navegar (pergunta se alterado) |
| A3 | Geometria editável à esquerda (grupos: dados da viga usados no cálculo, chapa, parafusos, soldas, pilar e apoio, fadiga; seções recolhíveis), desenho dimensionado à direita que acompanha o rascunho, tabela de verificações ordenada pela razão embaixo; Reverter/Aplicar fixos no rodapé; aviso de divergência no próprio campo | `ConnectionSheet.*`, `ConnectionPreview.*` (cotas), `ConnectionService::fields` (grupos) | grupos por tipologia, desenho acompanha rascunho, rodapé fixo, divergência no campo | mantém rascunho, regra "o modelo mudou" e validações atuais |
| A4 | Verificações: tabela (verificação, norma, solicitação/adotado, resistência/limite, razão com barra) ordenada pela razão; memorial como detalhe expansível | `ConnectionSheet.*` | ordenação por razão estável; memorial expansível; números iguais ao memorial | nenhum número muda |
| A5 | Resposta mecânica: cartões Sj,ini (+/−), Mj,Rd (+/−), meta rígida, componente que limita; gráfico M–θ com limites rígido/rotulado; desenho com o componente limitante destacado; "Sobrepor com outra ligação" do mesmo nó; tabela de componentes agrupada (painel e alma, fileiras) com k, participação na flexibilidade e F,Rd | `ConnectionSheet.*`, `MechanicalCurveWidget.h`, `ConnectionMechanicalResponseService` (só leitura dos dados) | cartões = resultado do serviço; sobreposição; agrupamento | nenhum número muda |
| A6 | Ribbon: Gerenciador, Nova, Replicar, Verificar todas. "Comportamento do nó" e "Gráfico momento-rotação": verificar se servem; se não, remover da faixa e registrar (código fica) | `MainWindowRibbon.cpp`, `MainWindowCommercialActions.cpp` | habilitação (nó selecionado / duas barras) | decisão registrada na tabela |
| A7 | Cobertura que a conferência não fez: lote com progresso e cancelamento; excluir e desfazer; nova ligação do zero; descartar rascunho; mudança do modelo na edição; escala 150%/200%; 1366×768 | testes + roteiro | resultado de cada um registrado | tabela de resultados |

Tabela final "mockup × tela implementada" no fim deste arquivo (a preencher na 3A).

## 3B — Pendências de cálculo

Agrupamento (ver `PENDENCIAS_POS_FASE1.md`): ver a seção "Fase 3B" ali. Os técnicos sem decisão são implementados; os de engenharia **não** são implementados até a sua decisão (opções e recomendação na seção).

### Agrupamento das pendências (PENDENCIAS_POS_FASE1.md: P1–P14, C2-4/C2-5, F9, R1/R2, F2-1–F2-7)

**Contra a segurança**
- P1 chaves obrigatórias por tipologia (valor presumido para dimensão ausente) — *decisão de engenharia*.
- P4 clamp que força 2 fileiras (a ligação gerada tem mais fileiras do que a pedida) — *decisão* (domínio de `rows`).
- P5 I laminado nas ligações que dependem das mesas — *decisão*.
- P7 modo Direct: o banzo não é verificado como peça — *decisão*.
- P8 filete barra–chapa sem `fu` / ruptura (6.5.5) — *decisão*.
- P9 flexão local da mesa do banzo/placa — *decisão*.
- P11 substitutos de chave ausente (legT 6,35, t 2,0, bf≥150, `tw` 6 …) — *decisão* (parte da regra 2).
- C2-4 / F9 material com fy/fu vazios cai no aço padrão sem aviso (o material é lido e ignorado) — *decisão* (material da barra no aço).

**Decisão de engenharia sua (conservadores, mas mudam o que a norma/tipologia permite)**
- P2 banzo 2L/T no nó de treliça; P3 torção em viga U; P6 chapas de enchimento (2L com espaçamento ≠ tg); P10 compressão normal pela 6.5.3 em vez da 6.5.4.

**Técnico, sem decisão**
- F2-3 lote de requerido e resposta mecânica em segundo plano real (hoje na thread da interface, com progresso e cancelamento).
- P12 rótulo "modelo: X mm" que não se atualiza durante a edição.
- P14 testes que nasceram sem fase vermelha (oneConnectionPerNodeAndBeam, selos, v1…, D1 etc.).
- F2-2 conferência visual dos selos (projeção VTK) e F2-6 escalas reais do Windows — verificações, não código.
- C2-5 "DADOS INSUFICIENTES" na lista (resolvido na C2; só confirmar) e P13 itens informativos.

### Opções e recomendação para as decisões de engenharia (**nenhuma será implementada antes da sua resposta**)

| Pendência | Opções | Recomendação |
|---|---|---|
| P1 chaves obrigatórias por tipologia | (a) lista obrigatória por tipologia → chave ausente de dimensão/aço/geometria = NÃO VERIFICÁVEL ("Dados ausentes"); (b) manter o valor padrão só onde reproduz o cálculo antigo (neutro) e avisar | (a) para dimensão, aço e geometria; (b) só para parâmetros neutros (coeficientes). Exige lista por tipologia revista por você. |
| P4 fileiras (`rows`) | (a) remover o clamp e bloquear fora do domínio [2; 12]; (b) manter o clamp com aviso visível | (a): nunca gerar mais fileiras do que o pedido. |
| P5 I laminado | (a) aceitar só nas tipologias de alma; (b) aceitar nas de mesa com raio de concordância no cálculo; (c) recusar | (a) agora, (b) depois com a tabela de raios. |
| P7 modo Direct (banzo) | (a) verificar o banzo como peça no Direct; (b) NÃO VERIFICÁVEL "banzo não verificado" no veredito | (b) já (barato, seguro); (a) como etapa de cálculo. |
| P8 fu no filete barra–chapa | (a) acrescentar ruptura 6.5.5 com fu/γa2; (b) avisar quando fu/γa2 < fy/γa1 | (a): fecha a lacuna sem mudar A36/MR250 (escoamento governa). |
| P9 flexão local da mesa | (a) implementar a verificação de flexão local (chapa de ligação sobre mesa esbelta); (b) NÃO VERIFICÁVEL para mesa esbelta | (b) até (a) existir; exige o item da norma que você indicar. |
| P11 substitutos | tratar cada um conforme a regra 2 (P1) | junto com P1. |
| P2 banzo 2L/T | (a) T só T-alma, T-mesa NÃO VERIFICÁVEL; 2L com e≠tg NÃO VERIFICÁVEL; (b) implementar excentricidade (tg+tw)/2 | (a) como já decidido; (b) depois da C2. |
| P3 torção em viga U | (a) manter bloqueio; (b) verificar torção pelo centro de cisalhamento | (a). |
| P6 chapas de enchimento | (a) manter NÃO VERIFICÁVEL; (b) implementar o item de enchimento (NBR 8800:2024) | (a) até você apontar o item. |
| P10 compressão normal | (a) manter 6.5.3 (conservador); (b) 6.5.4 | (a). |
| F9 / material da barra no aço | (a) o material (fy/fu) passa a mandar em barras **e** ligações; (b) manter DEFAULT_STEEL/aço da barra e **avisar** quando o material tem fy/fu diferentes | (b) agora (sem mudar resultados); (a) só com sua decisão (muda o dimensionamento das barras). |

## Tabela "mockup × tela implementada"
*A preencher no fim da 3A (itens ainda não implementados nesta data).*

## Estado da execução (fim da rodada)

| Item | Estado |
|---|---|
| 0a teste da 1c verificado por mutação | **feito** (`e4caf6b`; também restaura 5 testes apagados por engano em `c4395e4`) |
| 0b/0c/0d | **feito** (RELEASE_0.9.3.md `2c27455`; nenhum instalador fora de `dist/installers`; nada enviado ao servidor) |
| Spike A1 (splitter vertical + widget VTK) | **passou** (`0c6d238`); contexto OpenGL idêntico com OpenGL real; piscada/câmera/selos com o modelo real = conferência na tela |
| A1 dados (`ConnectionManagerModel`) | **feito** (`a5fcb57`, 10 testes) |
| A1 interface (área central, painel de resumo, 3D destacado, "Exportar quadro") | **NÃO feito** |
| A2, A3, A4, A5, A6, A7 | **NÃO feitos** |
| 3B P1 (lista de chaves) | **entregue para revisão** (`P1_LISTA_CHAVES_OBRIGATORIAS.md`); **parado** até a sua aprovação |
| 3B P4, P5, P7, P8, P9, F9, F2-3, P12, P14 | **NÃO feitos** |

A tabela "mockup × tela implementada" só pode ser preenchida quando a A1–A6 existirem na tela; está pendente.

## Limpeza (rodada 3, item 0)
Removidos `ConnectionManagerPanel::defaultPlacement` / `restorePlacement` e o teste `p6_opensAgainstTheSideAndRemembersTheLastPosition` (o dock flutuante não existe mais: o gerenciador vive no topo do splitter). A chave `connectionManager/geometry` não é mais gravada.

## Estado da execução (rodada 3)

| Item | Estado |
|---|---|
| Limpeza (placement) | **feito** (`6f17f0c`) |
| P1/P11 lista revisada + impacto | **entregue** (`9614872`); NÃO implementada, aguarda aprovação |
| A1 estrutura (splitter no `MainWindow`) | **feito** (`3c8c4c2`) |
| A1 interface (tabela 9 colunas, busca, filtros salvos, agrupar, propostas, resumo, exportar, câmera) | `d1f6b3d`; **a ordem das colunas estava ERRADA na tela** (a regra "colunas de estado primeiro" do P4 anterior continuava ativa) e o plano marcou "feito" sem conferir; corrigida em `54c76f6` com teste da ordem |
| A2 ficha (cabeçalho, chips, ◂ Gerenciador, ◂ ▸, Histórico desabilitado) | **feito** (`28eae1a`), conferência de tela pendente |
| A3, A4, A5, A6, A7 | **NÃO feitos** (aguardam a conferência da A1/A2) |
| 3B (P4, P5, P7, P8, P9, F9, F2-3, P12, P14) | **NÃO feitos** |

### Decisões desta rodada (A1/A2)
- Os filtros de estado em combo viraram a **lista de filtros salvos com contagens** (semântica do modelo: "✔ Atendem" = resistência E requerido; o filtro só-de-resistência continua acessível por API como `resistancePasses`).
- A "imagem" do painel de resumo é o **selo grande do estado** (símbolo + cor); miniatura 2D da ligação fica para aprovação (regra do plano).
- Linhas "proposta": pares viga↔barra dos **nós que já têm ligação** e ainda não têm ligação (critério conservador para não listar todo nó do modelo); some quando há filtro de tipologia.
- Botões secundários (ir para, ficha, editar a partir do nó, abrir, substituir, copiar, calculadora, usar dimensões) foram para **"Mais ações ▾"** (os botões continuam, ocultos; o menu os aciona) para a faixa caber em 1366.
- Cabeçalhos "Resposta mecânica" e "Ao requerido" quebram linha na tabela (o CSV mantém uma linha).
- Selecionar uma ligação centraliza a câmera nela (o 3D não é mais coberto pelo gerenciador).

### Tabela "mockup × tela implementada" (numeração corrigida pelos arquivos HTML reais 01–06)

> **Correção do plano:** a versão anterior desta tabela numerou os mockups errado (chamou a ficha de 02, geometria de 03, verificações de 04 e ribbon de 06) e deixou de fora três telas inteiras dos protótipos (`02_no`, `03_tipologia` e `06_classificacao`). Abaixo estão os arquivos reais de `proposal_C_connection_object/` e os itens do Bloco 1 (ajustes 1–5) e do Bloco 2 (U0–U7) que tratam cada um.

| Mockup (arquivo real) | Elemento | Tela / item | Estado |
|---|---|---|---|
| `_shared/proto.css` (01–06) | Estilo visual compartilhado (chips arredondados com borda e tom por estado, hierarquia de títulos, cabeçalhos em azul, cartões, tabelas com separadores e seleção, botão primário azul, espaçamentos) | **U0** — estilo único das telas de ligações | pendente (U0) |
| `01_inicial.html` | Tabela 9 colunas (ID, Nó, Par, Tipologia, Requerido, Resistência, Resposta mecânica, Ao requerido, Alterada) | `ConnectionManagerPanel` (A1 + ajuste 5: coluna Alterada curta junto da tabela) | implementado; ajuste 5 pendente |
| `01_inicial.html` | Busca e filtros salvos com contagens em uma linha | `ConnectionManagerPanel` (A1) | conferido na tela (30/11 16:18) |
| `01_inicial.html` | Agrupar por (Nenhum, Nó, Tipologia, Pórtico/nível) e linhas "proposta" | `ConnectionManagerPanel` (A1) | conferido na tela (30/11 16:18) |
| `01_inicial.html` | Painel de resumo à direita (selo, título, bloco Estado, Causa principal, Abrir ficha, Mostrar no modelo) | `ConnectionManagerPanel` (A1 + ajustes 1, 3 e 4: resumo sem corte/sobreposição, causa sem redundância, requerido não verificado por dados ausentes) | implementado; ajustes 1, 3 e 4 pendentes |
| `01_inicial.html` | Exportar quadro (CSV UTF-8 com BOM) e 3D com a ligação destacada | `ConnectionManagerPanel` (A1) | conferido na tela (30/11 16:18) |
| `02_no.html` | **"Nó N — análise do requisito"**: tabela de barras do nó (Barra, Papel, Perfil, L, Rotação na extremidade); Declarações do projeto (Sistema estrutural, Contraventamento) com aviso da continuidade do modelo; tabela de pares do nó (Par, Tipo, Requerido, Origem, Meta de Si, Situação); botões "Criar ligação para o par selecionado", "Criar para os N pares viga–pilar" e "Localizar nós semelhantes" | **U1** (não estava em nenhum item anterior) | pendente (U1) |
| `03_tipologia.html` | **Escolha de tipologia para N ligações**: lista agrupada em "Com resposta mecânica completa", "Somente resistência — sem rigidez, não permite classificar" e "Sem modelo mecânico — verifica resistência, comparação ficará indeterminada"; colunas Tipologia, Resistência e Rigidez e curva M–θ (chips); busca; filtro "Aplicáveis a todos os pares"; desenho da tipologia selecionada; compatibilidade geométrica por par; botão "Aplicar aos N e abrir L-xxx" | **U2** (não estava em nenhum item anterior) | pendente (U2) |
| `04_configuracao.html` | Cabeçalho da ficha (título, contexto, chips Resistência e Ao requerido, "◂ Gerenciador", ◂ Anterior / Próxima ▸), aba Histórico desabilitada ("disponível na Fase 4") e rodapé fixo | `ConnectionSheet` (A2) | conferido na tela (30/11 16:18) |
| `04_configuracao.html` | Aba Geometria: campos sempre visíveis e editáveis em grupos recolhíveis (aviso de divergência no campo, "Dados ausentes" com botão de preencher padrão para revisar), tabela de verificações ordenada pela razão embaixo | `ConnectionSheet` (A3 + ajuste 2: largura máxima dos campos ~140–220 px e 2 colunas quando couber) | conferido na tela (30/11 16:18); ajuste 2 pendente |
| `04_configuracao.html` | Desenho de elevação 2D com cotas sobre o desenho acompanhando o rascunho (tipos 147, 7, 0 e 1; demais mantêm legenda) | `ConnectionPreview` / `ConnectionSheet` (**U4** / A3 cotas) | pendente (U4) |
| `04_configuracao.html` | Aba Verificações: tabela com barra de razão ordenada pela razão e memorial expansível | `ConnectionSheet` / `ConnectionChecksTable` (A4) | conferido na tela (30/11 16:18) |
| `05_resultados.html` | **Aba Resposta mecânica**: cartões Sj,ini (+/−), Mj,Rd (+/−), meta rígida e componente que limita; gráfico M–θ com limites rígido/rotulado e faixa sombreada; desenho com componente limitante destacado; "Sobrepor com outra ligação" do mesmo nó; tabela de componentes agrupada (painel e alma, fileiras) com k, participação na flexibilidade e F,Rd | `ConnectionSheet` / `MechanicalCurveWidget` (**U5** / A5) | pendente (U5) |
| `06_classificacao.html` | **Visão geral / Classificação**: dois cartões (Resistência: Atende/Não atende, razão máxima e verificação governante; Comportamento requerido do nó: Atende/Não atende com requerido × real); barra Rotulada–Semirrígida–Rígida em escala logarítmica com marcador de Si (limites do cálculo); linha "Por que não atende"; tabela por sentido do momento (Sj,ini, Mj,Rd, η, Classe, Requerido, Comparação); "Comparação entre versões" e "Histórico" desabilitados ("disponível na Fase 4") | `ConnectionSheet` (**U3**, não estava em nenhum item anterior) | pendente (U3) |
| `01`–`06` (faixa) | **Ribbon**: Gerenciador, Nova, Replicar, Verificar todas; decisão registrada sobre "Comportamento do nó" e "Gráfico momento-rotação" (código mantido) | `MainWindowRibbon.cpp` (**U6** / A6) | pendente (U6) |
| Cobertura | Lote com progresso e cancelamento; excluir e desfazer; nova ligação do zero; descartar rascunho; mudança do modelo na edição; escala 150 % e 200 %; 1366×768 | Testes automatizados (**U7** / A7) | pendente (U7) |

## Estado da execução (rodada 4)

| Item | Estado |
|---|---|
| Ajustes 1–5 da conferência (ordem das colunas + larguras estáveis; filtros em uma linha; resumo com bloco Estado e causa; topo com metade da altura; destaque da seleção) | **feito** (`54c76f6`), conferência de tela pendente |
| Ajuste 6 (chips pequenos, rodapé fixo Editar/Aplicar/Reverter/Desfazer) | **feito** (`6cb0aa9`), conferência de tela pendente |
| Ajuste 7 (mutação da navegação e do resumo) | **feito**: 10 mutações, 10 detectadas (a do chip sobreviveu e foi reforçada) |
| A3 geometria (grupos recolhíveis, legenda dimensionada, tabela, divergência no campo) | **feito** (`6cb0aa9`), conferência pendente; **desenho dimensionado = legenda de dimensões ao lado do desenho; cotas desenhadas SOBRE o desenho não foram feitas** |
| A4 verificações em tabela | **feito** (`6cb0aa9`), conferência pendente |
| P1/P11 mecanismo (grupo 1: tipos 0–4, 6, 7) | **feito, regra DESLIGADA no produto** (`6426ea4`): aguarda autorização para atualizar 3 testes/arquivos de referência (ver `P1_IMPACTO_ARQUIVOS.md`) |
| P1/P11 grupo 2 (catálogo 101…192) e tubular (5) | **não feitos** |
| `weldFw` como material com origem "padrão do projeto" | **não feito** |

### Tabela "mockup × tela implementada": atualização
Tudo que esta tabela marca "feito" acima para A1 e A2 passa a **"implementado, conferido na tela pelo responsável"** exceto os pontos apontados nos ajustes 1–6 (já corrigidos e **"implementados, não conferidos"**). A3 e A4: **"implementado, não conferido"**. A5, A6 e A7: pendentes.

## Conferência de 30/11 (15:12) e correções (rodada 5)

**A1, A2, A3 e A4: conferido na tela em 30/11 (15:12)** pelo responsável. Corretos: ordem das colunas, filtros, destaque da seleção, chips, rodapé, tabela de verificações com barras.

Desvios encontrados na conferência e corrigidos (build recompilado; **conferência de tela das correções pendente**):

| # | Desvio | Correção | Commit |
|---|---|---|---|
| 0.1 | "Causa principal" dizia "Sem pendência" com requerido não atendido | a causa considera resistência, requerido (não atende / indeterminado), desatualizada e não calculada, com o texto do cálculo; teste cobre todos os estados | `fba91c2` |
| 0.2 | Geometria só editável depois de "Editar" | campos sempre visíveis e editáveis em grupos recolhíveis; mexer num campo abre o rascunho (só vale ao Aplicar); tabela de verificações com altura mínima de 160 px | `d327a11` |
| 0.3 | Topo do splitter com grande vazio | altura ajustada ao conteúdo (gerenciador 35–60 %, ficha até 65 %); divisão lembrada por página | `a1903e7` |
| 0.4 | Coluna "Alterada" vazia | data (hoje / ontem / dd/mm) da última alteração; **não havia dado persistente**: passou a ser gravado `modifiedAt` ao criar, editar, substituir e usar dimensões do modelo. Ligações antigas sem registro mostram "—" de propósito | `c1e6dc8` |
| 0.5 | Resumo sem hierarquia, linha de estado repetida | blocos Estado / Causa principal (a linha de estado geral não se repete), painel de 236 px | `aa591d8` |
| 0.6 | Tabela mockup × tela | esta seção | — |

Pendente de conferência na tela: tudo da tabela acima.

## Estado da execução (fim da rodada 5)

| Item | Estado |
|---|---|
| P1/P11 grupo 1 (tipos 0–4, 6, 7) ligada no produto | **feito** (`750ca04`) |
| P1/P11 grupo 2 (catálogo 101–192, tubulares 181–186 com regra própria), weldFw como material com aviso, avisos de presumidos na ficha | **feito** (`6e18f0b`, commit feito pelo usuário) |
| Impacto com `StructuraDatAudit` | **feito** (`a7f8256`): 11 ligações, 0 mudam; arquivo sem chaves = "Dados ausentes" |
| Ajustes 0.1–0.5 da conferência | **feitos** (`fba91c2`, `d327a11`, `a1903e7`, `c1e6dc8`, `aa591d8`); **aguardam conferência na tela** |
| A3 cotas (tipos 7, 0, 1) | **NÃO feito**: exige um desenho de elevação 2D novo com a geometria de cada tipologia; não vou chutar as chaves sem conferir com você |
| A5, A6, A7 | **NÃO feitos** |
| 3B restante (P4, P5, P7, P8, P9, F9, F2-3, P12, P14) | **NÃO feito** |

Tabela mockup × tela: A1–A4 "conferido na tela em 30/11 (15:12)"; as correções 0.1–0.5, a P1 ligada e os avisos de presumidos: **implementados, não conferidos**.

## Conferência de 30/11 (16:18) e plano da rodada 6 (Bloco 1 e Bloco 2)

**Conferido e aprovado na tela (build 16:18):** ordem das colunas do gerenciador, filtros salvos em uma linha, destaque da linha, resumo com bloco Estado e Causa principal (considerando o requerido não atendido), ficha com cabeçalho, chips pequenos, "◂ Gerenciador", Anterior/Próxima, aba Histórico desabilitada ("disponível na Fase 4"), rodapé fixo, aba Geometria com campos sempre visíveis e editáveis em grupos recolhíveis, tabela de verificações com barra de razão e memorial expansível, coluna "Alterada" com "—" nas ligações antigas, arquivo sem chaves mostrando "Dados ausentes" com a lista das chaves.

### Bloco 1 — Ajustes dos defeitos abertos na conferência de 16:18
1. **Resumo cortado/sobreposto**: selo menor ao lado do título (não por cima), rolagem interna se necessário e/ou altura mínima do topo garantida pelo conteúdo (testar em 1366×768 com a causa mais longa).
2. **Geometria**: limitar a largura dos campos (~140–220 px, valor ao lado do rótulo) e usar duas colunas se sobrar espaço.
3. **Causa redundante** ("Não atende ao requerido: Não atende: nenhum dos dois sentidos atende ao requerido"): uma frase só.
4. **Requerido de ligação não verificável por dados ausentes**: mostrar "não verificado: dados ausentes" em vez de "⁇ indeterminado" quando a causa real for dados ausentes; manter "⁇ indeterminado" quando a ligação é verificável mas a comparação com o requerido não pode ser concluída (ex.: tipologia sem modelo mecânico ou só resistência, Kv/Kp ou comprimento indisponível).
5. **Coluna Alterada junto da tabela**: largura curta, alinhada à esquerda, sem ficar isolada longe das demais colunas.

### Bloco 2 — Interface fiel aos mockups (U0–U7)
- **U0 — Estilo visual compartilhado** (`_shared/proto.css`): estilo único para as telas de ligações (chips arredondados com borda e tom por estado, hierarquia de títulos, cabeçalhos de seção em azul, cartões, tabelas com separadores e linha selecionada, botão primário azul, espaçamentos) aplicado ao gerenciador, à ficha e às telas novas, sem alterar texto nem números.
- **U1 — Tela do nó (`02_no.html`)**: "Nó N — análise do requisito" ao selecionar um nó e escolher "Nova ligação" (ou "Editar a partir do nó" quando ainda não há ligação): tabela de barras do nó, Declarações do projeto com aviso da continuidade do modelo, tabela de pares do nó e botões "Criar ligação para o par selecionado", "Criar para os N pares viga–pilar" e "Localizar nós semelhantes".
- **U2 — Escolha de tipologia (`03_tipologia.html`)**: lista agrupada em 3 grupos de resposta mecânica, colunas Tipologia / Resistência / Rigidez e curva M–θ (chips), busca, filtro "Aplicáveis a todos os pares", desenho da tipologia selecionada, compatibilidade geométrica por par e botão "Aplicar aos N e abrir L-xxx".
- **U3 — Visão geral / classificação (`06_classificacao.html`)**: dois cartões (Resistência e Comportamento requerido do nó), barra Rotulada–Semirrígida–Rígida em escala logarítmica com marcador de Si (limites do cálculo), linha "Por que não atende", tabela por sentido do momento (Sj,ini, Mj,Rd, η, Classe, Requerido, Comparação), "Comparação entre versões" e "Histórico" desabilitados ("disponível na Fase 4").
- **U4 — Cotas no desenho (A3, `04_configuracao.html`)**: tipos 147, 7, 0 e 1 com elevação 2D e cotas sobre o desenho acompanhando o rascunho (chaves existentes da ficha/memorial); demais tipologias mantêm a legenda. Mutação nos testes de A3/A4.
- **U5 — Resposta mecânica (A5, `05_resultados.html`)**: cartões Sj,ini (+/−), Mj,Rd (+/−), meta rígida e componente limitante; gráfico com limites rígido/rotulado e faixa sombreada; desenho com o componente limitante destacado; "Sobrepor com outra ligação" do mesmo nó; tabela de componentes agrupada (painel e alma, fileiras) com k, participação na flexibilidade e F,Rd.
- **U6 — Ribbon (A6)**: Gerenciador, Nova, Replicar, Verificar todas; decisão registrada sobre "Comportamento do nó" e "Gráfico momento-rotação".
- **U7 — Cobertura (A7)**: lote com progresso e cancelamento; excluir e desfazer; nova ligação do zero; descartar rascunho; mudança do modelo durante a edição; escala 150 % e 200 %; 1366×768.
