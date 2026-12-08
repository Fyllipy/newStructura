# Fase 10 — método dos componentes: o que foi conferido, feito e o que falta

Data: 04/12/2026 (revisto na rodada das bases). Estado: componentes de rigidez das **bases** implementados e testados; MEF das bases executado; **portão fechado; nenhuma tipologia nova liberada**.

## Regra de liberação

Sj,ini, curva M–θ, classificação e comparação com o requerido só são liberados para uma tipologia depois de o modelo ser **validado contra referência independente** (exemplo resolvido publicado, com 5 % de tolerância, ou MEF, com 20 %). Sem modelo validado, o requerido continua ⁇. Não há calibração para passar em teste.

A rigidez usa o método da EN 1993-1-8:2005 como **método complementar**; a resistência segue a NBR 8800:2024. A ficha, a aba Classificação e o memorial exportado declaram isso quando há curva M–θ.

## Correção de um diagnóstico anterior (base JRC 2.3.7)

A versão anterior deste plano afirmava que o exemplo 2.3.7 (JRC / F. Wald, base engastada) era inconsistente no Sj,ini. **A afirmação estava errada.** O erro foi meu: na Tabela 6.12 da EN, N é positivo na tração, então a compressão de 500 kN dá e = M/N **negativo** (−220,4 mm); eu havia usado e positivo.

| Conta | Sj,ini (kN·m/rad) | Diferença para o publicado (37 902) |
|---|---|---|
| Tabela 6.12, e = −220,4 mm, com os arredondamentos do autor (kt = 2,4; kc = 15,5) | 37 913 | 0,0 % |
| Tabela 6.12, e = −220,4 mm, sem arredondar | 37 444 | −1,2 % |
| Conta anterior (e positivo, errada) | 21 575 | −43 % |

Os coeficientes publicados (kb = 2,8; kp = 16,0; kt = 2,4; kc = 15,5) e a montagem (z = 252,5 mm; ek = 58,6 mm) também conferem.

O usuário autorizou o exemplo como referência de Sj,ini. O portão exige também os casos MEF dentro de 20 %: com a solda incluída no MEF, (a) e (d), sem tração, ficaram em −22 % e −25 %, e (b), com alavanca, em +57 % (ver `docs/validacao_bases/LEIAME.md`).

## Cláusulas conferidas no texto da EN 1993-1-8:2005

| Assunto | Onde | Observação |
|---|---|---|
| Montagem geral da rigidez, μ e ψ (2,7 para bases) | 6.3.1, equações 6.27 e 6.28, Tabela 6.8 | |
| Componentes a considerar por tipo de junta | Tabelas 6.9 e 6.10 | |
| k1 a k6, k10, k11, k12, k13, k15, k16 | 6.3.2, Tabela 6.11 | k14 = ∞ (já incluído em k13); soldas, mesa/alma da viga = ∞ (notas da tabela) |
| Largura e comprimento efetivos do T-stub em compressão para a rigidez | Tabela 6.11, nota 1 | c = 1,25 tp |
| Alavanca nos chumbadores | Tabela 6.11, nota de rodapé | ocorre se Lb ≤ 8,8 m³ As / (leff tp³) |
| Várias fileiras tracionadas (keq, zeq); método simplificado | 6.3.3, equações 6.29 a 6.31 | |
| Rigidez de bases | 6.3.4, Tabela 6.12 | kT = série de k15 e k16; kC = k13 |
| Braços zT e zC; T-stubs em compressão | 6.2.8.1 a 6.2.8.3, Tabela 6.7; 6.2.5 | |

Fórmulas usadas no código (símbolos próprios; unidades N e mm):

- concreto comprimido: k13 = Ec √(beff · leff) / (1,275 E);
- placa de base na tração: k15 = α · leff · (tp / m)³, α = 0,85 com alavanca e 0,425 sem;
- chumbadores: k16 = β · As / Lb, β = 1,6 com alavanca e 2,0 sem; Lb = 8 d + graute + placa + arruela + metade da porca;
- montagem: Sj = E z² / [μ (1/k₁ + 1/k₂)] · e/(e + ek), com ek = (z₂k₂ − z₁k₁)/(k₁ + k₂), e = M/N (N positivo na tração) e os índices 1 e 2 para os lados esquerdo e direito; sem força normal o fator e/(e + ek) vale 1.

### Conferência componente a componente contra o texto (rodada de fidelidade à EN)

Releitura no texto da EN 1993-1-8:2005 de cada fórmula e da montagem contra `design/JointComponents.cpp`:

| Item | Onde na norma | Programa × texto |
|---|---|---|
| k13, com o coeficiente 1,275 | Tabela 6.11 | sem divergência |
| k15 (0,85 com alavanca; 0,425 sem) | Tabela 6.11 | sem divergência |
| k16 (1,6 com alavanca; 2,0 sem) e Lb | Tabela 6.11 | sem divergência |
| Condição de alavanca Lb ≤ 8,8 m³ As / (leff tp³) | Tabela 6.11, nota de rodapé | sem divergência |
| Montagem: quatro casos de N e e = M/N, ek e e/(e + ek) | 6.3.4, Tabela 6.12 | sem divergência |
| Braço z (zT na linha dos chumbadores, zC no centro da mesa) | 6.2.8.1, Figura 6.18 | sem divergência |

Teste de conta manual: `TestMechanicalDirections::baseComponentsMatchTheHandCalculationOfTablesSixElevenAndTwelve`. Como o programa já conferia, o teste não teve fase vermelha.

**O que o programa não calcula (não é divergência, mas pesa numa liberação):** leff (Tabela 6.6), beff (c = 1,25 tp), m, z e a área do chumbador só existem no teste das bases (`baseStiffnessAgainstTheMefCasesKeepsTheGateClosed`), não no programa. Esse teste usa a distância até a borda no sentido do momento onde a Tabela 6.6 usa a distância lateral e; nos quatro casos os dois valores coincidem. Liberar qualquer dos critérios abaixo exige antes implementar e testar essa montagem geométrica.

## Frente D (05/12/2026): critério A escolhido, restrito a sem tração — preparado, ainda não liberado

Decisão do usuário: critério A (fidelidade à EN), liberando 4, 172 e 173 só sem tração nos chumbadores.

**No programa:** `baseAnchorRowM`, `baseAnchorRowEffectiveLength` (Tabela 6.6) e `baseStiffnessWithoutAnchorTension` (`design/JointComponents`), com guarda de domínio (N de compressão e |M/N| < zC) e sem valor presumido. Nada aparece ainda para o usuário.

