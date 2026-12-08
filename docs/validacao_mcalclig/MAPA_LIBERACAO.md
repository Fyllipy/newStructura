# Mapa de liberação das ligações (para o dono)

Data: 06/12/2026. **O `RELATORIO.md` continua dizendo: nenhum caso validado contra o mCalcLIG executado.** Nada novo é ligado ao usuário. "Esforço" = dias de trabalho humano. Detalhes e números: `REFERENCIAS_PUBLICADAS.md` (rodadas K a Q) e `PLANO_FASE10_COMPONENTES.md`.

| Família / tipologia | O usuário vê hoje | Evidência (casos, fontes, desvios) | O que bloqueia | Ação mais barata para destravar | Esforço |
|---|---|---|---|---|---|
| 144 viga–pilar soldada | resposta mecânica completa | CBFEM 10.1: Sj,ini +1,6 % (CM) / −7,9 % (CBFEM); Mj,Rd +0,6 % (CBFEM) / +7,6 % (CM); 1 fonte | < 3 casos independentes; k2 = k3 +3,7 % (beff não impresso) | rodar `CASOS_A_RODAR.csv` no mCalcLIG executado (**ação do usuário**) ou achar 2 exemplos resolvidos de viga–pilar soldada | 1 a 2 |
| 145, 146 (talas) | completa | herdam 144; nada próprio | sem caso próprio | idem | 1 a 2 |
| 7, 147 chapa de extremidade | completa | SCIA (Sj,ini e Mj,Rd), P398 C2 (k10, k1, Sj); CBFEM 10.2 e Leissmann/Gonçalves **fora do domínio** (fileira interna) | < 3 completos; **o produto não tem fileira interna** (Tabela 6.6, α) | implementar α em forma fechada validada (3 a 5) e reproduzir Leissmann (7 espessuras) | 3 a 5 |
| 135 emenda c/ chapa de topo | completa | só Python independente (não publicado) | 0 casos publicados | achar exemplo resolvido (JRC cap. 3 / P398) | 2 a 3 |
| Bases 4, 172, 173 (sem tração) | Sj,ini no domínio sem tração; ancoragem ⊘ | JRC 2.3.7 −1,2 %; P398 E.1 ≤ 0,3 %; Gerdau PBR 14 de 24 divergem (até +24 %, contra a segurança) | < 3 independentes para Sj,ini; PBR NBR 2024 contra a segurança | decisão do dono sobre o PBR (restringir ou aceitar) | 1 |
| Bases com tração | ⊘ (desligada) | 12 de 19 pontos Gerdau contra a segurança; H2 candidata, 0 de 3 casos independentes | decisão do dono (mantida desligada) | 3 casos independentes dentro do domínio | 3 a 5 |
| 143 perfis T | só Mj,Rd (resistência); Sj,ini ⁇ | tabela LT: Cd +0,7 %; Td não reproduzido (aço e estado-limite adicional não impressos) | dado do fabricante | consultar o aço e o estado-limite | 1 |
| 161–167 mistas | ⊘ (desligada) | 1 fonte (Tristão, 2 ensaios sem axial), kr em figura; Anexo O não cobre axial no painel nem *slim-floor* | valores de kr impressos / outra fonte de ensaios | obter outra fonte ou o kr impresso | 3 a 4 (+3 a 5) |
| 3, 131, 136, 148 emendas com talas | só resistência; Sj,ini ⁇ | Yılmaz (rigidez do sistema, não reproduzível); sem exemplo de Sj,ini | k11/k12 sem fonte | ensaio de emenda sob momento constante | ≥ 10 |
| 181–186 tubulares | verificação de resistência (CIDECT 2008); EN 7.4 **desligada** | CHS K-gap: implementação 5 casos (0,0 % / −0,3 %); método EN × CIDECT −5 a −24 % conservador; T/Y e X: 0 casos | T/Y atende o critério do CBFEM pela NBR 16239 (rodada T); X e K gap não; rigidez ⊘ | ver "Rodada T" | 3 a 5 |
| 0, 1, 101–116, 152 (cisalhamento) | resistência; rigidez rotacional ⁇ | Gerdau LCPP: indicativo (−42,5 %, conservador, geometria inferida) | EN 6.3 não dá montagem rotacional | rodar casos no mCalcLIG executado | 2 |
| Famílias Gerdau LMPA, LMSS, EP, LCHE, LCHS, LMMI | conforme as tipologias acima | exemplos são consultas de tabela | exemplo de cálculo desenvolvido ausente | reproduzir tabelas famílias (Q2) | 2 a 6 cada |

**Decisões já tomadas pelo dono (06/12/2026):** bases com tração, mistas, emendas com talas e Sj,ini do 143 seguem desligados/⊘; tubulares CHS K-gap **não liberar** (1 de 4 casos validado, 1 fonte, sem T/Y ou X); prioridade: evidência das tipologias liberadas, depois famílias Gerdau, depois fechar tubulares.

## Rodada R — decisões do dono, categoria no programa e o que o material atual permite

**Decisões registradas (06/12/2026):** (1) Vwp,add **não** é aplicado (omissão conservadora de −9,7 % no CBFEM 10.2; a EN diz que o valor "pode ser aumentado"); o golden das tipologias completas não muda. (2) Tubulares: o método a implementar é o da **prEN 1993-1-8:2020 cap. 9 (FMM)** como transcrito no CBFEM book 7.1; o código da EN de 2005 (`TubularEn`) e seus testes ficam para comparação. (3) **⊘ definitivo até haver fonte nova** (sem mais esforço): mistas 161–167, emendas com talas (3, 131, 136, 148), Sj,ini do 143, rigidez de tubulares, rigidez de ligações simples.

| ⊘ definitivo | o que seria preciso |
|---|---|
| mistas 161–167 | valores de kr impressos (não em figura) e/ou ensaios com axial no painel; cobertura de *slim-floor* |
| emendas com talas 3, 131, 136, 148 | exemplo resolvido de Sj,ini (k11/k12) ou ensaio de emenda sob momento |
| Sj,ini do 143 | rigidez do T-stub do fabricante; o CBFEM 5.1 mostra CM/CBFEM = 4,13 (484 727 contra 117 240 kN/m), logo o CM não serve de referência de rigidez |
| rigidez de tubulares | fonte com fórmula de rigidez + exemplo resolvido (EN 1993-1-8:2024 / CIDECT) |
| rigidez de ligações simples | montagem rotacional não dada pela EN 6.3; ensaios |

**Categoria no programa (R7).** `TypologyCapabilityService::mechanicalModelValidated(tipologia)`: verdadeira para 7, 135, 144, 145, 146, 147 e as bases 4, 172, 173 (domínio sem tração, já delimitado pelo serviço de bases); falsa para todas as demais, que passam ao grupo "Verificação de resistência — sem modelo mecânico validado" e mostram só resistência. Uma família migra de categoria ao entrar em `releasedMechanicalTypes()`.

| validável com o material atual | tipologias | fonte e página |
|---|---|---|
| sim (já validadas) | 7, 135, 144–147, bases 4/172/173 sem tração | ver linhas acima |
| em parte | tubulares CHS T/Y, X, K gap (resistência; FMM 2020: 33 casos) | CBFEM book 7.1, Tabs. 7.1.3–7.1.8 (PDF p. 128–137); CIDECT DG1 cap. 11; DG9 cap. 6.6 ex. 1–3 só rigidez/RHS, sem caso CHS de resistência |
| em parte | T-stub (143, só resistência) | CBFEM 5.1.8 p. 83: FT,Rd 174 kN; produto 153,6 kN (−11,7 %, conservador; leff = b = 100 mm assumido) |
| não | bases com tração | Tab. 8.2.1 do CBFEM dá N e M mas **não imprime a posição dos chumbadores** (só a figura 8.2.2/8.2.3); sem a distância dos chumbadores ao eixo não se roda o produto sem inferir |
| não (nesta rodada) | ligações simples e emendas à tração (R3) | não executado nesta rodada (ver relatório) |
| não | 2, 121–125, 6 | ver inventário R5 abaixo |

