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

**NBR 8800:2024, 6.3.5.4 (placa flexível, modo produto), ao lado da EN.** Inversão da espessura mínima (p. 90), Ft,Rd = 0,75 Ab fub / γa2 = 201,06 kN, p = 100, b = 72,5, a = 67,5:

| tf | EN, comparação (kN) | NBR, produto (kN) | NBR placa rígida 6.3.5.3 (kN) |
|---|---|---|---|
| 10 | 44,46 | 47,06 | 27,05 |
| 20 | 177,85 | 188,25 | 108,19 |
| 30 | 304,86 | 333,54 | 243,43 |

A NBR cobre a força no parafuso com alavanca e a espessura da placa. O **mecanismo plástico da mesa** com comprimentos efetivos (modos 1 a 3 e leff de 6.2.4 a 6.2.6) só está na EN.

### 1.2 Chapa de extremidade, uma linha de parafusos tracionados
T-stub equivalente: chapa t = 16, bf = 200, w = 100, alma da viga tw = 8,5, leff = 120, a = 6, fy = 355, M20 8.8 (As = 245, fub = 800), arruela 37 mm.
m = 38,96; e = 50,00; n = 48,70; Mpl = 2 726 400 N·mm; modo 1 = 339,06; modo 2 = 219,00; modo 3 = 282,24 → **219,00 kN, modo 2**.
**Premissa:** os coeficientes C1, C2 do diagrama do parafuso são os do M24 do livro (não impressos para M20). Eles só afetam o resultado quando o parafuso governa (aqui o parafuso governa no CBFEM: ver a diferença).

**Sensibilidade de C1 e C2 (Adendo 10, 1.3b; grupo `sensibilidade-parafuso`).** O modelo é o do gerador `buildEndPlate` (C1 = 0,030, C2 = 9,5, os do M24). Capacidade em kN e variação sobre a base (227,72 kN):

| Variação | Capacidade (kN) | Sobre a base | Sobre o manual (219,00) | Governa |
|---|---|---|---|---|
| base | 227,72 | 0,00 % | +3,98 % | parafuso |
| C1 −25 % | 227,89 | +0,07 % | +4,06 % | parafuso |
| C1 −10 % | 227,96 | +0,11 % | +4,09 % | parafuso |
| C1 +10 % | 227,78 | +0,03 % | +4,01 % | parafuso |
| C1 +25 % | 227,59 | −0,06 % | +3,92 % | parafuso |
| C2 −25 % | 227,52 | −0,09 % | +3,89 % | parafuso |
| C2 −10 % | 227,71 | 0,00 % | +3,98 % | parafuso |
| C2 +10 % | 227,86 | +0,06 % | +4,04 % | parafuso |
| C2 +25 % | 227,94 | +0,10 % | +4,08 % | parafuso |

**Conclusão:** a capacidade vem do Ft,Rd do parafuso (calculado pelo gerador, com a área do M20 e fub 800), não de C1 e C2; ±25 % em qualquer um muda a capacidade em no máximo 0,11 % e a rigidez inicial em nada (1,025e5 em todas as linhas); o modo de falha não muda. O caso continua VALIDADO (+3,98 %), com a premissa dos coeficientes do M24 declarada e sem efeito mensurável.

**NBR 8800:2024, ao lado da EN (modo produto):** 6.3.5.4 dá 246,45 kN para a placa e o parafuso, e a solda (6.2) dá 230,4 kN, que governa; a EN, em comparação, dá 219,00 kN (modo 2). Os leff da linha são da EN.

### 1.3 Solda em filete a 0°, 45° e 90° (NBR 8800:2024, Tabela 9, modo produto)
Haste de 30 mm de largura, garganta 8 mm, fw = 485 MPa, γw2 = 1,35, sem fator direcional: Rd = 0,6 fw a L / γw2 = 0,6 · 485 · 8 · 30 / 1,35 = **51,733 kN**, independente da direção da linha.

**O que este caso valida e o que não valida (Adendo 10, 1.3a).** A capacidade do elemento de solda é calibrada pela MESMA fórmula do cálculo manual (Y = 0,6 fw / γw2 na garganta). Por isso a diferença de 0,00 % NÃO é independência e NÃO valida a resistência do material da solda. O caso valida só (i) a distribuição dos comprimentos tributários (soma exata do trecho, em qualquer ângulo) e (ii) o caminho de carga da chapa soldada até o cordão, sem perda nem ganho de resistência pela malha ou pela ligação ao nó da base.

### 1.3b Solda por direção da carga (14/12/2026)

O caso 1.3 gira só a linha do cordão e carrega sempre na normal à base: **não exercita o cisalhamento**. O grupo `solda-direcoes` carrega o cordão (a = 3 mm, L = 30 mm, chapas elásticas) por direção:

| Modo e direção | Manual (kN) | CBFEM (kN) | Situação |
|---|---|---|---|
| Produto, normal (NBR 8800:2024, Tabela 9) | 19,40 | 19,40 | confere |
| Produto, cisalhamento longitudinal | 19,40 | 19,40 | confere |
| Comparação, longitudinal (EN, fu/(√3 β γM2)) | 23,33 | 23,33 | confere |
| Comparação, normal | 28,58 (EN direcional) | 39,62 | **ACHADO ABERTO** |

**Achado (modo comparação).** O modelo aplica sqrt(σ² + 3τ²) ≤ fu/(β γM2) nos eixos da chapa (normal à base), não no plano da garganta. Para tração normal isso dá fu a L/(β γM2) = 1,41 vez o método direcional da EN 4.5.3.2 e 1,70 vez o simplificado (4.5.3.3): **contra a segurança**. O modo produto (NBR, sem fator direcional) não é afetado. Nos casos de T-stub a solda não governa. Nada foi mudado: corrigir altera resultados e depende do dono. O teste só mede esse valor, não o fixa.

**Diagnóstico (14/12/2026, sem mudar parâmetro).** `WeldElement` calcula σ e τ nos eixos da interface (σ na normal à chapa de base, τ no plano dela), com a área a·L. A EN 4.5.3.2 define σ⊥ e τ⊥ no **plano da garganta**, a 45°: para uma força por comprimento (n, t, l), σ⊥ e τ⊥ = (n ± t)/(√2 a) e τ∥ = l/a. Carga normal: a EN dá √(1+3)·n/(√2 a) = √2 n/a; o modelo usa n/a. Previsto pelo modelo: fu a L/(β γ) = 40,42 kN (medido 39,62); EN: 40,42/√2 = 28,58. Pela mesma conta (não medido), a carga transversal no plano da base é o oposto: o modelo usa √3 t/a contra √2 t/a da EN, a favor da segurança. Longitudinal coincide. No modo produto o critério é o módulo da tensão, que não muda com a rotação dos eixos. Correção a aprovar: decompor no plano da garganta (rotação de 45° em torno da linha do cordão, com o lado do filete). **Até lá a comparação da solda sai INDICATIVA** (selo e premissa do memorial).

**Haste alta.** Com a haste de 80 mm no lugar de 30 mm, o produto longitudinal dá 18,29 kN (−5,7 %), igual nas duas malhas; a introdução da carga deixa tensões normais no cordão. A causa não foi isolada além disso.

### 1.4 Emenda parafusada em cisalhamento (EN 1993-1-8, Tab. 3.4)
2 × M16 8.8 em cisalhamento simples; chapas de 20 mm, fu = 490, furo 18, distância livre do furo à borda na direção da força ℓf = 21 mm.

**Norma de referência: a NBR 8800:2024 cobre** (parafuso em cisalhamento e pressão de contato são 6.3.3.2 e 6.3.3.3). Modo produto, γa2 = 1,35, Ab = 201,06 mm² (p. 84):

| Leitura | Fórmula | Por parafuso (kN) | Ligação (kN) | CBFEM produto (kN) |
|---|---|---|---|---|
| Rosca no plano de corte (6.3.3.2-a) | 0,45 Ab fub / γa2 | 53,62 | **107,23** | 102,79 informado (−4,1 %); último passo 107,31 |
| Rosca fora do plano (6.3.3.2-b) | 0,56 Ab fub / γa2 | 66,72 | **133,45** | 128,26 informado (−3,9 %); último passo 133,53 |
| Pressão de contato, deformação limitada (6.3.3.3-a, p. 85) | 1,2 ℓf t fu / γa2 ≤ 2,4 db t fu / γa2 | 182,93 | 365,87 (não governa) | não verificada pelo CBFEM |

O CBFEM recebe o coeficiente (0,45 ou 0,56) e a área como **dados de entrada**; portanto ele confirma a distribuição entre os parafusos e o caminho de carga, não a resistência do parafuso. A pressão de contato não é verificada pelo modelo: fica por conta do cálculo manual.

A diferença entre o valor informado e o do último passo era erro de interpolação: os passos eram largos (fator 0,90 → 1,07) e a lei do parafuso tem uma quina no patamar. **Corrigido (13/12/2026):** o passo que atravessa o limite é refeito menor enquanto o fator variar mais de 1 % nele. A leitura 6.3.3.2-a passa de 102,79 para 107,03 kN (−0,19 %). A tabela acima é o registro anterior à correção.

Comparação (EN 1993-1-8, Tab. 3.4, γM2 = 1,25, As = 157): Fv,Rd = 0,6 fub As / γM2 = 60,288 kN por parafuso → 120,576 kN.

### 1.5 Base de pilar tracionada, sem efeito alavanca (EN 1993-1-8, 6.2.4 e Tab. 6.2; gerador `buildBasePlate`)
Uma alma (tw = 12) sobre placa de base tp = 30, bf = 300, leff = 100, chumbadores M24 (As = 353, fub = 800) a 165 mm, Lb = 450 mm, filete a = 10, fy = 235, apoio com Ec = 30000 e profundidade 200 mm. m = 0,5 (165 − 12) − 0,8 √2 · 10 = 65,19 mm; Mpl = 5 287 500 N·mm; Lb* = 8,8 m³ As / (leff tp³) = 319 mm < Lb, logo a norma dispensa a alavanca: F = min(2 Mpl/m; 2 Ft,Rd; N da alma) = min(**162,23**; 406,66; 282,00) kN, modo 1-2.

**CBFEM (medida b): 258,98 kN, +59,64 %, veredito REPROVADO.** A tela mostra INDICATIVO com o motivo (um caso REPROVADO não aparece como ATENÇÃO).

Diagnóstico (chumbador e apoio variados; não são casos de referência):

| tp | Lb (mm) | h do apoio (mm) | CBFEM (kN) | Sobre 2 Mpl/m | 2 F_chumbador / F |
|---|---|---|---|---|---|
| 30 | 450 | 200 | 258,98 | +59,6 % | 1,293 |
| 30 | 2000 | 200 | 196,83 | +21,3 % | 1,070 |
| 30 | 10000 | 200 | 183,86 | +13,3 % | 1,001 |
| 30 | 450 | 2000 | 238,11 | +46,8 % | 1,275 |
| 40 | 450 | 200 | 293,11 | +1,6 % (governa a alma; +3,9 % sobre N da alma) | 1,000 |

Leitura: a diferença vem principalmente do efeito alavanca, que o modelo desenvolve mesmo com Lb > Lb* (a fórmula da norma o despreza); sem alavanca restam +13 %, ainda fora da tolerância. A placa de 40 mm não valida a flexão da placa (quem governa é a alma) e por isso **não** foi registrada como caso validado. O teste `base-pilar` checa que o resultado fica entre 2 Mpl/m e 4 Mpl/m e que, com chumbador muito longo, a alavanca some (diferença < 15 %); esses limites foram escolhidos **depois** de ver os números.

**NBR 8800:2024, ao lado da EN.** O caso está **fora de 6.7** (ver 1.6-c). Aplicando 6.3.5 como regra geral à placa (p = 100, b = 76,5, a = 67,5, fu = 360, γa1 = 1,10):

| Norma | Resistência (kN) | O que é |
|---|---|---|
| EN, sem alavanca (6.2.6.11(2)) | 162,23 | mecanismo plástico da mesa |
| NBR 6.3.5.3, placa rígida | 228,33 | carga até a qual a alavanca pode ser desprezada |
| NBR 6.3.5.4, placa flexível | 324,28 | placa e chumbador, com alavanca |
| NBR, alma (leff tw fy / γa1) | 256,36 | limita o conjunto |

Pela NBR o conjunto vale **256,36 kN** (governa a alma) e a placa é verificada **com** alavanca, o contrário do que a EN 6.2.6.11(2) manda para placas de base. A 6.7, que é a regra da NBR para bases, não usa alavanca, mas não cobre esta geometria. Qual das duas leituras vale é decisão de engenharia do dono.

**Fora do escopo:** resistência do concreto, arrancamento e ancoragem (o modelo declara "verificar o concreto à parte"); pilar H completo (o núcleo não tem solda alma–mesa); momento na base; chumbador em cisalhamento.

### 1.6 Base de pilar tracionada: os dois ramos, o ramo do caso e a NBR (Adendo 11, A2)
Escrita **antes** das execuções da B2. Todos os valores saem de um script só de aritmética sobre os dados de 1.5 (γM0 = 1,0; γM2 = 1,25).

**Grandezas** (EN 1993-1-8, 6.2.4 e Tabela 6.2): m = 65,19; e = 67,5; n = min(e; 1,25 m) = 67,5; Mpl,1 = Mpl,2 = 0,25 leff tp² fy / γM0 = 5 287 500 N·mm; Ft,Rd = 0,9 fub As / γM2 = 203,33 kN (Tabela 3.4), ΣFt,Rd = 406,66 kN; alma: leff tw fy / γM0 = 282,00 kN.

**(a) Critério do ramo** (Tabela 6.2 e nota da Tabela 6.11): há forças de alavanca se Lb ≤ Lb* = 8,8 m³ As nb / (Σleff,1 tp³). Aqui nb = 1 e Lb* = 318,7 mm. Para chumbador, a EN define Lb = 8 d + graute + placa + arruela + metade da porca (legenda da Tabela 6.2).

