# CBFEM — casos de referência contra o cálculo manual (Adendo 8, 2.1 e 2.2)

Regra do dono: se o cálculo manual bate com o CBFEM, está validado. Sem IDEA (A1 cancelado, sem licença). Fonte, nesta ordem: (a) cálculo manual pelo método dos componentes (EN 1993-1-8; NBR 8800:2024 onde cobrir, e a NBR prevalece); (b) a verificação analítica do Structura (não usada nesta rodada: os casos abaixo têm (a)).

**Critério de aprovação, PROVISÓRIO** (parâmetros `kValidated = 0,05` e `kAttention = 0,10` no teste `referencia`): diferença de resistência até 5 % **e** mesmo modo de falha = VALIDADO; entre 5 % e 10 % = ATENÇÃO (explicação obrigatória); acima de 10 % = REPROVADO (abre investigação).

Teste: `cbfem_joint_tests referencia` (Femdll/tests/cbfem_joint_tests.cpp, funções `referenceCases` e `referenceCasesOther`). O teste só falha se algum caso passar de 10 %; os vereditos desta tabela saem da execução.

## 1. Memória de cálculo manual

### 1.1 T-stub (EN 1993-1-8, 6.2.4, comprimento efetivo leff = b)
Dados (livro CBFEM 5.1, modo comparação): bf = 300, w = 165, tw = 20, b = 100, garganta da solda a (10, ou 13,5 para tf ≥ 25), fy = 235, parafusos M24 8.8 (As = 353, fub = 800), γM0 = 1,0, γM2 = 1,25. **Premissa não impressa:** arruela de 44 mm (ew = dw/4 = 11).

- m = 0,5 (w − tw) − 0,8 √2 a  (tf10: 61,19 mm; tf30: 57,23 mm)
- e = 0,5 (bf − w) = 67,5 mm; n = min(e; 1,25 m) = 67,5 mm
- Mpl = leff tf² fy / (4 γM0)   (tf10: 587 500 N·mm; tf20: 2 350 000; tf30: 5 287 500)
- Ft,Rd (2 parafusos) = 2 · 0,9 fub As / γM2 = 406,66 kN
- Modo 1 (método 2, arruela): (8n − 2ew) Mpl / (2 m n − ew (m + n))
- Modo 2: (2 Mpl + n Ft,Rd) / (m + n); Modo 3: Ft,Rd
- Resistência = menor dos três; modo = o que governa.

| tf | modo 1 | modo 2 | modo 3 | manual | modo |
|---|---|---|---|---|---|
| 10 | 44,46 | 222,43 | 406,66 | **44,46 kN** | 1 |
| 20 | 177,85 | 249,83 | 406,66 | **177,85 kN** | 1 |
| 30 | 431,08 | 304,86 | 406,66 | **304,86 kN** | 2 |

(Modo 1 sem arruela, método 1: 38,41 / 153,63 / 369,58 kN; a escolha do método 2 é a do cálculo de referência já usado nos testes do T-stub.)

### 1.2 Chapa de extremidade, uma linha de parafusos tracionados
T-stub equivalente: chapa t = 16, bf = 200, w = 100, alma da viga tw = 8,5, leff = 120, a = 6, fy = 355, M20 8.8 (As = 245, fub = 800), arruela 37 mm.
m = 38,96; e = 50,00; n = 48,70; Mpl = 2 726 400 N·mm; modo 1 = 339,06; modo 2 = 219,00; modo 3 = 282,24 → **219,00 kN, modo 2**.
**Premissa:** os coeficientes C1, C2 do diagrama do parafuso são os do M24 do livro (não impressos para M20). Eles só afetam o resultado quando o parafuso governa (aqui o parafuso governa no CBFEM: ver a diferença).

### 1.3 Solda em filete a 0°, 45° e 90° (NBR 8800:2024, Tabela 9, modo produto)
Haste de 30 mm de largura, garganta 8 mm, fw = 485 MPa, γw2 = 1,35, sem fator direcional: Rd = 0,6 fw a L / γw2 = 0,6 · 485 · 8 · 30 / 1,35 = **51,733 kN**, independente da direção da linha.

**O que este caso valida e o que não valida (Adendo 10, 1.3a).** A capacidade do elemento de solda é calibrada pela MESMA fórmula do cálculo manual (Y = 0,6 fw / γw2 na garganta). Por isso a diferença de 0,00 % NÃO é independência e NÃO valida a resistência do material da solda. O caso valida só (i) a distribuição dos comprimentos tributários (soma exata do trecho, em qualquer ângulo) e (ii) o caminho de carga da chapa soldada até o cordão, sem perda nem ganho de resistência pela malha ou pela ligação ao nó da base.

