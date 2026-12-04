# Plano da Fase 6 — Validação da Alavanca na Mesa do Pilar com 2+ Fileiras Tracionadas (e Itens 0.9.5)

> **Escopo:** **SOMENTE PLANO** (nenhuma implementação nesta rodada). Nenhuma linha de código ou arquivo golden foi alterada para esta fase.
>
> **Base técnica existente:** [docs/METODOLOGIA_ALAVANCA_MESA_PILAR.md](../../METODOLOGIA_ALAVANCA_MESA_PILAR.md), `docs/validacao_alavanca/`, `docs/validacao_mecway/` e `src/design/ColumnFlangeLever.cpp`.

---

## 1. Problema atual e decisão vigente na 0.9.4
- Em ligações viga–pilar com chapa de extremidade parafusada na mesa do pilar (`NodeConnection::kEndPlate`, tipo `7`), o arquivo `src/design/ColumnFlangeLever.cpp:109-113` libera a **Camada A (NBR 8800:2024, 6.3.5.4)** apenas para **1 fileira tracionada** (`tRows == 1`).
- Com `2+` fileiras tracionadas, a verificação obrigatória retorna `CheckStatus::Unverifiable` (`"⊘ LIMITE DO MÉTODO"`), exibindo apenas a **Camada B (EN 1993-1-8, T-stub)** como método complementar informativo (que não participa da aprovação global).
- **Esclarecimento normativo (registrado na 0.9.4):** esse limite de 1 fileira é uma **escolha do programa**, não uma restrição textual da NBR 8800:2024. Ele existe porque a aplicação de `6.3.5.4` à mesa de perfil laminado com múltiplas fileiras ainda não possui validação por elementos finitos (MEF) independente que comprove segurança da interação entre fileiras.

---

## 2. O que dizem as normas

### 2.1. ABNT NBR 8800:2024 (Camada A — decide aprovação)
- **Item 6.3.5.1:** exige considerar o efeito de alavanca *"produzido pelos deslocamentos e deformações das partes ligadas"*; os itens `6.3.5.3` (placa rígida) e `6.3.5.4` (placa flexível) atendem a `6.1.1.3`.
- **Item 6.3.5.2 e Figura 15:** define a largura tributária por parafuso ao longo da aba:
  - fileira externa: $p_{\text{ext}} = \min(e_{\text{ext}};\, 1{,}75 b) + \min(0{,}5 e_{\text{int}};\, 1{,}75 b)$;
  - fileira interna: $p_{\text{int}} = \min(e_{\text{int}};\, 3{,}5 b)$;
  - $\delta = 1 - d_f/p$, $\beta = \frac{a + 0{,}5 d_b}{b - 0{,}5 d_b}\left(\frac{F_{t,\text{Rd}}}{F_{t,0,\text{Sd}}} - 1\right)$, $\alpha = \min\!\left[1;\, \frac{1}{\delta}\frac{\beta}{1-\beta}\right]$ (com $a \le 1{,}25 b$).
- **Item 6.3.5.4:** $t \ge \sqrt{\dfrac{4 (b - 0{,}5 d_b) F_{t,0,\text{Sd}} \gamma_{a1}}{p f_u (1 + \delta \alpha)}}$.
- **Lacunas normativas que impedem liberação direta sem validação MEF:**
  1. **Raio de concordância ($r$):** a norma mede $b$ até a face da alma sem prescrever desconto de $0{,}8 r$ (hoje o programa adota H1 conservadora: $b$ literal).
  2. **Distribuição da tração entre fileiras:** a norma não define como repartir $T_{\text{Sd}} = M/z + N/2$ entre 2, 3 ou 4 fileiras (distribuição igual vs. proporcional ao braço de alavanca).
  3. **Interação de grupo entre fileiras:** em `6.3.5.2`, a interação entra apenas pelo recorte de $p_{\text{ext}}/p_{\text{int}}$; conforme já medido em `METODOLOGIA_ALAVANCA_MESA_PILAR.md` (§0.2 e §2.4), somar fileiras por largura tributária resulta **+7 % a +25 % acima do grupo do EN 1993-1-8** em geometrias publicadas de 2 e 3 fileiras.