**Dois achados que mudam o plano:**
- sem tração, a Tabela 6.12 usa só k13 e z = d − tf. Graute, porca, arruela, m e leff pertencem ao lado tracionado, fora do domínio: o único campo novo necessário é Ec (as dimensões da placa e do pilar já existem ou são verificadas);
- o JRC 2.3.7 (referência do critério A) **tem** tração nos chumbadores: ele confere a montagem completa, não o caso liberado. No domínio liberado a evidência é o MEF (a) −22 % e (d) −25 %.

**Falta, e depende de decisão:**
1. campo Ec nos formulários 4, 172 e 173 (muda a contagem de campos no golden: precisa de autorização);
2. de onde vêm N e M (por combinação) para a guarda;
3. classificação de base (5.2.2.5(2)): exige comprimento e inércia do pilar e saber se a estrutura é contraventada;
4. curva momento–rotação: depende de Mj,Rd de base (Tabela 6.7), ainda sem validação — proposta: mostrar só Sj,ini;
5. declaração na ficha e no memorial e comparação com o requerido.

## Critério de liberação das bases — decisão do usuário (nada foi liberado)

| | A) Fidelidade à EN | B) Precisão contra MEF |
|---|---|---|
| Exigência | exemplo JRC 2.3.7 com diferença ≤ 5 % e componentes conferidos contra o texto | todos os casos MEF com diferença ≤ 20 % |
| Situação hoje | **atende** (−1,2 %; tabela acima), faltando a montagem geométrica no programa | **não atende**: só o caso (c) |
| O que a ficha teria de declarar | método da EN, simplificado, complementar à NBR 8800:2024, com os desvios medidos no MEF listados abaixo | validação contra MEF dentro de 20 % |
| Risco | rigidez até 25 % abaixo ou 57 % acima do MEF; pode mudar a classificação (rígida, semirrígida, rotulada) perto das fronteiras | bases continuam sem rigidez até se achar a causa dos desvios; não se calibra para passar |

Desvios medidos (EN em relação ao MEF com solda, `docs/validacao_bases/LEIAME.md`):

| Caso | Situação | Desvio |
|---|---|---|
| (a) | sem tração nos chumbadores | −22 % |
| (b) | com alavanca | +57 % |
| (c) | com tração, sem alavanca | −0,9 % |
| (d) | sem tração, compressão alta | −25 % |

Nos dois critérios a ancoragem no concreto continua não verificável (⊘).

## Referências independentes disponíveis

| Referência (pasta `normas/`, só leitura) | Cobre | Rigidez? |
|---|---|---|
| JRC 2015, 2.3.7 | base engastada (HE 200 B) | sim, Sj,ini publicado e reproduzido (ver acima) |
| JRC 2015, capítulo 3 | ligação com chapa de extremidade (modelo que já existe) | sim |
| SCI P398, apêndices C, D, E, F | chapa de extremidade, emenda com talas, base, viga–pilar soldada | **não**: só resistência |
| EN 1993-1-8 | — | não traz exemplo resolvido |

Não há, nessas fontes, exemplo utilizável de Sj,ini para perfis T (143) nem para emendas com talas (3, 131, 136, 148). O P398 D.1 é uma emenda com talas calculada só à resistência.

## Resultado por família

| Tipos | Resultado | Motivo |
|---|---|---|
| 4, 172, 173 (bases) | **não validou, continua ⁇**, inclusive no domínio sem tração | JRC 2.3.7: −1,2 %; MEF com solda: (a) −22,2 %, (b) com alavanca +57,3 %, (c) −0,9 %, (d) −25,2 %. Ancoragem continua ⊘ |
| 143 (perfis T) | **não validou, continua ⁇** (só Mj,Rd) | sem exemplo publicado; MEF independente exige parafuso sólido com contato no furo (`docs/validacao_bases/PROTOCOLO_MEF_PARAFUSADAS.md`) |
| 3, 131, 136, 148 (emendas) | **não validou, continua ⁇** | idem; dependem de k11/k12 |
| 0, 1, 101–116, 152 (cisalhamento) | **não validou, continua ⁇** | a EN 1993-1-8 6.3 não dá montagem de rigidez rotacional para essas ligações; sem exemplo publicado; mesma dependência de k11/k12 |
| 161–167 (mistas) | **não validou, continua ⁇** | a NBR 8800:2024 Anexo O (O.2 e O.3.1) dá a rigidez em forma fechada, mas não há exemplo resolvido; a EN 1994-1-1 não está na pasta; um MEF teria de receber a própria lei dos conectores e da armadura |
| 5, 181–186 (tubulares) | **não validou, continua ⁇** | o CIDECT DG9 tem fórmula para T/Y circulares (ver "Fontes de nós tubulares"), sem validação independente na pasta e sem equivalente para RHS ou K; nada implementado |
| 132–134, 137 (emendas à tração) | **sem requisito** | o requisito do projeto é rotacional; nada usa a rigidez axial |

Contagem do seletor: 6 tipologias com resposta mecânica completa (7, 135, 144–147), 1 só Mj,Rd (143), 51 sem modelo — **inalterada**. Golden de resistência e momento–rotação: inalterados pela Fase 10.

## Proposta para as ligações simples (0, 1, 101–116, 152) — decisão Q2 do usuário

**Nada abaixo foi implementado.**

### Como as normas definem "nominalmente rotulada"

| Norma | Definição |
|---|---|
| EN 1993-1-8, 5.2.2.2 | transmite as forças sem desenvolver momentos que afetem de forma adversa as barras ou a estrutura **e** aceita as rotações resultantes das cargas de cálculo |
| EN 1993-1-8, 5.2.2.1 | a classificação por rigidez compara Sj,ini com os limites de 5.2.2.5 (rotulada: Sj,ini ≤ 0,5 EIb/Lb); também se admite classificar com base em evidência experimental, desempenho anterior satisfatório em casos semelhantes ou cálculos apoiados em ensaios |
| EN 1993-1-8, 5.2.3.2 (3) | por resistência: Mj,Rd ≤ 0,25 do momento de resistência total, **desde que** haja capacidade de rotação suficiente |
| EN 1993-1-8, 6.4 | dá capacidade de rotação para juntas **que transmitem momento** em análise plástica (6.4.2(2): t ≤ 0,36 d √(fub/fy) na chapa de extremidade, na cantoneira de mesa ou na mesa do pilar, com a flexão dessa peça governando). Não cobre as ligações de cisalhamento deste grupo. 6.4.2(3): junta governada pelo cisalhamento dos parafusos não deve ser presumida dúctil |
| NBR 8800:2024, 6.1.2.1 (viga–pilar) | rotulada se Si ≤ 0,5 EIv/Lv; Si pela EN 1993-1-8, por ensaios ou por análise numérica |
| NBR 8800:2024, 6.1.2.3 | as ligações usuais, tradicionalmente consideradas rotuladas, **podem ser simuladas** assim na análise, a critério do responsável técnico |
| NBR 8800:2024, 6.1.3 | ligação flexível: considera só as reações compatíveis com a hipótese e deve permitir a rotação da viga simplesmente apoiada sem colapso |