### 1.4 Emenda parafusada em cisalhamento (EN 1993-1-8, Tab. 3.4)
2 × M16 8.8 em cisalhamento simples, As = 157: Fv,Rd = 0,6 fub As / γM2 = 60,288 kN por parafuso → **120,576 kN**. A NBR 8800:2024 não foi usada porque o caso é de comparação (EN) com as mesmas entradas do teste existente.

## 2. Resultados

Diferença = (CBFEM − manual) / manual. Resistência do CBFEM = fator no limite × carga do caso. Medida (a) = pico no ponto (estudo de referência anterior); (b) = média não local, R = t/2 da chapa mais fina; (c) = média por elemento.

| Caso | Referência (kN) | CBFEM (a) | CBFEM (b) | CBFEM (c) | Modo CBFEM / manual | Veredito (b) |
|---|---|---|---|---|---|---|
| T-stub tf10 (4 mm, regra provisória) | 44,46 | 45,15 (+1,54 %) | 46,72 (+5,08 %) | 46,91 (+5,51 %) | mesa / 1 | ATENÇÃO |
| T-stub tf10, malha 3 mm | 44,46 | 44,20 (−0,60 %) | 46,52 (+4,62 %) | 46,13 (+3,76 %) | mesa / 1 | VALIDADO |
| T-stub tf20 | 177,85 | 168,66 (−5,17 %) | 173,50 (−2,44 %) | 174,26 (−2,02 %) | mesa / 1 | VALIDADO |
| T-stub tf20, malha 3 mm | 177,85 | 165,38 (−7,01 %) | 172,95 (−2,76 %) | 171,62 (−3,50 %) | mesa / 1 | VALIDADO |
| T-stub tf30 | 304,86 | 314,11 (+3,03 %) | 317,03 (+3,99 %) | 317,03 (+3,99 %) | parafuso / 2 | VALIDADO |
| Chapa de extremidade (1 linha) | 219,00 | 227,72 (+3,98 %) | 227,72 (+3,98 %) | 227,72 (+3,98 %) | parafuso / 2 | VALIDADO |
| Solda em filete 0° | 51,733 | 51,733 (0,00 %) | — | — | solda / solda | VALIDADO |
| Solda em filete 45° | 51,733 | 51,733 (0,00 %) | — | — | solda / solda | VALIDADO |
| Solda em filete 90° | 51,733 | 51,733 (0,00 %) | — | — | solda / solda | VALIDADO |
| Emenda 2 × M16 (cisalhamento) | 120,576 | 119,54 (−0,86 %) | — | — | parafuso / parafuso | VALIDADO |

Soldas e emenda não dependem da medida de deformação do plano da chapa (governam a solda e o parafuso); as colunas (b) e (c) só se aplicam aos casos em que a chapa participa.

**Explicação do ATENÇÃO (tf10, malha da regra, medidas (b)/(c)):** a diferença de +5,08 % passa o limite de 5 % por 0,08 ponto percentual. Com a malha de 3 mm o mesmo caso dá +4,62 %. A regra de malha provisória (4 mm) já declara viés de cerca de +7 % contra a segurança em saída (ver RELATORIO_G1A.md); a diferença contra o cálculo manual está dentro dessa declaração. Não é erro do modo de falha (mesa, modo 1, igual ao manual).

**tf30:** no CBFEM (b) e (c) governa o parafuso, no manual o modo 2 (chapa e parafuso juntos): consistente, e com (a) governa a mesa por 1 % de diferença na carga. O manual dá modo 2, que admite os dois.

## 3. Viés por medida (2.2)

Diferença (CBFEM − manual) nos seis casos com chapa (T-stub e chapa de extremidade):

| Medida | Média | Maior em módulo | Casos dentro de 5 % |
|---|---|---|---|
| (a) pico no ponto | −0,70 % | 7,01 % | 4 de 6 |
| (b) média não local, R = t/2 | +2,08 % | 5,08 % | 5 de 6 |
| (c) média por elemento | +1,95 % | 5,51 % | 5 de 6 |

**Conclusão:** nenhuma medida fica dentro de 5 % em todos os seis casos. (b) tem o menor maior desvio (5,08 %, 0,08 ponto acima do limite) e é a única independente da malha (estudo do Adendo 6). (a) varia com a malha e chega a −7,01 % (tf20, malha 3 mm). Por isso (b) é adotada como PROVISÓRIA, mantendo o parâmetro configurável.

## 4. Casos SEM REFERÊNCIA