### 2.2. EN 1993-1-8:2005 (Camada B — referência mecânica de T-stub e grupos)
- **Item 6.2.4 e Tabela 6.2:** define o T-stub equivalente com 3 modos de ruína (Modo 1: plastificação completa da mesa, método 2 com largura da arruela $e_w = d_w/4$; Modo 2: plastificação da mesa + ruptura dos parafusos; Modo 3: ruptura dos parafusos), com $\gamma_{M0}=1{,}00$, $\gamma_{M2}=1{,}25$ e $k_2=0{,}90$.
- **Item 6.2.6.4 e Tabela 6.4 (mesa de pilar não enrijecida):** comprimentos efetivos $l_{\text{eff,cp}}$ e $l_{\text{eff,nc}}$ para **fileira isolada** ($2\pi m$ e $4m + 1{,}25e$) e para **fileira pertencente a um grupo** (extremidade: $\pi m + p$ e $2m + 0{,}625e + 0{,}5p$; interna: $2p$ e $p$).
- **Item 6.2.4.2 e 6.2.7.2 (grupos de fileiras adjacentes):** a resistência efetiva de cada fileira $r$ (de cima para baixo, a partir da mais afastada do centro de compressão) é limitada simultaneamente pela resistência da fileira isolada e pela resistência de **todos os grupos contíguos** que a contenham ($R_{\text{ef},r} = \min(R_{\text{isol},r};\, R_{\text{grupo}(1..r)} - \sum_{j<r} R_{\text{ef},j};\, \dots)$).
- **Tabela 6.5 (mesa enrijecida)** e **Tabela 6.6 (chapa de extremidade com múltiplas fileiras):** fora do escopo atual, candidatas à mesma frente ou à `0.9.5`.

---

## 3. Calibração do modelo MEF, matriz de validação e tolerâncias

### 3.0. Etapa prévia obrigatória: calibração do próprio modelo MEF contra ensaios físicos publicados
Antes de usar o modelo MEF (Mecway/CalculiX) como referência para liberar `2+` fileiras, o **próprio modelo MEF** precisa ser calibrado e verificado contra **ensaios físicos publicados** de T-stub e mesa de pilar com 1 e 2 fileiras:
- **Fontes experimentais de referência:**
  1. **Bursi & Jaspart (1997, 1998)** (*"Benchmarks for finite element modelling of bolted steel connections"*, *Journal of Constructional Steel Research*, 43(1–3) e 47(3)) — ensaios clássicos de T-stub T1/T2 (Modos 1 e 2) e benchmarking de contato/parafuso;
  2. **Girão Coelho, Bijlaard & Simões da Silva (2004, 2006)** (*"Experimental assessment of the behaviour of bolted T-stub connections made up of welded plates"*, *JCSR* 60(2); *"High strength steel end-plate connections"*) — ensaios com curvas carga–deslocamento completas até ruptura;
  3. **Jaspart (1991) / Weynand & Jaspart / SCI P398 (2013)** — casos de mesa de pilar laminada (`HEB200`/`HEB300`) com **1 e 2 fileiras tracionadas** (grupo de fileiras).
- **Estudo de malha e sensibilidade (obrigatório antes da matriz paramétrica):**
  - **Convergência de malha:** testar 2, 3 e 4 elementos sólidos quadráticos (`C3D20R`) ao longo da espessura da mesa $t_f$ e refinamento no filete $r$ e ao redor dos furos; adotar a malha cuja variação de carga última entre refinamentos consecutivos seja **$\le 2\%$**.
  - **Sensibilidade de contato e atrito:** variar coeficiente de atrito chapa–mesa ($\mu \in \{0{,}0;\, 0{,}15;\, 0{,}30\}$), rigidez de contato e pré-tensão nominal do parafuso, documentando o impacto na carga de plastificação e no desenvolvimento da força de alavanca.
