# Auditoria de UI/UX — Módulo de ligações do Structura

Data da execução: 28/11/2026 · Escopo: fluxo de ligações em estruturas metálicas · Nenhum arquivo de produção foi alterado e nenhum commit foi feito.

Documentos relacionados: [PROPOSTAS_REDESIGN_UI_UX.md](PROPOSTAS_REDESIGN_UI_UX.md) · [protótipos](proposals/index.html) · [capturas](current_ui/)

---

## 1. Resumo executivo

O motor técnico do módulo é transparente: declara o que não sabe, não espelha curvas entre sentidos, explica a regra de combinação e separa quatro capacidades por tipologia. A interface, porém, entrega essa transparência como **texto corrido, tabelas largas e janelas empilhadas**. O projetista precisa montar mentalmente a resposta à pergunta central: *esta ligação serve para este nó, e por quê?*

### 1.1 Defeitos funcionais encontrados (tratar antes, independentemente do redesign)

Não são problemas de desenho de interface. Podem produzir **resultado errado ou enganoso** e foram encontrados durante a execução real e conferidos no código. **Não foram corrigidos.**

| ID | Defeito | Efeito observado |
|---|---|---|
| **F1** | Os mínimos dos campos do configurador substituem dimensões reais da viga, sem aviso | Viga 14 (modelo: 60×30×3×3 mm) configurada e calculada como **100×50×4×3 mm** |
| **F2** | "Substituir" uma ligação pela janela do nó mantém cabeçalho e formulário da tipologia anterior e grava valores antigos na nova | Mesma tipologia dá resultados diferentes conforme o caminho (ex.: chapa 22,4 × 9,5 mm; razão "T alma tracionada" 1e9 × 0,583) |
| **F3** | Geometria inválida aparece como reprovação de cálculo | Razão **1000000000.000**, resistências **negativas** e o rótulo "NÃO atende" |
| **F4** | "Chapa de cisalhamento" escolhida na janela do nó abre o configurador **vazio**, sem mensagem | A primeira linha do catálogo não funciona por esse caminho |
| **F5** | Na aba Resposta mecânica, o **resultado da comparação** é rotulado como "requerido:" | Lê-se "requerido: NÃO ATENDE" quando o requerido é "Rígido" |
| **F6** | Perfil **U** é aceito como se fosse **I/H** (o teste só exige que existam `tf` e `tw`) | Todas as seções do modelo auditado são U laminado; o configurador desenhou perfil I e calculou, sem aviso nas telas percorridas |