### O que sustentaria "rotulada por detalhamento, declarada pelo projetista"

O fundamento normativo é a NBR 8800:2024, 6.1.2.3: é uma **hipótese de análise assumida pelo responsável técnico**, não uma verificação. Critérios que o programa poderia conferir como condição para aceitar a declaração (cada um precisa ser confirmado numa fonte publicada antes de virar regra; nenhuma das fontes da pasta `normas/` os fixa):

- folga entre a extremidade da viga e o apoio compatível com a rotação de apoio da viga (as mesas não podem tocar o apoio): verificável por geometria, com a rotação calculada do modelo;
- altura da peça de ligação menor que a altura da viga, sem ligar as mesas;
- uma única linha vertical de parafusos (ou duas, com limite declarado);
- peça de ligação fina em relação ao diâmetro do parafuso, para que ela se deforme antes de parafusos e soldas (a EN 6.4.2(2) usa t ≤ 0,36 d √(fub/fy) em outro contexto; guias de ligações simples, como o SCI P358, que **não está na pasta**, dão limites próprios);
- solda com resistência superior à da peça que deve se deformar.

### O que o programa exibiria

- um estado próprio, distinto de ✔: por exemplo "◇ rotulada por declaração (NBR 8800:2024, 6.1.2.3)", com o nome de quem declarou e a data, gravados no arquivo;
- a lista dos critérios de detalhamento conferidos, com o valor de cada um; critério não atendido bloqueia a declaração;
- na ficha e no memorial, a frase: "A rigidez e a capacidade de rotação desta ligação não foram calculadas nem verificadas. A hipótese de rótula é do responsável técnico."

### O que o programa não pode afirmar

- que a ligação "é rotulada" ou "atende à classificação" (não há Sj,ini nem capacidade de rotação calculada);
- que a rotação necessária é suportada sem colapso (6.1.3);
- que momentos secundários são desprezíveis nos parafusos, soldas ou no apoio;
- qualquer coisa quando o requisito do modelo for semirrígido ou rígido: aí a declaração não se aplica.

A declaração não muda o veredito de resistência. Arquivos antigos continuam em ⁇.

## Referências que desbloqueariam a validação

As publicações marcadas com (?) foram citadas de memória ou pela bibliografia de outro texto: **não estão na pasta e o conteúdo não foi conferido**.

Dados mínimos que qualquer ensaio precisa trazer: geometria completa (incluindo soldas e furos), propriedades **medidas** dos aços e dos parafusos, classe e protensão dos parafusos, condições de apoio e de carga, curva M–θ com a definição da rotação e o valor de Sj,ini (ou pontos suficientes para obtê-lo).

| Família | O que buscar | Tipo | Dado específico necessário |
|---|---|---|---|
| Bases 4, 172, 173 | Jaspart, J.-P.; Vandegans, D., "Application of the component method to column bases", J. Constr. Steel Res., 1998 (?); Wald, F.; Sokol, Z.; Jaspart, J.-P., "Base plate in bending and anchor bolts in tension", HERON, 2008 (?) | ensaio | base sem tração e base com placa fina: espessura e resistência medidas do graute, Ec medido, curva M–θ sob N constante, aperto dos chumbadores |
| 143 (perfis T) | Swanson, J. A.; Leon, R. T., "Bolted steel connections: tests on T-stub components", J. Struct. Eng. ASCE, 2000 (?); tese de Swanson, Georgia Tech, 1999 (?) | ensaio | curva força × abertura do T e deslizamento dos parafusos da mesa da viga; protensão |
| 143 e emendas (k11/k12) | Rex, C. O.; Easterling, W. S., "Behavior and modeling of a bolt bearing on a single plate", J. Struct. Eng. ASCE, 2003 (?) | ensaio + modelo | rigidez por contato em um furo, para conferir k12 |
| Emendas com talas (3, 131, 136, 148) | ensaio de viga com emenda por talas de mesa e alma sob momento constante | ensaio | rotação relativa na emenda, folga real dos furos, escorregamento; exemplo resolvido com Sj,ini serviria como conferência de implementação |
| Cisalhamento com chapa (0, 101–116) | Astaneh-Asl, A.; Call, S. M.; McMullin, K. M., "Design of single plate shear connections", AISC Eng. J., 1989 (?) | ensaio | rotação × momento no apoio e rotação máxima sem ruptura |
| Cantoneiras (1, 152) | Kishi, N.; Chen, W. F., "Moment–rotation relations of semirigid connections with angles", J. Struct. Eng. ASCE, 1990 (?) | modelo analítico + ensaios compilados | Rki com exemplo numérico e a faixa de validade |
| Ligações simples (rotulada por detalhamento) | SCI P358, "Joints in steel construction: simple joints to Eurocode 3" (?) | guia com exemplos | critérios de detalhamento e capacidade de rotação assumida |
| Mistas (161–167) | EN 1994-1-1, Anexo A; ECCS TC11, "Design of composite joints for buildings", 1999 (?) | norma + exemplo resolvido | Sj,ini com armadura, conectores e chapa, passo a passo |
| Tubulares CHS T/Y (186) | Efthymiou, M., "Local rotational stiffness of unstiffened tubular joints", Shell, 1985 (?) — a fórmula está reproduzida no CIDECT DG9 (ver abaixo) | modelo paramétrico (MEF) | ensaio independente para validar a fórmula na faixa de uso |
| Tubulares K/N (181–185) | Fessler, Mockford e Webster, Proc. ICE, parte 2, 1986 (?), flexibilidade de nós CHS; Czechowski e outros, fórmulas de flexibilidade para treliças de RHS (?) (referências 37, 38 e 84 da tese da pasta) | modelo paramétrico + ensaio | expressões completas, faixa de validade e um exemplo numérico |