Sem fórmula de cálculo manual disponível (resultado continua INDICATIVO; nenhuma referência foi inventada): chapas com contorno livre (recortes, arcos), gusset e cantoneira dupla com geometria arbitrária, flexão fora do plano de chapas soldadas (mecanismo declarado), cargas combinadas além do momento puro (A2.1, só a solução fechada do balanço), contato chapa-chapa em geometrias sem fórmula, e a tipologia "emenda de viga" com excentricidade (só capacidade igual ao cisalhamento puro).

**Limite conhecido, medido (Adendo 9, item 3): My em haste soldada fora do centro (u = 15 e u = 30, largura 30 mm, base de 60 mm).** Com a mola de rotação de 1e-5 de E·t²·L (a adotada), a análise NÃO converge: "numero maximo de passos atingido", sem fator no limite, equilíbrio no último passo 2,2e-10 (u = 15) e 1,8e-8 (u = 30), cerca de 8 min por caso. A mola não foi alterada por causa disso (regra do revisor). O grupo `solda-paralela` não afirma esses dois casos; os demais esforços (Fz, Fx, Mz) convergem em todas as posições, e Fy e Mx são mecanismo declarado.

**Hipóteses para a correção numérica do My fora do centro (Adendo 10, 1.4; NÃO implementadas, ficam para a próxima rodada):**
1. Mola de rotação: o eixo da mola é o da linha de solda; com My (giro em torno de um eixo no plano da base, não paralelo à linha) a rigidez de 1e-5 E·t²·L pode ser pequena demais frente à rigidez de flexão da haste, e o passo fica no patamar. Teste: medir a sensibilidade do patamar à mola (1e-5, 1e-4) só nesses dois casos, sem mudar o padrão.
2. Passo adaptativo: "numero maximo de passos atingido" com equilíbrio já em 1e-8 a 1e-10 indica passos muito pequenos perto de um mecanismo parcial. Teste: critério de parada por trabalho plástico acumulado ou por fator de carga estacionário, em vez de contagem de passos.
3. Mecanismo parcial: se a flexão da haste em torno de um eixo no plano da base for de fato um mecanismo sem contato com a base (como Fy e Mx), o caso deveria ser declarado mecanismo, e não ficar no patamar. Teste: detectar o patamar (fator de carga estacionário com deslocamento crescendo) e reportar "mecanismo" no mesmo ponto em que Fy e Mx são reportados.

### 4.1 Modelos paramétricos (2.3), teste `cbfem_joint_tests modelos-novos`

| Modelo | Comparação | Tolerância do teste | Situação |
|---|---|---|---|
| Emenda parafusada (`buildSplice`) | n Fv,Rd (EN Tab. 3.4) | 3 % | coberta pela referência 1.4 |
| Chapa de extremidade (`buildEndPlate`) | T-stub equivalente, 219,0 kN (1.2) | 5 % | coberta pela referência 1.2 |
| Gusset soldado (`buildGusset`) | 0,6 fw a L / γw2 (1.3) | 1 % | só a solda; a chapa do gusset segue SEM REFERÊNCIA |
| Cantoneira dupla (`buildDoubleAngle`) | limite plástico do grupo, 2 × 3 Fv,Rd = 361,7 kN: CBFEM 345,1 kN (−4,59 %), parafusos governam | −10 % a +6 % | SEM REFERÊNCIA (o limite plástico não é o cálculo manual da ligação excêntrica); INDICATIVO |

## 5. Tipologias validadas e uso na tela de Verificação

| Tipologia | Caso de referência que a cobre |
|---|---|
| T-stub (mesa em flexão, parafusos em tração) | T-stub tf10, tf20, tf30 (1.1) |
| Chapa de extremidade, linha tracionada | 1.2 |
| Solda em filete (qualquer direção no plano da base) | 1.3 |
| Emenda parafusada em cisalhamento | 1.4 |

Texto da tela de Verificação para essas tipologias: "validado contra cálculo manual (caso X)". O status global do módulo só deixa de ser INDICATIVO nessas tipologias; nas demais continua INDICATIVO. **NÃO FEITO:** o campo `indicative` do resultado ainda é sempre verdadeiro e a tela de Verificação mostra "INDICATIVO" em todos os casos; falta o modelo carregar a tipologia até o resultado.

## 6. O que muda se a medida (b) for revertida
Troca de uma constante (`kDefaultStrainMeasure`, `joint_model.h`) e dos bancos que dependem do padrão do template: o T-stub do livro volta a +1,5 % / −5,2 % / +3,0 % (medida (a)), e o caso tf20 em malha 3 mm passa de VALIDADO a ATENÇÃO.