| Ramo (Tabela 6.2) | Fórmula | Valor (kN) |
|---|---|---|
| Sem alavanca, modo 1-2 | 2 Mpl,1 / m | **162,23** |
| Sem alavanca, modo 3 | ΣFt,Rd | 406,66 |
| Com alavanca, modo 1, método 1 | 4 Mpl,1 / m | 324,45 |
| Com alavanca, modo 1, método 2 (ew = 11) | (8n − 2ew) Mpl,1 / (2mn − ew (m + n)) | 373,12 |
| Com alavanca, modo 2 | (2 Mpl,2 + n ΣFt,Rd) / (m + n) | 286,57 |
| Com alavanca, modo 3 | ΣFt,Rd | 406,66 |

Resistência do conjunto, limitada pela alma: **sem alavanca 162,23 kN; com alavanca 282,00 kN** (governa a alma; a mesa sozinha daria 286,57, modo 2).

**(b) Ramo usado pelo caso e por quê.** O ramo sem alavanca, porque Lb = 450 > Lb* = 318,7 (chumbador **longo**, não curto). Há uma segunda razão, mais forte: a EN 1993-1-8, **6.2.6.11(2)**, diz que em placas de base as forças de alavanca **não** devem ser consideradas na determinação da espessura da placa, e **devem** ser consideradas no dimensionamento dos chumbadores. Portanto 162,23 kN é a resistência normativa da placa para qualquer Lb, e a comparação de 1.5 usa o ramo certo: CBFEM 258,98 = **+59,64 %**. O CBFEM desenvolve o efeito alavanca (2 F_chumbador / F = 1,29) e tira dele resistência de placa que a norma manda desprezar. Que ele fique a −8,16 % do ramo com alavanca é uma informação sobre o mecanismo, **não** uma referência para aprovar o caso.

**Ressalva sobre o Lb = 450.** É um dado informado pelo caso, não derivado. Pela definição da EN, M24 e placa de 30 dão 222 mm mais graute, arruela e meia porca, que o caso não informa (⊘). Com o Lb real abaixo de 318,7 a Tabela 6.2 admitiria alavanca, mas 6.2.6.11(2) continua valendo para a placa.

**(c) NBR 8800:2024.**
- **6.7 (bases de pilares)** cobre pilar I ou H com placa retangular soldada e 4 a 8 chumbadores (tipo 2: 4) de barra rosqueada **ASTM A36** (6.7.1.1, 6.7.1.2, 6.7.1.5-c, Tabela 18): compressão (C1 a C3), tração (T1 a T3), momento no eixo de maior inércia, cortante e pressão no concreto. Para a placa e para o chumbador tracionados, as equações de 6.7.2.2 (d, e, f) **não usam** força de alavanca: Ft,Sd vem só do equilíbrio (N/nb, mais M/(a nb)).
- **O caso 1.5 está fora do domínio** de 6.7 (uma alma, 2 chumbadores, chumbador de fub = 800). Por analogia com a base tipo 2, caso T1 (6.7.2.2-d, tp² = nb Ft,Sd (a2 − tw) / (ℓ0 fy/γa1), ℓ0 = leff): F = 138,24 kN (γa1 = 1,0) ou 125,67 kN (γa1 = 1,10). Também ignora a alavanca, e fica abaixo da EN porque usa o vão inteiro entre os chumbadores, sem descontar a solda. Sobre esses valores o CBFEM daria +87 % e +106 %. **Informativo**, não é o veredito.
- **6.3.5 (alavanca em parafusos e barras rosqueadas)** é regra geral e manda considerar o efeito na força do parafuso. Pela 6.3.5.3 (placa rígida, b = 76,5), a placa de 30 é rígida para a carga de 162,23 kN (t ≥ 25,3 mm com γa1 = 1,10).
- **Usa da EN:** 6.7 não traz T-stub. A NBR remete à EN 1993-1-8 para a rigidez inicial (6.1.2) e aceita outros métodos que atendam a 6.1.1.3 (6.7.1.1). Onde a 6.7 cobrir (pilar H com 4 chumbadores A36, segunda etapa da base), ela prevalece.

**Rigidez de apoio com fonte, fixada para a B2 antes de medir** (EN 1993-1-8, Tabela 6.11, k13 = Ec √(beff leff) / (1,275 E), com c = 1,25 tp pela Nota 1): beff = tw + 2c = 87, leff = 100, rigidez k13·E = 2 194 677 N/mm, ou 252,26 N/mm³ por área. Equivale a h = 118,9 mm no parâmetro Ec/h, ou 1,682 vez a rigidez do caso 1.5 (h = 200).

### 1.7 Base tracionada: sensibilidade ao apoio e à malha (Adendo 11, B2)

Teste `cbfem_joint_tests base-sensibilidade` com `CBFEM_DIAG=1` (só mede). Caso tp = 30 mm do 1.5. Rigidez de referência: k13 da EN 1993-1-8, Tab. 6.11, com c = 1,25 tp (h equivalente 118,9 mm; pré-registrada no 1.6 antes de medir).

| Apoio (malha 4 mm) | Resistência (kN) | Contra sem alavanca (162,23) | Contra com alavanca (282,00) | Força nos chumbadores / carga |
|---|---|---|---|---|
| k13 × 0,5 | 258,41 | +59,28 % | −8,37 % | 1,294 |
| Ec/200 (caso do 1.5) | 258,98 | +59,64 % | −8,16 % | 1,293 |
| k13 | 260,42 | +60,52 % | −7,65 % | 1,291 |
| k13 × 2 | 261,87 | +61,41 % | −7,14 % | 1,289 |
| k13 × 10 | 264,11 | +62,80 % | −6,34 % | 1,284 |
| plano rígido (penalidade do aço) | 264,68 | +63,15 % | −6,14 % | 1,285 |

| Malha (apoio k13) | Resistência (kN) |
|---|---|
| 3 mm | 256,49 |
| 4 mm | 260,42 |
| 6 mm | não convergiu |
| 8 mm | não convergiu |

Modo: plastificação da chapa em todos. A rigidez do apoio, em faixa de vinte vezes, muda 2 %; a malha de 3 para 4 mm, 1,5 %. **Veredito contra o ramo do caso: REPROVADO (+60,5 % com a rigidez documentada), INDICATIVO.** O modelo desenvolve alavanca (chumbadores recebem 1,29 vez a carga), que o ramo sem alavanca da EN ignora. Os parâmetros não foram ajustados. Malhas de 6 e 8 mm não convergem: registrar no estudo de perfis de malha (14, S5).

### 1.8 NBR 8800:2024, 6.3.5, contra o CBFEM em modo produto (Adendo 13, R10)

Manual: inversão da espessura mínima de 6.3.5.4 (ver `REVISAO_MODELAGEM.md`). Solda: 0,6 fw / 1,35 sobre os dois filetes, sem acréscimo direcional. CBFEM: `cbfem_joint_tests nbr-alavanca` com `CBFEM_DIAG=1` (mede; γ = 1,10 e 1,35, Abe = 0,75 Ab). Critério 5/10 %.

| Caso | NBR placa/parafuso (kN) | NBR solda (kN) | Manual que governa (kN) | CBFEM produto (kN) | Diferença | Veredito |
|---|---|---|---|---|---|---|
| T-stub tf = 10 | 47,06 | 320 | 47,06 | 46,49 | −1,2 % | VALIDADO |
| T-stub tf = 20 | 188,25 | 320 | 188,25 | 172,55 | −8,3 % | ATENÇÃO |
| T-stub tf = 30 | 333,54 | 432 | 333,54 | 314,22 (parafuso) | −5,8 % | ATENÇÃO |
| Chapa de extremidade | 246,45 | 230,4 | 230,4 | 205,71 (solda) | −10,7 % | REPROVADO |

Valores medidos com o padrão Simpson 5 (13/12/2026). Com Lobatto 5 eram 42,66 (−9,3 %), 159,96 (−15,0 %), 306,75 (−8,0 %) e 201,20 (−12,7 %). Todas as diferenças seguem para menos. Este quadro é do **modo produto pela NBR** e não substitui o quadro da seção 2 (modo comparação, EN). A última coluna da seção 2 ainda mostra os valores de Lobatto 5.

### 1.9 Base de pilar DENTRO do escopo da NBR 8800:2024, 6.7 (Adendo 13, R1)

Base tipo 1: perfil d = 150, bf = 150, tf = 10, tw = 8; placa 310 × 180 × 16 (fy 250); 4 chumbadores ASTM A36 de 19 mm (fub 400), a1 = 40, a2 = 100, furo 33 (Tab. 18); solda 8 mm (fw 485); Ec = 30 000; γa1 = 1,10, γa2 = 1,35. Gerador `buildColumnBase` (modelo completo; carga única na seção do pilar); apoio pelo k13 sob a mesa; Lb = 222 mm (8 db + argamassa + placa + arruela + meia porca).

Manual (6.7.2.2 d e e): m = (ℓx − 0,95 d) / 2 = 83,75; Ft,Sd = N/nb + M/(a nb), a = 115; tp² = 2 nb Ft,Sd (m − a1) / (ℓy fy/γa1). Logo nb Ft = tp² ℓy (fy/γa1) / (2 (m − a1)) = 119,69 kN e N = 119,69 / (1 + e/a). Chumbadores: 4 × 63,0 = 252 kN (não governam).

| Caso | NBR (kN) | CBFEM (kN) | Diferença | Governa no CBFEM | Veredito |
|---|---|---|---|---|---|
| T1 (e = 0) | 119,69 | 179,17 | +49,7 % | chapa | **REPROVADO** |
| T2 (e = 50 mm) | 83,42 | 125,63 | +50,6 % | chapa | **REPROVADO** |

**A diferença é para mais (lado inseguro).** A expressão da NBR é um balanço plástico de largura ℓy a partir da linha a 0,95 d, sem ação em duas direções; o CBFEM tem a chapa como placa, a solda no lugar e a alavanca. Valores já com o chumbador de rigidez E As / Lb (R3); antes da correção: 186,10 e 133,78 kN, com o chumbador governando T1. Ressalvas não testadas: os coeficientes de deformação do chumbador (c1, c2) são os do parafuso 8.8 do livro, aplicados ao A36; um só tamanho de malha. Nenhum parâmetro foi ajustado. **Base de pilar segue INDICATIVA.**

**Atualização (Adendo 13, R3):** as seções 1.5 a 1.7 foram medidas com o chumbador duas vezes mais rígido que E As / Lb (defeito corrigido). Com a correção o caso do 1.5 dá **254,18 kN (+56,68 %)** e, com o k13, 255,20 kN (+57,30 %; malha 3 mm: 241,71). O veredito não muda: REPROVADO.

### 1.10 Diagnóstico do caso 1.5 (13/12/2026, só entradas; nenhum parâmetro do projeto alterado)

Rodado com o `cbfem_host` sobre entradas montadas fora do repositório. A entrada do caso reproduz os 254,18 kN.

**(1) Onde está a deformação plástica no estado limite** (maior pico por ponto em cada região, em %; o critério é a média não local de 5 %):

| Região | Lb 450 (254,18 kN) | Lb 267 (257,49 kN) |
|---|---|---|
| **Pé da solda** (v = 19,3; junto ao plano do chumbador, u = 1,9) | **7,63** | **7,63** |
| Resto da placa (u = 48) | 1,83 | 1,79 |
| Linha da alma (sob a alma) | 0,04 | 0,04 |
| Borda do furo | 0,04 | 0,05 |
| Alma | 0,02 | 0,03 |

**(2) tp = 20 mm**, contra o ramo com alavanca (4 Mpl/m = 144,2 kN; método 2, com arruela de 44: 165,8 kN):

| Lb (mm) | CBFEM (kN) | Contra 4 Mpl/m | Contra método 2 | 2 F_chumbador / F | Pé da solda / furo (%) |
|---|---|---|---|---|---|
| 267 | 152,28 | +5,6 % | −8,2 % | 1,50 | 7,64 / 2,05 |
| 257 | 152,35 | +5,6 % | −8,1 % | 1,50 | 7,64 / 2,08 |

(A fórmula 8d + 30 + tp + 5 + meia porca dá 257 para tp = 20; 267 é o valor para tp = 30.)

**(3) Flexão de placa, t = 30, comprimento 200, momento puro; M/Mpl no centro com 5 % de deformação plástica:**

| Integração na espessura | b = 100 | b = 300 (10 tp) | b = 900 | 300 / 100 |
|---|---|---|---|---|
| Lobatto 5 (**padrão**) | 0,984 | 1,056 | 1,077 | 1,073 |
| Simpson 5 | 1,075 | 1,153 | 1,177 | 1,072 |
| Lobatto 9 | 1,051 | 1,127 | 1,150 | 1,072 |

Teoria para estado plano de deformação: 1,155 × 1,019 (encruamento) = 1,177, atingido pela placa de 900 com Simpson. Em b = 300 as bordas livres ainda pesam.

**Achado: a integração padrão subestima o momento plástico.** Com a seção toda plastificada, Lobatto de 5 pontos integra |z| como 0,913 em vez de 1,000. Efeito nos casos:

| Caso | Lobatto 5 (padrão) | Simpson 5 | Lobatto 9 |
|---|---|---|---|
| T-stub tf = 20 (manual 177,85) | 173,50 (−2,4 %) VALIDADO | 187,09 (+5,2 %) ATENÇÃO | 183,40 (+3,1 %) |
| Base tp = 30, Lb 450 | 254,18 | 263,25 | 260,89 |
| Base tp = 20, Lb 267 (método 2: 165,8) | 152,28 (−8,2 %) | 165,91 (+0,1 %) | 162,16 (−2,2 %) |

Parte da concordância do T-stub com o manual vem de dois erros que se compensam. tf = 10 e tf = 30 não foram medidos com as outras regras.

