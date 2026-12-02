# Plano da Proposta C — ligação como objeto de engenharia (revisão 2)

Estado: **plano, nada da fase 2 implementado.** Aguarda aprovação. Base: `ux_audit/RELATORIO_AUDITORIA_UI_UX.md`, `ux_audit/PROPOSTAS_REDESIGN_UI_UX.md` e os protótipos `ux_audit/proposals/proposal_C_connection_object/` (referência de organização, não especificação visual; itens NOVO e dados são fictícios).

Decisões do proprietário já incorporadas: gerenciador como painel flutuante não modal e compacto, com conteúdo independente do contêiner; **nenhum resultado persistido** na primeira entrega (em memória, marcado como desatualizado, "Verificar todas" medido); sem `[CONNECTION_STATE]` e sem coluna "Alterada"; escala de referência 50 / 200 / 1.000 ligações (assumida; o número real não foi informado); `NEXT_ID` aprovado (§2); política 2 para divergência com o modelo (§6).

## 0. Pré-requisitos (fase 1, branch `ligacoes-objeto`, sem push)

| Item | Commit |
|---|---|
| F5, F4, F2 | `9f207e1`, `aa5ac5e`, `fac68be` |
| F1 (domínio bloqueia, valor preservado, aviso) e pendências (campos do modelo travados, aviso acompanha a edição) | `f466a26`, `b0542c6` |
| F3 (resistência negativa ⇒ não verificável) | `b716457` |
| A (reprovação tem precedência; `kFailedRatioCap` 1e6 < `kUnverifiableEtaFloor` 1e8) | `f0e2af7` |
| B (relatório da cópia em 4 grupos) | `a7118f4` |
| C (IntegrityService, 3º estado) | `23c2691` |
| `StructuraDatAudit` (somente leitura) | `6e67608` |

Pendentes antes da fase 2 (ordem do proprietário): **F6** (perfil não I/H), **validação relacional** (decisão 2), **zeros que passam a ser não verificáveis** (decisão 3) e **divergência do modelo como não verificável** (decisão 5). A fase C2 só começa depois deles: o vocabulário de estados depende de todos.

## 1. Princípios

1. Resistência e requisito **nunca** viram um único "OK". Cada eixo tem estado, causa de uma linha e próxima ação.
2. Estados: *atende · não atende · não verificável (dado, geometria, família ou divergência do modelo) · não calculada · desatualizada*. Reprovação tem precedência sobre não verificável (como em `summarize`); a lista mostra que uma reprovada **também** tem não verificáveis.
3. Nada é calculado nem exibido a partir de dado fora do domínio, seção não I/H em tipologia I/H, furo que não cabe na peça ou dimensão que diverge do modelo.
4. Resultados da ligação são **derivados**: vivem em memória, nunca no `.dat`. Fonte da verdade: geometria gravada + modelo.
5. Conteúdo do gerenciador e da ficha independente do contêiner (sem conhecimento de janela/dock).
6. Referências numéricas (golden) só são regravadas com autorização expressa.

## 2. Identificação (ID) e formato

**Hoje:** `NodeConnection::id` é a 1ª coluna de `[CONNECTIONS]`. O diálogo atribui `max(id)+1` e, ao substituir, remove a antiga e cria nova com id novo. Excluir a de maior id e criar outra **reutiliza** o número.

**Aprovado (único acréscimo ao formato):**
- Linha `NEXT_ID n` em `[CONNECTIONS]`. O leitor atual ignora linhas com menos de 9 campos (confirmado no código); a linha tem 2.
- O escritor **grava a seção e `NEXT_ID` mesmo sem ligações** (hoje só grava `[CONNECTIONS]` se houver alguma).
- Ao abrir: contador = `max(NEXT_ID, maior id + 1)`. Projetos antigos (sem a linha): `maior id + 1`.
- Substituir passa a **herdar o id** da ligação substituída.
- **Limitação a documentar:** uma versão anterior descarta a linha ao salvar (e a seção inteira se não houver ligações). Nesse caso o contador volta a `maior id + 1` na próxima abertura na versão nova; ids de ligações excluídas antes disso podem ser reutilizados. Ids excluídos antes do upgrade nunca são recuperáveis.
- Testes: round-trip byte a byte das linhas de ligação; arquivo sem ligações mantém o contador; versão anterior abre o arquivo novo (leitura); id nunca reutilizado em exclusão + criação; id herdado na substituição.