**Inventário R5 (sem implementação).** AISC Design Guide 29 (PDF): Ex. 5.1 canto na mesa do pilar, método geral de força uniforme (p. 51); 5.2 e 5.3 casos especiais 1 e 2 (p. 86, 92); 5.4 gusset só na viga (p. 106); 5.5 a 5.8 canto na alma (p. 126, 155, 171, 186); 5.9 contraventamento em V invertido (p. 197); 5.10 não ortogonal (p. 213); 5.11 treliça (p. 245); 5.12.1 e 5.12.2 base com contraventamento (p. 276, 292); 6.1a e 6.1b sísmico (p. 300, 329). Atenderiam a tipologia **2 (gusset)** e, em parte, **121–125 (treliça)**; esforço estimado: método de força uniforme 8 a 12 dias, mais 3 a 5 por exemplo extra. NBR 14762:2010 do acervo é só o texto da norma: **não tem exemplo resolvido**; para a tipologia **6 (formados a frio)** é preciso outra fonte (manual do CBCA/ABCEM) antes de qualquer estimativa.

## Rodada T — regra da NBR, critério de liberação pelo CBFEM e resultados

**Regra geral do dono:** onde a NBR e a EN divergirem, **prevalece a NBR**; a EN (2005, 2020 ou 2024) é método complementar e de comparação.
**Tubulares:** o método de resistência é a **ABNT NBR 16239:2013** (a NBR 8800:2024, 6.1.14, manda aplicá-la); o FMM da prEN 2020 fica só para comparação. **R2 (bases do CBFEM 8.2): bloqueado, "não reproduzível: cotas dos chumbadores não impressas"** (a figura mostra 4 chumbadores, 2 por lado, sem cotas; não inferir; EN 1992-4 ausente). **R4 (143):** T-stub do CBFEM 5.1: produto 153,6 kN contra 174 kN (leff não impresso; −11,7 %, conservador); rigidez do CM = 4,13 vezes a do CBFEM. **R5:** AISC DG29 serviria a tipologia 2 e parte das 121–125 (8 a 12 dias, baixa prioridade); NBR 14762 do acervo não tem exemplo resolvido.

**Critério de liberação pela RESISTÊNCIA (adendo do dono):** por tipo/família, ≥ 3 casos distintos do CBFEM dentro do domínio da NBR; cada caso dentro de 20 % com o mesmo γ nos dois lados (resultado da NBR × γa1 contra o CBFEM com γ = 1,0); nenhum contra a segurança acima de 20 %. Só resistência: rigidez, Sj,ini, classe e curva M–θ continuam não liberadas; a ligação liberada só pela resistência permanece em "Verificação de resistência — sem modelo mecânico validado".

**T5 — NBR 16239, Tabela 2 (código desligado, `TubularNbr16239`).** Coeficientes da NBR = os da EN 2005 × 1,10 (3,08/1,1 = 2,8; 15,62/1,1 = 14,2; 5,72/1,1 = 5,2; 1,98/1,1 = 1,8; 11,22/1,1 = 10,2) com divisão por γa1 = 1,10 (NBR 8800:2024, Tabela 3): o modo A coincide com o código EN 2005 (testado, < 1e-9). Puncionamento: NBR 0,66·fy0/1,10 = 0,60·fy0 contra fy0/√3 = 0,577·fy0 da EN: **+3,92 %** (NBR prevalece). Domínio = só 6.2.1 (0,2 ≤ di/d0 ≤ 1,0; 10 ≤ d0/t0 ≤ 50, 40 em X; 10 ≤ di/ti ≤ 50); [**CORRIGIDO na rodada U:** a 6.1.2 da NBR exige θ ≥ 30°, g ≥ t1 + t2, q/p ≥ 0,25 e t ≥ 2,5 mm, e manda dividir por γn = 1,1 quando fy > 350 MPa; a NBR não exige ti ≤ t0 nem e/d0 ≤ 0,25. Os números da tabela abaixo são os da leitura SEM γn e SEM 6.1.2, superados pela seção "Rodada U"]. Prova independente: `scripts/nbr16239_tabela2_independente.py` (28 casos dentro do domínio, maior diferença 0,03 %, que é o arredondamento do CSV; ressalva: código e script saem da mesma leitura da página 26 impressa).

| Tipo | casos CBFEM | dentro de 6.2.1 | dentro de 20 % (NBR × γa1 contra CBFEM) | contra a segurança | pior desvio | critério |
|---|---|---|---|---|---|---|
| T/Y | 6 | 4 | 4 de 4 | 3 (pior +15,3 %) | conservador −5,6 % | **atendido** |
| X | 17 | 15 | 13 de 15 | 11 (pior **+30,0 %**) | −10,2 % | **não atendido** (2 casos acima de 20 %: +29,0 % e +30,0 %) |
| K gap | 10 | 9 | 6 de 9 | 2 (pior **+20,7 %**) | **−36,8 %** | **não atendido** (3 casos fora de 20 %: +20,7 %, −36,8 %, −33,0 %) |

Segunda coluna (FMM prEN 2020 do livro): NBR × γa1 contra o FMM do livro: T/Y −1,2 % a +8,2 %; X +2,2 % a +21,1 %; K −40,9 % a +21,9 %. Planilha por caso: `dados/nbr16239_casos.csv`.
Fora do domínio da NBR por di/ti < 10 (d1 = 48,3 com t1 = 5): T/Y 1 e 6, X 7 e 13, K 5. **CIDECT 11.1 (4 casos K, NBR × γa1 contra o publicado, γ = 1,0):** −13,3 %, −16,5 %, −4,8 %, +4,5 %. **Silva K3:** valor de projeto da NBR 1470,1 kN contra 1474,55 kN impresso para o PN 02.125.03-004 e a EN (−0,3 %: **o PN e a NBR dão o mesmo resultado**); NBR × γ contra o MEF (3 % d0, 2030 kN): −20,3 %. **Silva T (EX-01/02):** d0/t0 = 50,6 > 50, fora de 6.2.1 b) (⊘ LIMITE DO MÉTODO).
**Veredito (rodada T, superado pela rodada U):** T/Y atende o critério. **A flag `TubularNbr16239::releasedTY` ficou DESLIGADA:** ligá-la troca o caminho CIDECT do T/Y circular (tipos 5 e 186) pela NBR 16239 e **altera as linhas de tubular T/Y do golden `numerics.txt`**, o que as regras do dono proíbem sem aprovação expressa. A integração existe e está testada (flag ligada em escopo de teste: `tubularTYUsesNbr16239OnlyWhenReleased`). X e K gap: desligados (condição que falhou: casos fora de 20 % / contra a segurança acima de 20 %). Tabelas 3 a 5, 6.3 a 6.5 e seção 7 (flanges): não implementadas; rigidez ⊘.