## Fontes de nós tubulares lidas nesta rodada

- **CIDECT DG9** (`normas/DG 9 english.pdf`; é o CIDECT, de Kurobane, Packer, Wardenier e Yeomans, não o AISC). **Há fórmula de rigidez com exemplo numérico**, para nós T e Y **circulares** sem reforço (eqs. 6.2 e 6.3, p. 56, de Efthymiou 1985): `Cb,ip = 1,3 E (dc/2)³ β^(2,25+γ/125) γ^−1,44 / sin^(β+0,4)θ` e a análoga fora do plano. Dados: diâmetro e espessura do banzo, diâmetro da diagonal e ângulo; γ = dc/(2 tc), β = db/dc. Validade: 0,3 ≤ β ≤ 0,8; 10 ≤ γ ≤ 30; 0,3 ≤ τ ≤ 0,8; 35° ≤ θ ≤ 90°. Exemplo na seção 6 (p. 85–86): banzo 298,5 × 10, β = 0,8, resultado 10 890 kN·m/rad. O exemplo aplica a própria fórmula: serve para conferir a implementação, **não** é validação independente. Para RHS o guia declara que não há fórmulas (exemplo 2, p. 89, estima por gráficos).
- **Tese** (`normas/Joint_Flexibility_in_Rectangular_Hollow-1.pdf`, Saidani, Nottingham, 1991): monta matrizes de rigidez de nós de RHS por MEF para duas treliças específicas (T1 e T2). **Não dá fórmula de Sj,ini nem exemplo resolvido generalizável**; cita as fórmulas de Czechowski e outros, que compara com o próprio MEF (diferenças de +14 % a +45 % em deslocamentos locais). Foram lidas as páginas de texto; as páginas de figuras e de tabelas só têm legenda legível na extração.
- **PDF só de imagem** (`normas/toaz.info-cidect-1-pr_…`): é uma prévia de 22 páginas do CIDECT DG1 (2ª edição): capa, sumário e capítulos 1 a 3.2. Não há `tesseract` na máquina; as páginas foram renderizadas e lidas visualmente. Não contém fórmula de rigidez.

## Para retomar

1. Bases: referência **experimental** para base sem tração e para base com placa fina (o MEF desta pasta não abriu nem o domínio restrito). Depois: campos de entrada (graute, porca, arruela, Ec), guarda de domínio testado, 4 chumbadores apenas (Tabela 6.6), Mj,Rd pela Tabela 6.7 (ainda sem validação própria: no JRC 2.3.7 a conta publicada difere da Tabela 6.7), critério de classificação de base (5.2.2.5(2)) e passagem de N e M à resposta mecânica.
2. Parafusadas ao cisalhamento: ensaio publicado de ligação por talas e MEF com parafuso sólido.
3. Mistas: um exemplo resolvido do Anexo O ou a EN 1994-1-1 com exemplo.
4. Q2 (ligações flexíveis) continua aberta.

## Fora desta rodada (registro)

Treliça (121–125), gusset (2), pino (191, 192), formado a frio (6) e capacidade de rotação.

## Rodada de 06/12/2026 — pedido "Fase 10: modelo mecânico", avaliação por família

Regra aplicada: tipologia só mostra resposta mecânica depois de validada contra referência independente (exemplo publicado ≤ 5 % ou MEF com método provado ≤ 20 %, **3 casos distintos**). Nada foi calibrado; nenhum golden de resistência mudou; as 6 completas (7, 135, 144, 145, 146, 147) não foram tocadas.

### 1. Bases 4, 172, 173 — Mj,Rd (EN 6.2.8.3, Tabela 6.7) e curva M–θ no domínio sem tração: **não validou, continua só Sj,ini**

Achado novo desta rodada (leitura do texto do SCI P398, Apêndice E, Exemplo E.1, folhas 4 e 5, em `normas/`): o único exemplo publicado de **resistência** de base na pasta tem as duas situações com **tração nos chumbadores** (situação 1: N_L,f = +182 kN de tração, com M = 350 kN·m e N = −2000 kN; situação 2: +1007 kN). O JRC 2.3.7 também tem tração (ver acima). Ou seja:

| Fonte | Domínio | Serve para o domínio liberado (sem tração)? |
|---|---|---|
| JRC 2015, 2.3.7 | com tração | não |
| P398, E.1, situação 1 | com tração (esquerda tracionada, 182 kN) | não |
| P398, E.1, situação 2 | com tração (1007 kN) | não |
| MEF (Mecway, linear) | sem tração | só para **rigidez** (desvios −22 % e −25 %, fora dos 20 %); não dá Mj,Rd, que exige escoamento e contato não linear |

Sem nenhum caso publicado no domínio sem tração, a curva M–θ do domínio liberado ficaria sem Mj,Rd validado. Implementar a Tabela 6.7 completa e validá-la nos três casos **com** tração (JRC 2.3.7, P398 E.1 s.1 e s.2) é possível, mas liberaria Mj,Rd num domínio que o dono **não** liberou e que tem rigidez com desvio de +57 % no MEF (caso b). Estimativa: mais de uma semana humana (T-stubs em tração e compressão, Tabelas 6.6 e 6.7, guarda de domínio, três casos, testes e ficha). **Não iniciado; passou-se à família seguinte.**

### 2. Tipo 143 (perfis T) — rigidez do T-stub (k4/k5): **não validou, continua só Mj,Rd**

Não há exemplo publicado de Sj,ini para perfil T na pasta. O MEF independente exige parafuso sólido com contato no furo (`docs/validacao_bases/PROTOCOLO_MEF_PARAFUSADAS.md`) e o método ainda não foi provado reproduzindo o Sj,ini do tipo 7 com esse modelo de parafuso. Estimativa: > 1 semana. **Não iniciado.**

### 3. Emendas com talas (3, 131, 136, 148): **não validou, continua ⁇**

Mesma dependência de k11/k12 (contato do parafuso) e mesma falta de exemplo publicado (P398 D.1 é só resistência). Estimativa: > 1 semana. **Não iniciado.**

### 4. Mistas 161–167: **não validou, continua ⁇**