- **Critério de aceite da calibração:** sem ajuste empírico caso a caso, o modelo MEF calibrado deve reproduzir a carga última experimental dentro de **$\pm 10\%$** em todos os ensaios de controle (1 e 2 fileiras), reproduzir o modo de ruína observado (Modo 1, 2 ou 3) e acompanhar a rigidez inicial e o patamar plástico da curva experimental.

### 3.1. Formulação candidata para a Camada A com 2+ fileiras
Comparar duas formulações candidatas da Camada A (mantendo coeficientes exclusivamente NBR: $\gamma_{a1}=1{,}10$, $\gamma_{a2}=1{,}35$, $F_{t,\text{Rd}}$ de 6.3.3.1) contra o MEF independente:
- **Candidata A-1 (6.3.5.2–6.3.5.4 literal por fileira + limite de grupo por mecanismo de linhas de plastificação):** usa $p_i$ da 6.3.5.2 com $b$ literal, distribuição H3 (mais desfavorável entre proporcional ao braço e igual) **e** teto de grupo equivalente quando $e_{\text{int}} < 3{,}5 b$.
- **Candidata A-2 (6.3.5.4 + fator de interação calibrado ou envelope NBR/mecanismo de grupo):** garante que a resistência nominal da Camada A ($\gamma = 1{,}0$) nunca ultrapasse o colapso plástico obtido no MEF sólido não linear.

### 3.2. Matriz mínima de casos MEF independentes
| Eixo de variação | Casos obrigatórios |
|---|---|
| **Perfis de pilar (laminados)** | 3 famílias de esbeltez de mesa: mesa fina (`W310x38.7`, $t_f = 9{,}7$ mm), intermediária (`W250x73` / `HEB200`, $t_f = 14{,}2$–$15{,}0$ mm) e mesa espessa (`W310x117` / `HEB300`, $t_f = 19{,}0$–$22{,}0$ mm) |
| **Número de fileiras tracionadas** | `2 fileiras` (mín. 12 casos), `3 fileiras` (mín. 8 casos), `4 fileiras` (mín. 6 casos) + `1 fileira` (4 casos de controle cruzado contra o modelo já liberado) |
| **Espaçamento entre fileiras ($p = e_{\text{int}}$)** | Próximo ($p = 3 d_b = 60$ mm — forte interação de grupo), intermediário ($p = 70$–$90$ mm) e afastado ($p \ge 3{,}5 b$ — fileiras independentes) |
| **Gabarito ($g$) e borda ($e$)** | $g$ pequeno ($b$ curto, tende a Modo 3/2) e $g$ grande ($b$ longo, tende a Modo 1/2); borda $a < 1{,}25 b$ e $a \ge 1{,}25 b$ |
| **Parafusos e aço** | A325 (d16, d20, d24) e A490 (d20); pilar MR250 ($f_y=250$, $f_u=400$) e AR350 ($f_y=345$, $f_u=450$) |
| **Modos de ruína cobertos** | Modo 1 puro (mesa fina), Modo 2 (transição com efeito de alavanca relevante) e Modo 3 (mesa espessa / parafuso governa) |

### 3.3. Critérios de aceitação e tolerâncias (resistências nominais com $\gamma = 1{,}0$)
1. **Segurança (critério duro):** em **nenhum** caso da matriz a resistência nominal do programa ($R_{\text{prog,nom}}$) pode exceder $R_{\text{MEF}}$ em mais de **+5 %** ($R_{\text{prog,nom}} / R_{\text{MEF}} \le 1{,}05$ no máximo; média $\le 1{,}00$), usando critério de carga última MEF consistente (plastificação por deformação plástica equivalente $\varepsilon_p = 5\%$ conforme EN 1993-1-5 Anexo C, ou ruptura do parafuso / platô de carga-deslocamento).
2. **Aderência mecânica:** em Modo 2 e Modo 3, erro dentro de **$-15\%$ a $+5\%$** frente ao MEF; em Modo 1 com mesas muito finas, conservadorismo maior é aceito (o MEF sólido captura efeito de membrana não considerado em 6.3.5.4), desde que monotônico com $t_f$ e $p$.
3. **Coerência com a Camada B (EN 1993-1-8):** verificar que, ao aumentar o espaçamento $p \to \infty$, o modelo de grupo converge exatamente para a soma das fileiras isoladas, e que a razão Camada A / Camada B é explicada sem saltos artificiais.