**(4) Rigidez do chumbador.** EN 1993-1-8, Tab. 6.11, p. 96: k16 = 1,6 As/Lb com alavanca e 2,0 As/Lb sem, para a fila. O R3 usa E As / Lb por chumbador; com dois na fila dá 2,0 E As / Lb, igual ao valor sem alavanca. O 1,6 é 20 % menor porque o método dos componentes embute a alavanca na rigidez; no CBFEM ela é calculada pelo contato, então não se aplica a redução. A página não diz que a fila tem dois: é a leitura adotada no R3.

**(5) Reclassificação com as duas colunas** (Lb pela definição da EN = 267 mm ≤ Lb* = 318,7, há alavanca pelo critério da Tab. 6.11):

| Caso | CBFEM (kN) | Sem alavanca: 162,23 | Com alavanca: 282,00 (governa a alma) |
|---|---|---|---|
| Lb 450 (dado do caso) | 254,18 | +56,7 % REPROVADO | −9,9 % |
| Lb 267 (definição da EN) | 257,49 | +58,7 % REPROVADO | −8,7 % |

Com alavanca, a diferença fica na faixa de ATENÇÃO, mas o modo não coincide (CBFEM: placa; manual: alma); contra a placa sozinha (modo 2, 286,57) dá −10,1 %. **Não passa a VALIDADO.** A EN 6.2.6.11(2) continua mandando desprezar a alavanca na espessura da placa de base, por isso o veredito oficial não foi mudado.

### 1.13 Integração na espessura: quatro regras, novo padrão e reclassificação (13/12/2026)

**Este item prevalece sobre os vereditos das seções 1.5, 1.10 e 2, medidos com Lobatto 5.** Nenhum outro parâmetro mudou. Grupo `cbfem_joint_tests integracao` com `CBFEM_DIAG=1`; medida (b); um processo por regra, em sequência. Resistência em kN (diferença ao manual) e tempo em s.

| Caso | Manual | Lobatto 5 | Lobatto 9 | Simpson 5 | Simpson 9 |
|---|---|---|---|---|---|
| T-stub tf10 | 44,46 | 46,72 (+5,08 %) 27,6 | 49,72 (+11,83 %) 27,1 | 50,91 (+14,49 %) 27,8 | 50,76 (+14,16 %) 28,4 |
| T-stub tf20 | 177,85 | 173,50 (−2,44 %) 27,4 | 183,40 (+3,12 %) 26,6 | 187,09 (+5,20 %) 25,9 | 186,87 (+5,07 %) 26,3 |
| T-stub tf30 | 304,86 | 317,03 (+3,99 %) 14,7 | 323,01 (+5,95 %) 14,4 | 325,30 (+6,71 %) 13,9 | 325,18 (+6,66 %) 14,1 |
| Chapa de extremidade | 219,00 | 227,72 (+3,98 %) 9,9 | 232,10 (+5,98 %) 9,1 | 233,73 (+6,73 %) 8,2 | 233,50 (+6,62 %) 9,0 |
| Emenda 2 × M16 | 120,58 | 119,54 (−0,86 %) 3,6 | 119,54 (−0,86 %) 3,7 | 119,54 (−0,86 %) 3,7 | 119,54 (−0,86 %) 3,8 |
| Base tp 20, Lb 257, com alavanca (método 2) | 165,80 | 152,35 (−8,11 %) 21,9 | 162,24 (−2,15 %) 20,9 | 165,99 (+0,11 %) 20,3 | 165,64 (−0,09 %) 20,7 |
| Base tp 30, Lb 267, com alavanca (governa a alma) | 282,00 | 257,49 (−8,69 %) 21,5 | 264,52 (−6,20 %) 22,9 | 266,91 (−5,35 %) 20,9 | 267,13 (−5,27 %) 23,5 |
| Base tp 30, Lb 450, sem alavanca (**convenção**) | 162,23 | 254,18 (+56,68 %) 23,0 | 260,89 (+60,82 %) 25,1 | 263,25 (+62,27 %) 21,4 | 263,38 (+62,35 %) 26,0 |

**Seção toda plastificada (M / Mpl = soma dos pesos × |z|):** Lobatto 5 = 0,913; Lobatto 9 = 0,977; Simpson 5 e 9 = 1,000.

**Padrão novo: Simpson 5.** Difere de Simpson 9 em no máximo 0,3 % em todos os casos, dá M/Mpl = 1,000 e custa o mesmo que as outras. **Ressalva:** contra Lobatto 9 ele passa de 2 % em três casos (tf10 +2,39 %, tf20 +2,01 %, base tp 20 +2,31 %). O critério foi lido como “Lobatto 9 **ou** Simpson 9”; Lobatto 9 não atende ao M/Mpl ≥ 0,99 e por isso não serve de padrão.

**Lobatto 5** continua como opção `rápida`, com o viés de 0,913 escrito nas premissas. **Na medição ela não é mais rápida**: tem os mesmos 5 pontos e o mesmo tempo de Simpson 5.

**Base de pilar (1.5):** a referência principal passa a ser a coluna **com alavanca**, com Lb pela definição da EN (267 mm na placa de 30). A coluna **sem alavanca** fica registrada como **convenção** (EN 1993-1-8, 6.2.6.11(2), que manda desprezar a alavanca na espessura da placa). Há conflito entre as duas leituras: a tela passa a mostrar ATENÇÃO onde antes mostrava INDICATIVO.

**Vereditos (antes, com Lobatto 5 → agora):**

| Caso do selo | Antes | Agora |
|---|---|---|
| T-stub tf10 (4 mm) | ATENÇÃO +5,08 % | **REPROVADO** +14,49 % |
| T-stub tf10 (3 mm) | VALIDADO +4,62 % | **REPROVADO** +13,90 % |
| T-stub tf20 (4 mm) | VALIDADO −2,44 % | **ATENÇÃO** +5,20 % |
| T-stub tf20 (3 mm) | VALIDADO −2,76 % | VALIDADO +4,81 % |
| T-stub tf30 | VALIDADO +3,99 % | **ATENÇÃO** +6,71 % |
| Chapa de extremidade | VALIDADO +3,98 % | **ATENÇÃO** +6,73 % |
| Emenda 2 × M16 | VALIDADO −0,86 % | VALIDADO −0,86 % |
| Base tp 30 | REPROVADO +56,68 % (sem alavanca) | **ATENÇÃO** −5,35 % (com alavanca; o modo não coincide: CBFEM na placa, manual na alma) |

A base tp 20 não é caso do selo: contra o método 2 fica em +0,11 %, contra o método 1 (4 Mpl/m = 144,2 kN) em +15 %.

**Leitura:** com a seção plastificando por inteiro, o CBFEM fica **acima** do cálculo manual (lado inseguro) nas chapas finas; a concordância anterior vinha em parte do déficit de 8,7 % da quadratura. O tf10 (+14 %) é o ponto aberto mais sério: ação em duas direções, efeito de membrana e encruamento não foram separados.

### 1.14 Amostras da Tab. 5.1.3 do livro com o gerador atual (Adendo 17, 2a)

Livro CBFEM (Wald et al.), Tab. 5.1.3, p. 79 (resistências), com as entradas da Tab. 5.1.1, p. 77. Modo comparação, Simpson 5, malha 4 mm, nenhum parâmetro alterado. Grupo `cbfem_joint_tests livro-tstub` (`CBFEM_DIAG=1`). "Manual" = EN 1993-1-8, 6.2.4, com leff = b (1.1). Modos do livro: 1 = mesa, 2 = mesa e parafuso, 3 = parafuso.

**Premissas não impressas:** furo d + 2; arruela 30/37/44/50 mm (M16/M20/M24/M27); As 157/245/353/459; comprimento do parafuso 2 tf + 25; c1 e c2 do livro (0,030; 9,5) no 8.8 e pela eq. 3.5 com o alongamento da ISO 898-1 nas outras classes (14, 10, 8 e 9 % para 4.8, 5.8, 6.8 e 10.9); γ 1,0 e 1,25.

| Amostra | Manual EN (kN) / modo | Livro CM | Livro CBFEM / modo | Livro RM | Nosso (kN) | Governa | Contra CBFEM do livro | Contra manual |
|---|---|---|---|---|---|---|---|---|
| tf10 | 44,46 / 1 | 44 | 55 / 1 | 115,0 | 50,91 | mesa | −7,4 % | +14,5 % |
| tf12 | 64,03 / 1 | 63 | 74 / 1 | 144,0 | 72,74 | mesa | −1,7 % | +13,6 % |
| tf15 | 100,04 / 1 | 98 | 108 / 1 | 199,7 | 112,07 | mesa | +3,8 % | +12,0 % |
| tf20 | 177,85 / 1 | 174 | 174 / 1 | 268,8 | 187,09 | mesa | +7,5 % | +5,2 % |
| tf25 | 278,95 / 2 | 279 | 250 / 1 | 310,3 | 296,04 | parafuso | +18,4 % | +6,1 % |
| tf30 | 304,86 / 2 | 305 | 289 / 2 | 328,7 | 325,30 | parafuso | +12,6 % | +6,7 % |
| tf35 | 335,48 / 2 | 335 | 320 / 2 | 347,3 | 362,49 | parafuso | +13,3 % | +8,1 % |
| tf40 | 370,81 / 2 | 371 | 359 / 2 | 370,7 | 405,92 | parafuso | +13,1 % | +9,5 % |
| tf45 | 406,66 / 3 | 407 | 387 / 2 | 400,0 | 405,05 | parafuso | +4,7 % | −0,4 % |
| tf50 | 406,66 / 3 | 407 | 406 / 3 | 407,0 | 406,26 | parafuso | +0,1 % | −0,1 % |
| M16 8.8 | 151,94 / 2 | 152 | 149 / 2 | — | 163,56 | parafuso | +9,8 % | +7,6 % |
| M20 8.8 | 205,11 / 2 | 205 | 199 / 2 | — | 218,29 | parafuso | +9,7 % | +6,4 % |
| M24 8.8 | 270,37 / 2 | 270 | 252 / 1 | — | 278,05 | mesa | +10,3 % | +2,8 % |
| M27 8.8 | 284,30 / 1 | 278 | 262 / 1 | — | 282,33 | mesa | +7,8 % | −0,7 % |
| M24 4.8 | 163,72 / 2 | 164 | 160 / 2 | — | 176,05 | parafuso | +10,0 % | +7,5 % |
| M24 5.8 | 190,38 / 2 | 190 | 186 / 2 | — | 202,89 | parafuso | +9,1 % | +6,6 % |
| M24 6.8 | 217,04 / 2 | 217 | 211 / 2 | — | 229,90 | parafuso | +9,0 % | +5,9 % |
| M24 10.9 | 277,89 / 1 | 273 | 264 / 1 | — | 286,33 | mesa | +8,5 % | +3,0 % |
| w110 | 282,25 / 2 | 282 | 282 / 1 | 344,0 | 299,16 | mesa | +6,1 % | +6,0 % |
| w150 | 191,56 / 1 | 188 | 194 / 1 | 281,0 | 200,60 | mesa | +3,4 % | +4,7 % |
| w200 | 131,50 / 1 | 129 | 135 / 1 | 222,0 | 137,75 | mesa | +2,0 % | +4,8 % |
| w240 | 109,65 / 1 | 107 | 108 / 1 | 163,0 | 108,99 | mesa | +0,9 % | −0,6 % |
| b100 | 325,32 / 1 | 314 | 301 / 1 | 407,0 | 317,08 | mesa | +5,3 % | −2,5 % |
| b250 | 423,24 / 2 | 423 | 448 / 2 | 480,5 | 466,01 | mesa | +4,0 % | +10,1 % |
| b300 | 451,40 / 2 | 433 | 463 / 2 | 486,0 | 483,43 | mesa | +4,4 % | +7,1 % |
| b400 | 507,74 / 2 | 433 | 483 / 2 | 494,0 | 502,50 | mesa | +4,0 % | −1,0 % |

Contra o CBFEM do livro: de -7,4 % a +18,4 %. O nosso fica acima nas amostras com mesa de 15 a 45 mm (tf25: maior) e abaixo em tf10 e tf12. O CM do livro reproduz o nosso manual, salvo b300 e b400, em que o livro limita o comprimento efetivo e o manual daqui usa leff = b.

**O livro dá tf10 = 44 kN (CM) e 55 kN (CBFEM):** o próprio CBFEM publicado fica 25 % acima do manual nesse caso. O nosso (50,91) fica entre os dois.

**Variação do parafuso no tf30** (fora da tabela do livro, dentro da faixa dele; teste do item 2b):

| Parafuso | Manual EN / modo | Nosso | Governa | Contra manual |
|---|---|---|---|---|
| M24 8.8 (base) | 304,86 / 2 | 325,30 | parafuso | +6,7 % |
| M20 8.8 | 237,53 / 2 | 256,16 | parafuso | +7,8 % |
| M20 10.9 | 275,72 / 2 | 294,66 | parafuso | +6,9 % |
| M24 10.9 | 359,88 / 2 | 380,86 | parafuso | +5,8 % |
| M27 8.8 | 370,95 / 2 | 393,12 | parafuso | +6,0 % |
| M27 10.9 | 441,59 / 1 | 429,14 | mesa | −2,8 % |

O parafuso muda a resistência em proporção ao Ft,Rd enquanto governa (de 256 a 381 kN); com M27 10.9 a mesa passa a governar (429 kN). O excesso sobre o manual não depende do parafuso informado.

**Sem o furo da linha do parafuso (tf10 e tf20):** ainda não medido (falta compilar).

### 1.14b Manual corrigido do T-stub (14/12/2026) — proposta, sem reclassificar selos

"Manual corrigido": momento plástico da mesa multiplicado por 2/√3 (hipótese de placa em estado plano de deformação, von Mises) nos modos 1 e 2; modo 3 inalterado. O nosso é o mesmo da 1.14 (modo comparação; a mudança de parafuso de `b624b1e` só atinge o modo produto).

