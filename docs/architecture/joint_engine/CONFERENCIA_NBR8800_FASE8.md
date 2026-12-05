# Conferência da NBR 8800:2024 nas tipologias mais usadas (IM-19)

Data: 04/12/2026. **Somente leitura: nenhum resultado, código de cálculo ou golden foi alterado.**

Escopo: chapa de extremidade (tipos 7 e 147), emenda com chapa de topo (135), cisalhamento com chapa (0) e cantoneiras (1, 152) e talas de alma (101–108, 111–116). Norma lida em texto: 5.7, 6.1, 6.2, 6.3, 6.5 e Figura 15 (conferida na página renderizada).

Impacto: **inseguro** = o programa pode aprovar o que a norma reprova (ou não verifica o que ela exige); **conservador** = o contrário; **texto** = só redação, aviso ou informação.

Caminhos relativos a `src/`. "EP" = `design/EndPlateConnection.cpp`; "Conn" = `design/Connections.cpp`; "Shear" = `design/ShearConnections.cpp`; "WS" = `design/WebShearConnection.cpp`; "Splice" = `app/services/ConnectionCatalogEndPlateSplice.cpp`.

## 1. Divergências inseguras

| # | Verificação exigida | Cláusula | Existe? | Fórmula igual? | Divergência | Tipos |
|---|---|---|---|---|---|---|
| I1 | Efeitos locais no pilar (flexão da mesa, escoamento e enrugamento da alma, compressão da alma) e cisalhamento do painel, na viga flangeada fora do nó | 5.7.2–5.7.7 | **Não** (Splice:53 força `supType = 0`; Splice:83-92 descarta as linhas de pilar, inclusive a de NÃO APLICÁVEL) | — | A viga se liga ao pilar por solda e o pilar não é verificado em nada; a lista de verificações não registra a falta | 147 |
| I2 | Largura mínima do enrijecedor: bs + tw/2 ≥ b/3 | 5.7.9.5-a | Sim (EP:201) | **Não**: usa 2·bs + tw ≥ b/3, que equivale a bs + tw/2 ≥ b/6 | Aceita enrijecedor com cerca de metade da largura mínima. Ex.: b = 150, tw = 8: norma exige bs ≥ 46 mm; programa, 21 mm | 7 (com enrijecedores) |
| I3 | Força localizada perto da extremidade da barra (metade da resistência a menos de 10 tf; 2,5k quando ≤ d; coeficientes menores a menos de d/2) | 5.7.2.3, 5.7.3, 5.7.4, 5.7.6.3 | Parcial: EP:175 fixa `atMemberEnd = false` | Fórmulas iguais, condição não lida | Ligação no topo do pilar pode ter resistência local superestimada em até 2×. Os tipos 0 e 1 já leem `supEnd` (`app/services/ConnectionService.cpp:1213`) | 7 |
| I4 | Distância b do efeito de alavanca, medida até a face (Figura 15) | 6.3.5.2 | Sim (EP:78) | **Não**: b = firstRow − 0,8·perna da solda | b menor reduz a espessura exigida. Ex.: db 20, b = 40, solda 8, a = 35, p = 80, 90 kN por parafuso: 14,6 mm pela norma, 13,0 mm no programa (**−11 %**). O desconto do filete é prática da EN (m), não está no texto da NBR; a mesa do pilar usa b sem desconto (`design/ColumnFlangeLever.cpp:104`) | 7, 135, 147 |
| I5 | Largura tributária p = mín(e_ext; 1,75b) + mín(0,5 e_int; 1,75b) | 6.3.5.2 | Sim (EP:80) | **Não**: p = mín(bp/2; g), sem os tetos de 1,75b | Quando o teto governa, p fica maior. Ex.: bp 200, g 150, b 35: norma 86 mm, programa 100 mm → espessura **−8 %**. Quando o teto não governa o programa é igual ou conservador | 7, 135, 147 |
| I6 | Cisalhamento (escoamento e ruptura) e colapso por rasgamento da própria chapa de extremidade | 6.5.5, 6.5.6 | **Não** (nenhuma linha em EP) | — | Falta verificação; só tende a governar em chapa fina com cortante alto | 7, 135, 147 |
| I7 | Distâncias mínima e máxima do furo à borda e distância livre entre furos nas cantoneiras e na alma | 6.3.9, 6.3.11, 6.3.12 | **Não**: Shear:329-353 aproveita só "Cisalhamento", "Pressao", "Espacamento" e "Tracao"; as linhas "Distancia" são descartadas | — | Qualquer distância à borda passa. Confirmado no golden: tipos 1 e 152 não têm linha de distância | 1, 152 |
| I8 | Ruptura por cisalhamento da alma da viga na linha de furos (parte da peça afetada pela ligação) | 6.5.1, 6.5.5-b | **Não** (há só rasgamento 6.5.6: Shear:210, Shear:397, WS:148) | — | Falta verificação | 0, 1, 152, talas parafusadas |
| I9 | Cobrimento mínimo da superposição ≥ 5t e ≥ 25 mm; filete com comprimento ≥ 4 pernas e ≥ 40 mm | 6.2.6.2.3, 6.2.6.2.5 | **Não** (WS:75 e WS:157 aceitam comprimento de 20 mm) | — | Tala soldada curta é aceita | 101, 105, 112, 115 (talas soldadas) |
| I10 | Enrijecedor tracionado dimensionado por 5.2 (área líquida = seção ligada à mesa, descontados os recortes); comprimido para flambagem por 5.7.9.4; soldas para a diferença de forças | 5.7.9.1–5.7.9.4 | Parcial (EP:195-199): só escoamento da área 2·bs·ts | Não | Sem ruptura, sem desconto de recorte, sem flambagem; solda "a conferir" (ver seção 4) | 7 |
| I11 | Espaçamento máximo entre parafusos, em qualquer direção, com t da parte ligada **menos** espessa | 6.3.10 | Parcial (Conn:334-336 e 381-385): usa o **menor** passo | Não | O passo da outra direção (ex.: gabarito) não é verificado. Nas talas, WS:127 passa `plates × t` como espessura e a alma não entra no mínimo (afrouxa 6.3.10 e 6.3.12) | 7, 135, 147, talas |
| I12 | Excentricidade no lado do apoio das cantoneiras | 6.5.2, 6.1.8 | Não (Shear:341-345: parafusos do apoio só com V/2 e N/2) | — | Tração nos parafusos do apoio devida a V·a desprezada. Hipótese usual de projeto, mas não declarada na tela | 1, 152 |