---

## 4. Quem produz a referência MEF (reaproveitamento de `docs/validacao_mecway/`)
- **Reaproveitar o pipeline já existente do dono do projeto em `docs/validacao_mecway/`:**
  - `gen_mecway.py` → gera os modelos `.liml` parametrizados a partir da tabela de casos;
  - `compare.py` → lê os resultados extraídos do solver e compara automaticamente contra o executável de referência do Structura (`val_dump` / CLI de teste), gerando `summary.json`;
  - `make_report.py` → gera o relatório consolidado em Markdown + gráficos de curvas carga × deslocamento (`curvas/`).
- **Ajuste técnico obrigatório no solver do Mecway (lição de `METODOLOGIA_ALAVANCA_MESA_PILAR.md` §0.5):**
  - O solver **linear de cascas** do Mecway (usado na validação de vigas/lajes/torre) **não serve** para o ELU de alavanca na mesa do pilar, porque não modela plastificação do aço, contato unilateral chapa–mesa nem ruptura não linear dos parafusos.
  - A proposta é manter o **mesmo fluxo do Mecway**, configurando os `.liml` gerados pelo `gen_mecway.py` para o **solver não linear CalculiX (CCX)** já integrado ao Mecway:
    - malha sólida 3D (`C3D20R` / `C3D10`) de 1/4 ou 1/2 do trecho do pilar (simetria na alma e no eixo), incluindo o raio de concordância $r$ real;
    - material elastoplástico bilinear ($f_y$, módulo tangente $E_t = E/1000$ ou curva real até $f_u$);
    - contato unilateral sem atrito/com atrito entre chapa rígida de carregamento e face da mesa do pilar;
    - parafusos modelados como hastes não lineares com resistência $F_{t,\text{nom}}$ (ou sólidos com contato sob a cabeça/porca), aplicando deslocamento controlado até o colapso (Modo 1, 2 ou 3).
  - **Responsabilidade:** o agente gera os scripts (`gen_mecway.py`, `compare.py`, `make_report.py`) e a matriz de casos; o dono do projeto roda o Mecway/CCX localmente (ou em lote via CLI do CCX) e devolve os arquivos de resultado para fechamento de `summary.json` e do relatório.

---

## 5. Impacto esperado no golden (`numerics.txt`) e autorização
- Quando o limite de 1 fileira for levantado para `2` fileiras, o caso `### legado tipo 7` em `src/tests/golden/numerics.txt` (que usa `makeDefault(kEndPlate)` com `tRows = 2.0`) será impactado:
  - **Linhas 369–373 (`chk Efeito de alavanca - mesa do pilar (NBR 8800:2024, 6.3.5.4)`):** deixam de ser `0 0 - 1000000000 000` (`NÃO VERIFICÁVEL`) e passam a registrar demanda/espessura adotada, espessura requerida e razão numérica real;
  - **Linha 356 (`descricao ... governa ... max ...`):** só muda se a nova verificação da mesa do pilar passar a governar sobre `Apoio: flexão local da mesa (1.8751)`;
  - **Nenhuma outra tipologia** do golden é afetada (as 20 outras verificações do tipo 7 permanecem idênticas).
- **Regra obrigatória:** a regravação do golden só ocorrerá após conclusão do relatório MEF e **autorização expressa** do dono do projeto diante do `git diff src/tests/golden/numerics.txt`.

---