| Amostra | Manual EN / modo | Manual corrigido / modo | Nosso | Nosso contra manual EN | Nosso contra corrigido | ±5 % |
|---|---|---|---|---|---|---|
| tf10 | 44,46 / 1 | 51,34 / 1 | 50,91 | +14,5 % | −0,8 % | dentro |
| tf12 | 64,03 / 1 | 73,93 / 1 | 72,74 | +13,6 % | −1,6 % | dentro |
| tf15 | 100,04 / 1 | 115,52 / 1 | 112,07 | +12,0 % | −3,0 % | dentro |
| tf20 | 177,85 / 1 | 205,36 / 1 | 187,09 | +5,2 % | −8,9 % | fora |
| tf25 | 278,95 / 2 | 288,06 / 2 | 296,04 | +6,1 % | +2,8 % | dentro |
| tf30 | 304,86 / 2 | 317,98 / 2 | 325,30 | +6,7 % | +2,3 % | dentro |
| tf35 | 335,48 / 2 | 353,33 / 2 | 362,49 | +8,1 % | +2,6 % | dentro |
| tf40 | 370,81 / 2 | 394,12 / 2 | 405,92 | +9,5 % | +3,0 % | dentro |
| tf45 | 406,66 / 3 | 406,66 / 3 | 405,05 | −0,4 % | −0,4 % | dentro |
| tf50 | 406,66 / 3 | 406,66 / 3 | 406,26 | −0,1 % | −0,1 % | dentro |
| M16 8.8 | 151,94 / 2 | 160,76 / 2 | 163,56 | +7,6 % | +1,7 % | dentro |
| M20 8.8 | 205,11 / 2 | 213,94 / 2 | 218,29 | +6,4 % | +2,0 % | dentro |
| M24 8.8 | 270,37 / 2 | 279,20 / 2 | 278,05 | +2,8 % | −0,4 % | dentro |
| M27 8.8 | 284,30 / 1 | 328,28 / 1 | 282,33 | −0,7 % | −14,0 % | fora |
| M24 4.8 | 163,72 / 2 | 172,55 / 2 | 176,05 | +7,5 % | +2,0 % | dentro |
| M24 5.8 | 190,38 / 2 | 199,21 / 2 | 202,89 | +6,6 % | +1,8 % | dentro |
| M24 6.8 | 217,04 / 2 | 225,87 / 2 | 229,90 | +5,9 % | +1,8 % | dentro |
| M24 10.9 | 277,89 / 1 | 320,88 / 1 | 286,33 | +3,0 % | −10,8 % | fora |
| w110 | 282,25 / 2 | 290,97 / 2 | 299,16 | +6,0 % | +2,8 % | dentro |
| w150 | 191,56 / 1 | 221,19 / 1 | 200,60 | +4,7 % | −9,3 % | fora |
| w200 | 131,50 / 1 | 151,84 / 1 | 137,75 | +4,8 % | −9,3 % | fora |
| w240 | 109,65 / 1 | 126,62 / 1 | 108,99 | −0,6 % | −13,9 % | fora |
| b100 | 325,32 / 1 | 347,45 / 2 | 317,08 | −2,5 % | −8,7 % | fora |
| b250 | 423,24 / 2 | 445,02 / 2 | 466,01 | +10,1 % | +4,7 % | dentro |
| b300 | 451,40 / 2 | 477,55 / 2 | 483,43 | +7,1 % | +1,2 % | dentro |
| b400 | 507,74 / 2 | 508,32 / 3 | 502,50 | −1,0 % | −1,1 % | dentro |
| tf30 M20 8.8 | 237,53 / 2 | 250,65 / 2 | 256,16 | +7,8 % | +2,2 % | dentro |
| tf30 M20 10.9 | 275,72 / 2 | 288,83 / 2 | 294,66 | +6,9 % | +2,0 % | dentro |
| tf30 M24 10.9 | 359,88 / 2 | 373,00 / 2 | 380,86 | +5,8 % | +2,1 % | dentro |
| tf30 M27 8.8 | 370,95 / 2 | 384,06 / 2 | 393,12 | +6,0 % | +2,4 % | dentro |
| tf30 M27 10.9 | 441,59 / 1 | 455,60 / 2 | 429,14 | −2,8 % | −5,8 % | fora |

**Dentro de ±5 %: 23 das 31 amostras (contra 11 com o manual EN).** Faixa: −14,0 % a +4,7 %. Por modo do manual corrigido: modo 1, 3 de 9; modo 2, 17 de 19; modo 3, 3 de 3. As que ficam fora estão todas do lado da segurança (nosso abaixo): tf20, M27 8.8, M24 10.9, w150, w200, w240, b100 e tf30 M27 10.9. No modo 1 o fator 2/√3 passa do ponto em várias amostras. O dono decidiu em 14/12/2026: ver 1.16.

### 1.15 Rigidez inicial contra a Tab. 5.1.3 (Adendo 17, 1c)

Nosso modelo é um quarto; k = força de um quarto / abertura de um quarto. **Par** = dois T-stubs (2 k): abertura total entre as almas. **Uma mesa** = 4 k. O CM do livro equivale a uma mesa mais o parafuso inteiro: 1/(1/k4 + 1/k10) reproduz 80,0 (tf10) e 484,7 (tf20). **O livro não informa entre quais pontos mede o deslocamento no CBFEM e no RM** (⊘). O nosso inclui o alongamento de 100 mm de alma por lado (cerca de 2100 kN/mm no par), que pesa nas mesas grossas. Unidade: kN/mm.

| Amostra | Livro CM | Livro CBFEM | Livro RM | Nosso, par (inicial) | Nosso, par (secante a 2/3) | Nosso, uma mesa | Par contra CBFEM do livro |
|---|---|---|---|---|---|---|---|
| tf10 | 80,0 | 33,0 | 53,6 | 36,7 | 34,5 | 73,4 | +11,3 % |
| tf12 | 134,6 | 47,9 | 80,9 | 56,8 | 53,5 | 113,6 | +18,6 % |
| tf15 | 246,6 | 73,1 | 120,5 | 93,8 | 89,4 | 187,6 | +28,3 % |
| tf20 | 484,7 | 117,2 | 197,4 | 167,9 | 162,4 | 335,8 | +43,3 % |
| tf25 | 789,3 | 156,6 | 297,8 | 264,2 | 256,6 | 528,4 | +68,7 % |
| tf30 | 922,6 | 185,8 | 363,0 | 329,4 | 313,6 | 658,8 | +77,3 % |
| tf35 | 968,8 | 205,8 | 416,8 | 377,4 | 347,2 | 754,8 | +83,4 % |
| tf40 | 961,3 | 219,8 | 464,4 | 413,6 | 372,8 | 827,2 | +88,2 % |
| tf45 | 927,3 | 230,4 | 510,6 | 443,6 | 418,0 | 887,2 | +92,5 % |
| tf50 | 882,4 | 239,3 | 553,8 | 470,8 | 449,2 | 941,6 | +96,7 % |

**Leitura:** com a definição de par, o nosso fica entre o CBFEM do livro e o RM em todas as espessuras, sempre acima do CBFEM do livro (+11 % a +97 %); a diferença para ele cresce com a espessura. Contra o CM, nenhuma das duas definições coincide em toda a faixa. **A rigidez não está validada**; a gravação no projeto (D5) continua sem autorização.

### 1.15b Rigidez pelo método dos componentes da EN (14/12/2026) — só comparação

EN 1993-1-8, Tab. 6.11: k4 = 0,9 leff tf³/m³ (mesa; leff = b = 100 mm), k10 = 1,6 As/Lb (linha de dois parafusos; As = 353 mm², Lb = 2 tf + 25, premissa não impressa no livro). E = 210 000 MPa. **Par** (duas mesas e os parafusos) = E/(2/k4 + 1/k10), a mesma definição do nosso "par". **Uma mesa + parafuso** = E/(1/k4 + 1/k10). Nosso "uma mesa" contém meio parafuso, e a comparação equivalente da EN é 2 × par. Unidade: kN/mm.

| Amostra | EN uma mesa + parafuso | Livro CM | EN par | Nosso par (inicial) | Nosso contra EN par | Nosso par (secante) | Secante contra EN par | 2 × EN par | Nosso uma mesa | Alavanca (Lb ≤ Lb*) |
|---|---|---|---|---|---|---|---|---|---|---|
| tf10 | 80,0 | 80,0 | 40,6 | 36,7 | −9,6 % | 34,5 | −15,1 % | 81,2 | 73,4 | sim |
| tf12 | 134,6 | 134,6 | 69,2 | 56,8 | −18,0 % | 53,5 | −22,7 % | 138,5 | 113,6 | sim |
| tf15 | 246,6 | 246,6 | 130,8 | 93,8 | −28,3 % | 89,4 | −31,6 % | 261,6 | 187,6 | sim |
| tf20 | 484,7 | 484,7 | 279,5 | 167,9 | −39,9 % | 162,4 | −41,9 % | 559,0 | 335,8 | sim |
| tf25 | 789,3 | 789,3 | 525,9 | 264,2 | −49,8 % | 256,6 | −51,2 % | 1051,8 | 528,4 | sim |
| tf30 | 922,6 | 922,6 | 689,1 | 329,4 | −52,2 % | 313,6 | −54,5 % | 1378,2 | 658,8 | sim |
| tf35 | 968,8 | 968,8 | 791,4 | 377,4 | −52,3 % | 347,2 | −56,1 % | 1582,9 | 754,8 | sim |
| tf40 | 961,3 | 961,3 | 836,7 | 413,6 | −50,6 % | 372,8 | −55,4 % | 1673,4 | 827,2 | não |
| tf45 | 927,3 | 927,3 | 842,3 | 443,6 | −47,3 % | 418,0 | −50,4 % | 1684,6 | 887,2 | não |
| tf50 | 882,4 | 882,4 | 824,7 | 470,8 | −42,9 % | 449,2 | −45,5 % | 1649,4 | 941,6 | não |

**Leitura:** a coluna "EN uma mesa + parafuso" difere do CM do livro em no máximo 0,0 %; é assim que o livro calcula o CM. Com a mesma definição (par), o nosso difere da EN entre −52,3 % e −9,6 %. A rigidez continua **INDICATIVA** e a D5 continua bloqueada.

### 1.16 Critério de aceite do T-stub — **aprovado pelo dono em 14/12/2026 e aplicado**

**Regra.** O CBFEM é VALIDADO quando fica entre **o manual EN menos 5 %** e **o manual corrigido mais 5 %**, com o mesmo modo de falha. ATENÇÃO: fora disso, até mais 5 pontos de cada lado (EN − 10 % a corrigido + 10 %), ou dentro da faixa com modo diferente. REPROVADO: além disso. A faixa de ATENÇÃO mantém os dois níveis de antes; o dono só fixou a de validação.

**Manual corrigido.** O mesmo cálculo da EN 1993-1-8, 6.2.4, com o momento plástico da mesa multiplicado por 2/√3 nos modos 1 e 2 (no modo 2, só a parcela da mesa; o parafuso não muda); o modo 3 fica igual.

**Dedução.** O manual usa o momento plástico de viga, Mpl = t² fy / 4 por unidade de largura (tensão uniaxial fy). Numa charneira reta de placa larga, a deformação ao longo da charneira é impedida (ε_y = 0). No escoamento com volume constante, isso dá σ_y = σ_x / 2. Von Mises: σ_x² − σ_x σ_y + σ_y² = fy² → (3/4) σ_x² = fy² → **σ_x = 2 fy / √3 = 1,155 fy**. O momento da charneira é 2/√3 vezes o do manual. O manual EN é o piso (viga) e o corrigido é o teto (placa larga), sem encruamento e sem efeito de membrana.

**Aplicação aos casos do selo** (modo comparação; a diferença gravada continua sendo contra o manual EN):

| Caso | Manual EN | Corrigido | CBFEM contra EN | Antes | Agora |
|---|---|---|---|---|---|
| tstub-tf10-m4 | 44,46 | 51,34 | +14,5 % | REPROVADO | VALIDADO |
| tstub-tf10-m3 | 44,46 | 51,34 | +13,9 % | REPROVADO | VALIDADO |
| tstub-tf20-m4 | 177,85 | 205,36 | +5,2 % | ATENÇÃO | VALIDADO |
| tstub-tf20-m3 | 177,85 | 205,36 | +4,8 % | VALIDADO | VALIDADO |
| tstub-tf30-m4 | 304,86 | 317,98 | +6,7 % | ATENÇÃO | VALIDADO |

A chapa de extremidade (`endplate-1linha`, +6,7 %) **não** foi alcançada: a regra é do T-stub. Amostras do livro fora do domínio do selo continuam INDICATIVAS. Pelos valores da 1.14b, **as 31 amostras cabem na faixa** (a menor contra o manual EN é −2,8 %; a maior contra o corrigido é +4,7 %), contra 23 dentro de ±5 % só do corrigido.

### 1.17 Base de pilar 1.5: colunas por norma e γ (Adendo 17, 3)

**Referência principal: EN com alavanca** (Lb pela definição da EN). "EN sem alavanca" é a convenção da EN 1993-1-8, 6.2.6.11(2). NBR 8800:2024, 6.3.5.4 aplicada como regra geral (a 6.7 não cobre esta geometria), limitada pela alma. CBFEM Simpson 5. **Cada coluna tem o seu γ**; a diferença só é calculada entre valores do mesmo γ.

| Placa | EN com alavanca (γM0 = 1,0; γM2 = 1,25) | EN sem alavanca, convenção (idem) | NBR modo comparação (γ = 1) | NBR modo produto (γa1 = 1,10; γa2 = 1,35) | CBFEM comparação | CBFEM produto |
|---|---|---|---|---|---|---|
| tp 30, Lb 267 | 282,00 (alma) | 162,23 | 282,00 (alma; mesa 412,21) | 256,36 (alma; mesa 324,28) | 266,91 | 256,42 |
| tp 20, Lb 257 | 165,80 (método 2) | 72,10 | 194,23 (mesa) | 176,58 (mesa) | 165,99 | 151,61 |

