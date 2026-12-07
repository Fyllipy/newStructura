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

**T5 — NBR 16239, Tabela 2 (código desligado, `TubularNbr16239`).** Coeficientes da NBR = os da EN 2005 × 1,10 (3,08/1,1 = 2,8; 15,62/1,1 = 14,2; 5,72/1,1 = 5,2; 1,98/1,1 = 1,8; 11,22/1,1 = 10,2) com divisão por γa1 = 1,10 (NBR 8800:2024, Tabela 3): o modo A coincide com o código EN 2005 (testado, < 1e-9). Puncionamento: NBR 0,66·fy0/1,10 = 0,60·fy0 contra fy0/√3 = 0,577·fy0 da EN: **+3,92 %** (NBR prevalece). Domínio = só 6.2.1 (0,2 ≤ di/d0 ≤ 1,0; 10 ≤ d0/t0 ≤ 50, 40 em X; 10 ≤ di/ti ≤ 50); **a NBR não exige** ti ≤ t0, g ≥ t1 + t2 nem θ ≥ 30° (a prEN e o CIDECT exigem). Prova independente: `scripts/nbr16239_tabela2_independente.py` (28 casos dentro do domínio, maior diferença 0,03 %, que é o arredondamento do CSV; ressalva: código e script saem da mesma leitura da página 26 impressa).

| Tipo | casos CBFEM | dentro de 6.2.1 | dentro de 20 % (NBR × γa1 contra CBFEM) | contra a segurança | pior desvio | critério |
|---|---|---|---|---|---|---|
| T/Y | 6 | 4 | 4 de 4 | 3 (pior +15,3 %) | conservador −5,6 % | **atendido** |
| X | 17 | 15 | 13 de 15 | 11 (pior **+30,0 %**) | −10,2 % | **não atendido** (2 casos acima de 20 %: +29,0 % e +30,0 %) |
| K gap | 10 | 9 | 6 de 9 | 2 (pior **+20,7 %**) | **−36,8 %** | **não atendido** (3 casos fora de 20 %: +20,7 %, −36,8 %, −33,0 %) |

Segunda coluna (FMM prEN 2020 do livro): NBR × γa1 contra o FMM do livro: T/Y −1,2 % a +8,2 %; X +2,2 % a +21,1 %; K −40,9 % a +21,9 %. Planilha por caso: `dados/nbr16239_casos.csv`.
Fora do domínio da NBR por di/ti < 10 (d1 = 48,3 com t1 = 5): T/Y 1 e 6, X 7 e 13, K 5. **CIDECT 11.1 (4 casos K, NBR × γa1 contra o publicado, γ = 1,0):** −13,3 %, −16,5 %, −4,8 %, +4,5 %. **Silva K3:** valor de projeto da NBR 1470,1 kN contra 1474,55 kN impresso para o PN 02.125.03-004 e a EN (−0,3 %: **o PN e a NBR dão o mesmo resultado**); NBR × γ contra o MEF (3 % d0, 2030 kN): −20,3 %. **Silva T (EX-01/02):** d0/t0 = 50,6 > 50, fora de 6.2.1 b) (⊘ LIMITE DO MÉTODO).
**Veredito:** T/Y atende o critério. **A flag `TubularNbr16239::releasedTY` ficou DESLIGADA:** ligá-la troca o caminho CIDECT do T/Y circular (tipos 5 e 186) pela NBR 16239 e **altera as linhas de tubular T/Y do golden `numerics.txt`**, o que as regras do dono proíbem sem aprovação expressa. A integração existe e está testada (flag ligada em escopo de teste: `tubularTYUsesNbr16239OnlyWhenReleased`). X e K gap: desligados (condição que falhou: casos fora de 20 % / contra a segurança acima de 20 %). Tabelas 3 a 5, 6.3 a 6.5 e seção 7 (flanges): não implementadas; rigidez ⊘.

**T4 — emendas com cobrejuntas (tipologias 132–134, 137; `checkCoverSplice`) contra o CBFEM 5.2 (Tab. 5.2.1, PDF p. 87).** 13 dos 22 casos reproduzidos (o bloco "Splice thickness" não imprime a espessura da chapa ligada: não reproduzido); suposição não impressa: furos em uma linha no eixo da chapa. Produto (NBR 8800:2024) × γa2 = 1,35 contra CBFEM × γM2 = 1,25: 6 de 13 dentro de 20 %, **7 contra a segurança acima de 20 %** (+20,3 % a +26,0 %, nos casos governados por pressão de contato/rasgamento). Causa pelo texto: a NBR usa 1,2·lf·t·fu ≤ 2,4·d·t·fu na pressão de contato; a EN usa k1·αb·fu·d·t com αb por e1/3d0 e p/3d0 − 1/4, mais restritivo nesses casos. Valores de projeto (sem converter γ): +11 % a +17 % nesses casos; nos demais, −10,5 % a +10,2 %. **Veredito: critério NÃO atendido; flag não ligada.** Casos 4.3 (solda), 5.3, 5.5, 5.6 e JRC/P398: **não executados nesta rodada**. 143: o livro tem 1 caso CBFEM de T-stub (5.1.8) e a Tab. 5.1.3 traz outros de resistência (tf10 a tf50, parafusos, espaçamentos), todos com `leff` não impresso; não atinge o critério sem inferir `leff`.