NBR 8800:2024, Anexo O (O.2 e O.3.1) dá a rigidez em forma fechada, mas não há exemplo resolvido na pasta nem a EN 1994-1-1. Um MEF teria de receber a lei dos conectores e da armadura. Estimativa: > 1 semana. **Não iniciado.**

### 5. Tubulares circulares T/Y (CIDECT DG 9) — tipo 186: **não validou, continua ⁇**

O DG 9 tem a fórmula (eqs. 6.2 e 6.3) e **um** exemplo numérico; a regra pede 3 casos distintos, e o MEF de nó tubular (casca) para os outros dois não está provado. Estimativa: > 1 semana. **Não iniciado.**

### 6. Emendas à tração (132–134, 137) e demais: **sem requisito** (o requisito do projeto é rotacional).

### 7. Ligações simples (0, 1, 101–116, 152) — Q2: **não implementado** ("rotulada por declaração" não foi feita; estado registrado acima).

### Contagem

Tipologias com resposta mecânica completa: **6** (7, 135, 144, 145, 146, 147) — **inalterada**. Só Mj,Rd: 1 (143). Só Sj,ini no domínio sem tração: 3 (4, 172, 173; critério A, já em produto). Sem modelo: 51. O CSV `AUDITORIA_MATRIZ_TIPOLOGIAS.csv` e o seletor não mudaram porque nenhuma tipologia mudou de estado.

### O que destravaria cada item (pedido ao usuário)

1. Bases: um ensaio ou exemplo publicado de base **sem tração** com Mj,Rd e Sj,ini (as referências (?) da tabela abaixo não estão na pasta), **ou** a decisão de liberar também o domínio com tração (aí valem JRC 2.3.7 e P398 E.1 s.1 e s.2 para a resistência, e o desvio de rigidez de +57 % precisa de decisão).
2. 143 e emendas: o protocolo de MEF com parafuso sólido provado, ou um ensaio publicado.
3. Mistas: um exemplo resolvido do Anexo O.

## Atualização de 06/12/2026 (G2 e G7): referências novas e o que cada uma cobre

Detalhe e premissas: `docs/validacao_mcalclig/REFERENCIAS_PUBLICADAS.md`. **Nenhuma tipologia mudou de estado; as 6 completas continuam 6.**

| Referência (pasta `normas/`) | Cobre | Rigidez? | Situação |
|---|---|---|---|
| Oliveira 2015 (`290.pdf`), ex. 3, 6.4 | base com tração (6 espessuras, 3 chumbadores por lado): FT,Rd, FC,Rd, Mj,Rd, modo de falha | **Sj,ini descartado**: o valor publicado é a inclinação das curvas do próprio autor (método dele); a EN dá 71–84 % abaixo | resistência reproduzida **sem inferência** em ≤ 1,2 % (FC t = 31,75: +15,6 %, diverge); modos corretos com nb = nº de chumbadores; **Sj,ini não vale como evidência** |
| CBFEM book (Wald et al., 2021), 10.3 | base HEB 240 (ensaio Bajer 2014: Sj,ini medido 10 MNm/rad; CM 29), SHS 150×16 (CM 29; CBFEM 10,4) | sim (CM, CBFEM e ensaio) | **o ensaio dá rigidez menor que a da EN**; não reproduzido (dados incompletos / perfil tubular) |
| CBFEM book, 10.1 e 10.2 | soldada IPE 400/HEB 300 (Sj,ini 74,3) e chapa de extremidade IPE 330/HEB 200 (40,2) | sim | 10.1 conferido à mão (+0,3 %); sem teste no programa; 10.2 geometria só em figura |
| CBFEM book, 5.7 | chapa com 4 parafusos por linha (ensaios Samaan 2017) | não (resistência) | CM do livro 18–64 % abaixo do ensaio; alerta para o tipo 7 com 4 por linha |
| Gerdau 2018 (NBR 8800:2008), cap. 3–12 | catálogo de resistências e exemplos (inclui bases PBE, 143, 144, 136, mistas) | não | **ainda não usado** |
| Leissmann 2017, Gonçalves 2014, Maggi 2000 | chapa de extremidade (Sj,ini, Mj,Rd por espessura; com/sem enrijecedor; MEF e ensaios) | sim | **ainda não usados** (tabelas em imagem) |
| TCC UFJF 2025 | viga-pilar flexível e rígida pela NBR 8800:2024 | não | fonte secundária; **ainda não usado** |

**Continuam sem referência de rigidez:** perfis T (143), emendas com talas (3, 131, 136, 148), mistas (161–167) e tubulares (5, 181–186; a CIDECT DG 9 cobre só T/Y circulares). O CBFEM book (cap. 7) traz nós tubulares CHS/RHS, **não lidos por inteiro** nesta rodada.

**Código preparado e desligado (compilado e testado: `TestBasePublishedExamples`, 10 slots; linhas de evidência 24 validado / 11 diverge documentado / 3 não avaliado):** `baseTensionTStubResistance`, `baseCompressionTStubResistance`, `baseMomentResistanceTensionCompression` (Tabela 6.7, só a linha esquerda tracionada / direita comprimida). Falta para uma liberação: guarda de domínio com tração, campos Ec, graute, porca, arruela e comprimento do chumbador, curva M–θ, as outras linhas da Tabela 6.7 e o aviso do ensaio na ficha e no memorial.

## Atualização 06/12/2026 (rodada J/G4a)

- **Bases:** nb da alavanca explícito; resultado do Oliveira depende da leitura de nb (6 de 6 com nb = nº de chumbadores, 4 de 6 com a literal); nenhuma fonte fixa nb. Área do chumbador: EN (391 mm²) e NBR (0,75 Ab) dão o mesmo valor (+1,2 %). Nada liberado.
- **Manual Gerdau, bases (tipo 4, só compressão/flexão):** PBR 12 casos e PBE 21 pontos reproduzidos pela fórmula do manual (placa: ≤ 0,2 %; 2 casos de concreto +4 %; 3 pontos do PBE sem explicação). A NBR 8800:2024 dá +20 % de tensão admissível na placa; a diferença não foi atribuída à edição. Ancoragem no concreto continua ⊘.
- **Continuam sem referência de rigidez:** 143, emendas com talas, mistas e tubulares.
- **Próxima rodada:** G3 (Leissmann, Gonçalves), G5 (UFJF), G7 (restante) e as famílias LT/LMTS, LMPA, LMSS, EP, LCPP/LCSP, LCHE, LCHS, LMMI do manual.