**T4 — emendas com cobrejuntas (tipologias 132–134, 137; `checkCoverSplice`) contra o CBFEM 5.2 (Tab. 5.2.1, PDF p. 87).** 13 dos 22 casos reproduzidos (o bloco "Splice thickness" não imprime a espessura da chapa ligada: não reproduzido); suposição não impressa: furos em uma linha no eixo da chapa. Produto (NBR 8800:2024) × γa2 = 1,35 contra CBFEM × γM2 = 1,25: 6 de 13 dentro de 20 %, **7 contra a segurança acima de 20 %** (+20,3 % a +26,0 %, nos casos governados por pressão de contato/rasgamento). Causa pelo texto: a NBR usa 1,2·lf·t·fu ≤ 2,4·d·t·fu na pressão de contato; a EN usa k1·αb·fu·d·t com αb por e1/3d0 e p/3d0 − 1/4, mais restritivo nesses casos. Valores de projeto (sem converter γ): +11 % a +17 % nesses casos; nos demais, −10,5 % a +10,2 %. **Veredito: critério NÃO atendido; flag não ligada.** Casos 4.3 (solda), 5.3, 5.5, 5.6 e JRC/P398: **não executados nesta rodada**. 143: o livro tem 1 caso CBFEM de T-stub (5.1.8) e a Tab. 5.1.3 traz outros de resistência (tf10 a tf50, parafusos, espaçamentos), todos com `leff` não impresso; não atinge o critério sem inferir `leff`.

## Rodada U — T/Y de CHS liberado pela NBR 16239 (resistência); correção da 6.1.2; X, K gap, T-stub e 5.2

**Decisão do dono (rodada U):** ligar a resistência de CHS T/Y pela NBR 16239 (`TubularNbr16239::releasedTY = true`) e trocar o caminho CIDECT dos tipos 5 e 186. Rigidez, Sj,ini, classe e curva M–θ **não** são liberadas; a categoria mecânica dos tubulares não muda (teste `u1_releasingTubularTYResistanceDoesNotChangeMechanicalCategory`).

**Erro corrigido (6.1.2).** Nas rodadas anteriores o domínio foi lido só pela 6.2.1. A 6.1.2 da NBR 16239 diz que os procedimentos da seção 6 só valem se: a) θ ≥ 30° (banzo–diagonal e entre diagonais adjacentes); c) g ≥ t1 + t2; d) q/p ≥ 0,25; h) t ≥ 2,5 mm; e g) para aço com fy > 350 MPa a resistência é dividida por γn = 1,1 (exceto solda). O código e os testes foram corrigidos (θ ≥ 30° e t ≥ 2,5 mm como verificações do produto; γn aplicado quando banzo ou diagonal passa de 350 MPa; sobreposição sem q/p informado = não verificável). Os casos do CBFEM 7.1 usam S355 (fy > 350): a resistência da NBR fica EN/1,1 nesses casos. **Todos os números e vereditos de X e K gap da rodada T estão superados pelos abaixo.** A NBR não exige ti ≤ t0 nem e/d0 ≤ 0,25 (a prEN e o CIDECT exigem).

**Critério do dono reavaliado com a 6.1.2 (NBR × γa1 contra CBFEM, γ = 1,0; γn mantido, porque faz parte do método impresso; planilha por caso, com a leitura alternativa sem γn, em `dados/nbr16239_casos.csv`):**

| Tipo | casos CBFEM | dentro do domínio (6.1.2 + 6.2.1) | dentro de 20 % | contra a segurança | pior | critério |
|---|---|---|---|---|---|---|
| T/Y | 6 | 4 | 4 de 4 | 1 (+4,9 %) | conservador −14,2 % | **atendido** → flag LIGADA |
| X | 17 | 15 | 15 de 15 | 6 (pior +18,2 %) | conservador −18,4 % | **atendido pelos números, flag mantida DESLIGADA** (decisão do dono da rodada U: X e K permanecem desligados; a integração de X no produto não existe) |
| K gap | 10 | **3** (sete saem por g < t1 + t2 com o g impresso: 9,9 contra 10; 12,5 contra 12,6; 39,9 contra 40; não se infere g) | 2 de 3 | 0 | **−25,0 %** (caso K1) | **não atendido** (um caso fora de 20 %, conservador) |

Os valores impressos de g parecem arredondados para baixo, mas não foram corrigidos (regra: não inferir dado impresso). Fora de 6.2.1 por di/ti < 10: T/Y 1 e 6, X 7 e 13.
**Casos com maior desvio contra a segurança (β, γ = d0/2t0, τ = t1/t0, θ, g):** X5 (β 0,347; γ 10,96; τ 0,50; 90°) +17,3 %; X9 (β 0,275; γ 13,69; τ 0,63; 60°) +18,2 %; seguem X2 +8,2 %, X4 +8,4 %, X1 +6,3 %. Os contra a segurança de X têm β ≤ 0,35 ou τ ≤ 0,63; os mais conservadores têm τ ≥ 1,25 e braços grossos: K1 (β 0,638; γ 24,34; τ 2,22; 60°; g 20,1) −25,0 %; X16 (β 0,768; γ 13,69; τ 1,56; 30°) −18,4 %; X12 (β 0,638; γ 13,69; τ 1,25; 60°) −16,0 %. Padrão: a NBR é menos conservadora com β baixo e τ baixo, e mais conservadora com τ alto. Não houve recorte de domínio nem sub-faixa.
Leitura alternativa sem γn (informativa): T/Y 4 de 4 (pior +15,3 %); X 13 de 15 (2 acima de +20 %: +29,0 % e +30,0 %); K 3 de 3 dentro de 20 %. O resultado de X e de K depende de aplicar ou não o γn: a norma o manda aplicar para fy > 350 MPa.
**Outros resultados com 6.1.2:** CIDECT 11.1 (4 casos K, γ = 1,0): −21,1 %, −24,1 %, −13,5 %, −5,0 % (conservador; dois acima de 20 %, fora do critério, que é só do CBFEM). Silva K3: NBR com γn 1336,5 kN contra 1474,55 kN do PN 02.125.03-004 e da EN (a Tabela 2 reproduz o valor impresso sem o γn; a NBR publicada divide por 1,1). Silva T: fora de 6.2.1 b).
**golden:** `numerics.txt` mudou só nas linhas do T/Y circular do tipo 186 (verificações do banzo/diagonal trocadas pelas da NBR; puncionamento 362,28 → 340,71 kN, −5,9 %; face do banzo 0 → 0 com banzo sobrecarregado, reprovação mantida); `base_resistance.txt` e o golden das seis completas **não** mudaram. `tubular_catalog_explicit_checks.txt` (golden do caminho CIDECT) não foi alterado: o teste de números legados roda com a flag desligada.

**R3 / T4 — emendas com cobrejuntas, CBFEM 5.2:** os 13 casos reproduzidos dependem de uma suposição que o livro não imprime (furos em uma linha no eixo da chapa) e ficam **INDICATIVOS**, fora do critério. O desvio acima de +20 % no esmagamento do furo vem de a NBR 8800:2024 ser menos restritiva que a EN (1,2·lf·t·fu ≤ 2,4·d·t·fu contra k1·αb·fu·d·t): a NBR prevalece e o CBFEM segue a EN, então ali ele não mede erro do produto. Os outros 9 casos (bloco "Splice thickness", 3×M16, 2×200/t): falta a espessura da chapa ligada. Emendas continuam desligadas.
**JRC 2.2.8 (chapa de cisalhamento, tipologia 101):** pelo produto (`checkShearTab`, NBR 8800:2024): parafuso 52,36 kN contra 58,8 kN da EN (−10,9 %: 0,45·Ab·fub/γa2 contra 0,6·As·fub/γM2); contato na chapa 92,80 contra 109,1 (−14,9 %: 1,2·lf·t·fu/γa2 com lf = 29 mm contra k1·αb); contato na alma 51,97 contra 53,1 (−2,1 %; o produto adota a distância de borda da alma = e1 da chapa = 40 mm, o JRC imprime 65 mm: não comparável); VRd de dois parafusos 103,9 contra 106,2 kN (−2,2 %, conservador). Solda não comparada (eletrodo não impresso; o JRC usa fu e βw). Um caso: não atinge o critério (≥ 3).
**Não executados nesta rodada:** JRC 2.2.7 (chapa curta no pilar de alma: o catálogo não tem tipologia equivalente), JRC 2.1.8 e 2.2.6 (cantoneira dupla), P398 D.1, CBFEM 4.3 (solda: eletrodo não impresso), 5.3, 5.5 e 5.6. Nenhuma flag desses grupos foi ligada.
**143 (T-stub), CBFEM 5.1:** o livro imprime a geometria (Tab. 5.1.1) e CM e CBFEM (Tab. 5.1.3) de 26 amostras, mas **não** imprime o comprimento efetivo leff (só b). Com leff = min(EN; b) (suposição), 22 amostras dão: 20 dentro de 20 %, **2 fora (tf10 −30,2 % e tf12 −25,3 %, conservador)**, nenhuma contra a segurança acima de 20 %; INDICATIVO, fora do critério. 143 continua desligada (por duas razões independentes: leff é suposição e dois casos passam de 20 %). `dados/cbfem51_tstub_indicativo.csv`.

