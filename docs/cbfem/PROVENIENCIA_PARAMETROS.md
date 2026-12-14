# CBFEM — proveniência dos parâmetros de modelagem (Adendo 15)

Decisão do dono (12/12/2026): parâmetros de modelagem podem ser alinhados ao comportamento do IDEA StatiCa. Onde a NBR 8800:2024
cobre, ela prevalece (correção ao adendo). Cada item entra como opção; o padrão só muda se aproximar do alvo sem reprovar caso algum.
A coluna **efeito** foi medida em 13/12/2026 (Simpson 5) nas duas bases com chumbador, os únicos casos que esses parâmetros alcançam. Detalhe na seção "Medição".

| Id | Parâmetro | Antes | Novo | Padrão hoje | Motivo | Como reverter | Efeito |
|---|---|---|---|---|---|---|---|
| P2-NBR | Tração do chumbador no modo produto | área informada (As = 353 mm² no M24) | Abe = 0,75 Ab, Abe fub/γa2 | **novo** | norma: NBR 8800, 6.3.2.2 e 6.3.3.1 | reverter o commit `27cb032` | M24 8.8: 209 → 201 kN por chumbador (γa2 = 1,35) |
| P7-NBR | Parafuso comum no modo produto (tração e cisalhamento) | tração com As; cisalhamento com área e fator informados | Abe = 0,75 Ab; Fv,Rd = 0,45 ou 0,56 Ab fub/γa2 | **novo** | norma: NBR 8800:2024, 6.3.2.2, 6.3.3.1 e 6.3.3.2 (decisão do dono, 13/12/2026) | reverter o commit desta mudança | M16 à tração: −4 %; 2 × M16 a 45°: 131,39 → 130,04 kN |
| P2a | Área na rigidez do chumbador | As | área bruta (`anchorGrossArea`) | As | IDEA; a EN 1993-1-8, Tab. 6.11, usa As | não informar a opção | base tp30: resistência +0,6 %, rigidez +15 %; pilar H: +3,3 %, rigidez +13 % |
| P2b | Tração pela EN 1992-4 | EN 1993-1-8, Tab. 3.4 | k fu As / γMs, γMs = max(1,4; 1,2 fu/fy), k = 0,85 (`anchorEn1992Yield`, `anchorCutThreadFactor`) | desligado | norma (EN 1992-4), só onde a NBR não cobre | não informar a opção | base tp30: −12,3 %; pilar H: −22,2 % e passa a governar o chumbador |
| P2c | Comprimento do chumbador | informado | Lb = 8 d + meia porca + placa + arruela + graute, quando não informado | só sem valor informado | livro (8 d) | informar `anchorEffectiveLength` | base tp30: +1,4 %, rigidez +32 %; pilar H: +0,5 %, rigidez +2 % |
| P3 | Apoio da placa | Ec/h (k13 da Tab. 6.11) | Winkler kc = Ec / ((1,65 + ν) √Aef) · (1/(h/(0,5 d) + 0,3) + 1) | desligado | IDEA (α1 = 1,65 impresso no livro) | `winklerSupport = false` | base tp30: −0,2 %, rigidez igual; pilar H: −1,0 %, rigidez −2,5 % |

## Medição (13/12/2026, `cbfem_joint_tests adendo15` com `CBFEM_DIAG=1`; 45 min)

Resistência em kN e rigidez inicial em kN/mm. Manual da base tp30: 282,00 com alavanca (Lb 267) e 162,23 sem alavanca (convenção).

| Variante | Base tp30 (Lb 450) | Pilar H |
|---|---|---|
| atual | 263,25 / 48,4 | 186,41 / 205,8 |
| área bruta (P2a) | 264,77 / 55,6 | 192,47 / 232,6 |
| Lb pela geometria (P2c) | 266,96 / 63,9 | 187,32 / 210,2 |
| tração EN 1992-4 (P2b) | 231,00 / 48,4 | 145,10 / 205,8 (chumbador) |
| Winkler (P3) | 262,71 / 48,4 | 184,60 / 200,7 |
| todas juntas | 237,70 / 71,5 | 144,23 / 228,7 (chumbador) |

**P4, decomposição da base tp30** (um parâmetro por vez, a partir de 263,25):

| Parâmetro | Valores | Resistência (kN) |
|---|---|---|
| Lb do chumbador (mm) | 222 / 318 / 450 / 700 / 1000 / 10000 | 268,70 / 265,46 / 263,25 / 237,53 / 210,99 / 200,56 |
| Medida de deformação (P1) | (a) ponto / (b) não local / (c) elemento | 241,77 / 263,25 / 266,67 |
| Encruamento | nenhum / E/1000 | 258,89 / 263,25 |
| Malha (mm) | 3 / 4 | 252,90 / 263,25 |

**Leitura:** o que mais move a resistência da base é o comprimento do chumbador, porque define a alavanca (chumbador/carga de 1,25 a 1,00). Apoio, área, encruamento e malha ficam abaixo de 4 %. **Nenhum padrão muda:** o alvo que o Adendo 15 perseguia (IDEA) foi abandonado, e a tração pela EN 1992-4 só vale onde a NBR não cobre.

## Valores publicados e valores só de análise do programa

- **Publicados:** α1 = 1,65 e Lb = 8 d (livro); γMs e 0,85 (normas); 0,75 Ab (NBR).
- **Só da análise do programa** (risco de licença, informado ao dono): área bruta na rigidez do chumbador; fator 1e-6 do apoio na tração.
  O fator 1e-6 **não foi implementado**: o nosso apoio não transmite tração.

## Versão

Os arquivos de análise descrevem o IDEA 26.1; o dono roda o 24.0. O alinhamento pode não corresponder ao que ele mede.