## Atualização rodada K
Bases 4, 172 e 173: **resistência (Mj,Rd, FT,Rd, FC,Rd) com tração nos chumbadores liberada no domínio restrito** (BaseResistanceService; 2 chumbadores por fileira, 4 no total, N ≤ 0, concreto ≤ 55 % de FC,Rd). Sj,ini e curva M–θ com tração desligados. Pendências: G3 (Leissmann, Gonçalves), 10.2 do CBFEM, G5 (UFJF), famílias do manual Gerdau, golden numerics.txt (contagem de campos das 3 bases +3 e linhas de barras divergentes no HEAD: aguardam autorização/investigação).

## Atualização rodada L/M (06/12/2026)
- **L3:** o limite de 55 % de FC,Rd das bases com tração é empírico e **não se sustenta** em outros 5 perfis do Manual Gerdau PBE (12 de 19 pontos contra a segurança, até +59 %); domínio **não alterado**, decisão do dono pendente. Ver `REFERENCIAS_PUBLICADAS.md`, seção L3.
- **L4:** CBFEM 10.1 decomposto: k2/k3 dependem da dimensão da solda em beff; Mj,Rd do produto concorda com o CBFEM do livro (+0,5 %) e fica +7,6 % acima do CM; nada ajustado.
- **M (mistas, emendas e tubulares):** inventário de 9 documentos e casos por família em `REFERENCIAS_PUBLICADAS.md` (M1, M2). Estados inalterados: mistas 161–167, emendas 3/131/136/148 e tubulares 181–186 continuam ⊘; contagem de tipologias com resposta mecânica completa: **6** (inalterada). Esforços estimados: mistas 4 a 6 dias (+3 a 5), emendas com talas ≥ 10, tubulares CHS T/Y 5 a 10. Critério proposto para ensaios: decisão do dono.

## Atualização rodada N1 (06/12/2026)
A liberação do Mj,Rd das bases com tração (rodada K) está **DESLIGADA** por decisão do dono: **não liberado: 12 de 19 pontos contra a segurança no PBE (L3)**. Nenhum recorte do domínio; a causa está em investigação (N2). Ponto de controle único: `BaseResistanceService::releasedToUser`. Contagem de tipologias com resposta mecânica completa: 6 (inalterada).

## Frente O (modelos desligados): escopo levantado, nada implementado (rodada N)
- **O1, tipologia 143 (perfis T parafusados):** hoje `NbrResistanceOnly` (resistência pela NBR 8800, 6.3.5, `ColumnFlangeLever`); o núcleo EN de T-stub existe em `src/design/TStub.h`. O exemplo do manual Gerdau (cap. 8, p. 159, W310x44,5; T de W460x68 com Lt = 170: Td = 301 kN, Cd = 372 kN) é **consulta de tabela** (tabelas LT/LMTS, p. 162–186, geometria na figura de cada página): reproduzi-lo exige ler a tabela e a figura (p. 177 e 182) e comparar com a resistência do T pelo texto de 2024. Sj,ini de 143: **sem fonte independente de rigidez** (plano, seção 2) → continua ⁇; só a resistência pode avançar. Esforço: resistência 2 a 3 dias; Sj,ini ≥ 1 semana (k4/k5 de dois T-stubs + k10 + k11/k12 sem fonte).
- **O2, emendas com chapa de extremidade:** confirmar no catálogo quais de 3, 131, 136, 148 são chapa de extremidade; Yılmaz é rigidez do sistema (kN/mm) com M6 em escala reduzida: conversão para Sj,ini só com o modelo de viga do ensaio (3 a 4 dias). Com talas: ⊘ (k11/k12, ≥ 10 dias).
- **O3, mistas (161–167):** Anexo O já implementado; falta extrair entradas dos ensaios de Tristão e Bessa (4 a 6 dias).
- **O4, tubulares:** resistência pelo cap. 7 da EN e NBR 16239 com os casos da Silva 2012 (5 a 8 dias); rigidez T/Y ⊘.
- **O5, famílias do manual Gerdau:** levantamento de tabela de exemplos resolvidos pendente (2 dias).
Nenhuma família nova foi ligada ao usuário nem tem código novo; contagem de tipologias com resposta mecânica completa: **6**.

### O1 (143): leitura da tabela LT do manual Gerdau (p. 177, T de W460), rodada N
Lida a página renderizada (tabela e figura). Dados impressos: T de W460x52 a x106, Lt = 140 a 230 mm, parafusos A325N de ø3/4″ a 1″, X, Y, e = 51, s = 100, G (85 a 100), Ht (225 a 234 = d/2 do W) e A (74 a 83), com Td e Cd tabelados (p. ex. W460x68, Lt = 170: Td = 301, Cd = 480). **Não reproduzido: dado do caso insuficiente.** Não está impresso (a) quais parafusos a coluna "Paraf. ø" e as cotas e/s/X/Y descrevem (haste do T sobre a mesa da viga ou mesa do T no pilar: com e = 51 e s = 100 a largura 202 mm cabe na haste, Ht = 229, e não na mesa do T, bf = 154); (b) o número e o gabarito dos parafusos tracionados da mesa do T (G é o único gabarito que poderia ser deles); (c) o furo, a classe do aço do T e as arruelas. Inventar esses parâmetros seria calibrar. Próximo passo: ler as fórmulas do item 8.4 (p. 160–161, NBR 8800:2008, 6.3.5) e a figura ampliada para fixar a geometria, e só então comparar com a resistência do T pelo texto de 2024 (2 a 3 dias). Sj,ini de 143 continua ⁇. Nenhum código novo.