## 2. Divergências conservadoras

| # | Item | Cláusula | Onde | Divergência |
|---|---|---|---|---|
| C1 | Espaçamento mínimo | 6.3.9 | Conn:370; EP:154 | Norma: 2,7 db (de preferência 3 db). Programa reprova abaixo de 3 db (reprova indevidamente a faixa 2,7–3 db, cerca de 10 %) |
| C2 | Distância mínima à borda | 6.3.11 / Tab. 16 | Conn:388-390 | Usa um único valor, sem alternativa de verificação direta por 6.3.3.3 |
| C3 | Pressão de contato: lf por furo | 6.3.3.3 | Conn:337-345 | Menor lf aplicado a todos os parafusos (declarado na tela) |
| C4 | Perna máxima do filete | 6.2.6.2.2 | Shear:253; WS:36 | O limite é para filete ao longo de borda; aplicado também a juntas em T |
| C5 | Solda mesa–chapa sem o fator de ângulo | 6.2.5.2-a | EP:122-129 | Declarado no código |
| C6 | Rasgamento com duas linhas de parafusos | 6.5.6 | WS:152 | Considera só a primeira coluna, com Cts = 1,0 (a norma daria Ant maior com Cts = 0,5) nas geometrias usuais |

## 3. Só texto ou informação

| # | Item | Cláusula | Onde | Observação |
|---|---|---|---|---|
| T1 | Texto "recomendado 2,7 db" | 6.3.9 | Conn:371 | Invertido: 2,7 db é o mínimo e 3 db o recomendado |
| T2 | A490 sujeito a tração exige protensão inicial | 6.3.1-b | nenhum aviso (`design/Connections.cpp:208` só tabela o grau) | Falta aviso quando há tração e o grau é A490 |
| T3 | Compatibilidade metal de solda × metal-base | Tab. 8 | não verificada | `fw` é informado pelo usuário |
| T4 | Chapas de enchimento | 6.5.7 | só no atrito | Sem redução nas ligações por contato |
| T5 | Interação cortante + flexão na chapa/tala de cisalhamento e flexão na seção com furos | 5.4 / 6.5 | Shear:194; WS:197 | Verificações isoladas; a norma não dá fórmula específica em 6.5 |
| T6 | Mesa do pilar: p = 3,5b supõe bordas e fileiras vizinhas afastadas | 6.3.5.2 | `design/ColumnFlangeLever.cpp:115` | Hipótese H2 declarada na tela; deixa de valer no topo do pilar (ver I3) |