**U3 — mapa tipologia × NBR 16239 (leitura das seções 6.1 a 6.5 e 7; só mapa, sem implementação nova):**

| Parte da NBR | Conteúdo | Tipologia do catálogo | O produto cobre | Falta | Fonte de validação |
|---|---|---|---|---|---|
| 6.1.2 | requisitos gerais (θ ≥ 30°, g ≥ t1+t2, q/p ≥ 0,25, γn, t ≥ 2,5) | todas as tubulares | θ, t e γn no T/Y circular (rodada U); g no K | q/p da sobreposição (não informado) | — |
| Tabela 2 T/Y | modos A e D | 186 (e o tipo legado 5) | **sim, liberado (resistência)** | — | CBFEM 7.1: 4 casos no domínio |
| Tabela 2 X | modos A e D | tipo X (variante K/X do catálogo) | código existe, **sem integração** no produto; flag desligada | integração, golden | CBFEM 7.1: 15 casos, critério atendido pelos números |
| Tabela 2 K/N com afastamento | modos A e D | 181, 182, 184, 185 | código existe, sem integração | integração; casos no domínio | CBFEM 7.1: só 3 no domínio, 1 fora de 20 % |
| Tabela 2 K/N com sobreposição | kg com q | 183 | código existe, sem integração | q/p (6.1.2 d) | nenhuma impressa nos casos do livro |
| Tabela 3 | montantes I/H/retangulares em banzo circular | nenhuma | não | tudo | nenhuma encontrada |
| Tabela 4 | momentos (T, X, Y, K, N) | nenhuma | não | tudo | nenhuma encontrada |
| Tabela 5 | casos especiais (6.2.2.1) | nenhuma | não | tudo | nenhuma encontrada |
| Tabela 6 | multiplanares circulares | nenhuma | não | tudo | nenhuma |
| 6.3, Tabelas 7 a 17 | banzo retangular/quadrado: T/Y/X/K/N, reforçadas, multiplanares | nenhuma (o produto tem só banzo circular) | não | tudo | CIDECT DG 3 não está em `normas/` |
| 6.4, Tabelas 18 a 20 | diagonais entre si (circulares/retangulares) | 181, 184 (diagonal–montante) só com banzo circular | não | tudo | nenhuma |
| 6.5, Tabelas 21 e 22 | chapas em tubos (transversal, longitudinal, passante, simples, T de extremidade) | braceKind = chapa transversal (CIDECT 7.2, 7.3, 7.4 no produto) | **CIDECT, não a NBR**; a NBR prevalece | trocar pelo método da Tabela 21/22 | nenhuma |
| 7.2 | flanges circulares (escoamento da placa, tração dos parafusos, n ≥ 5) | 134 (emenda de tubos com chapas de extremidade) | produto usa NBR 8800:2024 6.3.5 (alavanca), **não** os critérios da NBR 16239 7.2 | comparar e adotar a 7.2 | nenhuma |
| 7.3 | flanges retangulares | nenhuma | não | tudo | nenhuma |

## Rodada V

**Registro.** A 6.1.2 da NBR 16239 só foi lida depois de uma rodada, por orientação incompleta do enunciado; as leituras anteriores estão superadas pelas da rodada U.

### V1. Tubular circular X (NBR 16239, Tabela 2)
- Flag `releasedX` ligada, **só para fy > 350 MPa** (banzo e diagonais). Para fy ≤ 350 (inclusive 350): ⊘ LIMITE DO MÉTODO "X sem validação para fy ≤ 350 MPa", sem calcular. Fronteira: fy = 350 não aplica γn e cai em ⊘; fy = 351 aplica γn (1,10) e calcula.
- Tipologia: X = `kindT = 1`. Só o id 185 já vem como X no catálogo; os ids 181, 182, 184 (K com folga), 183 (K com sobreposição) e 186 (T/Y) não mudam. K/N seguem desligados (`releasedK = false`).
- Golden `numerics.txt`: só as linhas do X (tipo 185): 17 linhas trocadas (CIDECT 4.1/4.2 → NBR 16239, 6.2.1/6.1.2/Tabela 2; plastificação da face 80 kN demanda: resistência 0,00 kN antes e depois, por banzo sobrecarregado kp = 0; punção 450,69 → 423,84 kN, −5,96 %).
- T/Y sem γn (leitura alternativa, fy ≤ 350, mesmas 4 casos): 4/4 dentro de 20 %, pior +15,3 %: T/Y continua atendendo. Premissa: o CBFEM escala linearmente com fy neste modo.
- K com folga (segue desligado): 3 casos dentro do domínio (K1 −25,0 %, K8 −14,1 %, K10 −13,0 %) têm a mesma geometria de barras (d0 219,1, d1 139,7, t1 10, θ 60°, g 20,1) e só diferem em t0: não são 3 geometrias independentes e K1 está fora de 20 %. Falta um terceiro caso independente dentro de 20 %. g impresso não foi corrigido.

### V2. Goldens
- `tubular_catalog_explicit_checks.txt` (caminho legado, flags desligadas) **não mudou**; o teste `explicitCatalogTubularsReproduceTheLegacyNumbers` continua, agora desligando T/Y e X.
- Novo `tubular_catalog_explicit_checks_nbr16239.txt` (caminho NBR, flags ligadas; ids 181–186) e teste `explicitCatalogTubularsNbr16239Path`. No conjunto legado (fy0 = 345), o id 185 (X) cai em ⊘ por fy ≤ 350 e o 186 fica fora do domínio de d0/t0 (51,67 > 50).
- `base_resistance.txt`, `modelos_desligados.txt` e `tubular_catalog_explicit_checks.txt`: sem diferença (`git diff` vazio).

### V3. Ligações aparafusadas e soldadas (só resistência; NBR 8800:2024 contra valores de projeto impressos)
Diferenças EN × NBR: γM2 = 1,25 (EN) contra γa2 = 1,35 e γa1 = 1,10 (NBR); cisalhamento do parafuso αv = 0,6 contra 0,4/0,5 da NBR; contato 2,5·αb·k1 contra 1,5·lf·t·fu (NBR 6.3.3.3); eixo do produto inclui excentricidade da cantoneira (Ct).