### O3 (mistas 161–167): entradas de Tristão levantadas, reprodução pelo Anexo O NÃO possível, rodada N
Tristão 2006, cap. 4 (PDF p. 116–121): viga IPE 300, pilar HEA 200, cantoneiras de assento e alma com parafusos M20 8.8 (variante `AnglesWeb` do Anexo O), laje 750 × 100 mm, 8 barras ø12 (6 contornam o pilar, 2 soldadas à mesa), **5 conectores do tipo cantoneira** (conexão total), ensaios sem axial (CJUMF0-1, CJSMF0-1) e com 30 % e 50 % de Ag·fy no pilar (CJSMF30-1, CJUMF30-1, CJUMF50-1). Resultados: Tab. 7.4 (PDF p. 218).
**Por que não reproduzido (⊘ LIMITE DO MÉTODO, sem inventar parâmetro):**
- Os conectores são **cantoneiras 80×40×8** (curva força–deslizamento na Fig. 5.3 da tese); o Anexo O da NBR 8800:2024 (O.2.4.1) dá kr para **pinos com cabeça** (`StudInput`/Tabela O.2.4.1). O produto aceita `krOverride`, mas a tese não imprime o kr do conector cantoneira como número (só a curva, em figura).
- Dimensões e furação das cantoneiras (Fig. 4.5), detalhe da laje (Fig. 4.3) e resistências medidas (Tab. 4.3) estão em figura/tabela ainda não extraídas; as resistências do concreto e do aço **medidas** diferem das nominais do Anexo O.
- Os ensaios com força axial (CJSMF30-1, CJUMF30-1, CJUMF50-1) estão **fora** do Anexo O (⊘ LIMITE DO MÉTODO; o EC3 da tese também o ignora: 1,55×).
- Bessa (pavimento tipo) depende do modelo global de pórtico; Duarte (slim-floor com chapa de extremidade) não traz a geometria (tese [1] fora da pasta).
**Reproduzível, em tese:** só CJUMF0-1 e CJSMF0-1 (sem axial), e só se o kr do conector cantoneira for lido da Fig. 5.3 (decisão do dono: leitura de curva em figura como entrada). Esforço: 3 a 4 dias. Nenhum código novo, nada ligado ao usuário.

## Decisões do dono (rodada P, 06/12/2026)
- **Bases com tração:** liberação segue DESLIGADA. A **H2** (flexão da placa na face da mesa, largura bf) fica **candidata à religação**, sem aplicar ao produto, a decidir quando houver pelo menos 3 casos independentes do manual Gerdau dentro do domínio (hoje 0).
- **Mistas (161–167): sem caminho curto de liberação:** 2 ensaios sem axial de uma só fonte (Tristão); kr do conector cantoneira só em figura (não usar leitura de curva como entrada); o Anexo O não cobre força axial no painel da alma nem laje *slim-floor*. **Destravaria:** valores do kr impressos (ou outra fonte de ensaios sem axial). Esforço: 3 a 4 dias após o dado; fonte adicional independente: +3 a 5.
- **Ordem da Frente O:** O4 → O2 → O1 → O5. Modelos novos desligados do usuário (flag por família, padrão desligado), golden existente intocado (resultados em `src/tests/golden/modelos_desligados.txt`), nada calibrado.
- **Pendentes:** O3, O5, L6 (Leissmann/Gonçalves e 10.2 do K5).

## P3 / O2: emendas com chapa de extremidade (rodada P)
**(a) Catálogo (`ConnectionCatalog.cpp`):** a emenda de viga com chapa de extremidade é a **135** ("Emenda de vigas I com chapa de topo", linha 232), que **já tem resposta mecânica completa** (uma das 6 liberadas: 7, 135, 144–147) e já reaproveita os componentes das tipologias 144–147. **131** (emenda entre perfis U, talas de mesa e uma de alma), **136** (emenda de pilares, talas de mesa e de alma) e **148** (viga–pilar com talas fora do nó) são **com talas**. A **3** não tem entrada própria no catálogo atual (aparece só no plano como emenda com talas). **Premissa do O2 corrigida: não existe emenda com chapa de extremidade fora da 135; não há família nova a implementar nem código novo.**
**(b) Exemplos resolvidos:** o que valida a 135 é o conjunto já registrado (JRC cap. 3, SCI P398 apêndices, CBFEM 10.2 só geometria); nenhum exemplo novo de emenda com chapa de extremidade foi achado além desses.
**(c) Código:** nenhum (ver (a)).
**(d) Yılmaz (2008):** é emenda **com talas** (IPN140, M6 8.8 em escala reduzida), não chapa de extremidade, e dá rigidez secante **do sistema** (kN/mm, Tab. 3.1: 9,31 / 7,59 / 7,47 / 5,08 / 2,96). Converter em Sj,ini exigiria o modelo de viga do ensaio (vão, posição do deslocamento medido, EI do IPN140) e separar o escorregamento dos furos, que a tabela não separa; e o produto **não tem modelo de Sj,ini de emenda com talas** para comparar. **Registro: não reproduzível.**
**(e) Com talas (3, 131, 136, 148): ⊘.** Falta: k11/k12 (contato do parafuso na chapa) com valor impresso ou ensaio de emenda sob momento constante com rotação medida. Esforço: ≥ 10 dias após o dado.

## P4 / O1: tipologia 143, tabela LT do manual Gerdau (p. 177) com as fórmulas 8.4 (p. 160)
Páginas renderizadas e lidas. **Fórmulas impressas (p. 160):** F_R,nf = (δ M_R,d + M_R,d) N_p2 / b'; M_R,d = p t_f² f_y / 4,44; a = (b_f − G)/2; b1 = (b_f − t_w)/2 − a; b' = b1 − 0,5 d; d' = d_b + 0,2; p = menor de p1 = y, p2 = 2 (b1 + 0,5 d), p3 = y/2 + x, p4 = b1 + 0,5 d + x; δ = (p − d')(f_u/1,35) / (p f_y/1,1) ≤ 1; corte dos parafusos 0,4 A_b f_ub N_p1/1,35; esmagamento/rasgamento 1,2 l_f t_wt f_ut N_p1/1,35 e 2,4 d t_wt f_ut N_p1/1,35.
**Cd (compressão/corte da haste):** reproduzido: W 460 × 52, 4 parafusos 3/4" A325N: 4 × 0,4 × 285 × 825/1,35 = 279 kN contra 277 impresso (+0,7 %): Cd é corte dos 4 parafusos da haste (N_p1 = 4), não da mesa.
**Td (tração, W 460 × 52, Y e X da linha):** tentativa com N_p2 = 4, b_f = 152, t_f = 10,8, t_w = 7,6, G = 85, d = 19,05: com f_y = 250 e f_u = 400 MPa dá 143 / 173 / 173 / 173 kN para L_t = 140 / 170 / 200 / 230 contra **139 / 156 / 161 / 162 impressos** (+3 %, +11 %, +8 %, +7 %); com f_y = 345 e f_u = 450 MPa (A572 gr. 50) dá ≈ 179 kN na primeira linha (+29 %).
**Ambiguidade que persiste (registrada, pare):** (i) o aço do perfil T e do parafuso não está impresso na tabela (só "A325N"); (ii) a tabela satura em 162 kN com L_t crescente enquanto a fórmula impressa satura em p2 = 96,4 mm a partir de L_t = 170 (outro estado-limite governa e não está nas fórmulas 8.4 reproduzidas); (iii) b_f do T e t_f vêm do catálogo do perfil W, não da tabela. **Não reproduzido por dado insuficiente; nada calibrado, nenhum código novo.** Sj,ini da 143: ⁇ (sem fonte). Esforço para fechar: obter o aço e o estado-limite adicional (consulta ao fabricante ou ao autor do manual): 1 dia após o dado.