**Persistência futura (não nesta entrega):** quando houver resultados persistidos, gravar a **versão do cálculo** (motor de ligações + norma) junto, e tratar resultados com versão diferente como "desatualizado". Seções desconhecidas devem ser **preservadas e regravadas** pelo leitor (padrão já exercitado por `TestDatPreservation`: a edição Demo preserva o que não conhece) para que uma versão anterior não apague o que uma posterior gravou.

## 3. Invalidação ("desatualizada") — risco principal

Sem persistência, cada ligação em memória carrega uma **impressão digital das entradas**; ao exibir, divergência ⇒ "desatualizada". Deve cobrir:

| Entrada | Fonte |
|---|---|
| geometria, aços, tipo e grade da própria ligação | `NodeConnection::values`, `grade`, `type` |
| seção, material, aço (`fy`, `fu`) das barras da ligação e do apoio; família (I/H ou não) | seções, materiais, `design.paramsFor(member)` |
| **comprimentos** das barras (viga e pilares: vão, Lv, altura do andar) | geometria do modelo (entram em E·Iv/Lv e nos limites de rigidez) |
| posição e inclinação das barras (`skew`, `supEnd`, continuidade do apoio) | geometria do nó |
| esforços de cálculo na extremidade e combinações | impressão digital da análise (`m_analysisFingerprint`) |
| **demais ligações do mesmo nó** | a barra de apoio soma a demanda de todas que chegam a ela |
| **barras que influenciam Kv/Kp** (todos os pilares e vigas do andar do nó, não só as do nó) | `RequiredBehavior` / `JointClassification` (relação do andar) |
| declarações de sistema estrutural e contraventamento | `DesignSettings` |
| requisito do nó (continuidade implícita, molas, rótulas) | `ConnectionRequirementService` / `jointengine/Fingerprint` |
| **norma e coeficientes** (edição NBR 8800 usada, γ de ligações, classe de parafuso padrão) e **versão do motor** | constantes de norma / versão do cálculo |
| divergência com a seção do modelo (§6) | `ConnectionService::modelDivergences` |

Testes por entrada: alterar cada uma e verificar que o estado muda para "desatualizada"; alterar uma barra do andar que só influencia Kv/Kp e verificar que **outras** ligações do andar ficam desatualizadas.

## 4. Escala e desempenho

Premissa a confirmar: 50 / 200 / 1.000. **Medir** "Verificar todas" nesses três tamanhos antes de escolher síncrono ou segundo plano com cancelamento. Lista virtualizada; cálculo só ao abrir a ficha ou em "Verificar todas". Meta definida depois da medição (não assumo valor).

## 5. Fases

Cada fase termina com: `ctest` completo verde, build Release sem erro, caso de referência com perfis W (§7) e nenhuma regravação de golden sem autorização.

### C0 — Vocabulário e serviço de estado (sem interface)
- **Arquivos:** novos `ConnectionStatus.h`, `ConnectionStateService.{h,cpp}`; usa `ConnectionService::evaluate*Gated`, `ConnectionMechanicalResponseService`, `ConnectionRequirementService`, `ConnectionCopyReport`.
- Estados de resistência (inclui "só resistência" como **estado de resposta mecânica distinto de indisponível**, ES2), classificação por sentido, comparação ao requerido, impressão digital das entradas.
- **Aceite:** testes dos cinco estados distintos; números dos casos atuais idênticos (golden intacto); resistência e requisito nunca fundidos; "só resistência" ≠ "indisponível" no modelo de dados.
- **Testes:** por estado; precedência (reprovada + não verificável); impressão digital por entrada (§3).
- **Risco:** cobertura da impressão digital.

