# Propostas de redesign — fluxo de ligações do Structura

Base: [RELATORIO_AUDITORIA_UI_UX.md](RELATORIO_AUDITORIA_UI_UX.md) · Protótipos: abra [proposals/index.html](proposals/index.html) no navegador.

**Nada do que está aqui foi implementado.** Os protótipos são HTML/CSS estáticos e independentes do código de produção.

---

## Resumo executivo

### Os cinco problemas mais importantes da interface atual

1. **Fluxo fragmentado em janelas modais** que cobrem o modelo e são recriadas a cada ida e volta.
2. **Não há como editar a ligação a partir do nó**; o botão sempre cria outra e pede para substituir.
3. **Vereditos separados e causa diluída:** "Atende" (resistência) e "Não atende" (rigidez requerida) em telas diferentes, sem quadro único.
4. **Catálogo e formulário organizados pela implementação:** 58 linhas sem filtro nem figura; formulário único, cortado, com jargão interno.
5. **Estados ambíguos e sem próxima ação:** inválido, não verificável, indisponível, indeterminado e reprovado se confundem.

Antes disso, há **seis defeitos funcionais** (F1–F6 no relatório). Os mais graves: dimensões reais da viga são substituídas sem aviso pelos mínimos dos campos (modelo 60×30×3×3, cálculo 100×50×4×3) e perfis U do modelo são calculados como se fossem I.

### As três propostas e a diferença principal

| | Organiza a experiência em torno de | Pergunta que responde melhor |
|---|---|---|
| **A — Fluxo guiado** | uma **sequência** de etapas | "O que faço agora?" |
| **B — Bancada integrada** | um **espaço de trabalho** simultâneo | "O que muda se eu alterar isto?" |
| **C — Ligação como objeto** | uma **coleção** de ligações com estado | "O que falta resolver no projeto?" |

### Recomendação

**B como destino**, incorporando a **lista de ligações de C** como visão de projeto e o **indicador de estado por etapa de A**. Entregar em fases, começando pelos defeitos e por componentes que servem a qualquer escolha. Não é a opção mais barata; é a que melhor atende o ciclo central do engenheiro (ajustar, ver o efeito, decidir).

### O que decidir antes de implementar