## Decisões do dono e rodada Q (06/12/2026, segunda parte)
- **Tubulares CHS K-gap: NÃO liberar** (1 de 4 casos validado, 1 fonte, nenhum T/Y ou X). Mantém desligado. Bases com tração, mistas, emendas com talas e Sj,ini do 143: seguem desligados/⊘.
- **Prioridade:** reforçar a evidência das tipologias já liberadas (7, 135, 144–147, bases sem tração), depois as famílias do manual Gerdau, depois fechar os tubulares. Nada novo ligado ao usuário; golden existente intocado; nada calibrado.
- **Q1:** Leissmann/Gonçalves fora do domínio do modelo (fileira interna, α da Figura 6.11); 10.2: produto omite Vwp,add (EN 6.2.6.1(4), conservador, não alterado); CM do livro internamente inconsistente (z 285,5 contra 314,5 mm). Q2: exemplos do Gerdau são consultas de tabela; 1 caso reproduzido (LCPP, indicativo). Q3: implementação EN verificada por script independente (0,000 %) e por Silva K3 (−0,3 %); NBR 16239 ausente. Q4: `docs/validacao_mcalclig/MAPA_LIBERACAO.md`.

## Decisões do dono — rodada R (06/12/2026)
- Vwp,add não aplicado; golden das tipologias completas intocado.
- Tubulares CHS: método selecionado = FMM da prEN 1993-1-8:2020 cap. 9 (implementado DESLIGADO em `TubularEn::chsFmm2020`; 33 casos do CBFEM 7.1: implementação ≤ 0,08 %, método ≤ 13,9 % contra o CBFEM). EN 2005 e testes ficam para comparação.
- ⊘ definitivo até fonte nova: mistas, talas, Sj,ini do 143, rigidez de tubulares e de ligações simples.
- Tipologias sem modelo mecânico validado vão para categoria própria na interface (`TypologyCapabilityService::mechanicalModelValidated`); resistência inalterada.

## Decisões do dono — rodada T (06/12/2026)
- **Regra geral:** onde a NBR e a EN divergirem, prevalece a NBR; a EN é método complementar e de comparação.
- Tubulares: método de resistência = NBR 16239:2013 (Tabela 2 implementada, `TubularNbr16239`); prEN 2020 só comparação. Critério de liberação pelo CBFEM (≥ 3 casos no domínio da NBR, cada um ≤ 20 % com mesmo γ, nenhum contra a segurança > 20 %): T/Y atendeu; X e K gap não. A flag do T/Y está desligada à espera de aprovação da mudança de `numerics.txt`.
- R2 bloqueado (cotas dos chumbadores não impressas). R4: T-stub 153,6 contra 174 kN. R5: DG29, baixa prioridade.
- Emendas com cobrejuntas contra o CBFEM 5.2: critério não atendido (7 de 13 acima de +20 % no nominal).

## Decisões do dono — rodada U
- Resistência de CHS T/Y liberada pela NBR 16239 (`TubularNbr16239::releasedTY`): tipos 5 e 186 mudam de caminho (CIDECT → NBR); rigidez, Sj,ini, classe e curva M–θ seguem não liberadas.
- Correção: a 6.1.2 (θ ≥ 30°, g ≥ t1+t2, q/p, t ≥ 2,5 mm, γn = 1,1 para fy > 350 MPa) faz parte do domínio. Com ela: T/Y atende o critério (4 casos); X atende pelos números (15 casos, pior +18,2 %) e **fica desligado por decisão do dono, aguardando nova decisão**; K gap não atende (3 casos no domínio; um com −25,0 %).
- 5.2 (emendas): 13 casos indicativos (suposição da posição dos furos), fora do critério; a NBR é menos restritiva que a EN no esmagamento do furo. 143: leff não impresso; 2 amostras fora de 20 %; desligada.
- Pendências de R3: JRC 2.2.7, 2.1.8, 2.2.6, P398 D.1, CBFEM 4.3, 5.3, 5.5, 5.6.

## Rodada V (resistência tubular X, ligações aparafusadas)
- X circular liberado pela NBR 16239 só para fy > 350 MPa; K/N desligados; K com folga: 3 casos de mesma geometria (t0 varia), falta um terceiro independente dentro de 20 %.
- T/Y sem γn continua dentro de 20 % (pior +15,3 %).
- Goldens: `numerics.txt` (linhas do X 185) e novo `tubular_catalog_explicit_checks_nbr16239.txt`; os demais sem diferença.
- Emenda de viga (P398 D.1) e gusset (JRC 2.1.8 + CBFEM 5.6) NÃO atendem o critério; flags desligadas. A 6.1.2 foi lida só depois de uma rodada (orientação incompleta do enunciado); leituras anteriores superadas.

## Rodada X
- X1: rasgamento por todos os caminhos (menor adotado), Cts pela 6.5.6; T-stub (alma) passa de atende para reprova; só `numerics.txt` muda.
- X2: bloco "Premissas adotadas"; grau de parafuso desconhecido vira ⊘; perfil fictício da emenda é só preview; limitações registradas no MAPA.
- X3: (a)–(o) feitos, salvo mini-mapa e contraste da seleção (registrados); falta a conferência visual na tela real.

## Rodada Y
- Y1: caminhos de rasgamento que faltavam; furo + 2 mm na chapa de extremidade flexível; método versão 3. Em aberto (dono): Cts do bloco central de duas linhas (Figura 16-b x 16-c) e blocos de k < n colunas.
- Y2: nenhuma ligação vira ⊘ por grau de parafuso; pilar ilustrativo rotulado; premissas de momento, mistas e flexíveis lidas (o mais grave: pilar fictício nas rígidas 143–146 sem apoio informado). Correções NÃO feitas.
- Y3: teste da janela principal (`TestMainWindowUi`), Ctrl+Z após excluir carga confirmado, contraste da linha selecionada, queda ao fechar a janela corrigida.