### C1 — Ids estáveis e compatibilidade (§2)
- **Arquivos:** `DatModelIoService.cpp`, `NodeConnectionsDialog.cpp` (herança de id), `ProjectDataTypes.h` (contador).
- **Aceite:** testes de §2.
- **Risco:** versão anterior regrava sem a linha (limitação documentada).

### C2 — Widgets comuns nos diálogos atuais (CO1 antecipado)
- **Arquivos:** novos `VerdictBar`, `StiffnessRuler`, `CheckTable`, `ConnectionMomentChart` (reaproveita `JointCharts`); alterados `NodeConnectionsDialog`, `NodeBehaviorDialog`, `MainWindowConnectionsView`.
- Quadro de dois vereditos; régua de rigidez; verificações ordenadas com governante no topo e colunas consistentes; estados com causa e próxima ação.
- **VE4:** o cabeçalho de esforços mostra **V, N e M**, inclusive em ligação rígida.
- **ES2:** "só resistência" aparece como tal na aba/gráfico (hoje o gráfico diz "Sentido positivo INDISPONÍVEL"), com Mj,Rd da NBR e sem curva M–θ.
- **Lista:** coluna de resistência mostra "reprovada" e um selo "+N não verificáveis" quando a reprovada também tem não verificáveis (hoje só o veredito do configurador diz isso).
- **CO1:** o glifo 3D reflete resistência **e** requisito, com símbolo além da cor; nunca "aprovado" se não atende ao requerido; nunca vermelho para não verificável.
- **Aceite:** capturas comparadas à auditoria; sem `1e9`; glifo e lista concordam em todos os estados (teste); sem mudança de fluxo. Ponto de parada seguro.
- **Testes:** estados em lista/veredito/glifo (tabela de verdade); cabeçalho com M; selo "+N".

### C3 — Gerenciador (painel flutuante não modal, compacto)
- **Arquivos:** novo `ConnectionManagerPanel` (conteúdo em widget independente do contêiner), `MainWindowRibbon.cpp`, `MainWindowConnections.cpp`.
- Lista (nó, par, tipologia, resistência, ao requerido, desatualizada), filtros salvos, agrupamento, seleção sincronizada com o modelo; "Verificar todas"; "Abrir ficha" abre os diálogos atuais; ação em lote **"Usar as dimensões do modelo"** (§6).
- **Aceite:** abre dentro da meta medida em 50/200/1.000; selecionar na linha seleciona no modelo e vice-versa; filtros batem com os dados; "Verificar todas" limpa "desatualizada" e respeita todos os estados.
- **Risco:** desempenho; painel acoplado é padrão novo (por isso flutuante).

### C4a — Ficha em modo **leitura**
- **Arquivos:** novo `ConnectionSheet`; abas Visão geral, Geometria (leitura), Resposta mecânica, Verificações, Classificação. Sem Histórico/Versões.
- **Aceite:** toda a informação hoje espalhada nas 3 janelas está na ficha; nenhum diálogo aposentado.

### C4b — Ficha em modo **edição**
- Aplicar/Reverter, desfazer (`StateGuard`), campos do modelo travados, validação relacional ao vivo.
- **Regra para mudança do modelo durante a edição:** a ficha guarda a impressão digital do modelo no início da edição. Se o modelo mudar (seção, material, geometria, esforços ou outra ligação do nó), a ficha **não** sobrescreve o modelo nem o rascunho: marca "o modelo mudou", **bloqueia Aplicar** e oferece "Recarregar do modelo (descarta o rascunho)" ou "Continuar sobre a versão antiga (somente leitura do resultado)". Nenhuma gravação silenciosa.
- **Só aposenta uma janela após a lista de equivalência 100 % marcada:**