| Caso | Verificação | Publicado | Produto | Erro | Lado |
|---|---|---|---|---|---|
| JRC 2.1.8 | cisalhamento do parafuso (2 planos) | 141,1 | 125,7 | −10,9 % | seguro |
| JRC 2.1.8 | contato (parafuso extremo) | 98,9 | 105,2 | +6,3 % | contra a segurança |
| JRC 2.1.8 | tração da diagonal | 589,7 | 537,9 | −8,8 % | seguro |
| JRC 2.1.8 | ligação (5 parafusos) | 595,0 | 525,9 | −11,6 % | seguro |
| P398 D.1 | cisalhamento do parafuso | 94,1 | 83,8 | −11,0 % | seguro |
| P398 D.1 | tala de mesa, seção líquida | 547 | 481,1 | −12,1 % | seguro |
| P398 D.1 | tala de mesa, compressão | 582 | 540,0 | −7,2 % | seguro |
| P398 D.1 | talas de alma, cisalhamento | 850 | 976,7 | +14,9 % | contra a segurança |
| P398 D.1 | talas de alma, bloco de cisalhamento | 1040 | 1310,2 | +26,0 % | contra a segurança, > 20 % |
| CBFEM 5.6 | ~~contato (7 M20 10.9)~~ | 527 | ~~609,3~~ | **RETIRADO na rodada W**: o padrão de 7 parafusos (grade 3×3 menos 2) não é representável no produto; a entrada do V3 (uma linha de 7) era um mapeamento errado | — |

- Emenda de viga (P398 D.1): **critério NÃO atendido** (bloco de alma +26,0 %). Flag mantida desligada. A distribuição de esforços também difere (o produto leva todo o momento nas mesas).
- Gusset/cantoneira dupla: só o JRC 2.1.8 é executável (1 caso); o CBFEM 5.6 **não** é executável no produto (padrão de parafusos irregular; ver rodada W). **Critério NÃO atendido** (menos de 3 casos). Flag desligada.
- JRC 2.2.6 (soldas da cantoneira dupla): **não executável sem inferir**. O JRC usa βw e fu do aço-base; o produto usa a resistência do eletrodo (fw), que o JRC não imprime.
- CBFEM 5.3 (chapa de topo no eixo de menor inércia): sem tipologia equivalente no produto.
- CBFEM 5.5 (emenda por atrito, M20 8.8): o produto devolve ⊘ NÃO VERIFICÁVEL porque a Tabela 19 só dá a protensão de A325/A490 (não 8.8). Não foi inferida.
- Excluídos: JRC 2.2.7 (sem tipologia equivalente) e CBFEM 4.3 (eletrodo não impresso).
- JRC 2.2.8, apoio da alma com borda de 65 mm: o produto **não** aceita informar a distância de borda da alma da viga (`ShearTabInput` só tem distâncias da chapa); não refeito.
- Nenhuma flag nova foi ligada nesta etapa além do X para fy > 350.

### V4. Tubulares: resistência sim, rigidez não
- Consumidores de Sj,ini, classe, curva M–θ e régua de rigidez: `evaluateForUser` (gate por `mechanicalModelValidated`), e os que chamam `JointComponentService::evaluate` direto (`ConnectionMechanicalResponseService`, `ConnectionStateService`, `ConnectionSheet`) não têm modelo para 181–186, então devolvem "indisponível". Teste novo `tubularFamilyNeverGivesStiffnessOnTheMechanicalConsumers` trava isso (guarda estrutural: sem modelo tubular não há mutação que o derrube sem criar um modelo).
- Descoberto: nenhum ponto de interface mostra rigidez tubular.
- Sem teste: a lambda do MainWindow que chama `evaluateForUser` precisa da janela; coberta uma camada abaixo (`evaluateForUserNeverReturnsStiffnessForUnvalidatedTypologies`). Ficaram sem cobertura os três pontos de ligação em `MainWindowJoints.cpp`.

## Rodada W

Três categorias, não misturar: **validado por exemplo publicado** (o produto reproduz o valor impresso), **confere com o texto da NBR** (o produto iguala um cálculo independente feito do texto da norma) e **diferença de norma, NBR prevalece** (a NBR dá outro valor que o exemplo publicado em EN, por fórmula ou item).

Observação: o X circular sai ⊘ para fy = 350 MPa (inclusive VMB 350) por falta de evidência nessa faixa (V1); não é limite da norma, é limite da validação.

### W1. Casos contra a segurança do V3 (script: `scripts/nbr8800_w1_casos_independentes.py`, escrito do texto da NBR 8800:2024; teste `w1_productEqualsIndependentNbr`)
| Caso | Publicado (EN) | NBR independente | Produto | Produto × NBR | Causa da diferença com o publicado | Veredito |
|---|---|---|---|---|---|---|
| JRC 2.1.8, contato do parafuso extremo | 98,9 kN | 105,17 kN | 105,17 kN | 0,0 % | EN: 2,5·αb·d·t·fu/γM2 com αb = e1/(3·d0) = 0,606 e γM2 = 1,25. NBR 6.3.3.3-a: 1,2·lf·t·fu/γa2 (≤ 2,4·db·t·fu/γa2) com lf = 40 − 22/2 = 29 mm e γa2 = 1,35. Fórmulas diferentes (linear em e1 da borda do furo, contra αb·k1 pelo centro) | produto = NBR; diferença de norma, NBR prevalece |
| P398 D.1, cisalhamento das talas de alma | 850 kN | 976,71 kN | 976,71 kN | 0,0 % | ver decomposição abaixo | produto = NBR; diferença de norma |
| P398 D.1, bloco de cisalhamento das talas de alma | 1040 kN (uma coluna) | 1310,22 kN (duas colunas, caminho do produto); 939,70 kN (uma coluna, caminho do P398) | 1310,22 kN | 0,0 % | EN: fu·Ant/γM2 + fy·Anv/(√3·γM0) com área líquida de cisalhamento; NBR 6.5.6: (0,60·fy·Agv + Cts·fu·Ant)/γa2 com área BRUTA de cisalhamento e γa2 = 1,35. O P398 usa uma coluna (Ant = 390 mm²), o produto o bloco que envolve as duas colunas (Ant = 1980 mm²) | produto = NBR para o caminho que ele verifica; **o produto não verifica o caminho de uma coluna** (decisão em aberto, abaixo) |
| CBFEM 5.6 | 527 kN | escoamento de Whitmore × γa1: 529,5 kN (+0,5 %) | não executável (padrão irregular) | — | CBFEM usa aço bilinear sem encruamento (fu não entra); coincide com o escoamento NBR da seção de Whitmore | **retirado do V3**; produto não executa o caso |

**Decomposição do cisalhamento das talas de alma (P398 D.1).** Dados mapeados iguais ao exemplo: 2 talas 340×10 mm, fy 275, fu 410, 3 furos de M20 (d0 = 22), uma coluna de 3 parafusos por tala. Produto usa a seção **líquida** (governa): Anv = 2·10·(340 − 3·24) = 5360 mm², 0,60·5360·410/1,35 = 976,71 kN; a bruta daria 0,60·6800·275/1,10 = 1020,0 kN. O publicado 850 kN é a seção **bruta** da EN com um fator 1,27 impresso no P398 (Av·fy/(1,27·√3·γM0)), sem equivalente na 6.5.5 da NBR; razão NBR-bruta/EN-bruta = 1,200. A seção líquida da EN dá 1180 kN e a da NBR 976,71 kN: razão 0,828 = 1,039 (0,60 contra 1/√3) × 0,815 (γa2 1,35 contra γM2 1,1) × 0,978 (furo 24 contra 22, 5.2.4.1-a). Ou seja, a NBR fica ABAIXO da EN em cada modo, mas o modo que governa na EN (bruta com 1,27) não existe na NBR; por isso o produto fica +14,9 % acima do publicado. Nenhum dado de entrada difere do exemplo (mapeamento conferido; na emenda o vão da junta foi 40 mm para a distância de 140 mm entre colunas internas, o que só afeta a excentricidade dos parafusos).