| CBFEM contra | tp 30 | tp 20 |
|---|---|---|
| EN com alavanca (principal) | **−5,35 %** | +0,11 % |
| EN sem alavanca (convenção) | +64,5 % | +130 % |
| NBR comparação, γ = 1 | −5,35 % | −14,5 % |
| NBR produto | +0,02 % | −14,1 % |

**Modo de governo diferente no tp 30:** no CBFEM governa a placa; nos manuais, a alma. Por isso a proximidade não valida a alma, e a base continua sem VALIDADO. Valores do CBFEM em modo produto medidos com o `cbfem_host`; os de comparação reproduzem a tabela 1.13.

**Mapa de deformação (1.10):** pico no pé da solda (7,63 %); borda do furo 0,04 %. **Pendência do dono:** modelar ou não o contato de topo entre pilar e placa.

### 1.18 Parafusos: pressão de contato (L1) e interação tração–cisalhamento (L2) pela NBR 8800:2024

Modo produto. Grupos `parafuso-contato` e `parafuso-interacao-nbr`. **L1**, 6.3.3.3 (p. 84–85): Fc,Rd = 1,2 ℓf t fu/γa2 ≤ 2,4 db t fu/γa2 (deformação em serviço limitada, o ramo mais severo). **L2**, 6.3.3.4 (p. 85): (Ft,Sd/Ft,Rd)² + (Fv,Sd/Fv,Rd)² ≤ 1,0.

| Caso | Manual (kN) | CBFEM (kN) | Diferença | Governa | Veredito |
|---|---|---|---|---|---|
| Emenda 2 × M16, chapas 5 mm, ℓf = 6 mm até a borda | 21,33 | 21,41 | +0,38 % | pressão de contato | VALIDADO |
| Emenda 2 × M16 em fila, ℓf = 12 mm entre furos | 42,67 | 42,71 | +0,10 % | pressão de contato | VALIDADO |
| 2 × M16 com a força a 45° do plano de corte | 131,39 | 131,39 | 0,00 % | parafuso | VALIDADO |

**Fase vermelha (antes do código):** 107,23 e 106,63 kN nos dois casos de contato, contra 21,33 e 42,67 kN (5 e 2,5 vezes o permitido, contra a segurança); a lei antiga (reta da EN) entregava 68 % do círculo a 45°.

**Como ficou a lei quadrática:** uma família de elipses, como a família de retas da figura 3.6 do livro, que alcança o círculo da NBR exatamente na razão de deformação 1; tração pura e cisalhamento puro não mudam. O modo comparação continua com a reta da EN.

**Limites declarados:** só furo padrão; bordas das chapas tratadas como livres (conservador junto a solda ou chapa contínua; borda que passa pelo centro do furo, plano de simetria, não conta); o modo comparação não verifica pressão de contato; a área do parafuso comum no modo produto passou a ser a da NBR em 13/12/2026 (1.21); os valores de 45° desta seção foram medidos antes, com As.

**Achado:** com carga combinada (controle de força) e folga no furo, uma chapa presa só por parafusos é um mecanismo até encostar e a análise **não converge** (vale também para a lei antiga). O caso de 45° usa furo justo. Precisa de solução antes de L5.

### 1.19 T-stub sem o furo da linha do parafuso (Adendo 17, 2b) — só medição

| Amostra | Com furo | Sem furo, disco de 26 mm | Sem furo, ponto | Manual EN | Livro CM / CBFEM |
|---|---|---|---|---|---|
| tf10 | 50,91 | 54,66 (+7,4 %) | 45,75 (−10,1 %) | 44,46 | 44 / 55 |
| tf20 | 187,09 | 197,67 (+5,7 %) | 182,92 (−2,2 %) | 177,85 | 174 / 174 |

Na chapa fina, o modo de ligar o parafuso à mesa muda a resistência em cerca de 20 % entre disco e ponto. Nenhum parâmetro do modelo foi alterado.

### 1.20 Contorno livre M1: chapa tracionada com janela retangular (Adendo 17, 4a)

Chapa 240 × 120 × 10 mm, modo produto, malha 5 mm. Grupo `contorno-tracao`.

| Caso | Norma de referência | Manual (kN) | CBFEM (kN) | Diferença | An fy/γa1 (kN) | Veredito |
|---|---|---|---|---|---|---|
| Janela 40, S355 | NBR 8800:2024, 6.5 (ruptura da seção líquida) | 290,37 | 265,00 | −8,74 % | 258,18 | ATENÇÃO |
| Janela 40, S235 | idem | 213,33 | 177,68 | −16,71 % | 170,91 | REPROVADO (lado seguro) |
| Janela 20, S355 | idem | 362,96 | 330,88 | −8,84 % | 322,73 | ATENÇÃO |
| Sem janela, S355 | NBR 8800:2024, 6.5 (escoamento da seção bruta) | 387,27 | 397,80 | +2,72 % | 387,27 | VALIDADO |

Com janela, o CBFEM fica entre o escoamento e a ruptura da seção líquida: o critério de 5 % de deformação com fy não enxerga a ruptura por fu. O desvio é a favor da segurança. O veredito de modo de falha não se aplica da mesma forma, e a classificação acima é só pela resistência.

### 1.22 Nó inteiro, L2b: folga do furo e várias cargas por caso (14/12/2026)

`cbfem_joint_tests folga varias-cargas`.

**Manual, folga.** A folga do furo não muda a resistência. Emenda com 2 parafusos M16, plano de corte único: Fv,Rd = 0,45·201,06·800/1,35 = 53,62 kN por parafuso, 2·Fv,Rd = **107,23 kN**; força a 45° com o plano de corte (parcela axial sem cortante): **130,04 kN**.

**Fase vermelha (antes do código):** furo 18 sem convergência nos 3 carregamentos ("sem convergencia no menor passo"); furo 16 convergia.

**Causa e escolha.** Dentro da folga as forças são da ordem de 1 N, e o arredondamento do elo rígido (1e-4 N) ficava acima da tolerância relativa. Não é falta de rigidez. Nenhuma das três opções cogitadas foi usada (protensão não fecha folga ao cisalhamento sem atrito; encostar por deslocamento exige saber a direção; rigidez de estabilização altera a força). Ficou um **critério numérico**: nos casos com folga e esforços combinados, o resíduo é comparado com pelo menos 1/100 da carga do caso (`loadFloor = 1e-2`). Com 1/1000 o cisalhamento oblíquo no plano não convergia. O modelo não muda.

| Carregamento | Furo 16 | Furo 18 | Manual |
|---|---|---|---|
| cisalhamento puro | 107,23 | 107,31 (+0,08 %) | 107,23 |
| oblíquo no plano | 107,22 | 107,30 (+0,06 %) | 107,23 |
| 45° com o plano de corte | 130,04 | 130,12 (+0,06 %) | 130,04 |

**Várias cargas.** Cada carga tem o seu nó mestre; o fator é comum. Recusadas: duas cargas na mesma borda ou sobre um mesmo nó. **Manual:** duas hastes soldadas independentes na mesma base (a = 3, L = 30, fw = 485): Rd = 0,6·485·3·30/1,35 = 19,40 kN por cordão; fator = 19,40 kN sobre a maior carga. A referência do plano (viga contínua e portal) **não** foi usada: ela exige a junta entre chapas da L3. O cálculo manual desta parte e o teste foram escritos antes do código; a fase vermelha **não foi executada na época**. Feita depois (15/12/2026), repondo na cópia de build a recusa antiga "uma carga por caso": `varias-cargas` com **15 falhas** (os quatro casos sem resultado, fator 0 contra 1,94); com o código atual, nenhuma.

| Caso | Fator | Manual | Governa | Equilíbrio forças / momentos |
|---|---|---|---|---|
| duas trações iguais | 1,9400 | 1,9400 | weld:c2 | 3e-11 / 2e-11 |
| opostas (soma nula) | 1,9400 | 1,9400 | weld:c | 1e-11 / 1e-11 |
| segunda com metade | 1,9400 | 1,9400 | weld:c | 5e-11 / 3e-11 |
| primeira com metade | 1,9400 | 1,9400 | weld:c2 | 3e-11 / 2e-11 |

No patamar plástico com dois cordões, o Newton alternava carga e descarga e rejeitava passos com resíduo de 2e-6 N. Com várias cargas, o passo vale quando o resíduo está abaixo de 1/1000 da tolerância, sem os critérios de correção e de energia (`residualAlone = 1e-3`). Casos de carga única: saída hexadecimal dos casos de referência idêntica à anterior (809 linhas, 0 diferentes).

**ACHADO ABERTO: equilíbrio de momentos não fecha em parafuso com cortante.** Na emenda parafusada o resíduo de momento é 0,5 (relativo a força × vão) e é igual ao binário dos parafusos (−3,86e6; 5,15e6 N·mm; o resto soma 0,06 N·mm). `BoltElement` mede o deslizamento entre os planos médios das chapas sem usar as rotações: o cortante passa de um plano ao outro sem o binário F·d, e uma rotação de corpo rígido do conjunto produz deslizamento falso. O defeito é anterior à L2b (vale desde os primeiros casos com parafuso ao cisalhamento). **Veredito da L2b: cordões VALIDADO; ligação parafusada com cortante REPROVADO no requisito de equilíbrio nos seis graus de liberdade.** O efeito na resistência e na rigidez não foi medido. **Corrigido em 14/12/2026: ver 1.23.**

### 1.23 Parafuso: deslizamento medido num plano de corte comum (autorizado pelo dono em 14/12/2026)

`cbfem_joint_tests parafuso-momento parafuso-chapas varias-cargas folga`.

**Correção.** Em parafuso que liga duas chapas, cada lado passa a ser levado ao plano de corte comum (meio caminho entre as faces em contato) antes da subtração: `u + θ × (h·a)`, h = distância do plano médio daquele lado ao plano de corte, a = eixo do parafuso. Parafuso em chapa única sobre apoio não tem cisalhamento e não muda (T-stubs, bases, chapa de extremidade): inalterado por construção.

**Manual.** (1) Duas chapas com contato, F = 20 kN na direção v aplicada em (180, 40, 20), planos médios distantes d = 20: a reação em momento é F × vão, M = (F·d, 0, −F·180) = (20F, 0, −180F) N·mm. (2) Giro de corpo rígido, u = U + W × X e rotação W: deslizamento e alongamento nulos, força zero.

**Fase vermelha (antes do código).** Sem contato: M = (0; 0; −4,708e6), faltando o binário 523132 N·mm, erro relativo de momento 0,167; giro rígido com forças de até 100 N. Com o contato e o elemento antigo: binário 0 e equilíbrio 0,167. (O erro 0,5 citado na 1.22 é o da emenda em tração, outra geometria.) Depois: M = (507049; 0; −4,563e6), igual ao manual; giro rígido ~1e-12 N; emenda parafusada em várias cargas com erro de momento 2e-9 (antes 0,5).

**Emenda excêntrica: limite estático.** O binário F·d só fecha com tração nos parafusos: cada chapa leva F·10 em relação ao plano de corte e o braço do contato é no máximo 30, logo tração por parafuso ≥ F/6 e, pela interação linear EN (Fv = 60,29 kN, Ft = 90,43 kN), F ≤ 104,1 kN (estimativa com pressão triangular: 97,4 kN). O elemento antigo dava 119,5 kN com tração zero, **acima do limite estático (contra a segurança)**. O corrigido dá 95,2 kN, com tração média de 26,45 kN.

**Antes × depois** (capacidade = fator no limite × carga; rigidez secante a 2/3 da capacidade de cada análise):