Ver [as onze questões](#questões-para-decisão-do-proprietário-do-produto). As três que bloqueiam o início: (1) corrigir F1–F6 e revisar dados já gravados; (2) manter dois vereditos sempre separados; (3) aceitar edição fora de diálogo modal, com desfazer.

---

## 1. Base comum a todas as propostas

Estas decisões valem para A, B ou C e resolvem boa parte dos problemas.

### 1.1 Vocabulário de estados

| Eixo | Estados | Observação |
|---|---|---|
| Resistência | Atende · Não atende · Não verificável (falta dado) · Geometria inválida · Não calculada | Número só nos dois primeiros |
| Resposta mecânica | Completa · Só resistência · Sem modelo para a tipologia · Indisponível por dado | "Sem modelo" nunca usa vermelho |
| Classificação real | Rígida · Semirrígida · Rotulada · Não classificável | Por sentido |
| Comparação | Atende · Não atende · Indeterminado · Não aplicável | Regra conservadora atual mantida |

Cada estado: **símbolo + palavra** (nunca só cor), causa em uma linha e próxima ação. Distinguir "geometria inválida" de "não atende" requer que o cálculo informe essa diferença à interface.

### 1.2 Componentes

- **Quadro de dois vereditos** (resistência | requisito), fixo.
- **Régua de rigidez** com os limites de 6.1.2 e o Si calculado.
- **Gráfico M–θ** com eixos, unidades, limites e os dois sentidos sobrepostos (eixos, unidades e escala de classificação podem partir de "Análise de Ligação"; limites sobre a curva e sobreposição dos sentidos são novos).
- **Dados do modelo travados** e identificados; qualquer sobrescrita é explícita.
- **Verificações ordenadas** pela razão, com a governante no topo e sentido de coluna consistente.
- Formato único: vírgula decimal, unidades fixas por grandeza, português em todos os botões.
- Jargão (fingerprint, topologia, nomes de classes) apenas em "Detalhes técnicos".

### 1.3 O que não muda

Lógica de cálculo, regra de combinação, recusa em inventar valores, liberdade de escolha da tipologia e as quatro capacidades por tipologia.

### 1.4 Convenções dos protótipos

- A etiqueta **NOVO** marca o que **não existe hoje** e exige desenvolvimento.
- Valores numéricos vêm do percurso auditado e são **afetados por F1 e F6**. Linhas L-002 a L-006, contagens e marcas no modelo são **fictícias**, para mostrar escala.
- Resistência por componente aparece como "sem resistência própria", como o programa informa hoje; a causa não foi investigada.
- Desenhados para 1600×900. **1366×768 não foi desenhado** e precisa ser validado.
- Desenhos da ligação são esquemáticos; na aplicação, seria a vista 3D existente com cotas.

---

## 2. Proposta A — Fluxo guiado por etapas

**Conceito central:** um assistente em área de trabalho única, com trilha de sete etapas, contexto fixo no topo e navegação livre entre etapas concluídas.

**Perfil favorecido:** engenheiro que faz ligações esporadicamente, usuários novos no programa, ensino e revisão.

**Organização:** trilha à esquerda (estado de cada etapa) · faixa de contexto (nó, par, requisito, tipologia, dois vereditos) · área central com uma tarefa · rodapé Voltar/Avançar.

**Fluxo:** Nó e par → Requisito → Tipologia → Geometria → Resposta mecânica → Verificações → Resultado. O cálculo é automático; alterar uma etapa atualiza as seguintes.

**Estimativa (a partir dos protótipos, sem contar digitação):** 7 etapas em 1 janela; ~11 cliques na primeira definição; ~4 para um ajuste (voltar, editar, ir ao resultado). Hoje: ~12 cliques mais rolagens, e ~6 por ajuste, em duas modais alternadas.

| Telas | |
|---|---|
| [![A1](proposals/proposal_A_guided_flow/preview/01_inicial.png)](proposals/proposal_A_guided_flow/01_inicial.html) | [![A2](proposals/proposal_A_guided_flow/preview/02_no.png)](proposals/proposal_A_guided_flow/02_no.html) |
| [![A3](proposals/proposal_A_guided_flow/preview/03_tipologia.png)](proposals/proposal_A_guided_flow/03_tipologia.html) | [![A4](proposals/proposal_A_guided_flow/preview/04_configuracao.png)](proposals/proposal_A_guided_flow/04_configuracao.html) |
| [![A5](proposals/proposal_A_guided_flow/preview/05_resultados.png)](proposals/proposal_A_guided_flow/05_resultados.html) | [![A6](proposals/proposal_A_guided_flow/preview/06_classificacao.png)](proposals/proposal_A_guided_flow/06_classificacao.html) |

A etapa 6 (Verificações) aparece na prévia da tela 4 e não tem tela própria no protótipo.

| Tema | Tratamento em A |
|---|---|
| Seleção do nó | Clique no modelo ou menu de contexto; etapa 1 confirma nó e par |
| Comportamento requerido | Etapa própria; separa o que o programa determinou da decisão pendente; declarações no local |
| Tipologia | Lista agrupada por capacidade, filtrada por aplicabilidade, com "o que você receberá" |
| Configuração geométrica | Formulário por peça ao lado do desenho cotado, com prévia dos vereditos |
| Cálculo | Automático, sem botão |
| Resultados | Etapa 5: indicadores, curva e componentes |
| Curvas M–θ | Dois sentidos sobrepostos, com limites |
| Classificação | Etapa 7, régua de rigidez e tabela por sentido |
| Requerido × real | Quadro de dois vereditos e "por que não atende" |

**Vantagens:** ordem evidente; ótimo para aprender; cada tela tem espaço; menor risco de interpretar resistência como aprovação total.

**Desvantagens:** lento para quem itera; resultado e geometria não ficam inteiros juntos; ruim para comparar e para muitas ligações.

**Riscos de usabilidade:** "avançar, avançar" sem ler; a sequência sugerir que o requisito restringe a tipologia; trilha virar obstáculo para o especialista. A prévia ao vivo e o salto livre reduzem, mas não eliminam, a lentidão.

**Impacto na implementação — médio.** Novo contêiner com páginas; extrair o conteúdo de `NodeBehaviorDialog` e o formulário e a tabela de `NodeConnectionsDialog` para widgets reutilizáveis; estado de rascunho (novo).

**Compatibilidade — boa.** Pode continuar modal e manter Aplicar/Cancelar; os serviços de cálculo são reaproveitados sem mudança.

---

## 3. Proposta B — Bancada integrada (CAD/CAE)

**Conceito central:** um modo da janela principal em que modelo, geometria, propriedades e resultados convivem; selecionar é navegar.

**Perfil favorecido:** engenheiro projetista de uso frequente, que ajusta geometria várias vezes por ligação.

**Organização:** painel esquerdo (nó, barras, pares, requisito, declarações) · centro (modelo / nó isolado / ligação cotada) · painel direito contextual (tipologia ou propriedades) · painel inferior com abas Resumo, M–θ, Componentes, Verificações, Memorial, e os dois vereditos sempre visíveis.

**Fluxo:** clicar no nó → escolher par → escolher tipologia no painel direito → editar propriedades e ler o resultado na mesma tela → Aplicar ou Reverter.

**Estimativa (sem contar digitação):** 4 passos na própria janela principal, 0 janelas adicionais; ~7 cliques na primeira definição; ~2–3 por ajuste.

| Telas | |
|---|---|
| [![B1](proposals/proposal_B_integrated_workspace/preview/01_inicial.png)](proposals/proposal_B_integrated_workspace/01_inicial.html) | [![B2](proposals/proposal_B_integrated_workspace/preview/02_no.png)](proposals/proposal_B_integrated_workspace/02_no.html) |
| [![B3](proposals/proposal_B_integrated_workspace/preview/03_tipologia.png)](proposals/proposal_B_integrated_workspace/03_tipologia.html) | [![B4](proposals/proposal_B_integrated_workspace/preview/04_configuracao.png)](proposals/proposal_B_integrated_workspace/04_configuracao.html) |
| [![B5](proposals/proposal_B_integrated_workspace/preview/05_resultados.png)](proposals/proposal_B_integrated_workspace/05_resultados.html) | [![B6](proposals/proposal_B_integrated_workspace/preview/06_classificacao.png)](proposals/proposal_B_integrated_workspace/06_classificacao.html) |

| Tema | Tratamento em B |
|---|---|
| Seleção do nó | Direta no modelo; troca de nó atualiza os painéis |
| Comportamento requerido | Bloco permanente no painel esquerdo, por par |
| Tipologia | Painel direito, com pré-visualização antes de usar |
| Configuração geométrica | Propriedades por grupo; campo em foco realça a cota |
| Cálculo | Contínuo, sobre a edição ainda não aplicada |
| Resultados | Painel inferior redimensionável |
| Curvas M–θ | Aba própria, ao lado dos componentes; seleção realça a peça |
| Classificação | Aba Resumo |
| Requerido × real | Dois vereditos fixos na barra do painel, em todas as abas |

**Vantagens:** ciclo editar–ver imediato; contexto nunca se perde; relação geometria ↔ resultado; alinhado a práticas de CAD/CAE.

**Desvantagens:** densidade alta; muita informação simultânea para iniciantes; exige tela grande; maior esforço.

**Riscos de usabilidade:** painéis apertados em 1366×768; confusão entre valor aplicado e em edição; perda de edição ao trocar de nó; sobrecarga visual.

**Mitigações:** painéis recolhíveis; marca clara de "não aplicado" e pergunta ao trocar de contexto; aba Resumo como padrão.

**Impacto na implementação — alto.** Extrair widgets dos três diálogos; sincronizar seleção entre viewport e painéis; edição não modal com desfazer (hoje o `StateGuard` envolve um diálogo inteiro); realce por componente na vista 3D (novo).

**Compatibilidade — boa, com ressalva.** Os serviços de cálculo são independentes da interface e há precedente de painel flutuante sobre a viewport e de painel não modal com modelo clicável. Os docks de grupos e de dimensionamento são só flutuantes (`NoDockWidgetArea`): painéis acoplados seriam um padrão novo.

---

## 4. Proposta C — Ligação como objeto de engenharia

**Conceito central:** cada ligação é um objeto com identificação, estado, geometria, resposta, verificações, classificação e histórico. O ponto de partida é a lista do projeto.

**Perfil favorecido:** responsável pelo projeto com dezenas ou centenas de ligações; revisão, compatibilização e emissão de documentos.

**Organização:** filtros e agrupamentos à esquerda · tabela de ligações e modelo sincronizado · resumo lateral · ficha em tela cheia com abas.

**Fluxo:** Gerenciador → filtrar → abrir ficha (ou criar a partir do nó, inclusive em lote) → percorrer abas → próxima ligação.

**Estimativa (sem contar digitação):** 4 passos em 1 área de trabalho, 0 janelas adicionais; ~9–10 cliques na primeira definição; ~3 por ajuste (alterna aba para ver a curva); criar para vários pares: ~4 cliques para o lote.

| Telas | |
|---|---|
| [![C1](proposals/proposal_C_connection_object/preview/01_inicial.png)](proposals/proposal_C_connection_object/01_inicial.html) | [![C2](proposals/proposal_C_connection_object/preview/02_no.png)](proposals/proposal_C_connection_object/02_no.html) |
| [![C3](proposals/proposal_C_connection_object/preview/03_tipologia.png)](proposals/proposal_C_connection_object/03_tipologia.html) | [![C4](proposals/proposal_C_connection_object/preview/04_configuracao.png)](proposals/proposal_C_connection_object/04_configuracao.html) |
| [![C5](proposals/proposal_C_connection_object/preview/05_resultados.png)](proposals/proposal_C_connection_object/05_resultados.html) | [![C6](proposals/proposal_C_connection_object/preview/06_classificacao.png)](proposals/proposal_C_connection_object/06_classificacao.html) |

| Tema | Tratamento em C |
|---|---|
| Seleção do nó | Pela lista, pelo modelo sincronizado ou pela ficha do nó |
| Comportamento requerido | Coluna da lista e ficha do nó; cada par gera um objeto |
| Tipologia | Aplicável a uma ou várias ligações, com compatibilidade por par |
| Configuração geométrica | Aba Geometria da ficha |
| Cálculo | Automático no objeto; "Verificar todas"; estado "desatualizada" |
| Resultados | Abas da ficha; resumo na lista |
| Curvas M–θ | Aba Resposta mecânica, com sobreposição entre ligações |
| Classificação | Visão geral e aba Classificação |
| Requerido × real | Duas colunas na lista e dois selos no cabeçalho da ficha |

**Vantagens:** visão de pendências; escala; comparação entre ligações e versões; base para relatórios.

**Desvantagens:** mais uma camada entre o modelo e a edição; ficha em abas separa geometria de curva; histórico e persistência são trabalho novo.

**Riscos de usabilidade:** parecer um banco de dados distante do modelo; estado desatualizado exibido como válido; identificadores sem significado; lista pesada em modelos grandes.

**Impacto na implementação — alto.** Ampliar `NodeConnection` (estado de comparação, controle de atualização, histórico) e o formato do arquivo de projeto; avaliação em lote com análise de desempenho; compatibilidade com projetos antigos.

**Compatibilidade — regular.** Reaproveita serviços e a lista atual de ligações, mas altera dados persistidos.

---

## 5. Matriz comparativa

Escala, sempre do ponto de vista favorável: **●●●● muito bom · ●●● bom · ●● regular · ● fraco**. Avaliação heurística sobre os protótipos, **sem teste com usuários**. As bolinhas não são somadas: os critérios não têm o mesmo peso.

| Critério | A — Guiado | B — Bancada | C — Objeto |
|---|---|---|---|
| Facilidade para novos usuários | ●●●● uma tarefa por vez | ●● muita informação simultânea | ●● exige entender o objeto |
| Produtividade para experientes | ● passos obrigatórios | ●●●● editar e ver juntos | ●●● forte em lote, alterna abas |
| Clareza do fluxo | ●●●● trilha explícita | ●●● depende de estados bem marcados | ●● sem ordem sugerida |
| Facilidade de navegação | ●● linear, com saltos | ●●●● selecionar é navegar | ●●● lista ↔ ficha |
| Densidade de informações | ●● baixa para profissional | ●●●● alta, exige tela grande | ●●● alta na lista, média na ficha |
| Comparação de resultados | ● uma configuração por vez | ●●● dois sentidos e fotografia fixada | ●●●● entre ligações e versões |
| Escalabilidade para muitas ligações | ● uma a uma | ●● navega pelo modelo, sem panorama | ●●●● filtros, grupos, lote |
| Complexidade de implementação (●●●● = menor) | ●●● média | ● alta: edição não modal e 3D | ● alta: dados, formato, desempenho |
| Compatibilidade com o Structura | ●●●● mantém o padrão de diálogo | ●●● precedente parcial de painéis | ●● muda a persistência |

---

## 6. Recomendação profissional

**Adotar B como arquitetura de interação, com dois empréstimos:**

1. **De C:** a lista de ligações do modelo, como vista do painel esquerdo e do painel inferior, com os dois vereditos por ligação. Começar **sem** histórico nem versões.
2. **De A:** o indicador de estado "requisito → tipologia → geometria → resposta → verificações → comparação", compacto, no cabeçalho do par. Informa onde se está sem obrigar a seguir ordem.

**Por quê.** O trabalho central é iterativo: o percurso auditado mostrou que atender à resistência não basta e que o efeito de cada ajuste sobre a rigidez precisa estar à vista. B é a única que encurta esse ciclo. A resolve a descoberta, mas penaliza a repetição. C resolve o projeto grande, problema real porém secundário enquanto a edição de uma ligação for difícil.

**O que se paga.** B é cara e é onde há mais risco técnico (edição não modal, desfazer, sincronização, 3D). Iniciantes terão uma tela densa. Se não houver capacidade para ela, a alternativa responsável é executar as fases 0 a 2 abaixo **dentro dos diálogos atuais** e adiar a decisão estrutural; é preferível a uma bancada pela metade.

### Plano em fases (tamanho relativo: P, M, G)

| Fase | Conteúdo | Tamanho | Depende da escolha? |
|---|---|---|---|
| 0 | Corrigir F1–F6; localizar projetos e evidências com dimensões substituídas ou perfis não I/H | P–M | Não |
| 1 | Estado unificado da ligação; quadro de dois vereditos; estados e mensagens; editar a partir do nó | M | Não |
| 2 | Widgets reutilizáveis: formulário por peça, verificações, curva, componentes; catálogo por capacidade | M | Não |
| 3 | Bancada B (painéis, seleção sincronizada, desfazer) | G | Sim |
| 4 | Lista de ligações do modelo; marcas de situação no modelo | M–G | Sim |
| 5 | Histórico, versões e sobreposição entre ligações, se houver demanda | G | Sim |

### Validar antes da fase 3

Teste do protótipo B com 3 a 5 engenheiros, em tarefas reais: descobrir por que a ligação não atende; ajustar até atender resistência; encontrar uma ligação pendente. Medir acerto da interpretação dos dois vereditos, tempo e erros. Repetir em 1366×768.

---

## Questões para decisão do proprietário do produto

1. **Defeitos:** autoriza tratar F1–F6 antes do redesign e revisar projetos já salvos?
2. **Domínio das tipologias:** quando o perfil real está fora dos mínimos de um campo ou não é I/H (caso dos perfis U), o programa deve bloquear o cálculo, permitir com aviso ou ampliar o domínio? É decisão de engenharia.
3. **Veredito:** confirma que resistência e requisito nunca serão fundidos em um único "OK"? (Recomendado.)
4. **Edição:** aceita edição fora de diálogo modal, com Aplicar/Reverter e desfazer?
5. **Idealização:** o projetista deve poder declarar ou revisar o comportamento requerido neste fluxo? Hoje a janela do nó não oferece isso; há uma aba de idealização em "Análise de Ligação".
6. **Duas análises:** unificar "Resposta mecânica" e "Análise de Ligação"? Qual prevalece em pares viga–viga e qual Mj,Rd é exibido quando há dois?
7. **Glifo no modelo:** a cor deve representar resistência, requisito ou a pior das duas, com símbolo distinto?
8. **Catálogo:** quais regras definem aplicabilidade? Tipologias sem modelo ficam visíveis (recomendado) ou ocultas por padrão? Haverá figuras?
9. **Escala:** quantas ligações um projeto típico tem? Isso define a prioridade da lista de C.
10. **Persistência:** o arquivo de projeto pode passar a guardar o resultado da comparação e, no futuro, histórico?
11. **Hardware:** qual a menor resolução e escala de tela a suportar?