Detalhes e evidências na [seção 6](#6-defeitos-funcionais).

> **Consequência para evidências anteriores:** o arquivo `visual/inc6_t147_projeto.dat` (evidência do Incremento 6) também contém `beamD=100 bfl=50 tfl=4 tw=3` para a barra 14, cuja seção no próprio arquivo é `d=60 bf=30 tf=3 tw=3`. Os resultados numéricos desta auditoria para a tipologia flangeada (Sj,ini ≈ 439 kN·m/rad) valem para essa viga **substituída** e tratada como perfil I (F6), e não para a viga do modelo. Eles servem para avaliar a interface, **não** para decisão de engenharia.

### 1.2 Os cinco problemas mais importantes de interface

| # | Problema | Por que importa |
|---|---|---|
| **P1** | **O fluxo está fragmentado em janelas modais que se destroem e recriam.** Nó → configurador → parâmetros → de volta ao nó, sempre na primeira aba. O modelo fica coberto. | Perde-se contexto a cada iteração; ajustar uma geometria é caro. |
| **P2** | **Não existe "editar" a ligação a partir do nó.** O único botão cria uma nova e pergunta "Substituir?". Para editar é preciso fechar e usar o comando "Ligações" da ribbon. | O ciclo mais frequente (ajustar e recalcular) não tem caminho natural. |
| **P3** | **O veredito e sua causa se perdem.** "Atende" (resistência, no configurador) e "NÃO ATENDE" (rigidez requerida, no nó) aparecem em telas diferentes, sem quadro único; Mj,Rd, Sj,ini e classificação ficam entre parágrafos, três áreas com rolagem e tabelas de componentes. | Risco real de aprovar uma ligação olhando só a resistência. |
| **P4** | **Catálogo e configurador organizados pela implementação.** 58 linhas sem busca, filtro, figura ou aplicabilidade; "EnComponentMethod", "Topologia (JME)", "Fingerprint"; formulário único e longo, cortado no tamanho padrão. | Escolher e configurar exige conhecer o programa, não a engenharia. |
| **P5** | **Estados não se distinguem nem explicam o próximo passo.** Dado inválido, não verificável, indisponível, indeterminado e reprovado usam textos parecidos; a causa fica em tooltip ou em memorial; não há "o que fazer agora". | O usuário não sabe se corrige dados, troca de tipologia ou revisa a ligação. |

---

## 2. Método, ambiente e limitações

### 2.1 Como foi executado

- Aplicação real: `build-dev\Release\Structura.exe` (build de desenvolvimento, que dispensa login), já compilado; **não recompilei**. A data do executável é posterior à dos arquivos de interface consultados.
- Interação por controle do computador (mouse e teclado), tela 1920×1080, tema claro.
- Modelo: cópia de demonstração `ux_audit/demo_data/restaurante_demo_sem_ligacoes.dat`, derivada de `visual/inc6_t147_projeto.dat` sem a linha de `[CONNECTIONS]`. Os originais não foram alterados. As mudanças feitas durante os testes **não foram salvas**.
- Método de captura: duas capturas parciais da própria ferramenta de controle (metades esquerda e direita) unidas lado a lado e recortadas em 1920×1032 (sem a barra de tarefas), para não incluir janelas de outros programas. Diálogos foram capturados por recorte da própria janela. As capturas 19–22 saíram reduzidas (≈0,8) pela ferramenta e não há original maior; a captura 09 é um recorte do diálogo de parâmetros. Nenhum elemento foi desenhado sobre as imagens.
- Avaliação **heurística por especialista**, sem teste com usuários. Contagens de cliques são aproximadas, do percurso executado.

### 2.2 Cobertura dos cenários

| Cenário | Situação | Observação |
|---|---|---|
| A — descoberta e seleção do nó | Executado | |
| B — comportamento requerido | Executado | Estados vistos: Rígido, Indeterminado, dados insuficientes. "Rotulada"/"Semirrígida" **como requerido** não apareceram com este modelo. |
| C — catálogo e configurador | Executado | Modificar, aplicar, cancelar, excluir, substituir. |
| D — resposta mecânica | Executado | Tipologia "Viga–pilar flangeada fora do nó", nos dois sentidos. |
| E — classificação e comparação | Parcial | Observados **Não atende** e **Indeterminado**. O estado global **Atende** não foi alcançado. |
| F — capacidades diferentes | Parcial | Modelo completo e sem modelo observados. **"Somente resistência" não foi alcançado** (ver abaixo). |
| G — continuidade | Parcial | Retorno ao modelo, outro nó, persistência **na sessão**. Salvar e reabrir o arquivo não foi testado. |

### 2.3 Limitações registradas (nada foi simulado)

1. **Ligação com somente resistência (captura obrigatória 18).** Só há uma tipologia assim no catálogo ("Viga–pilar rígida com perfis T"). Com os perfis do modelo, a barra 14 resultou em geometria inválida e a barra 1228 em reprovação por pressão de contato, sem Mj,Rd. A evidência do Incremento 6 obteve o estado com `rows = 1`, valor **abaixo do mínimo 2** do campo "Parafusos por linha" (`ConnectionCatalogMoment.cpp:149`). A captura 42 mostra apenas a linha do catálogo. Para ilustrar o estado, referencio a imagem **pré-existente do repositório, não capturada nesta auditoria**: [inc6_t143_visita3_aba3.png](../visual/inc6_t143_visita3_aba3.png).
2. Não exercitados: "Propor mais leve que atende", "Calculadora avulsa", execução de "Copiar ligações" (só o painel), aplicação de idealização na análise global, tema escuro, outras resoluções, salvar/reabrir.
3. Cálculos foram instantâneos neste modelo; não observei estado de "calculando". Isso não demonstra que não exista em casos demorados.
4. Observado e **não investigado**: a impressão digital da configuração mudou (`b669dbf70f02` → `17b45e417bd9`) sem mudança de parâmetro visível e com os mesmos resultados.

---

## 3. Investigação do repositório (mapa do módulo)

| Papel | Arquivo |
|---|---|
| Habilitação de comandos, laço da janela do nó, análise M–θ | `src/ui/MainWindowJoints.cpp` |
| Janela "Comportamento requerido do nó" (3 abas) | `src/ui/NodeBehaviorDialog.cpp/.h` |
| Janela "Ligações do modelo" (configurador) | `src/ui/NodeConnectionsDialog.cpp/.h`, `MainWindowConnections.cpp` |
| Janela "Análise de Ligação" (gráfico momento–rotação) | `src/ui/JointAnalysisDialog.cpp`, `JointCharts.cpp` |
| Glifo 3D das ligações | `src/ui/MainWindowConnectionsView.cpp` |
| Painel de cópia (não modal) | `src/ui/ConnectionCopyPanel.cpp` |
| Ribbon (grupo "Ligações e mistas") | `src/ui/MainWindowRibbon.cpp:632` |
| Requisito, resposta mecânica, capacidades | `src/app/services/NodeBehaviorService`, `ConnectionRequirementService`, `ConnectionMechanicalResponseService`, `TypologyCapabilityService` |
| Catálogo e campos | `src/app/services/ConnectionService.cpp`, `ConnectionCatalog*.cpp` |
| Dado persistido | `NodeConnection` em `src/app/ProjectDataTypes.h` |

Dois fatos de arquitetura condicionam qualquer redesign:

- `NodeConnection` guarda geometria e o último **aproveitamento de resistência** (`eta`, `governing`, `verified`). O atendimento ao requerido **não é guardado**: só é calculado ao abrir a janela do nó. Por isso não há visão do estado de todas as ligações do modelo.
- O programa já tem precedentes não modais: o painel flutuante de propriedades sobre a viewport, o painel de dimensionamento (dock flutuante) e o painel "Copiar ligações", que mantém o modelo clicável.

---

## 4. Fluxo atual

```
Ribbon > Cálculo
 ├─ [Ligações] ───────────────► Ligações do modelo (modal) ── Aplicar/Cancelar ─► modelo
 ├─ [Copiar ligações] ────────► painel não modal (clicar origem e destinos)
 ├─ [Comportamento do nó]  (exige exatamente 1 nó)
 │      ▼
 │   Comportamento requerido do nó (modal, ~1180×1030)
 │    ├ aba 1 Comportamento requerido ─ [Declarar sistema…] ─► Parâmetros (modal) ─► recria a janela
 │    ├ aba 2 Definir ligação ─ [Configurar a selecionada] ─► fecha ─► Ligações do modelo ─► recria a janela
 │    └ aba 3 Resposta mecânica (curvas, tabelas, classificação)
 └─ [Gráfico momento-rotação] (exige exatamente 2 barras)
        ▼
     Análise de Ligação (não modal, 7+ abas)
```

A cada retorno, a janela do nó é construída de novo (`MainWindowJoints.cpp`, laço `for (;;)`): volta à aba 1, e seleção de par, rolagem e linha do catálogo são perdidas.

### 4.1 Percurso até a classificação (nó 10, viga 14, modelo completo)

| Passo | Ação | Cliques aprox. | Janela |
|---|---|---|---|
| 1 | Aba Cálculo, clicar no nó, "Comportamento do nó" | 3 | principal → nó |
| 2 | (opcional) Declarar sistema e contraventamento | ~6 | nó → parâmetros → nó |
| 3 | Aba "Definir ligação", escolher par, rolar até a linha, "Configurar" | 3–5 + rolagem | nó → configurador |
| 4 | Alargar a janela, rolar parâmetros, editar, "Aplicar e fechar" | ~5 + rolagem | configurador → nó |
| 5 | Voltar à aba "Resposta mecânica", rolar até a classificação | 1 + rolagem | nó |
| **Total** | sem declaração | **~12 + várias rolagens** | 2 modais alternadas |
| Cada ajuste | fechar nó → "Ligações" → editar → aplicar → reabrir nó → aba 3 | ~6 + rolagem | 2 modais |

---

## 5. Inventário das telas

| # | Tela | Tipo | Acesso | Capturas |
|---|---|---|---|---|
| T1 | Janela principal / ribbon Cálculo | principal | — | 01–04 |
| T2 | Nó · Comportamento requerido | modal, aba | ribbon | 05–07, 10, 29, 45, 54 |
| T3 | Parâmetros de dimensionamento | modal | botão no nó / ribbon | 08, 09 |
| T4 | Nó · Definir ligação (catálogo) | modal, aba | T2 | 11–15, 28, 42 |
| T5 | Ligações do modelo (configurador) | modal | T4 / ribbon | 16–24, 33, 44, 48–52 |
| T6 | Confirmação "Substituir?" | modal | T5 | 43 |
| T7 | Nó · Resposta mecânica | modal, aba | T2 | 25–27, 30, 31, 46, 47, 53 |
| T8 | Análise de Ligação | não modal | 2 barras | 34–40 |
| T9 | Modelo após operação / glifo | principal | — | 32, 41 |
| T10 | Copiar ligações | painel não modal | ribbon | 55 |

---

## 6. Defeitos funcionais

### F1 — Dimensões reais substituídas pelos mínimos dos campos

![Campos da viga no mínimo](current_ui/20_configurador_parametros_viga.png)

- Modelo: seção 1 `d=60 bf=30 tf=3 tw=3`. Configurador: `100,0 / 50,0 / 4,0 / 3,00 mm`.
- Mínimos em `ConnectionService.cpp:764-767` (100, 50, 4, 3); na família de momento, `ConnectionCatalogMoment.cpp:162-165` (80, 40, 3, 3) e largura do T ≥ 60 (`:128`).
- `NodeConnectionsDialog.cpp:315-318` aplica `setRange` e `setValue` (a caixa limita o valor); `readForm()` (`:354-365`) grava o valor limitado na ligação.
- Duas manifestações: **(a)** o valor substituído é gravado e calculado (capturas 20, 24; `.dat` do Incremento 6); **(b)** ao reabrir, a tela mostra o valor limitado enquanto o cálculo ainda usa o original, até o primeiro campo ser tocado (captura 48: "Largura do T 60" na tela, "16.0 x 30 mm" na lista de peças).

### F2 — Substituição grava valores da tipologia anterior

| Substituindo (captura 44) | Criando do zero (captura 50) |
|---|---|
| Título "Viga–pilar flangeada fora do nó" | Título "…rígida com perfis T" |
| Campos "Posição da junta / Solda" | Campos "Perfis T" |
| Tala **22,4** mm; T largura **30** | Tala **9,5** mm; T largura **60** |
| Esforço 24,67 kN; "T alma tracionada" −66,67 kN, razão **1e9** | Esforço 25,91 kN; 44,44 kN, razão **0,583** |

Causa provável pelo código (`NodeConnectionsDialog.cpp:617-631`): quando a nova ligação ocupa a mesma linha já selecionada (ex.: substituir a única ligação), `selectRow` não dispara sinal, o formulário não é reconstruído e `proposeCurrent()` chama `readForm()` sobre os campos antigos.

### F3 — Geometria inválida apresentada como reprovação

![Razão 1e9 e resistência negativa](current_ui/50_configurador_perfis_T_criado_do_zero.png)

Mesmo criada do zero, a ligação mostra resistência **−7,11 kN**, razão **1000000000.000** e "NÃO atende". O valor 1e9 parece ser um marcador interno de "sem dado" (é gravado como `1e+09` no arquivo de projeto do Incremento 6) — hipótese a confirmar. O correto é um estado de **geometria inválida**, com a causa e o campo a corrigir, sem número.

### F4 — "Chapa de cisalhamento" abre o configurador vazio

![Configurador vazio](current_ui/51_chapa_de_cisalhamento_abre_configurador_vazio.png)

`NodeConnection::kShearTab = 0` (`ProjectDataTypes.h:705`) e a criação só ocorre se `m_pendingConnection.type > 0` (`MainWindowConnections.cpp:273`).

### F5 — Resultado rotulado como "requerido"

Combo da aba Resposta mecânica: "… — **requerido:** NÃO ATENDE (+: …; −: …)" (capturas 25, 53). O texto inserido após "requerido:" é o resultado da comparação (`NodeBehaviorDialog.cpp:447`). Confunde justamente os dois conceitos que o produto precisa separar.

### F6 — Perfil U tratado como I/H

- Modelo: as cinco seções de `[SECTION_GEOMETRY]` do projeto auditado são `U_Laminado`, inclusive a seção 1 (viga 14 e apoio 18).
- `MainWindowConnections.cpp` (`connectionBeamInfo`) copia `d`, `bf`, `tf` e `tw` para a ligação. Em `attachConnectionToSupport`, o apoio recebe `supType` de I/H sempre que a geometria contém `tf` e `tw`, o que um perfil U também satisfaz; o comentário no código diz que essas verificações "só existem para perfis I/H". `MainWindowJoints.cpp:210` usa o mesmo critério no modelo preliminar.
- Em `ConnectionService.cpp:393-395`, com `supType` preenchido, a barra de apoio é registrada como "seção efetiva do modelo".
- Observado: o desenho do configurador mostra viga em I (captura 24) e a resposta mecânica foi calculada, incluindo componentes da alma do pilar. Não vi aviso sobre a família do perfil nas telas percorridas.
- **A confirmar por engenharia:** se existe alguma aproximação intencional para perfis U. Não encontrei declaração disso nos arquivos consultados; não revisei todo o motor de cálculo nem o memorial completo com esse foco.
- Esperado: recusar a tipologia, com a causa, ou declarar de forma visível a aproximação adotada.

---

## 7. Análise de usabilidade por cenário

### A — Descoberta e seleção do nó

- Os comandos ficam só na aba **Cálculo**, com ícones de corrente quase idênticos (captura 02). "Comportamento do nó" nasce desabilitado; a condição (1 nó) não é evidente na própria tela.
- Em Geometria existe "**Vínculos e ligações**", outro conceito com nome concorrente.
- O menu de contexto do nó **não tem nenhuma ação de ligação** (captura 04) e usa rótulos sem acento ("Forca nodal").
- A dica do nó informa coordenadas, apoio e deslocamentos, mas **nada** sobre ligações definidas (captura 03).
- Cliques: 3. Retorno ao modelo: só fechando a janela, que cobre a maior parte da área (captura 05).

### B — Comportamento requerido

Bom: declara que o resultado vem da **continuidade implícita do modelo**, mostra metas numéricas de rigidez e lista lacunas e decisões pendentes.

Problemas:
- Cabeçalho denso; o estado ("determinado, com ressalvas") não diz quais ressalvas.
- A coluna "Base" é truncada; há rolagem horizontal que esconde "Par", a chave da linha (captura 06).
- Notação científica e ponto decimal (`1.8571e-07`, `2.0594e+08`) em contexto brasileiro, com vírgula no configurador.
- **Decisão de projeto × recomendação** só se distingue lendo o memorial ("DECISÃO DE PROJETO pendente", captura 07). Não há controle para o projetista declarar a idealização ali.
- "Declarar sistema…" abre o diálogo genérico de parâmetros, com os dois campos no meio de uma lista longa e o botão "Cancel" em inglês (captura 08). Ao voltar, nada destaca o que mudou (captura 10).
- Os pares viga–viga aparecem como "Indeterminado / critério não aplicável": são dois estados diferentes na mesma linha.
- Nó sem par de barras: três tabelas vazias e a causa só na última linha do memorial (captura 54).

### C — Catálogo e configurador

Catálogo (capturas 11–15, 42):
- 58 linhas, sem busca, filtro, figura, favorito ou recente; grupos repetidos e separados ("Emendas" em 40–44 e 57–58).
- Não filtra por aplicabilidade ao par (aparecem tubulares, bases e treliças para um par viga–pilar).
- As seis tipologias com modelo completo estão espalhadas nas linhas 5, 37–39, 44 e 45 (inclui uma emenda); a "só resistência" na 36. "Configurável" e "Dimensionamento normativo" são "Sim" em todas as linhas observadas.
- "Observação" truncada, sem acentos; nome interno "EnComponentMethod".
- A lista de pares oferece combinações viga–viga cujo critério não se aplica.

Configurador (capturas 16–24):
- No tamanho padrão, o painel de parâmetros aparece **cortado** (só os dois primeiros caracteres dos valores); é preciso arrastar a janela.
- A geometria padrão da tipologia nasce **inválida** neste nó ("gauge = 60 deve ser menor que plateWidth = 60"). A causa aparece **apenas em tooltip**, com nomes internos de variáveis (captura 17).
- Uma única lista rolável mistura parafusos, chapa, viga (que deveria vir do modelo), soldas, pilar e fadiga; bloco de fadiga repetido (captura 22).
- Verificações sem acento; linha "Ligação com barra inclinada" duplicada; pseudo-verificações com 0,00 / 1,00.
- **Colunas com sentido invertido nas verificações geométricas:** em força, razão = coluna 1 ÷ coluna 2; em espaçamentos, distâncias e espessura, razão = coluna 2 ÷ coluna 1. Em "Espaçamento máximo" a coluna "Solicitação / valor" mostra 300 mm (o limite) e "Resistência / limite" mostra o valor adotado (captura 24).
- O cabeçalho de esforços mostra V e N, **sem M**, mesmo em ligação rígida (capturas 16, 24, 44).
- Bom: desenho 3D rotacionável e reverificação a cada alteração. Falta cotar o desenho e ligar campo ↔ peça ↔ verificação.
- "Cancelar" descarta tudo sem confirmar. "Excluir" não pede confirmação (reversível só por "Cancelar", que descarta as demais mudanças; o código registra estado para desfazer, não testado). "Substituir?" usa Yes/No e não diz o que se perde.
- "Ir para a viga" aproxima o modelo **atrás** da janela modal, que continua cobrindo-o (captura 33).
- Duas ações em azul de destaque ("Nova ligação", "Propor mais leve que atende"); a ação que **grava** ("Aplicar e fechar") é discreta.

### D — Resposta mecânica

![Resposta mecânica](current_ui/25_resposta_mecanica_resultado_global_e_curvas.png)

Bom: resultado global primeiro; sentidos calculados separadamente; simetria ou assimetria declarada; Sj,ini e Mj,Rd por sentido; hipóteses e limitações listadas.

Problemas:
- Um parágrafo explicativo permanente ocupa o topo.
- O gráfico da janela do nó não tem títulos de eixo, grade nem leitura de ponto; não destaca o sentido selecionado; não mostra os limites de classificação (rotulada/rígida).
- Três níveis de rolagem (aba, tabelas, memorial). A tabela M/θ mostra ≈3 linhas.
- Mj,Rd aparece na tabela, na curva e em uma frase com separadores "|"; nenhum com destaque.
- Componentes: todas as linhas com **F,Rd "sem resistência própria"** e "Modo de ruptura" vazio (capturas 27, 31). O componente que limita Mj,Rd ("alma do pilar comprimida") **não aparece** como linha com sua resistência.
- Não há relação visual entre componente, fileira e geometria.
- Comparar os dois sentidos exige alternar a linha selecionada; classificação e componentes mostram um de cada vez.

### E — Classificação e comparação

- Resultado por sentido e global existem e a regra conservadora está escrita.
- A justificativa é boa ("η = 15,52 < 25 EIv/Lv: semirrígida"), mas é uma frase longa; o leitor não vê a posição de Sj,ini entre os limites 14,158 e 707,91 kN·m/rad.
- "Kv/Kp = n/d" é uma lacuna que afeta a admissibilidade, exibida como detalhe.
- "Não atende" sugere duas saídas (ajustar a ligação **ou** revisar a idealização), citadas só nas ressalvas, sem ação.
- A janela **Análise de Ligação** (barras 14+48) mostra outra leitura: configuração viga–viga, "NÃO CLASSIFICADA", aplicando a curva da ligação viga–pilar cadastrada na barra 14; só sentido positivo; dois Mj,Rd (1,163 componentes × 4,364 "NBR nível C"); unidades diferentes (cm⁴/MPa × m⁴/kN/m²); aba "Dados da ligação" com sobreposição; idealização inicial "Rotulada" no combo, embora o modelo seja contínuo (capturas 34–39).
- Bom, e reaproveitável: o gráfico M–θ dessa janela (eixos, unidades, exportação) e o gráfico log de classificação com as três faixas (captura 35).

### F — Capacidades diferentes

| Situação | Como a interface diz | Avaliação |
|---|---|---|
| Modelo completo | "Disponível (EnComponentMethod)" + "Curva M–θ: Sim" | Compreensível só para quem conhece o nome |
| Só resistência | "Só resistência (NBR, nível C)"; tabela "Parcial: SÓ resistência", mas o **gráfico diz "Sentido positivo INDISPONÍVEL"** | Contraditório (imagem pré-existente; confirmado no código do gráfico) |
| Sem modelo mecânico | "INDISPONÍVEL" + causa repetida 4 vezes; tabelas vazias (captura 53) | Honesto, mas não diz o que ainda pode ser verificado nem para onde ir |
| Geometria inválida | "NÃO VERIFICÁVEL" ou "NÃO atende 1e9" | Dois comportamentos para a mesma classe de problema |

A aba não informa que a ligação sem modelo mecânico **tem** verificações de resistência (no configurador, a cantoneira dupla reprova por "flexão transversal da alma", captura 52). Nada na aba Resposta mecânica mostra essa reprovação.

### G — Continuidade

- Ao voltar, a barra de status informa quantas ligações foram gravadas; é fácil não ver.
- O glifo 3D só é legível com zoom (capturas 32, 41). Sua cor deriva do **aproveitamento de resistência** (`MainWindowConnectionsView.cpp:211`), não do atendimento ao requerido: uma ligação "NÃO ATENDE" ao nó pode parecer aprovada no modelo.
- Outro nó: a janela abre do zero; não há "usar a última configuração" nem lista de pendências. "Copiar ligações" cobre a repetição, mas é um comando separado.
- Não há visão de todas as ligações com os dois vereditos.

---

## 8. Problemas encontrados — visão geral

Severidade: **P0** pode levar a erro de engenharia · **P1** quebra ou distorce o fluxo · **P2** atrito relevante · **P3** acabamento. Esforço de correção estimado: B (baixo), M (médio), A (alto).

| ID | Categoria | Problema | Evidência | Sev. | Esf. |
|---|---|---|---|---|---|
| F1 | Funcional | Dimensões substituídas pelos mínimos | 20, 48 | P0 | B–M |
| F2 | Funcional | Substituição grava valores antigos | 43, 44, 48, 50 | P0 | B |
| F3 | Funcional/Estado | Inválido como reprovação (1e9, negativo) | 44, 50 | P0 | M |
| F4 | Funcional | Chapa de cisalhamento abre vazio | 51 | P1 | B |
| F5 | Funcional/Rótulo | "requerido:" mostra o resultado | 25, 53 | P0 | B |
| F6 | Funcional | Perfil U tratado como I/H | 24; código; `.dat` | P0 | M |
| HV1 | Hierarquia | Dois vereditos separados, sem quadro único | 24 × 29 | P0 | M |
| CO1 | Consistência | Glifo colore resistência, não atendimento | 41 | P0 | M |
| WF1 | Fluxo | Modais encadeadas e recriadas | 05, 16, 29 | P1 | A |
| WF2 | Fluxo | Sem "editar" a partir do nó | 28 | P1 | B–M |
| IA1 | Arquitetura | Catálogo plano, sem aplicabilidade | 11–14 | P1 | M |
| IA2 | Arquitetura | Formulário único e longo | 19–22 | P1 | M |
| VE1 | Resultados | Componentes sem resistência nem ruptura | 27, 31 | P1 | M–A |
| VE2 | Resultados | Gráfico sem eixos, limites ou seleção | 25 | P1 | M |
| ES1 | Estados | Causa escondida em tooltip/memorial | 17, 54 | P1 | B |
| ES2 | Estados | "Só resistência" exibido como indisponível no gráfico | inc6 (pré-existente) | P1 | B |
| IA3 | Arquitetura | Duas janelas com respostas diferentes para o mesmo nó | 34–39 | P1 | A |
| WF3 | Navegação | Sem visão das ligações do modelo | 32 | P1 | A |
| VE3 | Resultados | Colunas invertidas nas verificações geométricas | 24, 52 | P1 | B |
| VE4 | Resultados | Cabeçalho de esforços sem M | 16, 24 | P2 | B |
| WF4 | Navegação | Comandos escondidos; sem menu de contexto | 02, 04 | P2 | B |
| WF5 | Navegação | "Ir para a viga" com janela cobrindo | 33 | P2 | B |
| WF6 | Segurança | Excluir/Cancelar/Substituir sem proteção clara | 43, 49 | P2 | B |
| HV2 | Hierarquia | Ação de gravar discreta; duas primárias concorrentes | 24 | P2 | B |
| HV3 | Hierarquia | Parágrafos permanentes antes do conteúdo | 11, 25 | P2 | B |
| IA4 | Linguagem | Jargão interno (JME, Fingerprint, EnComponentMethod, `gauge`) | 17, 28 | P2 | B |
| CO2 | Consistência | Unidades, decimais, acentos, Yes/No/Cancel | 05, 08, 39, 43 | P2 | B–M |
| CO3 | Consistência | Verdes e vermelhos diferentes por janela (#1e8449/#c0392b × #2e7d32/#c62828) | 24, 29 | P3 | B |
| HV4 | Layout | Colunas truncadas e painel cortado no tamanho padrão | 06, 12, 16, 37 | P2 | B |

---

## 9. Arquitetura da informação

1. **Organizada pela implementação, não pela tarefa.** Três janelas correspondem a três subsistemas (requisito/JME, módulo paramétrico, análise M–θ). A tarefa "ligar a viga 14 ao pilar" atravessa as três.
2. **O objeto "ligação" não tem lugar próprio.** É uma linha em uma tabela em duas janelas, com nomes de coluna diferentes e nenhum estado consolidado.
3. **Dois eixos de resultado não são declarados como eixos.** Resistência (NBR, por verificação) e atendimento ao requerido (rigidez, por sentido) deveriam aparecer sempre lado a lado, cada um com seu estado.
4. **Repetições:** causa de indisponibilidade em quatro lugares; hipóteses em memorial e em frases; Mj,Rd em três formatos; dados do nó na tabela e no memorial.
5. **Consolidáveis:** aba Resposta mecânica e "Análise de Ligação"; lista de ligações do nó e lista do configurador.
6. **Declarações de projeto distantes do uso:** sistema e contraventamento ficam em Parâmetros gerais.

### 9.1 Como a interface atual comunica as distinções exigidas

| Conceito | Onde está hoje | Confunde-se com | Situação |
|---|---|---|---|
| Comportamento requerido | aba 1; frase no quadro de classificação | idealização do modelo (padrão implícito) e resultado (F5) | Parcial |
| Tipologia | aba 2 e configurador | grupo "Viga–pilar (rígida)" soa como classificação | Parcial |
| Resposta mecânica | aba 3 e Análise de Ligação | duas janelas divergem | Fraco |
| Resistência (verificações) | só no configurador | "Atende" lê-se como aprovação total | Fraco |
| Classificação real | quadro textual por sentido | resultado da comparação | Parcial |
| Comparação | banner, quadro, tabela, coluna | classificação; glifo mostra outra coisa | Parcial |

## 10. Hierarquia visual

- **Banner vermelho** de não atendimento é eficaz e deve ser preservado; o de indeterminado é cinza e passa despercebido.
- Texto corrido com negritos substitui indicadores. Não há bloco fixo com veredito, Sj,ini, Mj,Rd, classe e causa.
- Verde célula a célula em dezenas de razões dilui a única verificação governante; ela deveria subir ao topo e a tabela ser ordenável.
- Densidade desigual: grandes tabelas vazias ao lado de painéis cortados.
- Contraste e tipografia seguem o padrão do sistema e são legíveis; o texto "small" da regra de combinação é difícil de ler.

## 11. Navegação e fluxo de trabalho

- **Onde estou?** Não há indicação de etapa nem do que falta.
- **Contexto:** o título guarda o nó; o par de barras escolhido não persiste; o modelo fica oculto.
- **Corrigir e recalcular:** recálculo imediato dentro do configurador (bom); o efeito na rigidez exige aplicar, fechar e navegar.
- **Comparar:** não é possível comparar duas configurações ou tipologias; ao substituir, a anterior é perdida.
- **Primárias × secundárias:** "Declarar sistema…" é um botão de largura total, mais proeminente que a próxima ação do fluxo.

## 12. Visualização dos resultados de engenharia

| Item | Hoje | Direção de melhoria |
|---|---|---|
| Geometria | 3D sem cotas, só no configurador | Mesma vista, com cotas, visível junto aos resultados |
| Parâmetros | Lista única; viga editável | Grupos por peça; dados do modelo travados e identificados, com sobrescrita explícita |
| Componentes | Tabela de flexibilidade sem resistência | Resistência, participação e "governa" por fileira; destaque na geometria |
| Curva M–θ | Sem eixos na aba do nó | Eixos, Sj,ini, 2/3 Mj,Rd, Mj,Rd, limites 6.1.2 e M solicitante, se disponível |
| Rigidez | Número em frase | Régua rotulada–semirrígida–rígida com o valor posicionado |
| Resistência | Duas fontes (componentes e NBR) | Mostrar as duas com a origem e qual limita |
| Sentidos | Um por vez no detalhe | Duas colunas lado a lado |
| Modos de falha | Coluna vazia | Nomear o componente governante e a verificação NBR governante |
| Verificações | Lista longa | Governante no topo; filtros: reprovadas, não verificáveis, todas |

## 13. Estados e feedback

| Estado | Hoje | Problema |
|---|---|---|
| Carregando / calculando | Não observado | — |
| Concluído | Barra de status ao aplicar | Discreto |
| Dados ausentes | "n/d", "LACUNA" no memorial | Sem ação associada |
| Geometria inválida | "NÃO VERIFICÁVEL" ou 1e9 | Inconsistente (F3) |
| Tipologia sem modelo | "INDISPONÍVEL" | Repetido; sem alternativa |
| Modelo parcial / só resistência | Texto + gráfico "INDISPONÍVEL" | Contraditório |
| Indeterminado | Âmbar/cinza | Não diz o que falta fornecer em primeiro plano |
| Não atende | Vermelho + banner | Bom; falta causa curta e ações |
| Advertências normativas | Dentro de textos | Sem contagem nem lista |

Regra a adotar em qualquer proposta: **indisponível ≠ inválido ≠ não verificável ≠ indeterminado ≠ não atende**, cada um com ícone, palavra, causa de uma linha e próxima ação.

## 14. Consistência com o restante do Structura

- Mantém ribbon, azul institucional e diálogos Qt; isso deve ser preservado.
- Diverge no número decimal (ponto × vírgula), acentuação, idioma dos botões, unidades e paletas de estado.
- O restante do programa já usa painéis flutuantes sobre o modelo; o módulo de ligações é predominantemente modal.

### O que funciona e deve ser preservado

1. Recusa em inventar valores; "indisponível" com causa.
2. Sentidos positivo e negativo calculados separadamente.
3. Regra de combinação conservadora explicitada.
4. Quatro capacidades independentes (mudar a **forma**, não a informação).
5. Escolha de tipologia não restringida pelo requisito.
6. Pré-visualização 3D e reverificação imediata.
7. Memorial copiável e rastreabilidade (fingerprint, em área de detalhes).
8. Gráficos M–θ e de classificação da "Análise de Ligação".
9. "Copiar ligações" não modal, com o modelo clicável.

## 15. Evidências por captura

| Arquivo (`current_ui/`) | Evidencia |
|---|---|
| 01_janela_principal_modelo | Janela principal e modelo |
| 02_ribbon_calculo_acoes_de_no_desabilitadas | Descoberta; ações desabilitadas |
| 03_no10_selecionado | Nó selecionado; dica sem ligações |
| 04_menu_contexto_no_sem_acoes_de_ligacao | Menu de contexto |
| 05_no_comportamento_requerido | Janela do nó cobrindo o modelo |
| 06_comportamento_tabela_rolada_sem_coluna_par | Rolagem horizontal |
| 07_comportamento_memoria_textual | Memorial |
| 08_parametros_declaracao_sistema | Declaração em Parâmetros |
| 09_parametros_sistema_declarado | Campos declarados |
| 10_comportamento_apos_declaracao | Retorno sem destaque |
| 11_catalogo_topo | Catálogo |
| 12_catalogo_coluna_observacao_truncada | Truncamento |
| 13_catalogo_meio | Catálogo |
| 14_catalogo_final | Grupos separados; 58 linhas |
| 15_catalogo_selecao_do_par_de_barras | Combo de pares |
| 16_configurador_tamanho_padrao_parametros_cortados | Painel cortado |
| 17_configurador_causa_apenas_em_tooltip | Causa em tooltip |
| 18_configurador_alargado_manualmente | Após alargar |
| 19_configurador_parametros_parafusos | Parâmetros |
| 20_configurador_parametros_viga | **F1** |
| 21_configurador_parametros_soldas_pilar_fadiga | Parâmetros |
| 22_configurador_bloco_fadiga_repetido | Repetição |
| 23_configurador_nao_atende_detalhamento | Reprovação geométrica |
| 24_configurador_atende_resistencia | "Atende" resistência; colunas |
| 25_resposta_mecanica_resultado_global_e_curvas | Global, curvas, F5 |
| 26_curva_positiva_classificacao_componentes | Sentido positivo |
| 27_tabela_componentes_todos_sem_resistencia_propria | Componentes |
| 28_ligacao_definida_na_lista_do_no | Lista com jargão |
| 29_aviso_nao_atende_apos_atende_resistencia | Vereditos divergentes |
| 30_curva_negativa_selecionada_classificacao | Sentido negativo |
| 31_componentes_sentido_negativo | Componentes negativos |
| 32_retorno_ao_modelo_visao_geral | Retorno |
| 33_ir_para_a_viga_com_janela_cobrindo_o_modelo | Navegação |
| 34_analise_ligacao_momento_rotacao_par_viga_viga | Gráfico M–θ |
| 35_analise_ligacao_classificacao_rigidez | Gráfico de classificação |
| 36_analise_ligacao_ligacoes_no_no | Pares |
| 37_analise_ligacao_dados_layout_comprimido | Sobreposição |
| 38_analise_ligacao_idealizacao_padrao_rotulada | Combo inicial |
| 39_analise_ligacao_propriedades_outras_unidades | Unidades |
| 40_analise_ligacao_memoria_calculo | Memorial bruto |
| 41_modelo_glifo_da_ligacao_definida | Glifo |
| 42_catalogo_tipologia_so_resistencia | Linha "só resistência" |
| 43_confirmacao_substituir_ligacao | Confirmação |
| 44_configurador_perfis_T_razao_1e9_resistencia_negativa | **F2, F3** |
| 45_comportamento_resultado_indeterminado | Indeterminado |
| 46_resposta_mecanica_indisponivel_causas | Indisponível |
| 47_resposta_indisponivel_tabelas_vazias | Tabelas vazias |
| 48_configurador_reaberto_titulo_e_parametros_corretos | Reabertura; F1(b) |
| 49_ligacoes_lista_vazia_apos_excluir_sem_confirmacao | Exclusão |
| 50_configurador_perfis_T_criado_do_zero | **F2, F3** (comparação) |
| 51_chapa_de_cisalhamento_abre_configurador_vazio | **F4** |
| 52_configurador_cantoneira_dupla_nao_atende | Tipologia sem modelo, reprovada na resistência |
| 53_resposta_mecanica_tipologia_sem_modelo | Indisponível; F5 |
| 54_no_com_dados_insuficientes | Dados insuficientes |
| 55_copiar_ligacoes_painel_nao_modal | Painel não modal |

## 16. Priorização

**Onda 0 — correções funcionais (antes de qualquer redesign):** F1, F6, F2, F3, F5, F4. Revisar as ligações e evidências já gravadas que possam conter dimensões substituídas ou perfis não I/H calculados como I.

**Onda 1 — ganhos pequenos, independentes da proposta escolhida:** ES1, ES2, VE3, VE4, WF2, WF4, WF5, WF6, HV2, IA4, CO2, CO3, HV4.

**Onda 2 — núcleo do redesign:** HV1, CO1, IA1, IA2, VE1, VE2.

**Onda 3 — estrutural:** WF1, WF3, IA3.