| Função atual | Onde fica | Aposentável quando |
|---|---|---|
| Todas as famílias (legadas 0–7 e as ~58 do catálogo) | criação + Geometria | formulário de cada família abre, edita e verifica igual |
| **Escolha da barra de apoio** ("Barra de apoio…", com realce no modelo) | ação na Geometria | mesma barra vinculada e mesmas dimensões copiadas; apoio não I/H ⇒ não verificável |
| **Editar a partir do nó** (hoje só cria e pergunta "Substituir?") | botão "Editar" na ficha do nó | edita a ligação existente sem recriá-la; id mantido |
| Calculadora avulsa | comando da ficha/gerenciador | mesmo resultado |
| "Propor mais leve que atende" | ação da ficha | mesma proposta (teste numérico) |
| Copiar ligações | comando do gerenciador | grupos reprovada / não verificável / sem esforços idênticos |
| Memorial (copiar) | aba Verificações | texto idêntico |
| Excluir | ação com confirmação | desfazer devolve a ligação e o mesmo id |
| Substituir | ação com confirmação (diz o que se perde) | id herdado |
| Ir para a viga / selecionar no modelo | ação | modelo visível (janela não cobre) |
| Declarar sistema e contraventamento | ação no cabeçalho do par | mesma persistência |
| Gráfico M–θ e classificação da "Análise de Ligação" | aba Resposta mecânica | unificação decidida (questão 6 do documento de propostas) |

### C5 — Marcas no modelo e criação em lote
- **Arquivos:** `MainWindowConnectionsView.cpp`, `MainWindowConnections.cpp`.
- **Aceite:** lote cria N ligações com a mesma tipologia respeitando I/H, domínio e validação relacional; recusas listadas com a causa.

### C6 — Adiado
Histórico, versões, comparação entre versões, coluna "Alterada" (só existiria com persistência), resultados persistidos.

## 6. Divergência com o modelo — **decisão 5: política 2** (a implementar na fase 1, antes da fase 2)

Dimensão gravada que difere da seção da barra no modelo (viga e apoio) é **NÃO VERIFICÁVEL, com a causa**, até o usuário acionar **"Usar as dimensões do modelo"**. Não existe "aceitar as gravadas" e **o formato não muda** (nada é persistido; a divergência é recalculada a cada avaliação).

| Onde | Comportamento |
|---|---|
| Avaliação | `evaluate`/`evaluateExactGated` recebem o `MemberLookup` e devolvem não verificável com a causa (dimensão, valor gravado × modelo) |
| Lista e veredito | "NÃO VERIFICÁVEL — dimensões gravadas diferem do modelo" |
| Cópia | grupo "não verificável" com a causa |
| Integridade | terceiro estado, com a causa |
| 3D | cor neutra de não verificável, nunca verde nem vermelho |
| Ação | "Usar as dimensões do modelo", **por ligação e em lote** |
| Depois de aplicar | domínio dos campos e validação relacional continuam valendo (pode virar não verificável por outro motivo; ex.: viga de 60×30) |

Campos iguais ao modelo já ficam travados. Dimensão ausente na seção do modelo não é comparada (nada é presumido).

## 7. Validação relacional e zeros (decisões 2 e 3, fase 1)

- **Furo que não cabe na peça** (seção líquida ≤ 0, gabarito maior que a largura útil, distância à borda ≤ 0) ⇒ **NÃO VERIFICÁVEL**, com a causa. **Furo que cabe mas viola mínimo normativo** ⇒ **reprovação**. Só limites da norma já adotada; se faltar algum, perguntar.
- Zeros: pressão de contato/rasgamento com distância livre ≤ 0, bloco de cisalhamento com comprimento líquido ≤ 0 e fator de pega zerado (pega − 5·db ≥ 150 mm) ⇒ não verificável. Atrito com tração ≥ 1,13·FTb e tubular com Qf = 0 por banzo sobrecarregado ⇒ continuam reprovação.

## 8. Testes e casos de referência

- `ctest` completo a cada fase. O golden numérico exige `STRUCTURA_TEST_DLL_KEY` (injetada pelo `ctest`); rodar o executável direto degrada o dimensionamento de barras.
- **Caso de referência com perfis W** (o modelo da auditoria só tem U): derivado do `inc6_t147_projeto.dat` trocando as seções por W e **gerando as dimensões das ligações a partir do modelo** (não copiando os valores gravados).
- Cada estado/defeito novo: teste que falha **por execução** antes (não só por compilação).

## 9. Arquivos afetados (consolidado)