**Decisão em aberto (dono): caminho do bloco de cisalhamento.** A NBR 6.5.6 manda considerar "uma ou mais linhas de falha". O produto verifica só o bloco que envolve todas as colunas de uma tala; o P398 verifica o de uma coluna, que dá 939,70 kN (−28,3 % contra o do produto). O texto não diz qual é o crítico para duas colunas com a força dividida entre elas; não alterei o produto (defeito não provado). Com Cts = 0,5 (Fig. 16-c) o de uma coluna dá 824,30 kN. Cts = 1,0 é fixo no produto.

**Quais tipologias mostram a resistência hoje e em que base.** Cantoneira dupla/gusset (2, 121–125 e família "gusset e trelica") e emendas (3, 131, 132–134, 136, 137, 148): a resistência é mostrada ao usuário hoje; base = **confere com o texto da NBR 8800** (os três itens acima iguais ao cálculo independente) e **não** validação por exemplo publicado. Rigidez não é mostrada (flags mecânicas das famílias falsas).

### W2. Premissas silenciosas (sem alterar o produto), por risco
Risco = a premissa, se errada, favorece a insegurança. "Na ficha" = aparece na ficha/memorial hoje.

| # | Premissa assumida | Onde | Efeito se o real for diferente | Na ficha |
|---|---|---|---|---|
| 1 | Caminho do bloco de cisalhamento: um só (o que envolve todas as colunas) | `TrussConnections.cpp:369`, `ShearConnections.cpp:208,230,422,433` | P398 D.1: o de uma coluna dá −28 % (+39 % de contra-segurança do produto sobre ele) | não |
| 2 | Cts = 1,0 sempre | `ConnectionHelpers.h:113`, `ShearConnections.cpp:48` | Cts = 0,5 (Fig. 16-c): Ant pesa metade; no P398 D.1 uma coluna, −12,3 % | sim ("Cts = 1,0" na linha do bloco da chapa; não nos blocos do gusset/emenda) |
| 3 | Furos sempre padrão (Tabela 14), nunca alargados/alongados | `Connections.cpp:232,274,351` | alargado reduz a seção líquida e o contato (6.3.3.3); o produto não pergunta | sim ("dh = ...") |
| 4 | Distância de borda da alma da viga derivada: lhw = a − folga (borda horizontal) e a vertical = edgeV da chapa; não há campo | `ShearConnections.cpp:193,229` | borda real menor reduz contato e rasgamento da alma (JRC 2.2.8 usa 65 mm; o produto não aceita informar) | sim ("lh = a − folga") |
| 5 | Aço da alma da viga, da chapa e do apoio com valores iniciais 250/400 MPa quando o campo não é editado | `ConnectionService.cpp:56-80` (`plateFy`, `webFy`, `supFy`...) | aço real mais fraco que o inicial reduz tudo | os campos aparecem; o valor inicial não é marcado como presumido |
| 6 | Perfil de apoio fictício (d 260, bf 146, tw 7,6, r 10) na emenda viga-viga por chapa de extremidade | `ConnectionCatalogEndPlateSplice.cpp:98-102` | a flexão da "mesa" (outra chapa) usa bf = 146 mm, não a largura real da chapa | não |
| 7 | Coeficientes γa1 = 1,10, γa2 = 1,35, γw2 = 1,35 (combinação normal) nunca lidos da combinação | `ShearConnections.h:48-50`, `TrussConnections.h:45-47`, `BasePlate.h:70-72`, `EndPlateConnection.h` | combinações especiais têm os mesmos valores (Tabela 3); as excepcionais usam 1,00/1,15 (o produto fica conservador); fogo usa o módulo próprio | não |
| 8 | Whitmore a 30° fixo; ruptura com Ae ≤ 0,85·Ag | `TrussConnections.cpp:47,115` | ângulo/limite diferentes mudam a largura da seção | sim (linha de Whitmore) |
| 9 | Ct limitado a 0,9 (o texto da 5.2.5-c não limita) | `TrussConnections.cpp:85` | conservador (JRC 2.1.8: 537,9 contra 551,3 kN sem limite) | sim ("limitado a 0,9") |
| 10 | Contato: lf mínimo (borda ou passo) aplicado a todos os parafusos e modo 1,2/2,4 sempre | `Connections.cpp:274-283,355-360`, `Connections.h:151` | conservador (JRC 2.1.8: 105,17 contra 131,47 kN no modo 1,5/3,0) | sim (linha "conservador") |
| 11 | Parafuso sem protensão, planos e pega: pega longa reduz Fv,Rd; comprimento da ligação > 950 mm só na emenda por cobrejunta | `Connections.h:153`, `Connections.cpp:316-321`, `CoverSplice.cpp:47` | conservador para protendido | parcial |
| 12 | Parafuso de grau desconhecido cai em A325 | `ConnectionService.cpp:41` | fub maior que o real (A307, 4.6...) = contra a segurança | não |
| 13 | Espaçamento mínimo 3·db e máximo 24·t/300 mm (aço pintado ou sem corrosão) | `Connections.cpp:396-405` | patinável não pintado: 14·t/180 mm (a ficha cita) | sim |
| 14 | Vão da junta ("gap"), altura livre da alma d − 2·tf (sem os raios), excentricidade da tala de alma pelo gap | `TrussConnections.cpp:257-265`, `SpliceInput::webHeight` (nunca lida) | altura maior que a real superestima a seção da alma | não |

Limite do levantamento: percorri as funções de entrada das tipologias legadas (cisalhamento, cantoneira dupla, gusset, emenda, base, tubular, chapa de extremidade), `checkBolted`, `blockShear` e as atribuições fixas do catálogo (`values["..."] = número`). Não percorri linha a linha as avaliações das famílias de catálogo de momento, mistas e flexíveis; não achei nelas, pela busca por atribuições numéricas fixas, premissas além das listadas, mas isso não prova ausência.

## Rodada X (rasgamento, premissas, UI)

**X1 – colapso por rasgamento (NBR 8800:2024, 6.5.6).** Todos os caminhos geometricamente plausíveis são verificados e o menor é adotado; a ficha mostra "Caminho que governa", cada caminho verificado e "Cts adotado = … (motivo)". Cts = 1,0 quando o plano de tração cruza uma linha de parafusos (Figura 16-b) e 0,5 quando cruza mais de uma (Figura 16-c, conservador: a distribuição das tensões não é modelada).

| Caso | Antes | Depois | Veredito |
|---|---|---|---|
| P398 D.1, uma coluna (Cts 1,0) | – | 939,70 kN (dentro de 0,5 % do publicado) | – |
| P398 D.1, duas colunas (Cts 0,5) | – | 1009,56 kN | – |
| T-stub, rasgamento da alma | 0,979 | 1,154 | **atende → reprova** |
| T-stub, rasgamento da mesa | 1,065 | 1,244 | já reprovava |
| Emenda, mesa (rasgamento) | 0,64 | 0,75 | continua atendendo |

Golden alterado: apenas `numerics.txt` (linhas do rasgamento); `base_resistance.txt` e o golden de seis completas sem diferença. Projetos salvos antes recebem o aviso de método versão 2 (fingerprint/épocas). Decisão em aberto: caminho de uma face (força total x metade dos parafusos) não adotado por inverter vereditos; a regra de Cts pelo número de linhas é interpretação da Figura 16.