## 6. Critérios objetivos para liberar 2, 3 e 4 fileiras (liberação escalonada)
A liberação pode ser feita de forma incremental (cada faixa exige seu próprio conjunto validado):
1. **Liberar `2 fileiras`:** ≥ 12 casos MEF não lineares (3 perfis × 2 espaçamentos × 2 gabaritos, cobrindo Modos 1, 2 e 3) atendendo aos critérios da §3.3, + testes unitários cobrindo transição `1 → 2` fileiras e convergência para $p \ge 3{,}5 b$.
2. **Liberar `3 fileiras`:** critério anterior + ≥ 8 casos MEF com 3 fileiras (incluindo fileira interna confinada por duas vizinhas, $p_{\text{int}}$) atendendo à §3.3, validando que a fileira interna não superestima o mecanismo de grupo.
3. **Liberar `4 fileiras`:** critério anterior + ≥ 6 casos MEF com 4 fileiras (validando distribuição de tração entre fileira externa e 2 fileiras internas + eventual limite de rigidez/rotação da chapa).
- Enquanto apenas `2` (ou `2–3`) fileiras estiverem validadas, fileiras acima do limite validado continuam retornando `"⊘ LIMITE DO MÉTODO"` com a mensagem transparente de escolha do programa.

---

## 7. Demais itens "para depois" do 5.4 (revisados contra o código atual)
*(Nota: `C1 — NEXT_ID em [CONNECTIONS]` **já foi implementado** na Fase 3 em `ProjectDataTypes.h:862`, `DatModelIoService.cpp:906,1725,2576` e testado em `TestDatPreservation.cpp:469`; portanto não está pendente.)*

| Item | Origem | Estado no código atual | Indicação |
|---|---|---|---|
| **Mesa enrijecida (EN Tabela 6.5) e chapa de extremidade multi-fileiras (EN Tabela 6.6)** | `METODOLOGIA_ALAVANCA_MESA_PILAR.md` §3.3/§3.5 | Ainda fora do escopo (listado como limitação em `TStub.cpp` / `ColumnFlangeLever.cpp`). | Fase 6 (junto com MEF) |
| **Autor opcional em `[CONNECTION_HISTORY]`** | `PLANO_FASE4_C6.md` §1 (E2) | Não implementado por decisão E2 (formato aceita acréscimo opcional futuro sem quebra). | `0.9.5+` (sob demanda) |
| **Projeção visual das marcas 3D sob zoom extremo** | `PLANO_PROPOSTA_C.md` (C5) | Contrato de tamanho/ocultação implementado em `ConnectionMarks.cpp`; polimento sob alta densidade pendente. | `0.9.5` |

---

## 8. Estado das etapas (04/12)

Números em `docs/validacao_alavanca/relatorio_validacao_alavanca.md` (gerado de `summary.json`). Atrito adotado para todos os casos: μ = 0,30; malha n_t = 3.

| Etapa | Estado |
|---|---|
| 0 — verificação da ferramenta | concluída |
| 1 — calibração, 1 fileira | atende (WT7_M12) |
| 1 — calibração, 2 fileiras | **não atende**: WT4A e WT1g/h (S355) dentro de ±10 %, WT51 (S690) fora, do lado inseguro. Modelo não alterado: a simplificação identificada (filete com o material da chapa; zona termicamente afetada sem dados) não pode ser corrigida só com o que o artigo mede |
| 2 — controle, 1 fileira em mesa laminada | **não atende / PARE**: o modelo `column_plate` produz curva não física nos 4 casos (2 sem convergência). Causa não identificada |
| 3 — 2 fileiras | **bloqueada** (não rodada) |
| 3 e 4 fileiras | não iniciadas |

Produto, golden e limite de 1 fileira tracionada: inalterados.

### Decisões pendentes do responsável
1. WT51 (S690): aceitar que o critério de ±10 % se aplique só a aços comuns (S235–S355), que são os do produto (MR250 / AR350), ou exigir o S690 (precisaria do alongamento do metal de solda e dados da zona afetada, que o artigo não traz).
2. Etapa 2: autorizar a depuração do modelo `column_plate` (contato sob a porca e a chapa de carga, saída da força do parafuso, critério de ruptura), de preferência com um ensaio publicado de mesa de pilar com 1 fileira para calibrar esse tipo de modelo (fonte em §3.0; preciso do PDF).