| Caso | Comparação antes (kN) | depois | Δ | Produto antes (kN) | depois | Δ | Δ rigidez inicial (comp. / prod.) | Δ rigidez secante (comp. / prod.) |
|---|---|---|---|---|---|---|---|---|
| 1.4 emenda 2xM16 | 119,54 | 120,11 | +0,5 % | 107,31 | 107,31 | 0 | 0 | 0 / -0,5 % |
| 1.18 contato borda lf 6 | 117,91 | 115,31 | -2,2 % | 21,41 | 21,41 | 0 | 0 | -2,6 % / -0,1 % |
| 1.18 contato entre furos lf 12 | 134,75 | 132,21 | -1,9 % | 42,71 | 42,71 | 0 | 0 | -2,5 % / -1,0 % |
| 1.18 45 graus | 134,98 | 135,17 | +0,1 % | 130,04 | 130,04 | 0 | +2,1 % | +1,6 % / +2,5 % |
| 1.4 emenda excêntrica com contato | 119,54 | 95,20 | -20,4 % | 107,31 | 101,80 | -5,1 % | 0 | -25,3 % / -13,6 % |
| chapa de extremidade | 58,43 | 58,43 | 0 | 51,47 | 51,47 | 0 | 0 | 0 |
| 1.5 base tp30 | 65,81 | 65,81 | 0 | 63,18 | 63,18 | 0 | 0 | 0 |
| 1.5 base tp20 | 41,14 | 41,14 | 0 | 37,62 | 37,62 | 0 | 0 | 0 |
| 1.9 T1 | 191,49 | 191,49 | 0 | 186,41 | 186,41 | 0 | 0 | 0 |
| 1.9 T2 | 136,60 | 136,60 | 0 | 131,59 | 131,59 | 0 | 0 | 0 |
| 1.12 compressão e = 150 | 242,38 | 242,38 | 0 | 213,50 | 213,50 | 0 | 0 | 0 |
| 1.12 compressão e = 300 | 86,48 | 86,48 | 0 | 82,15 | 82,15 | 0 | 0 | 0 |
| 1.12 tração e = 150 | 83,42 | 83,42 | 0 | 80,30 | 80,30 | 0 | 0 | 0 |
| 1.12 compressão centrada | sem convergência | sem convergência | — | 772,61 | 772,61 | 0 | — / 0 | — / 0 |
| T-stub tf10 | 12,73 | 12,73 | 0 | 11,62 | 11,62 | 0 | 0 | 0 |
| T-stub tf12 | 18,19 | 18,19 | 0 | 16,62 | 16,62 | 0 | 0 | 0 |
| T-stub tf15 | 28,02 | 28,02 | 0 | 25,63 | 25,63 | 0 | 0 | 0 |
| T-stub tf20 | 46,77 | 46,77 | 0 | 43,15 | 43,15 | 0 | 0 | 0 |
| T-stub tf25 | 74,01 | 74,01 | 0 | 68,29 | 68,29 | 0 | 0 | 0 |
| T-stub tf30 | 81,33 | 81,33 | 0 | 78,47 | 78,47 | 0 | 0 | 0 |
| T-stub tf35 | 90,62 | 90,62 | 0 | 86,92 | 86,92 | 0 | 0 | 0 |
| T-stub tf40 | 101,48 | 101,48 | 0 | 96,60 | 96,60 | 0 | 0 | 0 |
| T-stub tf45 | 101,26 | 101,26 | 0 | 100,17 | 100,17 | 0 | 0 | 0 |
| T-stub tf50 | 101,56 | 101,56 | 0 | 99,96 | 99,96 | 0 | 0 | 0 |
| T-stub M16 8.8 | 40,89 | 40,89 | 0 | 39,16 | 39,16 | 0 | 0 | 0 |
| T-stub M20 8.8 | 54,57 | 54,57 | 0 | 52,68 | 52,68 | 0 | 0 | 0 |
| T-stub M24 8.8 | 69,51 | 69,51 | 0 | 63,79 | 63,79 | 0 | 0 | 0 |
| T-stub M27 8.8 | 70,58 | 70,58 | 0 | 65,05 | 65,05 | 0 | 0 | 0 |
| T-stub M24 4.8 | 44,01 | 44,01 | 0 | 42,25 | 42,25 | 0 | 0 | 0 |
| T-stub M24 5.8 | 50,72 | 50,72 | 0 | 48,86 | 48,86 | 0 | 0 | 0 |
| T-stub M24 6.8 | 57,48 | 57,48 | 0 | 55,54 | 55,54 | 0 | 0 | 0 |
| T-stub M24 10.9 | 71,58 | 71,58 | 0 | 66,20 | 66,20 | 0 | 0 | 0 |
| T-stub w110 | 74,79 | 74,79 | 0 | 55,82 | 55,82 | 0 | 0 | 0 |
| T-stub w150 | 50,15 | 50,15 | 0 | 46,36 | 46,36 | 0 | 0 | 0 |
| T-stub w200 | 34,44 | 34,44 | 0 | 31,68 | 31,68 | 0 | 0 | 0 |
| T-stub w240 | 27,25 | 27,25 | 0 | 25,02 | 25,02 | 0 | 0 | 0 |
| T-stub b100 | 79,27 | 79,27 | 0 | 55,82 | 55,82 | 0 | 0 | 0 |
| T-stub b250 | 116,50 | 116,50 | 0 | 86,69 | 86,69 | 0 | 0 | 0 |
| T-stub b300 | 120,86 | 120,86 | 0 | 91,23 | 91,23 | 0 | 0 | 0 |
| T-stub b400 | 125,62 | 125,62 | 0 | 94,96 | 94,96 | 0 | 0 | 0 |
| T-stub tf30 M20 8.8 | 64,04 | 64,04 | 0 | 61,42 | 61,42 | 0 | 0 | 0 |
| T-stub tf30 M20 10.9 | 73,67 | 73,67 | 0 | 70,95 | 70,95 | 0 | 0 | 0 |
| T-stub tf30 M24 10.9 | 95,22 | 95,22 | 0 | 92,14 | 92,14 | 0 | 0 | 0 |
| T-stub tf30 M27 8.8 | 98,28 | 98,28 | 0 | 93,26 | 93,26 | 0 | 0 | 0 |
| T-stub tf30 M27 10.9 | 107,28 | 107,28 | 0 | 99,11 | 99,11 | 0 | 0 | 0 |

**Efeito na resistência.** Nenhum nos 31 T-stubs, nas bases de pilar e na chapa de extremidade. Emenda em cisalhamento (1.4): +0,5 % na comparação (diferença contra o manual de −0,86 % para −0,38 %) e nada no produto. 1.18 com contato de borda: −1,9 % a −2,2 % na comparação (governa a chapa), nada no produto (governa a pressão de contato). Emenda excêntrica: **−20,4 % na comparação e −5,1 % no produto**; o valor antigo era contra a segurança.

**Efeito na rigidez.** Inicial inalterada, salvo o 2 × M16 a 45° (+2,1 %). Secante: emenda excêntrica −25 % (comparação) e −14 % (produto); 1.18 com contato de borda até −2,5 %; 45° +1,6 % (comparação) e +2,5 % (produto). Rigidez dos T-stubs (1.15b) inalterada.

**1.12, compressão centrada no modo comparação:** não converge, antes e depois; não vem desta correção.

**Critério de convergência (item 4).** Com o elemento corrigido, `loadFloor` de volta a 0 e também 1e-3 (resíduo contra 1/1000 da carga): o furo 18 continua sem convergir nos três carregamentos. Confirmada a hipótese do **arredondamento** (dentro da folga as forças são da ordem de 1 N), e não a do defeito do parafuso. `loadFloor = 1e-2` permanece, só nos casos com folga e esforços combinados.

**Selos.** Tabela **aprovada pelo dono em 18/12/2026** (`kBoltSealsApproved = true`): os selos de parafuso voltam a valer. Nenhum veredito foi reclassificado; o registro de `splice-2xM16` passou de −0,8597 % para −0,3849 % (a medida corrigida).

### 1.24 Extensões do núcleo (auditoria): referências manuais, escritas antes de rodar (15/12/2026)

`cbfem_joint_tests validacao-ext`. Casos próprios, diferentes dos da auditoria.

**1. Solda, comparação (EN 1993-1-8, 4.5.3.2, p. 43).** a = 4, L = 40, fw = 415, βw = 0,9, γM2 = 1,25: fu/(βw γM2) = 368,89 MPa. Carga no plano da base a θ do eixo do cordão: τ∥ = F cos θ/(aL), σ⊥ = τ⊥ = F sen θ/(√2 aL), logo F = fu aL/(βw γM2 √(3 − sen²θ)): θ = 0°: **34,08 kN**; 45°: **37,33**; 90°: **41,73**. Normal ao plano da base: **41,73**. Normal e transversal iguais (F a 45° no plano y–z): conforme o lado do filete, σ⊥ = F/(aL) e τ⊥ = 0 (59,02 kN, sem o teto 0,9 fu) ou τ⊥ = F/(aL) (34,08 kN). O modelo não informa o lado do filete: o resultado não pode depender do sentido do eixo `axisU` da chapa, e sem o lado o valor admissível é o menor, **34,08 kN**.

**2. Esmagamento (EN 1993-1-8, Tab. 3.4, p. 27).** M20, d0 = 22, fu = 450, t = 8, γM2 = 1,25, fub = 1000 (o cisalhamento não governa). (a) e1 = 33, e2 = 30, p2 = 50: αb = 0,5; k1 = min(2,118; 1,482; 2,5) = 1,482; Fb,Rd = 42,68 kN; dois parafusos **85,36 kN**. (b) dois em fila, p1 = 55, e1 = 66, e2 = 40: interno αb = 55/66 − 0,25 = 0,5833, k1 = 2,5, Fb,Rd = 84,0; **168,0 kN**. (c) geometria (a), força a 30° pelo centro do grupo; nota 3 da tabela (componentes separadas): x: Fb = 42,68; y: ponta a 30 mm, αb = 0,4545, k1 = 2,5, Fb = 65,45; F ≤ 2·42,68/cos 30° = **98,57 kN**.

**3. Punção e deslizamento.** Punção (Tab. 3.4): Bp,Rd = 0,6 π dm tp fu/γM2, dm = média entre faces e vértices (M24: 38). Deslizamento, comparação (EN 3.9, eq. 3.6 e 3.8b): Fs,Rd = ks n μ (Fp,C − 0,8 Ft,Ed)/γM3, Ft,Ed = tração **aplicada**. M16, Fp,C = 0,7·800·157 = 87,92 kN, μ = 0,4, ks = 1, n = 1, γM3 = 1,25. Cisalhamento puro: 28,13 kN por parafuso, **56,27 kN** nos dois. Força a 45° com o plano (Fv = Ft = F/(2√2)): v = 0,32 (87,92 − 0,8 v) → v = 22,40; **F = 63,36 kN**. No modo produto a NBR 8800:2024 prevalece (6.3.4, p. 86): o deslizamento é estado-limite **último** só com furo alargado ou alongado paralelo à força (6.3.4.3: Ff,Rd = 1,13 μ Ce FTb ns/γe · (1 − Ft,Sd/(1,13 FTb)), γe = 1,20); com furo padrão é de **serviço** (6.3.4.4: Ff,Rk = 0,80 μ Ce FTb ns (1 − Ft,Sk/(0,8 FTb))) e não limita a resistência de cálculo. A NBR não cobre punção da cabeça.

**4. Concreto.** Winkler (livro CBFEM, 3.9.3, p. 37): k = Ec/((1,65 + ν) √(Aeff/1 m²)) · (1/(h/(0,5 d) + 0,3) + 1,0) por metro. Ec = 27000, ν = 0,15, Aeff = 90000 mm², h = 500, d = 300: k = 27000/(1,80·300) · (1/3,6333 + 1) = **63,76 N/mm³**. Pressão (EN 6.2.5; produto: NBR 6.6.5 dá σc,Rd, informado em `bearingStrength`): placa rígida, F = fj·A. Placa fina 200 × 160 × 6, haste 100 × 8 no centro, fy = 250, fj = 5: c = t √(fy/(3 fj γM0)) = 24,49 mm; Aeff = (8 + 2c)(100 + 2c) = 8485 mm²; **F = 42,4 kN**. O livro (3.9.2) faz a média sobre a interseção da área comprimida com essa área efetiva.

**5. Tensão da solda e rigidez.** σeq = √(σ² + 3(τ⊥² + τ∥²)); no limite do caso normal de 1, σeq = 368,89 e razão 1,00. Tab. 6.11 (p. 96), por parafuso: k11 = 8 d² fub/dM16; k12 = 12 kb kt d fu; kb = min(0,25 eb/d + 0,5; 0,25 pb/d + 0,375; 1,25); kt = min(1,5 tj/16; 2,5). d = 20, fub = 1000, chapas 8 (fu 450) e 12 (fu 510), eb = 33, pb = 55: k11 = 200000, k12 = 73913 e 125651; em série **37751 N/mm**. Com pb = 40 e eb = 66: kb = 0,875.

**6. EPS.** A análise para no fator 1,0. Caso normal de 1 com F = 25 kN (abaixo de 41,73): o aproveitamento deve ser 25/41,73 = **0,599**, e o resultado não pode apresentar o fator 1,0 como capacidade (memorial, rigidez M-φ). O padrão (busca de capacidade) não muda nenhum resultado.

#### 1.24.1 Resultados medidos (17/12/2026) e veredito pelo critério vigente (±1 % para fórmula fechada, ±5 % para o que depende de malha)

Os valores da referência acima foram escritos antes de rodar. Nos casos de punção e deslizamento os testes usam Fp,C = 30 kN (não os 87,92 kN do texto); a referência manual correspondente foi recalculada: punção 125,46 kN; deslizamento puro 19,28 kN; a 45° 21,62 kN.

| Item | Manual | CBFEM | Diferença | Veredito |
|---|---|---|---|---|
| 1. Solda 0° / 45° / 90° / normal (comparação) | 34,08 / 37,33 / 41,73 / 41,73 | iguais | ≤ 0,05 % | VALIDADO |
| 1. Normal + cortante, 4 sinais e sentidos | 34,08 | 34,07 | −0,03 % | VALIDADO |
| 1. Fase vermelha (sem a rotação de 45°) | 41,73 | 50,07 | +20 % | o teste falha como deve |
| 2. Esmagamento (a) borda / (b) fila | 85,36 / 168,0 | 85,43 / 168,07 | +0,09 % / +0,04 % | VALIDADO |
| 2. Oblíquo (c), razão força/manual | 0,1757 | 0,1755 a 0,1756 | −0,05 % | VALIDADO |
| 2. Distância de borda perpendicular pequena (e2 = 22, k1 = 1,1) | 63,36 | 63,44 | +0,13 % | VALIDADO |
| 3. Punção | 125,46 | 125,46 | 0,00 % | VALIDADO |
| 3. Deslizamento puro / a 45° | 19,28 / 21,62 | 19,36 / 21,71 | +0,42 % / +0,41 % | VALIDADO |
| 4. Winkler | 63,76 N/mm³ | 63,76 | 0,00 % | VALIDADO |
| 4. Placa rígida | 160,00 | 160,00 | 0,00 % | VALIDADO |
| 4. Placa fina (contato rígido / com Winkler) | 42,4 | 20,00 / 40,13 | −52,8 % / −5,4 % | lado seguro (critério: nunca acima de 42,4 × 1,05) |
| 5. k11 + k12 em série | 37751 / 36484 | 37753 / 36484 | 0,00 % / +0,03 % | VALIDADO |
| 5. σeq no limite (longitudinal, transversal, 45°, penetração total) | 368,89 / 250,00 | 368,89 / 368,89 / 368,79 / 250,00 | ≤ 0,03 % | VALIDADO |
| 6. EPS, F = 25 kN | 0,599 | 0,60 | +0,2 % | VALIDADO |
| 6. EPS com torção | 1,00 | 1,00 | 0,0 % | VALIDADO |
| 6. EPS com excentricidade (V = 20 kN, Mz = 200 kN·mm), aproveitamento | 0,775 | 0,775 (DR: fator 1,258, −2,5 %) | 0,0 % | VALIDADO |
| 6. EPS com normal + flexão (N = 20, My = 200), aproveitamento | 0,775 | 0,775 (DR: fator 1,304, +1,1 %) | 0,0 % | VALIDADO |