**X2.** (a) Bloco "Premissas adotadas" na Visão geral e no memorial (furo padrão, contato, Cts, borda da alma = a − folga, aço 250/400 "padrão, não informado", γ, Whitmore/Ct 0,9, método versão 2); o aço inicial só é detectável por igualdade com 250/400. (b) Grau de parafuso desconhecido não cai mais em A325: ⊘ "Grau do parafuso". (c) Perfil fictício do apoio da emenda viga–viga (ConnectionCatalogEndPlateSplice.cpp:98-102) provado, por mutação, que não entra na resistência: só preview. (d) `webHeight` nunca lida: conservador/código morto, sem correção. (e) Famílias de momento, mistas e flexíveis: só as buscas por padrões fixos de `val(c, "x", n)` foram feitas; não li linha a linha as avaliações, então a ausência de outras premissas não está provada. (f) Limitações de modelagem: só grade uniforme de parafusos linhas×colunas (CBFEM 5.6 é 3×3 menos 2); sem opção de furo alargado/alongado; sem campo de borda da alma da viga.

**X3 (UI), concluído em segunda passada (só layout e texto; nenhum cálculo muda).**
- (a) "Aplicar tipologia" desabilitado sem viga, com o motivo; a última escolha volta marcada. (d) Resistência x detalhamento no cabeçalho. (l) "Diafragmas e vínculos entre nós".
- (b) `src/ui/WorkSplitter.h`: lado a lado quando 55 % da largura dá ao menos 760 px à ficha (1366 px fica empilhado); divisória arrastável com fração lembrada por orientação; botão "Recolher o modelo 3D" lembrado. Verificações com coluna do nome até 380 px e texto quebrando; Geometria com uma coluna de campos (desenho acima dos campos abaixo de 1000 px de ficha; ao lado quando mais larga); Visão geral empilha; tabela direcional reparte a largura só quando não cabe.
- (c) nó de uma barra com mensagem; (e) aviso de tipologia flexível contra requisito rígido (seletor e Visão geral); (f) gerenciador vazio com orientação e menor; (h) título do seletor com nó e par; (i) comparação entre versões escondida com uma versão; (j) resumo em tabela, "indeterminado" por extenso na Visão geral, com legenda.
- (g) causa: depois de "Aplicar tipologia" a ficha abre em modo de edição e a faixa aparecia pelo modo, não pela alteração. Agora "rascunho não aplicado" só com alteração.
- (k) Delete de carga passa por `StateGuard` (inclui cargas nodais, de barra, momentos e ações): Ctrl+Z desfaz (verificado por leitura do código); sem confirmação nova. Prioridade de seleção no 3D não alterada.
- (m) bases: "◐ só Sj,ini" em grupo próprio (antes "sem modelo"); tipo 145 renomeado para "tala simples de alma" (só o cabeçalho no `numerics.txt`). (n) "incompatível com o par selecionado" em cinza, ao fim do grupo. (o) combo do aço "(escolher…)" com dica; no resumo do gerenciador o desenho vem depois de "Estado" e "Causa principal"; botão "viga X → pilar Y".
- Registrado sem fazer: mini-mapa do nó ilegível e não clicável; contraste "escuro sobre azul" não localizado (as janelas de ligação usam seleção clara).
- Mapeamento de teste: `b1_2_…UseTwoColumnsWhenWide` virou `b1_2_…InOneColumn` (a regra de duas colunas foi trocada a pedido). Não conferido a olho na tela real: as medidas dos testes usam o modo sem tela.

## Rodada Y (rasgamento, premissas, UI)

### Y1(a). Cts e a Figura 16 (NBR 8800:2024, 6.5.6; página impressa 96): NÃO confere por inteiro — decisão do dono
A regra do produto é Cts = 1,0 quando o plano de tração cruza uma linha de parafusos e 0,5 quando cruza mais de uma. A Figura 16-c (0,5) é uma viga recortada sob cisalhamento com duas linhas verticais, e a regra confere com ela. A Figura 16-b (1,0), porém, inclui à direita uma chapa de nó com DUAS linhas de parafusos, tração uniforme entre elas. Para o bloco central simétrico tracionado (alma e mesa do T, mesa da emenda, gusset de duas linhas) a regra do produto dá 0,5 onde a 16-b admite 1,0. Não foi relaxado: continua 0,5 (a favor da segurança) e a ficha desses blocos ainda cita "Figura 16-c". Com a leitura 16-b: alma do T 438,89 kN (0,979), mesa 403,52 kN (1,065), mesa da emenda 654,75 kN (0,640) — exatamente os valores anteriores à rodada X.

### Y1(b). Prova independente (`scripts/nbr8800_y1_rasgamento.py`, escrito a partir do texto; tolerância 0,5 %)
Antes do conserto, 2 de 17 não batiam: gusset com 1 linha (produto 369,44 kN, independente 263,54; razão 1,40) e chapa de extremidade flexível (252,28 contra 249,46; furo sem os +2 mm de 5.2.4.1-a). Depois: 17 de 17.

| Caso | Independente = produto (kN) |
|---|---|
| T: alma / mesa da viga | 372,22 / 345,32 |
| Emenda: mesa / talas de alma (2) / uma tala de alma de perfil U | 560,17 / 349,53 / 174,77 |
| Chapa simples: chapa / alma | 249,46 / 203,00 |
| Cantoneira dupla: aba / alma | 291,69 / 177,87 |
| Gusset: diagonal / chapa com 1 linha | 281,30 / 263,54 |
| Tala 103 / dupla tala: alma / cada tala | 249,46 / 238,15 / 210,07 |
| Chapa de extremidade flexível / emenda por chapa de extremidade / cobrejunta | 249,46 / 585,72 / 412,25 |

### Y1(c). Força total contra parte dos parafusos, por tipologia
| Tipologia | Decisão | Motivo |
|---|---|---|
| Duas linhas simétricas com bordas livres (alma do T, mesa sob o T, mesa da emenda, gusset de 2 linhas) | exigido e implementado: as DUAS faixas de borda rasgando juntas contra a força total (Fig. 16-a) | envolve todos os parafusos; uma faixa só contra a força total não é caminho (a outra linha continua presa) |
| Uma linha (gusset, mesa da emenda) | exigido e implementado: bloco da linha até a borda mais próxima | idem; muda o golden do gusset |
| Alma e tala com 2 colunas (família de talas, alma das ligações rígidas) | exigido e implementado: bloco que envolve as duas colunas (Fig. 16-c) | faltava |
| Chapa simples e cantoneira dupla (1 coluna) | já coberto | |
| Chapa de extremidade flexível ou de topo | não se aplica o bloco central | a alma está soldada no meio; cada faixa já recebe V/2 |
| Diagonal, cobrejunta, talas de alma da emenda (uma borda livre ou excentricidade) | **dúvida para o dono, não alterado** | o bloco de k < n colunas é comparado com a força total (muito conservador; P398 D.1: 939,70 kN); comparar com k/n exige distribuir a excentricidade |
| Mais de 2 linhas | faixas de borda não verificadas | limitação |

Pendências vistas e não alteradas: `FlexEndPlate.cpp:82` (ruptura ao cisalhamento 6.5.5 com furo sem +2 mm, contra a segurança), `FlexEndPlate.cpp:97` (largura p − dh na flexão), `ShearConnections.cpp:405` (alavanca com furo sem +2 mm); não há rasgamento das talas de mesa da emenda nem das cobrejuntas; barra chata de cobrejunta com 2 ou mais linhas sem o caminho central; gusset de 2 linhas supõe a mesma borda dos dois lados.

### Y1(d). Vereditos
Rodada X: só o tipo 143, "T: rasgamento da alma", 0,979 → 1,154 (atende → reprova); mesa 143 1,065 → 1,244 (já reprovava); mesa da emenda (legado 3, 131, 136, 148) 0,640 → 0,748. Rodada Y: nenhum veredito muda; gusset legado 2 0,162 → 0,228; 124/125 0,217 → 0,297; 107/108/161 0,159 → 0,160. Os exemplos de `Examples/` não têm ligações; dos 11 `.dat` versionados com ligações, só `inc6_t143_projeto.dat` é de família afetada e já reprovava (η gravado 3,92; julgado pelo tipo, não recalculado). Método de cálculo: versão 3.

