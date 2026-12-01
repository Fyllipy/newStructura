# Release 0.9.4 beta — rascunho de notas de lançamento

> **RASCUNHO — não publicado.** Nenhum manifesto (10/11), tag ou instalador foi gerado por esta rotina. A geração dos instaladores, dos manifestos 10 (Comercial) e 11 (Demo), da tag `v0.9.4` e a publicação no servidor ficam sob responsabilidade do dono do projeto.

---

## O que mudou em relação à 0.9.3

### 1. Proposta C — Interface fiel aos mockups (Fase 3A: U0–U7)
- **Estilo visual unificado (`ConnectionStyle.h`, `_shared/proto.css`):** chips arredondados com borda e cor por estado, cabeçalhos em azul, cartões KPI, tabelas com separadores e destaque de seleção, botão primário azul aplicados de forma consistente em todas as telas de ligações.
- **Gerenciador de ligações (`01_inicial.html`):**
  - área de trabalho no topo do splitter (mantendo o modelo 3D visível e interativo embaixo, com altura lembrada por página);
  - tabela de 9 colunas na ordem do mockup (`ID`, `Nó`, `Par`, `Tipologia`, `Requerido`, `Resistência`, `Resposta mecânica`, `Ao requerido`, `Alterada`);
  - busca sem distinção de caixa/acentos, filtros salvos com contagens em uma linha, agrupamento (`Nenhum`, `Nó`, `Tipologia`, `Pórtico/nível`), linhas "proposta" para pares sem ligação, painel de resumo com selo ao lado do título e rolagem interna (sem corte em 1366×768), exportação CSV (UTF-8 com BOM) e destaque no 3D;
  - correção da causa redundante no resumo e exibição explícita de `"⊘ não verificado: dados ausentes"` no requerido quando a ligação tem dados ausentes;
  - correção de invalidação espúria (`⟳ desatualizada`) ao navegar nas abas da ficha e retornar ao gerenciador sem editar nada.
- **Tela do nó (`02_no.html` — `"Nó N — análise do requisito"`):**
  - acessível pelo botão **`Analisar nó`** (na ribbon e no gerenciador), pelo **duplo clique em linhas "proposta"** ou por `"Nova ligação"` / `"Editar a partir do nó"` em nó sem ligação;
  - exibe tabela de barras do nó, Declarações do projeto (Sistema estrutural e Contraventamento, com aviso de continuidade implícita), tabela de pares do nó com meta de rigidez e situação, e botões `"Criar ligação para X → Y"`, `"Criar para os N pares viga–pilar"` e `"Localizar nós semelhantes"`.
- **Escolha de tipologia (`03_tipologia.html`):**
  - lista agrupada nos 3 grupos de capacidade mecânica (*Com resposta mecânica completa*, *Somente resistência — sem rigidez* e *Sem modelo mecânico*);
  - busca, filtro `"Aplicáveis a todos os pares"` / `"Todas"`, desenho da tipologia, tabela `"Compatibilidade geométrica por par"` (regras F6 e domínio) e botão `"Aplicar aos N e abrir L-xxx"`.
- **Ficha da ligação (`04_configuracao.html`, `05_resultados.html`, `06_classificacao.html`):**
  - **Geometria:** campos sempre visíveis e editáveis em grupos recolhíveis, largura limitada (~140–220 px) em 2 colunas quando há espaço, rótulo `"modelo: X mm"` nos campos divergentes (P12), e **desenho 2D em elevação com cotas ao vivo** para as tipologias `147`, `7`, `0` e `1` (demais tipologias mantêm o 3D esquemático + legenda);
  - **Verificações:** tabela com barra de razão ordenada pelo aproveitamento e memorial expansível por linha e completo;
  - **Resposta mecânica (`05_resultados.html`):** 4 cartões KPI (`Sj,ini (+/−)`, `Mj,Rd (+/−)`, `Meta rígida`, `Componente que limita`), gráfico M–θ com retas-limite rígida/rotulada e faixas sombreadas, sobreposição de outra ligação do mesmo nó, desenho com componente limitante destacado e tabela agrupada de componentes em splitter vertical com altura útil;
  - **Classificação (`06_classificacao.html`):** dois cartões de veredito (Resistência e Comportamento requerido), régua logarítmica `Rotulada`–`Semirrígida`–`Rígida` com limites calculados e marcadores `Si (+)` / `Si (−)`, caixa `"Por que não atende"`, tabela direcional com símbolo + veredito na coluna Comparação, e espaços desabilitados reservados para a Fase 4 (`Comparação entre versões` e aba `Histórico`).
- **Ribbon de ligações (`Ligações e mistas`):** `Gerenciador`, `Nova`, `Analisar nó`, `Replicar` e `Verificar todas`. As ações antigas `"Comportamento do nó"` e `"Gráfico momento-rotação"` tiveram seu código mantido para automação, mas saíram da ribbon principal por estarem unificadas na tela do nó e na ficha.

### 2. Engenharia e validação de dados (Fase 3B)
- **P1/P11 (chaves obrigatórias e avisos de presumidos):** regras ativas para tipos legados (0–7) e catálogo (101–192), `weldFw` como material com aviso visível e ação explícita `"Preencher com o valor padrão para eu revisar"` (desfazível).
- **P4(a):** removido o clamp silencioso que forçava `rows = 2` em vigas rasas nos catálogos (`102`, `107`, `145` e variantes); valores fora de `[2; 12]` agora bloqueiam explicitamente por `domainViolations`.
- **P12:** rótulo do campo divergente na aba Geometria exibe `"modelo: X mm"` (ou MPa) atualizado ao vivo.
- **Pendências paradas por trava de golden (aguardando autorização):**
  - **P8(a)** (ruptura 6.5.5 com `fu/γa2` no filete barra–chapa do nó de treliça): pronta para aplicação mediante autorização para atualizar a linha 2835 de `src/tests/golden/numerics.txt` (`metal-base 1229.6 N/mm → 1128.9 N/mm` no tipo 121; `Rd = 121.92 kN` e veredito inalterados; 0 mudanças nos 3 projetos de amostra).
  - **P7(b)** (modo `Direct` = `"banzo não verificado"`) e **P9(b)** (mesa esbelta = `NÃO VERIFICÁVEL`): aguardam autorização de atualização do golden `numerics.txt` e confirmação do critério normativo de P9.

---

## Compatibilidade de arquivos
- **Sem quebra de formato em relação à 0.9.3:** a chave `modifiedAt` (timestamp da última alteração) é opcional; ligações antigas sem registro exibem `"—"` na coluna `"Alterada"`.
- **Edição Demonstrativa:** compilada com stubs atualizados para as novas ações da ribbon (`Gerenciador`, `Nova`, `Analisar nó`, `Replicar`, `Verificar todas`), sem incluir lógica de cálculo de ligações.

---

## Validação (build-dev)
- `ctest --test-dir build-dev -C Release --output-on-failure`: **59/59** (a preencher com o resultado final desta rodada).
- `build-demo` (edição Demonstrativa): ver resultado registrado no relatório da rodada.
- Próximos manifestos previstos para quando o dono decidir publicar: **Comercial = versão 10**, **Demo = versão 11** (`server/deploy/manifest_version.txt` permanece em `9` neste rascunho).