Limites declarados: a placa fina de concreto fica do lado seguro (a média sobre a área efetiva é a do livro, 3.9.2, e o contato rígido não a representa); o Winkler existe como função isolada e a análise ainda não o usa; no modo produto o deslizamento com furo padrão é de serviço (NBR 6.3.4.4) e não limita a resistência; n = 1 superfície e γM3 = `gammaConnector` do deslizamento no produto **não** têm teste independente.

**Antes × depois do conjunto de referência (98 linhas, dois modos).** 69 linhas idênticas. **Modo produto: nenhuma mudança.** Mudanças só no modo comparação, todas explicadas:

| Caso | Antes | Depois | Causa |
|---|---|---|---|
| 1.18 contato, borda (lf 6) | 115,31 | 20,15 (−82,5 %) | esmagamento da Tab. 3.4 passou a atuar (governa `bearing`) |
| 1.18 contato, entre furos (lf 12) | 132,21 | 39,16 (−70,4 %) | idem |
| 1.3 solda a 45° | 22,40 | 24,54 (+9,6 %) | garganta no plano a 45° (4.5.3.2) |
| 1.3 solda a 90° | 21,38 | 27,44 (+28,4 %) | idem |
| 1.3 solda normal | 38,77 | 27,44 (−29,2 %) | o valor antigo superestimava √2 vezes |
| Chapa de extremidade (1 linha) | 58,43 | 58,35 (−0,14 %) | rigidez do parafuso |
| Bases 1.5 / 1.9 / 1.12 | — | +0,02 % a +0,13 % | rigidez do parafuso e concreto |
| T-stub b100 / w110 | 79,27 / 74,79 | 75,22 (−5,12 %) / 72,56 (−2,99 %) | mesa passa a governar na solda |
| T-stub b400 / b250 / b300 | — | +1,11 % / −0,86 % / −0,13 % | idem |
| Demais T-stubs | — | até ±0,13 % | — |

Não convergem antes e depois (anteriores a esta rodada): 1.3 solda a 90° no produto; 1.12 compressão centrada no comparação. Os selos `endplate-1linha` e `baseplate-tf30` (continuam ATENÇÃO) foram atualizados no registro para 6,5809 e −5,3097.

#### 1.24.2 Malhador livre, soldas genéricas e montador de nó (validados nesta rodada)

| Caso | Manual | CBFEM | Diferença |
|---|---|---|---|
| Triângulo 90 × 60 (área) | 2700 | 2700 | 0,00 % |
| Pentágono chanfrado | 6700 | 6700 | 0,00 % |
| Quarto de disco r = 55 | 2369,05 | 2369,05 | 0,00 % |
| Chevron côncavo | 6000 | 6000 | 0,00 % |
| U inclinado | 5900 | 5900 | 0,00 % |
| Meio disco, 40 segmentos | 3922,955 | 3922,955 | 0,00 % |
| Trapézio suave em tração (k, N/mm) | 759.266–759.298 | 756.741 | −0,34 % |
| Trapézio íngreme (só registro; teoria 1D aproximada) | 626.437 | 583.567 | −6,84 % |
| Viga I laminada (Tied), k em N/mm | 68.689 | 70.973 | +3,33 % |
| Viga I soldada (filete duplo) | 68.689 | 69.140 | +0,66 % |
| Filete duplo / simples | 2,000 | 2,000 | 0,00 % |
| Penetração total, produto, normal / longitudinal | 36,36 / 21,82 | iguais | 0,00 % |
| Penetração total, comparação, normal / longitudinal | 40,00 / 23,09 | iguais | 0,00 % |

Todas as malhas passam pela verificação obrigatória (conformidade, convexidade, área do contorno) e, quando ela falha, o resultado é uma recusa **LIMITE DO MÉTODO**, nunca malha errada em silêncio. Penetração total, produto: NBR 8800:2024, Tabela 9 (p. 77–78), 0,6 fy/γa1 no cisalhamento; comparação: EN 1993-1-8, 4.7.1. A geometria das chapas, enrijecedores, talas, chapas de topo e emendas do montador de nó é conferida por posições manuais (grupo `vl-no-geometria`).

#### 1.24.3 Segunda rodada de extensoes: fidelidade do nucleo, contrato e no inteiro (18/12/2026)

Referencias manuais escritas antes de rodar, com valores diferentes dos testes do autor do codigo (grupos `vb-*`, `no-*`, `contrato-ampliado`).

| Item | Manual | CBFEM | Diferenca | Veredito |
|---|---|---|---|---|
| Tensao de von Mises da chapa (F/A, 75 kN em 500 mm2) | 150,000 MPa | 150,000 | 0,00 % | VALIDADO |
| Razao da chapa, comparacao / produto (fy = 355; gamma = 1,10) | 0,4225 / 0,4648 | iguais | 0,00 % | VALIDADO |
| Teto normal da solda, 0,9 fu/gammaM2 (fu = 220), carga normal | 35,84 kN | 35,84 | 0,00 % | VALIDADO |
| Fase vermelha (teto num plano so, `weld.cpp` do HEAD) | 35,84 | 41,74 | +16,4 % | o teste falha como deve |
| Pico de pressao no concreto (placa 200 x 160, N e M manuais) | 1,000 MPa | 0,997 | -0,3 % | VALIDADO |
| Gerador de no: momento resultante no centro do no (M + r x F) | 124,000 kN.m em y | 124,000 | 0,00 % | VALIDADO |
| Gerador, duas chegadas (+x tala, -x chapa de topo) | 124 e 60 kN.m em y | iguais | 0,00 % | VALIDADO |
| Apoio por lado (chapa de topo a -x) | flange de x = 905 | `c_bf` | exato | VALIDADO |
| Gusset a +x e a -x: face externa da flange | x = 1100 / 900 | iguais | exato | VALIDADO |

O que a validacao encontrou e o agente corrigiu: o momento da flexao forte saia no eixo da altura (Vy e Mz no mesmo eixo); o momento do centro do no era aplicado na ponta do toco sem o braco r x F; toda operacao se apoiava na mesma flange, e a viga do lado oposto era ligada a flange do lado errado, sem aviso; um ponteiro era lido depois de o vetor de chapas realocar (gusset com chapa explicita saia com solda sem base). A viga sem chapa paralela do seu lado e recusada como LIMITE DO METODO.

Contrato JSON (campos novos, todos opcionais): `polygonCutouts`, tipos de solda `doubleFillet`/`butt`/`tied`, `attachedEdge`, `attachedSegment`; resultado: `plates` (tensao equivalente e razao), `concrete.peakStress`, e por parafuso `shear`, `bearingRatio`, `punchingRatio`, `slipRatio`. Ida e volta sem perda, v3 antigo igual, tipo, borda, trecho e vertice invalidos e campos desconhecidos recusados. Modelo de no: `"template": "node"`, pedido com `source` (com `"bearing": true` na barra de apoio) e `options`. Regra do dono (item 6 das decisoes): barra de apoio e todas as barras que chegam, cada uma com suas operacoes, no mesmo modelo e no mesmo calculo.

**Fora desta rodada.** O deslizamento sob flexao (atribuicao da compressao de contato ao parafuso mais proximo) **nao foi validado**: nao ha referencia manual unica (a EN usa a tracao externa de projeto por parafuso; o codigo usa o equilibrio local) e o teste do autor so confere `slipRatio > 0`. Fica fora do commit. Casos com fu da chapa menor que fw (transversal nao converge; longitudinal 24,04 kN) ja se comportavam assim antes e estao na divida.

## 2. Resultados

Diferença = (CBFEM − manual) / manual. Resistência do CBFEM = fator no limite × carga do caso. Medida (a) = pico no ponto (estudo de referência anterior); (b) = média não local, R = t/2 da chapa mais fina; (c) = média por elemento.

| Caso | Referência (kN) | CBFEM (a) | CBFEM (b) | CBFEM (c) | Modo CBFEM / manual | Veredito (b) | Norma de referência | Modo produto: NBR (kN) / CBFEM (diferença) |
|---|---|---|---|---|---|---|---|---|
| T-stub tf10 (4 mm, regra provisória) | 44,46 | 45,15 (+1,54 %) | 46,72 (+5,08 %) | 46,91 (+5,51 %) | mesa / 1 | ATENÇÃO | EN 6.2.4 (mecanismo da mesa); NBR 6.3.5.4 cobre a alavanca | 47,06 / 42,66 (−9,3 %) ATENÇÃO |
| T-stub tf10, malha 3 mm | 44,46 | 44,20 (−0,60 %) | 46,52 (+4,62 %) | 46,13 (+3,76 %) | mesa / 1 | VALIDADO | EN 6.2.4 (mecanismo da mesa); NBR 6.3.5.4 cobre a alavanca | 47,06 / 42,66 (−9,3 %) ATENÇÃO |
| T-stub tf20 | 177,85 | 168,66 (−5,17 %) | 173,50 (−2,44 %) | 174,26 (−2,02 %) | mesa / 1 | VALIDADO | idem | 188,25 / 159,96 (−15,0 %) REPROVADO |
| T-stub tf20, malha 3 mm | 177,85 | 165,38 (−7,01 %) | 172,95 (−2,76 %) | 171,62 (−3,50 %) | mesa / 1 | VALIDADO | idem | 188,25 / 159,96 (−15,0 %) REPROVADO |
| T-stub tf30 | 304,86 | 314,11 (+3,03 %) | 317,03 (+3,99 %) | 317,03 (+3,99 %) | parafuso / 2 | VALIDADO | idem | 333,54 / 306,75 (−8,0 %) ATENÇÃO |
| Chapa de extremidade (1 linha) | 219,00 | 227,72 (+3,98 %) | 227,72 (+3,98 %) | 227,72 (+3,98 %) | parafuso / 2 | VALIDADO | EN 6.2.4 (mecanismo); NBR 6.3.5.4 (alavanca) e 6.2 (solda) | 230,4 / 201,20 (−12,7 %) REPROVADO |
| Solda em filete 0° | 51,733 | 51,733 (0,00 %) | — | — | solda / solda | VALIDADO | NBR 8800:2024, Tab. 9 (cobre) | o próprio caso é NBR |
| Solda em filete 45° | 51,733 | 51,733 (0,00 %) | — | — | solda / solda | VALIDADO | NBR 8800:2024, Tab. 9 (cobre) | o próprio caso é NBR |
| Solda em filete 90° | 51,733 | 51,733 (0,00 %) | — | — | solda / solda | VALIDADO | NBR 8800:2024, Tab. 9 (cobre) | o próprio caso é NBR |
| Emenda 2 × M16 (cisalhamento) | 120,576 | 119,54 (−0,86 %) | — | — | parafuso / parafuso | VALIDADO | NBR 6.3.3.2 e 6.3.3.3 (cobre); EN Tab. 3.4 só como comparação | ver 1.4 |
| Base de pilar tracionada tp30 (1.5 e 1.6) | 162,23 (sem alavanca, EN 6.2.6.11(2)) | — | 254,18 (+56,68 %) | — | — / mesa 1-2 | REPROVADO | fora de NBR 6.7; EN 6.2.4/6.2.6; NBR 6.3.5 (alavanca) como regra geral | 256,36 / 243,97 (−4,8 %), governa a chapa |

As colunas anteriores são do **modo comparação** (γ da EN). A última é do **modo produto** (γa1 = 1,10; γa2 = 1,35; Abe = 0,75 Ab) e prevalece onde a NBR cobre.

Soldas e emenda não dependem da medida de deformação do plano da chapa (governam a solda e o parafuso); as colunas (b) e (c) só se aplicam aos casos em que a chapa participa.

**Explicação do ATENÇÃO (tf10, malha da regra, medidas (b)/(c)):** a diferença de +5,08 % passa o limite de 5 % por 0,08 ponto percentual. Com a malha de 3 mm o mesmo caso dá +4,62 %. A regra de malha provisória (4 mm) já declara viés de cerca de +7 % contra a segurança em saída (ver RELATORIO_G1A.md); a diferença contra o cálculo manual está dentro dessa declaração. Não é erro do modo de falha (mesa, modo 1, igual ao manual).

**tf30:** no CBFEM (b) e (c) governa o parafuso, no manual o modo 2 (chapa e parafuso juntos): consistente, e com (a) governa a mesa por 1 % de diferença na carga. O manual dá modo 2, que admite os dois.

### 2.1 O que a NBR 8800:2024 não cobre nestes casos

Onde a NBR não cobre, a referência declarada é a EN:

1. Mecanismo plástico da mesa e da chapa em flexão (modos 1 a 3) e comprimentos efetivos leff: EN 1993-1-8, 6.2.4 a 6.2.6. A NBR traz a alavanca por larguras tributárias (6.3.5.2), sem padrões de linhas de plastificação.
2. Rigidezes dos componentes (k5 a k19): EN 1993-1-8, Tab. 6.11. A NBR remete à EN (6.1.2.1).
3. Base de pilar fora de 6.7 (uma alma, dois chumbadores, chumbador que não é A36): EN 1993-1-8, 6.2.6, justificado por 6.1.1.3.
4. Critério de deformação plástica de 5 % e a análise por elementos finitos das chapas: EN 1993-1-5, Anexo C.

A lista vale para os casos desta memória; não é um levantamento de toda a norma.

### 1.20b Contorno livre: referência do modelo — **aprovada pelo dono em 14/12/2026**

A referência principal é o escoamento da seção líquida, An fy/γa1, que é o que o critério de 5 % de deformação com fy representa. **An fy/γa1 é referência do modelo, não fórmula da NBR 8800.** A ruptura por fu da NBR 8800:2024, 6.5, é verificada à parte, analiticamente.