### Y2(a)-(c)
(a) Nenhuma ligação passa a ⊘ por grau desconhecido: as 13 linhas de ligação dos `.dat` versionados usam "ASTM A325 / F1852", os goldens não têm a linha "Grau do parafuso" e `Examples/` não tem ligações. (b) Só o tipo 147 desenha perfil de dimensões fixas (pilar 240×160×12×8): rotulado "ilustrativo" na pré-visualização e no desenho; o 135 não desenha perfil (o relato anterior de "só preview" estava errado). Não rotulado: `addSupportContext` (`ConnectionDrawing.cpp`) desenha apoio 240×170×12×8 quando as dimensões não foram informadas. (c) Não existe marcador de origem por valor; criá-lo mudaria a persistência. **Limitação:** aço 250/400 informado pelo usuário é indistinguível do padrão; o texto da premissa diz isso.

### Y2(d). Premissas nas avaliações de momento, mistas e flexíveis (só relatório; produto inalterado)

| # | Premissa assumida | Onde | Efeito | Na ficha |
|---|---|---|---|---|
| 1 | **Pilar fictício 260×146×12,7×7,6 nas rígidas 143–146** quando nenhum apoio é vinculado nem informado (`supD` = 0) | `ConnectionCatalogMoment.cpp:85-88` | efeitos locais e painel de alma calculados e aprovados contra um pilar que não existe; a chapa de extremidade (tipo 7) recusa isso (⊘) | não |
| 2 | Rígidas 143–146 nascem com `supEnd` = 0 (ligação NÃO está na extremidade do pilar) | `ConnectionCatalogMoment.cpp:201` | contra a segurança em 5.7 se for extremidade; sem aviso, porque a chave existe | só o campo |
| 3 | Mista: par de enrijecedores existe e tem área 1,1·bf·tf | `ConnectionCatalogComposite.cpp:259` | a verificação O.2.5.2.1 passa sozinha | não |
| 4 | Mista: solda da mesa inferior de penetração total; furos alongados; parafusos pré-tensionados | `ConnectionCatalogComposite.cpp:262` | três exigências de O.2.5 atendidas por padrão | campos; não como premissa |
| 5 | Mista: fck 30, laje maciça 120 mm, 8 φ12,5, pinos φ19, vãos 8000, espaçamento de vigas 3000, y = 85, β = 0,95, não escorada | `ConnectionCatalogComposite.cpp:255-263` | decidem M⁻Rd, largura efetiva e rotação; os vãos não vêm do modelo | campos; não como premissa |
| 6 | Mista: ha = bc = 260 mm (pilar), fixos | `ConnectionCatalogComposite.cpp:259` | rigidez ks e limite 2,5·bc | não |
| 7 | Mista: fy da viga cortado em 350 MPa | `ConnectionCatalogComposite.cpp:254` | resistência a favor; limites b/t de O.3.2-c ficam MENOS exigentes se o aço real for mais forte (contra) | não |
| 8 | Mista: força axial só informada, nunca reprova | `CompositeConnection.cpp` ("Forca axial na viga apoiada desprezivel") | N grande passa | só o valor de N |
| 9 | Mista: alma na linha de furos retirada | `ConnectionCatalogComposite.cpp:286` | verificação não feita | não |
| 10 | Mista: L = 200 mm na deformação da armadura; Δui = 3 mm; dm = 16 mm; L1 = 0,15·L | `CompositeConnection.cpp:228,304,338,247` | constantes do método; não conferidas contra o texto nesta rodada | L e Δui sim; L1 sim |
| 11 | Rígidas: N inteiro nas mesas; alma só cortante; colN = colV = 0 sem equilíbrio do nó; sem dobrador nem enrijecedor | `MomentConnection.cpp:150`, `ConnectionCatalogMoment.cpp:96-98,201` | colN = 0 favorece o painel se o pilar estiver muito comprimido | binário sim; resto campos |
| 12 | Rígidas: comprimento da carga no pilar = 0,8·bf; largura tributária do T = max(largura/parafusos ; 3·db) | `MomentConnection.cpp:170,71` | o piso 3·db pode superar a largura disponível (contra) | não |
| 13 | Apoio de 12 mm quando não vinculado (talas e chapa de extremidade flexível; mistas) | `ConnectionCatalogWebShear.cpp:156`, `ConnectionCatalogFlexEndPlate.cpp:115`, `ConnectionService.cpp:1058,1125` | contato e metal-base com espessura não informada | não |
| 14 | Chapa soldada sem altura informada: 0,8 da alma reta, ou 150 mm | `WebShearConnection.cpp:68` | altura maior que a executada superestima | dimensão aparece |
| 15 | Talas: borda vertical da alma = (alma reta − (n−1)p)/2; sem dados da viga, a borda da chapa. Chapa simples e cantoneira: borda vertical da alma = a da peça | `WebShearConnection.cpp:150`, `ShearConnections.cpp:232,438` | borda real menor (viga recortada) reduz rasgamento e contato | parcial |
| 16 | Efeito local no apoio: comprimento 0,5·H; par de forças 1,5·V·e/(n·H) | `ConnectionCatalogWebShear.cpp:164-171`, `ConnectionCatalogFlexEndPlate.cpp:126` | hipótese de distribuição sem item citado | não |
| 17 | Cantoneira dupla: excentricidade = gabarito do apoio | `ShearConnections.cpp:342` | aproximação | comentário no código; não |

**Lido:** montagem das entradas e as funções de avaliação (`toInput`/`evaluate`) dos catálogos de momento, mistas, chapa flexível e talas; `checkMomentConnection`, `checkFlexEndPlate`, os trechos de verificação de `checkWebShear`, chapa simples e cantoneira dupla, e `checkCompositeConnection`. **Não lido:** rotinas compartilhadas que elas chamam (`checkBolted`, `checkSlip`, `checkPrying`, `checkFilletWeld`, `weldGroupIcr`, `checkSupportMember`, `checkColumnPanel`, `Composite::checkBeam`, `studResistance`), a base de `checkCompositeConnection` após o apoio (peças) e o começo de algumas funções de `ShearConnections.cpp` (geometria). Estimativa do restante: uma rodada curta (cerca de 900 linhas). Não há afirmação de que não existam outras premissas.

### Y3. Interface
- `TestMainWindowUi` constrói a janela principal em modo sem tela: botão "Recolher o modelo 3D" (esconde, volta ao ocultar a área, é lembrado), fração da divisória lembrada e excluir carga + Desfazer (a carga volta; sem confirmação nova). Não coberto: desenho do 3D, arraste real com o mouse, atalho entregue à janela visível.
- Defeito achado pelo teste: destruir a janela principal com a pilha de desfazer não vazia causava violação de acesso (o `QUndoStack` emite sinais durante a destruição). Corrigido no destrutor. O registro de eventos do Windows mostra quedas do `Structura.exe` por corrupção de heap (c0000374); a ligação com este defeito **não foi demonstrada**.
- Aviso de conflito com requisito rígido testado na ficha com o requisito calculado; última tipologia volta marcada no seletor.
- Linha selecionada da tabela de verificações: texto branco sobre `#0b5a85`, contraste mínimo 4,5 testado nos dois temas.
- Vistos e não alterados: `ConnectionService.cpp:2811` (`"[.;]\s"` sem escape duplo: o corte do item "Falta informar" procura ".s" em vez de ". ") e aviso de escape em `MainWindowErrors.cpp:73`.