| Área | Arquivos |
|---|---|
| Dados | `ProjectDataTypes.h`, `DatModelIoService.cpp` (`NEXT_ID`) |
| Serviços | novos `ConnectionStateService`, `ConnectionStatus.h`; já alterados `ConnectionService`, `ConnectionCopyReport`, `IntegrityService` |
| Widgets novos | `VerdictBar`, `StiffnessRuler`, `CheckTable`, `ConnectionMomentChart` |
| UI nova | `ConnectionManagerPanel`, `ConnectionSheet` |
| UI alterada | `MainWindowConnections.cpp`, `MainWindowJoints.cpp`, `MainWindowRibbon.cpp`, `MainWindowConnectionsView.cpp`, `ConnectionCopyPanel.cpp`, `NodeBehaviorDialog.cpp` |
| A aposentar (após C4b) | `NodeBehaviorDialog`, `NodeConnectionsDialog` |

## 10. Riscos

1. "Desatualizada" que se mostra válida (§3): cobertura da impressão digital, sobretudo Kv/Kp e comprimentos.
2. Custo de "Verificar todas" em 1.000 ligações.
3. Painéis acoplados são padrão novo; por isso C3 flutuante.
4. 1366×768 não foi desenhado nos protótipos; validar antes de C4.
5. Valores presumidos: `makeDefault`, `connectionBeamInfo`, `makeTubular` e dezenas de `value(c, chave, padrão)` ainda presumem dimensões e aços quando a chave/seção não informa (inventário na entrega da fase 1). Tratar por classe: cálculo (bloquear) × desenho/3D (declarar).
6. Versão anterior regrava o arquivo sem `NEXT_ID` (§2).
7. Mudança do modelo durante a edição (C4b): sem a regra de bloqueio, a ficha pode gravar sobre dado obsoleto.

## Status ao fim da Fase 2

| Fase | Status | Observação |
|---|---|---|
| Fase 1 (pré-requisitos §0, validação relacional, divergência com o modelo) | **Concluída** | Rodadas anteriores; F7/F8, regra de divergência (decisão 5), nomes por causa. |
| C0 — vocabulário e serviço de estado | **Concluída** | `ConnectionStateService`: resistência, resposta mecânica, requerido, atualização por impressão digital (27 entradas testadas); `TestConnectionState`. |
| C1 — ids estáveis e compatibilidade (§2) | **Não feita** | `NEXT_ID` em `[CONNECTIONS]` não foi implementado: ids novos usam `maior + 1` (pode reutilizar o id de uma ligação excluída antes de salvar; "desfazer exclusão" devolve o mesmo id). **Pendência.** |
| C2 — widgets comuns e estados nas janelas | **Concluída** | Vocabulário símbolo + palavra + cor único (7 estados), colunas Resistência/Requerido, causas legíveis, VE3/VE4/ES2, formulário legível. |
| C3 — gerenciador | **Concluída** | Painel flutuante, filtros, ir para, lote; verificar todas 1.000 em 0,24 s. |
| C4a/C4b — ficha (leitura e edição) | **Concluída** | `ConnectionSheet` (5 abas + gráfico M–θ compartilhado), Aplicar/Reverter/Desfazer, regra de mudança do modelo (aviso do programa), editar a partir do nó. Paridade 58/58 com o diálogo antigo. |
| C5 — marcas e ações em lote | **Concluída (com ressalva)** | Marcas com símbolo, dica, clique e duplo clique; filtros no 3D; lote com progresso, cancelamento, relatório e desfazer. **Ressalva:** projeção das marcas no VTK não foi verificada visualmente; marcas 3D por "zoom normal" só testadas pelo contrato (22 px / 14 px). |
| Aposentadoria do diálogo antigo | **Concluída (Fase 5.2)** | Referências removidas do código, testes e `CMakeLists.txt` (0 ocorrências ativas). |
| C6 — histórico e versões | **Concluída e conferida em tela** | Fase 4 concluída e conferida em tela em 01/12/2026 (`F4-1..F4-6`, `A1`, `A2`, `B1–B5` confirmados; `[CONNECTION_HISTORY]` preservado em round-trip). |