| Caso | An fy/γa1 (kN) | CBFEM (kN) | Diferença | Classe | Ruptura NBR 6.5 (kN) | CBFEM / ruptura | Verificação analítica |
|---|---|---|---|---|---|---|---|
| Janela 40, S355 | 258,18 | 265,00 | +2,6 % | VALIDADO | 290,37 | 0,91 | atende (CBFEM abaixo da ruptura) |
| Janela 40, S235 | 170,91 | 177,68 | +4,0 % | VALIDADO | 213,33 | 0,83 | atende (CBFEM abaixo da ruptura) |
| Janela 20, S355 | 322,73 | 330,88 | +2,5 % | VALIDADO | 362,96 | 0,91 | atende (CBFEM abaixo da ruptura) |
| Sem janela, S355 | 387,27 (= Ag fy/γa1) | 397,80 | +2,7 % | VALIDADO | — | — | governa o escoamento bruto |

Nos três casos com janela o CBFEM fica de 2,5 % a 4,0 % **acima** de An fy/γa1 e abaixo da ruptura. A ruptura por fu não é vista pelo CBFEM: a verificação analítica separada continua necessária sempre que ela puder governar (An fu/γa2 < An fy/γa1 não ocorre nestes aços).

### 1.21 Parafuso no modo produto pela NBR 8800:2024 (decisão do dono, 13/12/2026)

- Tração: Ft,Rd = Abe fub/γa2, Abe = 0,75 Ab (6.3.2.2, p. 83; 6.3.3.1, p. 84). Vale para parafuso comum e chumbador; antes o comum usava a As informada.
- Cisalhamento por plano de corte (6.3.3.2, p. 84): Fv,Rd = 0,45 Ab fub/γa2 (comum, ou rosca no plano de corte) ou 0,56 Ab fub/γa2 (rosca fora). Ab é a área bruta; a área de cisalhamento informada não vale neste modo. Outros fatores (0,4, 0,5, 0,6) são recusados como DADO INVÁLIDO.
- Não muda: modo comparação (EN) e a rigidez do parafuso (As).

| Caso | Antes | Depois | Manual NBR |
|---|---|---|---|
| Emenda 2 × M16, área de cisalhamento informada 157 mm² | 83,81 kN | = manual (tolerância 1,5 %) | 107,23 kN |
| T-stub modo 3 (2 × M24) | 415,99 kN | = manual (tolerância 2 %) | 402,12 kN |
| 2 × M16 a 45° | 131,39 kN | 130,04 kN | 130,04 kN |

Testes: `cbfem_joint_tests parafuso-area-nbr`, `template` e `parafuso-interacao-nbr`.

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

Texto da tela de Verificação para essas tipologias: "validado contra cálculo manual (caso X)". O status global do módulo só deixa de ser INDICATIVO nessas tipologias; nas demais continua INDICATIVO. **FEITO (Adendo 10, 1.2):** o modelo e o JSON de entrada v3 carregam `typology`, `origin` e a assinatura do gerador; o resultado traz `reference` e `indicative` (falso só com estado `validated`). Estados exibidos: "validado contra cálculo manual (caso X)", "ATENÇÃO (caso X, diferença +5,1 %)" e "INDICATIVO (motivo)". Com a regra de 1.16, os cinco casos de T-stub do selo saem como VALIDADO. A tela de Verificação do `cbfem_app` exibe o selo (2.2, feito).

### 5.1 Domínio de validade por tipologia (Adendo 10, 1.2)
O domínio de uma tipologia é a **caixa envolvente** (mínimo e máximo de cada um dos 59 parâmetros; o 59º é a rigidez do apoio) dos seus casos de referência, em `Femdll/src/cbfem/reference_table.inc` (gerado por `cbfem_joint_tests referencia-selo-dados` e conferido por `referencia-selo`). Parâmetro igual em todos os casos é um ponto (o modelo precisa ter exatamente esse valor, com folga relativa de 1e-9). Entram também: número de chapas, parafusos e soldas, direção da força do caso, presença de momento, medida de deformação, limite de deformação, gamas, malha e regra de malha. **A carga não entra na assinatura do gerador, mas entra no domínio** (direção e momento).
A distância ao domínio é o maior excesso relativo (excesso / valor do limite violado) entre os parâmetros fora da caixa; 0 = dentro. O caso mais próximo é o de menor distância euclidiana relativa entre os vetores de parâmetros. Estados: `validated` (gerado, não editado, dentro, veredito VALIDADO), `attention` (dentro, veredito ATENÇÃO) e `indicative` (qualquer outro caso, com o motivo). **A caixa é conservadora só em parte:** ela admite combinações entre dois casos que nunca foram calculadas (p. ex. espessura 25 mm com solda de 13,5 mm); isso é uma limitação declarada do critério provisório.

**`tstub`** (5 caso(s)); faixas:

| Parâmetro | Mínimo | Máximo |
|---|---|---|
| `plate0.thickness` | 10 | 30 |
| `bolt.gripLength` | 45 | 85 |
| `weld.throat` | 10 | 13.5 |
| `weld.lineV` | 21.3137 | 25.2735 |
| `criterion.meshSize` | 3 | 4 |
| `criterion.meshSecondary` | 6 | 8 |

Fixos: `plates` = 2, `boltGroups` = 1, `welds` = 1, `holes` = 1, `boltPositions` = 1, `contacts` = 1, `supports` = 4, `loadCases` = 1, `loads` = 1, `forceDirX` = 0, `forceDirY` = 0, `forceDirZ` = 1, `momentApplied` = 0, `plate0.width` = 50, `plate0.height` = 150, `plate1.thickness` = 10, `plate1.width` = 50, `plate1.height` = 100, `material.fy` = 235, `material.fu` = 360, `material.E` = 210000, `material.nu` = 0.3, `bolt.diameter` = 24, `bolt.effectiveArea` = 353, `bolt.fub` = 800, `bolt.c1` = 0.03, `bolt.c2` = 9.5, `weld.strength` = 360, `criterion.strainMeasure` = 1, `criterion.strainLimit` = 0.05, `criterion.mode` = 1, `criterion.gammaPlate` = 1, `criterion.gammaConnector` = 1.25, `criterion.gammaWeld` = 1.25, `criterion.betaWeld` = 0.8, `criterion.weldRotationSpring` = 1, `criterion.holeDivisions` = 4, `criterion.radialDivisions` = 4, `criterion.meshRuleMax` = 4.

**`endplate`** (1 caso(s)); faixas:

| Parâmetro | Mínimo | Máximo |
|---|---|---|
| (nenhuma: todos os parâmetros são pontos) | | |

Fixos: `plates` = 2, `boltGroups` = 1, `welds` = 1, `holes` = 1, `boltPositions` = 1, `contacts` = 1, `supports` = 4, `loadCases` = 1, `loads` = 1, `forceDirX` = 0, `forceDirY` = 0, `forceDirZ` = 1, `momentApplied` = 0, `plate0.thickness` = 16, `plate0.width` = 60, `plate0.height` = 100, `plate1.thickness` = 4.25, `plate1.width` = 60, `plate1.height` = 100, `material.fy` = 355, `material.fu` = 490, `material.E` = 210000, `material.nu` = 0.3, `bolt.diameter` = 20, `bolt.effectiveArea` = 245, `bolt.fub` = 800, `bolt.gripLength` = 57, `bolt.c1` = 0.03, `bolt.c2` = 9.5, `weld.throat` = 6, `weld.strength` = 360, `weld.lineV` = 11.0382, `criterion.strainMeasure` = 1, `criterion.strainLimit` = 0.05, `criterion.mode` = 1, `criterion.gammaPlate` = 1, `criterion.gammaConnector` = 1.25, `criterion.gammaWeld` = 1.25, `criterion.betaWeld` = 0.8, `criterion.weldRotationSpring` = 1, `criterion.meshSize` = 4, `criterion.meshSecondary` = 8, `criterion.holeDivisions` = 4, `criterion.radialDivisions` = 4, `criterion.meshRuleMax` = 4.

**`splice`** (1 caso(s)); faixas:

| Parâmetro | Mínimo | Máximo |
|---|---|---|
| (nenhuma: todos os parâmetros são pontos) | | |

Fixos: `plates` = 2, `boltGroups` = 1, `welds` = 0, `holes` = 4, `boltPositions` = 2, `contacts` = 0, `supports` = 3, `loadCases` = 1, `loads` = 1, `forceDirX` = 1, `forceDirY` = 0, `forceDirZ` = 0, `momentApplied` = 0, `plate0.thickness` = 20, `plate0.width` = 120, `plate0.height` = 80, `plate1.thickness` = 20, `plate1.width` = 120, `plate1.height` = 80, `material.fy` = 355, `material.fu` = 490, `material.E` = 210000, `material.nu` = 0.3, `bolt.diameter` = 16, `bolt.effectiveArea` = 157, `bolt.fub` = 800, `bolt.gripLength` = 40, `bolt.c1` = 0.0282686, `bolt.c2` = 9.84375, `bolt.shearArea` = 157, `bolt.shearFactor` = 0.6, `bolt.shearStiffness` = 200000, `criterion.strainMeasure` = 1, `criterion.strainLimit` = 0.05, `criterion.mode` = 1, `criterion.gammaPlate` = 1, `criterion.gammaConnector` = 1.25, `criterion.gammaWeld` = 1.25, `criterion.betaWeld` = 0.8, `criterion.weldRotationSpring` = 1, `criterion.meshSize` = 10, `criterion.meshSecondary` = 10, `criterion.holeDivisions` = 3, `criterion.radialDivisions` = 3.

**`baseplate`** (1 caso, 1.5): domínio de um só ponto, veredito REPROVADO, portanto sempre INDICATIVO.

**`gusset` e `doubleangle`:** sem caso de referência (SEM REFERÊNCIA): sempre INDICATIVO. **`custom`** e qualquer modelo editado depois do gerador (assinatura que não confere): sempre INDICATIVO. O `result.json` v3 devolve `reference` = {caseId, verdict (VALIDADO | ATENCAO | nenhum), inDomain, distanceToDomain, status, fromGenerator, differencePercent, reason, outside, text}; `indicative` = falso somente com `status` = `validated`.

## 6. O que muda se a medida (b) for revertida
Troca de uma constante (`kDefaultStrainMeasure`, `joint_model.h`) e dos bancos que dependem do padrão do template: o T-stub do livro volta a +1,5 % / −5,2 % / +3,0 % (medida (a)), e o caso tf20 em malha 3 mm passa de VALIDADO a ATENÇÃO.

### 1.11 Limite plástico em duas direções para a placa de 1.5 (Adendo 15 P5; só cálculo)

Dados: b = 100 mm (largura física, um chumbador por lado, e1 = 50), m = 0,5·(165 − 12) − 0,8·√2·10 = 65,19 mm, tp = 30, fy = 235.
Comprimentos efetivos (EN 1993-1-8, Tabelas 6.4 e 6.6, p. 77 e 80): os padrões que abrem em duas direções são maiores que a placa — circular 2πm = 409,6 mm e πm + 2e1 = 304,8 mm. A largura física limita: **leff = b = 100 mm**, duas charneiras retas paralelas à alma, atravessando toda a largura. Qualquer mecanismo em leque ou inclinado dentro de 100 mm tem charneiras mais longas que dissipam mais; pelo teorema cinemático ele só é candidato se der carga menor, nunca para aumentar a resistência.
**Resultado:** o limite em duas direções coincide com o do T-stub (2 Mpl/m por lado, 162,23 kN sem alavanca). **Ele não explica o excesso do CBFEM.** O "+13 %" citado no adendo é anterior à correção R3 do chumbador; o valor atual sem alavanca é +56,7 % (Lb 450), e a causa é a alavanca, que o CBFEM desenvolve (2F_chumbador/F de 1,29 a 1,50) e a comparação sem alavanca despreza. O ganho bidimensional que sobra é o do estado plano de deformação da placa larga, pequeno em b/t = 3,3 (M/Mpl medido em 1.10: 0,984 em b = 100 contra 1,056 em b = 300, com Lobatto 5).

### 1.12 Base de pilar I/H com momento e compressão (Adendo 11 C1)

`cbfem_joint_tests base-pilar-combinado` (`CBFEM_DIAG=1`). Pilar 150 × 150 (mesas 10, alma 8), placa 310 × 180 × 16, 4 chumbadores A36 Ø19, filetes de 8. **Manual:** equilíbrio de EN 1993-1-8, 6.2.8 (Tab. 6.7): F_T = (M + N z_C)/(z_C + z_T), N positivo em tração, z_C = 70 mm, z_T = 115 mm. Ele dá a força nos chumbadores sem precisar da resistência do concreto.

| Caso (no fator limite) | N (kN) | M (kNm) | Chumbadores tracionados, CBFEM | Equilíbrio | Diferença | Governa |
|---|---|---|---|---|---|---|
| compressão + momento, e = 150 | −209,9 | 31,49 | 105,78 kN | 90,78 kN | +16,5 % | solda da mesa comprimida |
| compressão + momento, e = 300 | −77,7 | 23,31 | 108,75 kN | 96,59 kN | +12,6 % | placa |
| tração + momento, e = 150 | +76,7 | 11,50 | 110,21 kN | 91,20 kN | +20,9 % | placa |
| compressão centrada | −772,6 | 0 | 0 | — | — | **solda** |

- A força maior nos chumbadores é a alavanca, que o equilíbrio de dois pontos despreza. É o lado **seguro** para o chumbador e **inseguro** se o resultado for usado para dispensar a espessura da placa (ver 1.5).
- **Compressão: limitação do modelo.** Não há contato direto entre o pé do pilar e a placa: toda a compressão passa pelos filetes. Numa base com a extremidade usinada e em contato, a norma permite transmitir por contato; aqui o resultado é conservador e a solda aparece como governante. Falta a opção de contato de topo (decisão do dono).
- **Compressão da placa e do concreto:** sem referência manual aplicável só ao aço (EN 1993-1-8, 6.2.5 e NBR 6.7 dependem da resistência do concreto). O aviso "verificar o concreto à parte" continua nas premissas. **Base de pilar segue INDICATIVA.**