## 4. O que confere (fórmula igual)

| Verificação | Cláusula | Onde |
|---|---|---|
| Ft,Rd = 0,75 Ab fub/γa2 | 6.3.3.1 | Conn:351; EP:64 |
| Fv,Rd 0,45/0,56 | 6.3.3.2 | Conn:311 |
| Pressão de contato e rasgamento (1,2/1,5; 2,4/3,0) | 6.3.3.3 | Conn:339-347 |
| Tração + cisalhamento | 6.3.3.4 | Conn:356 |
| Pega longa e ligação longa | 6.3.7, 6.3.8 | Conn:304, 313 |
| Atrito (ELU e ELS) | 6.3.4 | Conn:430-455 |
| Furo-padrão (Tab. 14) e valores da Tab. 16 | 6.3.6, 6.3.11 | Conn |
| Efeito de alavanca: δ, α, β e espessuras | 6.3.5.2–6.3.5.4 | `design/ColumnFlangeLever.cpp:20-50` e `checkPrying` (as divergências são nos dados b e p: I4, I5) |
| Filete (metal da solda), centro instantâneo de rotação, perna mínima (Tab. 11) | 6.2.5, 6.2.6.2.1 | Shear:219-245; WS:167-175 |
| Escoamento e ruptura por tração, compressão e cisalhamento de elementos de ligação | 6.5.3–6.5.5 | Shear:180-205; WS:188-206 |
| Colapso por rasgamento (linha única) | 6.5.6 | Shear:47-62 |
| Estados-limite locais (fórmulas) e cisalhamento do painel | 5.7.2–5.7.7 | `design/SupportChecks`, `checkColumnPanel` |
| Espessura do enrijecedor | 5.7.9.5-b | EP:204 |
| Força mínima de 45 kN | 6.1.5.2 | `ConnectionService::minimumForceApplies` |

## 5. Contagem por impacto

- Inseguro: **12** (I1–I12).
- Conservador: **6** (C1–C6).
- Só texto/informação: **6** (T1–T6).
- Conferem: 14 grupos (seção 4).

Fora do escopo, visto de passagem: na chapa de extremidade flexível (`design/FlexEndPlate.cpp:82-88`) a área líquida e o bloco usam o furo dh, sem os 2 mm de 5.2.4.1-a.

## 6. Propostas de correção (nenhuma aplicada)

Ordem sugerida: I1, I2, I3, I7, I9, I6/I8, I4/I5, I10/IM-14, I11, I12.

| Item | Proposta | Diff esperado no golden |
|---|---|---|
| I1 | No 147, não forçar `supType = 0`; aplicar 5.7 com a geometria do pilar (já existe `supportMember`) | Novas linhas `chk Apoio: …` e `Painel de alma …` nos blocos do tipo 147; campos de pilar entram na contagem `campos` do 147 |
| I2 | Trocar a demanda para `bs + tw/2` | Nenhum nos casos gravados (não há bloco com enrijecedores) |
| I3 | Ler `supEnd` no tipo 7 | **Decisão necessária** sobre o valor quando a chave falta: nos tipos 0 e 1 a ausência vale 1 (extremidade, `ConnectionService.cpp:1213`), e a mesma regra mudaria os blocos do tipo 7; com ausência = 0 (intermediária) os números atuais se mantêm, mas a ligação de topo em arquivo antigo continua sem aviso |
| I4, I5 | b até a face e p com os tetos | Linhas de alavanca dos tipos 7, 135 e 147 mudam (resistência e texto) |
| I6, I8 | Novas verificações 6.5.5/6.5.6 | Novas linhas nos tipos 0, 1, 7, 135, 147, 152 e talas |
| I7 | Aproveitar também as linhas "Distancia" nas cantoneiras | Novas linhas nos tipos 1 e 152 |
| I9 | Duas regras de detalhamento na tala soldada | Novas linhas nos tipos 101, 105, 112, 115 |
| I11 | Verificar o maior passo; t = menor parte ligada | Texto e razão de "Espacamento maximo" |

Todas exigem autorização para regravar o golden, exceto I2 (a confirmar com a suíte) — e mesmo I2 precisa de teste novo com enrijecedores.

## 7. IM-14: solda dos enrijecedores do pilar — não implementada

5.7.9.1 a 5.7.9.3 exigem que a solda enrijecedor–mesa carregada resista à diferença entre a força solicitante e a resistente, e que a solda enrijecedor–alma transfira essa diferença. A conta de 6.2 é conhecida, mas **falta o dado**: `EndPlateInput` só tem `continuityPlates`, `stiffenerThickness` e `stiffenerWidth` (`design/EndPlateConnection.h:53-55`). Não há perna de solda nem recorte do enrijecedor.

Para implementar é preciso:

1. dois campos novos (perna da solda na mesa e na alma do pilar), sem valor presumido;
2. decidir o que acontece com arquivos antigos que têm enrijecedores e não têm o dado: a linha de solda ficaria NÃO VERIFICÁVEL (⊘), o que **muda o veredito** desses arquivos;
3. regravar o golden: `### legado tipo 7 campos 45` passaria a `campos 47` (os tipos 135 e 147 não recebem os campos se as chaves começarem com `cont`).

Como altera o golden, a regra da rodada manda parar: **aguarda autorização**.

## 8. Estado das correções

As seções 1 a 7 descrevem o programa **na data da conferência**. O que mudou depois está abaixo.

### Corrigidos

| Item | O que passou a valer | Commit |
|---|---|---|
| I1 | Pilar do 147 verificado por 5.7, por combinação, com painel e normal do equilíbrio do nó. Pilar reprovado: ficha e memorial dizem que o 147 não oferece enrijecedor nem reforço | fe15187, d2beca6, 8189179 |
| I2 | Largura do enrijecedor: bs + tw/2 ≥ bf/3 (chapa de extremidade) | 85a46aa |
| I2, mesmo erro nos enrijecedores de vigas | `design/StiffenerDesign.cpp`: b + tw/2 | 312d8c3 |
| I3 | Tipo 7 lê `supEnd`; sem a chave vale extremidade, com aviso | 420ace6 |
| I3, mesma regra nas ligações de momento (143–146) | Campo no formulário; sem a chave vale extremidade, com aviso. No golden mudou só a contagem de campos | f6e45ed |
| I4, I5 | b até a face, sem desconto da solda; p com os tetos de 1,75b. Muda também o Mj,Rd de nível C (NBR) da curva momento–rotação (casos C08–C12) | 00e2c3e |
| I6 | Cisalhamento (6.5.5) e rasgamento (6.5.6) da chapa de extremidade | d9d1ca3 |
| IM-14 (soldas, parte do I10) | Dois campos de perna sem valor presumido; sem eles, não verificável. C11 do momento–rotação perde o nível C por isso | 4d31f55 |
| Fora da lista | Escolha da combinação: uma verificação não verificável já não esconde a reprovação de outra combinação (chapa de extremidade, emenda, base, tubular) | 48a6199 |

### Prontos e parados: aguardam autorização para regravar o golden

Cada um está num `git stash` local, com teste.

| Item | Por que parou | Tipos que mudariam |
|---|---|---|
| I7 | A seção 6 omitiu os tipos 162 e 163, que reaproveitam a cantoneira dupla | 1, 152, 162, 163 (+14 linhas cada, todas atendidas nos padrões) |
| I9 | A seção 6 omitiu os tipos 106 e 116 | 101, 105, 106, 112, 115, 116 (+4 linhas cada) |
| I11 | Muda muito mais que "texto e razão do espaçamento máximo": a distância máxima à borda também muda, e são 19 tipologias | 102–104, 107, 108, 111, 113, 114, 125, 131, 136, 143, 145, 146, 148, 161, 164, 165 e o legado 3 (nenhuma passa a reprovar nos padrões) |
| T1 | A seção 6 não lista diff para o T1; o texto aparece em 32 tipologias | 32 |

### Não feitos

| Item | Situação |
|---|---|
| I8 | Não implementado: a função da cantoneira dupla é compartilhada com 162 e 163 (e a da alma com a ligação de momento), e falta decidir qual altura de alma usar |
| I10 | Só as soldas (IM-14). Falta o dimensionamento por 5.2 (área líquida) e a flambagem por 5.7.9.4 na chapa de extremidade |
| I12, C1–C6, T2–T6 | Fora do pedido |

### Mesmo defeito de escolha de combinação, ainda presente

`ConnectionCatalogComposite.cpp`, `ConnectionCatalogMoment.cpp`, `ConnectionCatalogSplices.cpp` (flange tubular), `ConnectionCatalogTruss.cpp` e o laço de proposta de `ConnectionService.cpp` escolhem a combinação por `worstRatio`, que devolve um valor sentinela quando há verificação não verificável: nesse caso só a primeira combinação é considerada. **Lado inseguro; aguarda decisão** (são outras tipologias).
