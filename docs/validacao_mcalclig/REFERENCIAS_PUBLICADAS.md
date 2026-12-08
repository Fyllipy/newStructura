# Referências publicadas adicionadas à pasta `normas/` (somente leitura)

Regra: fontes de terceiros; nada é calibrado para bater; divergência é analisada pelo texto da norma e relatada. Aqui só entram dados de entrada e resultados dos casos escolhidos, com fonte e página — nada de tabelas ou trechos inteiros.

Estado (06/12/2026): G1 (inventário) feito; **G2 revisado e executado em teste (I1)**; G7 parcial; G3 a G5 em andamento (ver o relatório). O Oliveira ex. 3 trata a resistência da base **com tração**; Sj,ini dele não vale como evidência.

## G1. Inventário

| Arquivo | Fonte, ano | Norma e edição | O que traz | Dados completos para reproduzir? | Serve a |
|---|---|---|---|---|---|
| `290.pdf` | Oliveira, tese UFMG, 2015 (acadêmica) | EN 1993-1-8:2005 (método dos componentes) | Cap. 5–6: pórticos com ligações semirrígidas; ex. 3 (6.4): base com 6 espessuras de placa e 3 chumbadores por lado; ex. 2.1/2.2: chapa de extremidade estendida com 6 espessuras. Tabelas com Mj,Rd, Sj,ini, FT,Rd, FC,Rd, modo de falha, curvas M–θ | **Parcial**: geometria da base na Figura 6.13 (lida); Ec, Lb, γ do chumbador e o comprimento do graute/arruela/porca **não estão** | 4, 172, 173 (com tração); 7 (chapa estendida) |
| `TF Espees Versão FINAL.pdf` | Leissmann, trabalho final UFMG, 2017 (acadêmica) | EN 1993-1-8:2005 e NBR 8800:2008 | Cap. 7: chapa de extremidade, 7 espessuras (6,35 a 25,4 mm), sem e com enrijecedor no pilar; Tabelas 7.1 a 7.4 (Sj,ini, Mj,Rd, classificação); exemplo 4.2.4 de Queiroz e Vilela (2012) | **Parcial**: tabelas e figuras são imagens; geometria da chapa e dos parafusos só nas figuras | 7 e variantes com enrijecedor |
| `content.pdf` | Gonçalves, dissertação UNL, 2014 (acadêmica) | EN 1993-1-8 (Eurocódigo 3) | Cap. 4: dois casos de estudo (chapa de extremidade não reforçada e reforçada) calculados à mão e no Powerconnect, erros relatados (<1 % no global do caso 1; "diferenças significativas" no caso 2: 15,76 % na resistência do banzo e alma da viga à compressão, 12,66 % na rigidez dos parafusos tracionados, ~100 % na solda ao corte). Quadros A.1 a A.10 | **Parcial**: quadros em imagem (equações 4.209–4.214 também) | 7 e variantes com enrijecedor |
| `2000ME_YuriIvanMaggi.pdf` | Maggi, dissertação USP-São Carlos, 2000 (acadêmica) | NBR 8800 (versão da época) e EC3 | Cap. 5–6: MEF de ligação viga-coluna com chapa de topo; tensões na viga, chapa e parafusos; comparação com os ensaios de Ribeiro (tese) | **Não** reproduz Sj,ini por componentes; serve como MEF/ensaio | 7 (comportamento, sem Sj,ini por componente) |
| `Manual Ligações para Estruturas de Aço.pdf` | Gerdau, 7ª ed., 2018 (oficial de fabricante) | NBR 8800:2008 | Catálogo de ligações LCPP/LCSP, LCHE, LCHS, LMPA, LMSS, LT/LMTS, EP1/EP2, PBR, PBE, LMMI, com "exemplos de utilização", fórmulas e tabelas de resistência de cálculo por perfil | **Sim** nos exemplos (ex.: PBE, cap. 11.3: W 250x73 com N = 1900 kN, M = 45 kN·m; tabela dá Md,max = 49,6 kN·m) | 0, 1, 152, 143, 136, 144, 4, 172, 173, 161–167 |
| `osmanilimasoaresjunior.pdf` | TCC UFJF, 2025 | NBR 8800:2024 | Ferramenta de dimensionamento de duas ligações viga-pilar (flexível e rígida) | a verificar | fonte **secundária**: nunca valida sozinha |
| `František Wald et al. - CBFEM book ... libgen.li.pdf` | Wald et al., IDEA StatiCa, 2021 (oficial: benchmarks do fabricante do programa) | EN 1993-1-8:2005, EN 1992-4 | Cap. 10: rigidez (CM × CBFEM); 3.8 e 3.9: chumbador e bloco de concreto; 5.7, 7.1–7.4, 12.2: chapa com 4 parafusos por linha, nós tubulares, ensaios de chapa. **O CBFEM é um MEF por componentes de terceiro, não um ensaio.** Único ensaio: base HEB 240 (Bajer et al., 2014) | ver G7 | 4, 172, 173; 144, 7; tubulares |

Fontes já em uso antes desta rodada: JRC 2015 (ex. 2.3.7, cap. 3), SCI P398 (apêndices C a F), CIDECT DG 9, EN 1993-1-8:2005, NBR 8800:2024, NBR 6118:2023.

## G2. Oliveira (2015), exemplo 3, item 6.4 — base com seis espessuras de placa (revisado em I1)

Fonte: `290.pdf`, Figura 6.13 (PDF p. 210) e Tabelas 6.9 e 6.10 (p. 211–212; trabalho 194–195). Inconsistência anotada: o texto escreve "16,88 mm"; tabelas e Figura 6.14 mostram "#15,88". **Vale 15,88 mm (5/8″)**; "16,88" é erro de digitação.

**Correção da rodada anterior (I1).** A versão anterior lia a figura errado (2 chumbadores por lado, área bruta do Ø25,4 mm) e, para fechar, **inferia** a soma dos chumbadores (317,2 kN) do modo 3 publicado: calibração circular. Foi removida. Releitura da Figura 6.13 renderizada a 300 dpi:

- **(a) Chumbadores:** a vista em planta mostra **6 chumbadores, 3 por lado** (furos Ø27), em 3 fileiras a 50 / 140 / 230 mm (cotas 50-90-90-50 na direção paralela às mesas) e a 240 mm entre lados (cotas 50-240-50); os chumbadores ficam fora das mesas do pilar.
- **(b) Área resistente:** o chumbador de 1″ é rosca UNC de 8 fios por polegada; área resistente à tração **0,606 pol² = 391 mm²** (tabela de roscas UNC do AISC Manual; confere com a fórmula de ASME B1.1, π/4 (d − 0,9743 p)² = 390,8 mm²). É valor de tabela: **não está em nenhum texto da pasta `normas/`** (conferência pendente). Não é a área bruta (506,7 mm²).
- **(c) Ft,Rd sem inferência:** 0,9 · 380 · 391 / 1,25 = 106,98 kN por chumbador; 3 por lado = **320,9 kN contra 317,2 kN publicados (+1,2 %)**. Fecha dentro de 5 % **sem inferência**; a inferência e a dependência dela foram removidas do teste e dos documentos.
- **(d) Condição de alavanca:** a Tabela 6.2 da EN com a emenda AC2 (página 68 do PDF, renderizada) dá **Lb* = 8,8 m³ As nb / (Σleff,1 tp³)**, com nb = "número de fileiras de parafusos (com 2 parafusos por fileira)". O pareamento correto é **As de um chumbador × nb**, contra Σleff do mesmo T-stub. Para 3 chumbadores em linha a definição de nb é ambígua (1,5 fileira de 2). Resultado da sensibilidade (modo e erro de FT,Rd, t = 19,05 e 22,23): nb = 1 ou 1,5: sem alavanca, **−31,6 % e −16,1 %**; nb = 2: acerta 19,05 e erra 22,23 (−16,1 %); **nb = 3 (um por chumbador, área total contra comprimento total): reproduz os modos e os erros caem para +0,8 % e +0,7 %**. **Sim, o desvio anterior vinha de pareamento errado** (As de um chumbador contra o T-stub inteiro). O programa usa nb = nº de chumbadores do T-stub por padrão; é a leitura que a dimensão sustenta, mas **o texto da EN não a fixa**, e a escolha coincide com a do autor: é premissa declarada, não verificação.
- **Lb** pela EN (8 d + graute 50 mm + placa + arruela 4 mm + meia porca 11,1 mm) = 284 a 300 mm; a decisão de alavanca é robusta a ±20 mm nesses valores (limites de Lb* de 911, 527, 332, 222, 156, 114 mm).

Entradas: W150x29,8 A572 (d 157, bf 153, tf 9,3, tw 6,6); placa 340 × 280 mm A36 (fy 250); fck = fgk = 30 MPa; solda 6 mm; m = 36,7 mm e leff = 140 mm (Tabela 6.6, 0,5 bp).

### (e) Erros por caso (teste executado; `EVIDENCIA_BASES.csv`)

| t (mm) | FT,Rd pub. → programa (kN) | erro | modo pub. → programa | Mj,Rd pub. → programa (kN·m) | erro | FC,Rd pub. → programa (kN) | erro |
|---|---|---|---|---|---|---|---|
| 15,88 | 229,6 → 231,7 | +0,9 % | 2 → 2 | 44,5 → 44,9 | +0,9 % | 302,1 → 302,1 | 0,0 % |
| 19,05 | 253,1 → 255,2 | +0,8 % | 2 → 2 | 49,1 → 49,5 | +0,8 % | 377,9 → 377,9 | 0,0 % |
| 22,23 | 280,9 → 283,0 | +0,7 % | 2 → 2 | 54,5 → 54,9 | +0,7 % | 460,4 → 460,4 | 0,0 % |
| 25,40 | 307,6 → 307,6 | 0,0 % | 1-2 → 1-2 | 59,6 → 59,6 | +0,1 % | 549,6 → 549,6 | 0,0 % |
| 28,58 | 317,2 → 320,9 | +1,2 % | 3 → 3 | 61,5 → 62,2 | +1,2 % | 617,0 → 645,5 | +4,6 % |
| 31,75 | 317,2 → 320,9 | +1,2 % | 3 → 3 | 61,5 → 62,2 | +1,2 % | 617,0 → 713,5 | **+15,6 %** (diverge) |

FC,Rd usa fjd = 0,85 · 30 / 1,5 = 17 MPa (valor de cálculo, não inferido). Para t = 31,75 o autor aplica um limite que o texto não descreve: **diverge (documentado)**; não afeta Mj,Rd, que é governado pelo chumbador.

**Critério A (≤ 5 %) para Mj,Rd:** atendido nos 6 casos do Oliveira **só com nb = nº de chumbadores (premissa não confirmada pelo texto da EN)**; com a leitura literal (nb = 1,5), 4 de 6. Os casos do P398 E.1 e do JRC 2.3.7 contam à parte (2 situações e 2 resistências, ambos oficiais; nenhum fixa nb, ver J1(c)).

### Sj,ini do Oliveira: descartado como evidência

A Figura 6.14 mostra que o valor publicado (≈ 1,4·10⁵ kN·m/rad) é a **inclinação das curvas M–θ do próprio autor** (M ≈ 30 kN·m em ≈ 0,0003 rad), isto é, o método dele, fora da EN. A EN completa dá 71 % a 84 % **abaixo** dele (2,3 a 3,7·10⁴ kN·m/rad, com a área correta dos chumbadores). **Esta fonte não serve para Sj,ini**; o teste registra as linhas como "diverge (documentado)" e não como validação.

### (d do pedido anterior) Oliveira × MEF caso (b) (alavanca, +57 %)

Com Sj,ini do Oliveira descartado, **não há comparação a fazer**: o valor publicado não é da EN. O MEF (b) continua isolado (EN +57 % com alavanca).

### Contagem das linhas de evidência (I2)

Teste `TestBasePublishedExamples`: 10 slots passam (6 de validação ou guarda, 3 de divergência documentada, 1 de casos não avaliados). **Linhas de evidência: 24 validado | 11 diverge (documentado) | 3 não avaliado** (CSV com coluna `situacao`). "Passou" não significa validado: as 11 linhas divergentes são os modos com nb = 1 e 1,5, FC,Rd em t = 31,75 e os seis Sj,ini descartados; as 3 não avaliadas são HEB 240 (Bajer), SHS 150×16 e o 10.2.

## J1. nb da condição de alavanca (Tabela 6.2, emenda AC2)

Lb* = 8,8 m³ As nb / (Σleff,1 tp³); nb = "número de fileiras de parafusos (com 2 parafusos por fileira)". O código das bases (desligado) agora recebe `nb` como parâmetro **obrigatório, sem valor padrão** (`JointComponents.h`, `baseTensionTStubResistance`). O teste registra os dois cenários.

**(b) Oliveira, 6 casos** (FT,Rd e Mj,Rd com erro; modo programa; publicado: 2, 2, 2, 1-2, 3, 3):

| t (mm) | Lb* nb=1,5 / nb=3 (mm) | nb = 1,5 (literal): modo, erro FT / Mj | nb = 3 (leitura do Oliveira): modo, erro FT / Mj |
|---|---|---|---|
| 15,88 | 456 / 911 (Lb 284) | 2: +0,9 % / +0,9 % | 2: +0,9 % / +0,9 % |
| 19,05 | 264 / 527 (Lb 287) | **1-2: −31,6 % / −31,7 %** | 2: +0,8 % / +0,8 % |
| 22,23 | 166 / 332 (Lb 291) | **1-2: −16,2 % / −16,2 %** | 2: +0,7 % / +0,7 % |
| 25,40 | 111 / 222 (Lb 294) | 1-2: 0,0 % / +0,1 % | 1-2: 0,0 % / +0,1 % |
| 28,58 | 78 / 156 (Lb 297) | 3: +1,2 % / +1,2 % | 3: +1,2 % / +1,2 % |
| 31,75 | 57 / 114 (Lb 300) | 3: +1,2 % / +1,2 % | 3: +1,2 % / +1,2 % |

Na leitura literal divergem **t = 19,05 e 22,23**: com Lb* abaixo de Lb (264 < 287; 166 < 291 mm) a alavanca "não se desenvolve" e o modo 2 (que governa no publicado) deixa de existir, restando o modo 1-2 (2 Mpl/m), menor que o modo 2.

**(c) Outras fontes:** nada fixa a leitura. EN 6.2.4 e 6.2.6.12: só repetem "número de fileiras com 2 parafusos por fileira". JRC 2015 (Wald, 2.3.4, eq. 2.50): Lb,min = 8,82 m³ As / (leff t³), com As = área do parafuso e leff do T-stub equivalente, **sem fator nb** (uma fileira de 2 parafusos, coerente com nb = 1 da EN). SCI P398 E.1 e JRC 2.3.7: o teste verifica que nb = 1 ou 2 (JRC) e nb = 2 ou 4 (P398) dão o mesmo modo (Lb muito acima de Lb*): **não discriminam**. CBFEM book: cita só o efeito de alavanca (sem a fórmula). **Nada achado** com chumbadores em fileira de 3 ou mais.

## J2. Área do chumbador de 1″ (dois critérios, ambos declarados)

| Cálculo | Área (mm²) | Ft,Rd por chumbador (kN) | 3 por lado (kN) | erro vs 317,2 kN |
|---|---|---|---|---|
| EN 1993-1-8, Tabela 3.4: 0,9 fub As / γM2, As = 391 (tabela de roscas UNC, **fonte externa, não está na pasta**), γM2 = 1,25 | 391,0 | 106,98 | 320,9 | +1,2 % |
| NBR 8800:2024, 6.3.2.2 e 6.3.3.1: Abe fub / γa2, Abe = 0,75 Ab = 0,75 · 506,7; γa2 = 1,35 (Tabela 3, combinações normais) | 380,0 | 106,97 | 320,9 | +1,2 % |

As duas contas diferem em 0,01 % e dão o mesmo resultado (+1,2 %); não se escolheu a que fecha melhor. O produto aplicaria a NBR (0,75 Ab, 6.3.2.2); o Oliveira usa a EN.

## J3. Diálogo antigo de verificação (`ConnectionDialog`)

É **alcançável**: o botão "calculadora" do Gerenciador de ligações abre `MainWindow::onOpenConnectionCalculator` (`MainWindowConnectionStates.cpp:685`). O veredito agora usa o rótulo da causa (mesmo enum), com teste (`TestConnectionState::calculatorDialogVerdictNamesTheCause`).

## G4a. Manual Gerdau (NBR 8800:2008), bases PBR e PBE

Fonte: `Manual Ligações para Estruturas de Aço.pdf`, cap. 10 (PBR, tabelas das p. 205–232) e cap. 11 (PBE, p. 235–266). **Só os casos escolhidos**; as figuras foram renderizadas para ler placa, bloco e espessura. Os perfis conferem com `data/catalog_steel.json`.

Coeficientes de 2008 **deduzidos das fórmulas do próprio manual** (10.4 e 11.4), usados só no teste: concreto fc ≤ fck √(A2/A1) / (1,4 × 1,4) ≤ fck, com A2 homotético contido no bloco; placa tp ≥ √(6 Mmax / (1,25 fy / 1,1)), Mmax = fc l²/2, l = máx(m, n), m = (Apb − 0,95 d)/2, n = (Bpb − 0,80 bf)/2. Texto de 2024 (6.7.2.2 a, página renderizada): tp,min = ℓmax √(2 σ / (fy/γa1)); σc,Rd = mín(0,85 fck/γc √(A2/A1); 1,7 fck/γc) (funções do produto `basePlateMinThicknessUniform` e `basePlateBearingStrength`, extraídas de `checkBasePlate` sem mudar a conta).

**PBR (12 casos, fck 20 MPa, A36):**

| Grupo | Casos | Governa | Fórmula do manual (2008) vs publicado | NBR 8800:2024 (funções do produto) vs publicado |
|---|---|---|---|---|
| placa (flexão) | 10 de 12 (W150 22,5/29,8/37,1, W310 21/38,7/52) | placa | **−0,0 a +0,2 %** | **+20,0 a +20,2 %** |
| concreto sob a placa | W150x29,8 t=25 (857) e W150x37,1 t=31,5 (979) | concreto | **+4,2 %** (manual ~4 % abaixo do cálculo; resíduo **sem explicação**) | +24,0 % |

Modos de falha cobertos: flexão da placa (10) e compressão no concreto (2). **Tração/arrancamento dos chumbadores: não há no PBR** (só 2 chumbadores sem tração). **Ancoragem no concreto continua ⊘ no programa; nada foi liberado.**

**Diferença de edição.** A tensão que a placa suporta na NBR 8800:2024 é 0,5 fyd t²/ℓ²; na fórmula do manual é (1,25/3) fyd t²/ℓ² = 0,4167 fyd t²/ℓ². Razão 2024/manual = **1,200 em todos os 10 casos de placa** (testado). A diferença está **demonstrada na aritmética das duas fórmulas**, mas **atribuí-la à mudança de edição não está demonstrado**: o texto da NBR 8800:2008 não está na pasta, e o 1,25 e o limite fck/(1,4·1,4) são escolhas impressas no manual. **Não aceita como explicada: investigação.** O programa, pela NBR 8800:2024, dá +20 % em relação ao manual nos casos de placa. O programa não aceita a placa livre do manual (deriva a placa da Tabela 18 dos chumbadores), por isso a comparação é feita pelas funções da fórmula, não por `checkBasePlate`.

**PBE (W250x73, placa 500 × 350 × 50 mm, 4 chumbadores Ø1½″ a 380 mm, bloco 900 × 750 mm):** a espessura de 50 mm está **cotada na figura** (corte A-A). A fórmula do manual (casos 1 a 3 do 11.4 + momento da placa na face da mesa, 1,25 fy/1,1) reproduz o Mdmax tabelado em **18 de 21 pontos (|erro| < 0,05 %)**, todos governados pela flexão da placa. Nos 3 últimos pontos (N = 246, 123 e 0 kN) a tabela para em T = 474 kN e o cálculo sem esse limite passa dela (+4,0 %, +27,6 %, +56,9 %): o limite que a tabela usa **não foi identificado** (não é o chumbador, que resiste a ≈ 1013 kN): **diverge (documentado), investigação**. Exemplo 11.3 (Nd = 1900 kN, Md = 45 kN·m): o manual adota o menor Mdmax entre 1843 e 1966 kN (49,6); o cálculo direto em 1900 kN dá mais; 45 < ambos: **a base é adequada** como no manual. Pela NBR 8800:2024 a base PBE não foi calculada com o programa (mesma limitação de geometria).

Contagem das linhas de evidência (`EVIDENCIA_BASES.csv`): **60 validado | 28 diverge (documentado) | 3 não avaliado**.

## Pendente (registrado no plano)

G3 (Leissmann, Gonçalves), G5 (UFJF), G7 (restante) e as demais famílias do manual (LT/LMTS, LMPA, LMSS, EP, LCPP/LCSP, LCHE, LCHS, LMMI) ficam para a próxima rodada.

## G7. CBFEM book (Wald et al., 2021)

### (a) Base — cap. 10.3 (`cbfem.txt` p. 205–208 do livro)

| Caso | Dados | Resultado publicado | Reprodução |
|---|---|---|---|
| Ensaio HEB 240 (Bajer et al., 2014) | HEB 240; placa 330 × 440 × 20 S235; 4 M20 8.8 (As = 245 mm²); C20/25; graute ~30 mm; cabeça Ø60; N = −400 kN | **Sj,ini medido 10 MNm/rad** (dois ensaios); CM 29 MNm/rad; CBFEM menor que 29 (CBFEM usou Lb = 12 d) | **dados incompletos**: a posição dos chumbadores ("offset top 50, left −20") não define a bitola; não reproduzi o CM |
| Verificação SHS 150×16 | placa 350 × 350 × 20 S420; 4 M20 8.8; graute 30; bloco 750 × 750 × 800 C20/25; N = −762 kN, M = 56 kN·m | k13 = 15, k15 = 11, k16 = 2 mm; **CM 29 MNm/rad; CBFEM 10,4 MNm/rad** | perfil **tubular**: o código das bases é só de perfil I; **não reproduzido** |
| Benchmark 10.3.4 | mesmo; N = −756 kN, M = 56 kN·m | Rd,c = 67,2 kN (cone de concreto), Ed = 65,6 kN (97,7 %); σ = 24,4 × fjd = 26,8 MPa (91,1 %); θ = 5,205 mrad, Sj = 10,760 MNm/rad | não reproduzido |

**Lb usado pelo livro:** o livro diz que Lb é "soma da espessura da arruela, da placa, do graute e do comprimento livre embutido, 8 d" (cap. 3.8.1), e que a rigidez do chumbador é E·As/Lb; não dá o número usado no CM. Pelos k publicados no caso SHS: k16 = 2,0·As/Lb = 2 mm para As = 245 mm² implica Lb ≈ 245 mm (sem alavanca) ou 196 mm (com alavanca); a soma pela EN (8·20 + 30 + 20 + arruela + meia porca) dá ≈ 220 mm → k16 ≈ 2,2, arredondado para 2. **Consistente com a EN; premissa, não dado do livro.** Sensibilidade: ±20 % em Lb mudam k16 em ∓17 % e Sj,ini em menos de 6 %, porque k13 e k15 dominam.

**O ensaio publicado dá rigidez inicial menor que a do método da EN:** 10 MNm/rad medidos contra 29 do CM (a EN supera o ensaio em 190 %). O CBFEM (10,4 no caso SHS; "menor que 29" no HEB 240) aproxima o ensaio. O ATENA (MEF de pesquisa) dá rigidez maior que a medida.

**Proposta ao usuário** (não implementada): se as bases forem liberadas com tração, liberar primeiro **Mj,Rd**, e mostrar **Sj,ini só com aviso visível na ficha e no memorial** citando que o ensaio publicado (Bajer et al., 2014, via CBFEM book 10.3.2) deu 10 MNm/rad contra 29 pelo método da EN, e **sem classificar a base a partir de Sj,ini sem esse aviso**. A ficha preparada (desligada) deve carregar o aviso.

### Tabela única de evidência das bases (domínio com tração)

| Fonte | Tipo | Grandeza | Publicado | Programa (EN, desligado) | Erro |
|---|---|---|---|---|---|
| JRC 2015, 2.3.7 | oficial | Sj,ini (kN·m/rad) | 37 902 | já testado (`baseAssemblyReproducesTheJrcRotationalStiffness`) | −1,2 % (sem arredondar; 0,0 % com os arredondamentos do autor) |
| JRC 2015, 2.3.7 | oficial | FT,3,Rd e FT,1-2,Rd | 205,1 e 417,4 kN | teste executado | ≤ 0,01 % |
| SCI P398 E.1 | oficial | Fc,pl,Rd; FT,Rd; razões de utilização (s.1 e s.2) | 2193; 812 kN; 0,978; 0,985 | teste executado | ≤ 0,3 % |
| Oliveira 2015 | acadêmica | FT,Rd, Mj,Rd e FC,Rd (6 espessuras, sem inferência) | ver G2 | teste executado | ≤ 1,2 % (FC t = 31,75: +15,6 %) |
| Oliveira 2015 | acadêmica (**descartada para Sj,ini**) | Sj,ini | 1,24–1,44·10⁵ (método do autor) | teste executado | −71 % a −84 % |
| CBFEM book, ensaio Bajer 2014 | ensaio (via livro oficial) | Sj,ini | 10 MNm/rad medido | CM do livro: 29 | CM +190 % sobre o ensaio |
| CBFEM book, SHS 150×16 | MEF de terceiro | Sj,ini | CM 29 / CBFEM 10,4 | não reproduzido (tubular) | — |
| MEF desta pasta (a)–(d) | MEF provado em tipo 7 | Sj,ini | — | EN | −22 %, +57 %, −0,9 %, −25 % |

Conclusão sobre o critério A: **Mj,Rd com tração: atendido por 9 casos em 3 fontes (JRC, P398, Oliveira; esta com premissas declaradas); Sj,ini com tração: não atendido** (um caso oficial a favor, JRC; o Oliveira não vale como fonte; o ensaio e o MEF contra). **Nenhuma base é liberada.**

### (c) Caps. 10.1 e 10.2 — soldada e chapa de extremidade com enrijecedor (reforçam 144 e 7)

- **10.1, soldada IPE 400 / HEB 300 S235, a_f = 9 mm, a_w = 5 mm** (CM: k1 = 4,7; k2 = 9,6; k3 = 9,6; 2/3 Mj,Rd = 123 kN·m; **Sj,ini = 74,3 MNm/rad**; Mj,Rd = 185 kN·m; CBFEM 82,0 e 198 kN·m). Conferi à mão com HEB 300 (d 300, bf 300, tf 19, tw 11, r 27, A 14 910 mm²): Avc = 4745 mm², z = 386,5 mm, k1 = 0,38·Avc/(β z) = **4,67 (−0,6 %)**; beff,c,wc = tfb + 2√2·a + 5(tfc + r) = 269,0 mm, dc = 208 mm, k2 = k3 = 0,7·beff·tw/dc = **9,96 (+3,7 %)**; com os k publicados, Sj,ini = E z²/Σ(1/k) = **74,5 MNm/rad (+0,3 %)**. A diferença de 3,7 % em k2 e k3 não está explicada pelo texto (beff do livro seria 259 mm). Falta o teste com `computeStiffness` (tipo 144) — **não escrito**.
- **10.2, chapa de extremidade IPE 330 / HEB 200, M24 8.8, chapa 15 mm, enrijecedores 15 mm no pilar** (CM: k1 = 3,0; keq = 10,8; Sj,ini = 40,2 MNm/rad; Mj,Rd = 107 kN·m; CBFEM: 41,2 MNm/rad a 50 kN·m): a geometria da chapa (gabarito dos parafusos) está só na Figura 10.2.1; **não reproduzido**.

### (d) Arrancamento — caps. 3.8 e 3.9 e benchmark 10.3.4

- O livro avalia a resistência do chumbador pela **EN 1992-4:2018** (aço pela EN 1993-1-8, 6.2.6.12; cone de concreto por EN 1992-4) e o concreto sob a placa pela EN 1993-1-8, 6.2.5, e EN 1992-1-1, 6.7 (fjd); a rigidez do chumbador é E·As/Lb.
- **NBR 8800:2024, 6.7.1.3** lista "arrancamento do chumbador" entre os estados-limite últimos da base e 6.7.2 dá o dimensionamento por aderência (comprimento de ancoragem, armadura vertical); **o cone de ruptura do concreto da EN 1992-4 não está nem na NBR 8800:2024 nem na NBR 6118:2023** (esta não trata chumbadores). O produto verifica a ancoragem por aderência (NBR 6118:2023, 9.4.2) e mantém ⊘ "LIMITE DO MÉTODO" para o resto. **Nada foi implementado nem liberado.**

### (e) Caps. 5.7, 7.1 a 7.4 e 12.2 — leitura parcial

- **5.7, chapa de extremidade com 4 parafusos por linha:** o T-stub modificado de Jaspart et al. (2010) com modos 1, 2 (com e sem alavanca) e 3; comparação com ensaios de Samaan et al. (2017) (S450, 8.8): resistências à flexão (kN·m) **ensaio / ROFEM / CBFEM / CM**: F20 427/394/204/154; F32 393/422/229/242; ENS20 470/461/384/251; ENS32 495/495/407/342; EX20 494/525/445/272. O CM modificado (sem alavanca) fica **abaixo do ensaio em 18 % a 64 %**: serve de alerta ao tipo 7 com 4 parafusos por linha (não coberto), não de validação.
- **7.1–7.4 (nós tubulares CHS e RHS, placa em CHS, T RHS–H/I) e 12.2 (validação experimental de chapa de extremidade):** só o índice foi conferido; **não li os capítulos por inteiro nesta rodada**. Registrado como pendência; o que serviria às tipologias 181–186 (tubulares) está nesses capítulos e não foi usado.

## Situação desta rodada

- **Compilado e executado:** `TestBasePublishedExamples` (10 slots) e as funções desligadas de `JointComponents`. Fases vermelhas: os slots do Oliveira falhavam com os dados antigos (2 chumbadores, área bruta, inferência): o teste revisado exige o modo certo em t = 19,05 e 22,23, que o pareamento antigo não dava.
- **Ainda não feito:** G3 a G5, G7 (restante). Ver o relatório da rodada.

## K1: PBE, os 3 pontos finais (N = 246, 123, 0 kN) e o portão da liberação

- **O que governa:** a flexão da placa (50 mm) no lado tracionado, na face da mesa do pilar: Td,máx = (tp²/6)(1,25 fy/1,1) bf / (braço) = 118,4 N·mm/mm × 254 mm / 63,5 mm = **473,5 kN** (largura bf, braço = chumbador − d/2). Com Td = 473,5 kN os três pontos saem em 209,9 / 189,4 / 168,9 kN·m, iguais à tabela (< 0,1 %). **Hipótese não impressa no manual** (ele só diz "Mmax = momento máximo de cálculo na placa"); sem parâmetro livre (bf e d do catálogo, braço da figura). Os chumbadores (2 × ø1 1/2": 506,7 kN) não governam. É o domínio de tração (caso C3 da NBR 8800:2024, 6.7.2.2-c; casos 3 e 4 do manual), com a simplificação de bloco triangular sobre A/2.
- **Código desligado (EN, FT,Rd = 506,7 kN, modo 3; FC,Rd = 1533 kN):** N = 0: 156,7 (−7,2 %); 123: 171,4 (−9,5 %); 246: 186,1 (−11,3 %); 369: 200,8 (+3,0 %); 492: 215,5 (+25,6 %); 615: 230,2 (+55,3 %); 737: 244,7 (+95,8 %).
- **Decisão do portão:** abaixo de N ≈ 246 kN a EN fica no lado seguro (−7 a −11 %). Acima, o concreto governa no manual (bloco triangular, fc ≤ 18,4 MPa) e a EN (fjd uniforme) passa do manual. Liberado só até 55 % de FC,Rd (o ponto N = 369, 57 %, concorda +3 %; o seguinte, 65 %, diverge +26 %).

## K5 (parcial): CBFEM book 10.1, soldada IPE 400 / HEB 300 (S235, a_f = 9 mm), computeStiffness/computeResistance
k1 = 4,66 (pub. 4,7); k2 = k3 = 9,96 (pub. 9,6; +3,7 %, não explicado pelo texto); Sj,ini = 75,5 (pub. 74,3; +1,7 %); Mj,Rd = 199,1 kN·m, governa Fc,wc (pub. CM 185; +7,6 %; o CBFEM do livro dá 198). Divergências registradas, nada ajustado. **10.2 (IPE 330 / HEB 200) não feito** (gabarito dos parafusos só na figura); HEB 240 não reproduzido (sem geometria).

## L3: PBE do manual Gerdau em outros 5 perfis (p. 243, 254, 257, 263, 264), pelo fluxo do produto
Geometria lida nas figuras renderizadas (placa A × B, afastamento e distância entre chumbadores, ø; espessura da placa = cota interna do par "50 | t" do corte A-A: 31,5 / 37,5 / 50; perna do filete só quando impressa — W150x37,1: 8 mm; nos demais, 0); perfil de `data/catalog_steel.json`; fck = 20 MPa. Slot `gerdauPbe_l3_otherProfiles` (`TestBasePublishedExamples.cpp`).
- **A leitura está certa:** a fórmula de 2008 (casos 1 a 4 + momento da placa) reproduz a região comprimida da tabela em todos os perfis (|erro| < 1 % em 16 a 18 dos 21 pontos).
- **Resultado no domínio liberado (4 chumbadores, 2 por fileira, N ≤ 0, concreto ≤ 55 % de FC,Rd): 19 pontos, 12 CONTRA A SEGURANÇA** (Mj,Rd da EN acima do Mdmax do manual): W200x59 N=76/0: +47,6 / +58,8 %; W200x100 N=475: +15,5 % (N=356/237/119/0: −4,2 / −17,2 / −14,9 / −12,2 %, conservador); W250x44,8 N=169/113/56/0: +7,2 / +9,9 / +13,1 / +16,8 %; W250x38,5 N=146/97/49/0: +7,9 / +10,3 / +13,0 / +16,4 %; W150x37,1 N=128: +15,2 % (N=86/43/0: −2,4 / −4,1 / −0,7 %).
- **Causa provável (não demonstrada):** na cauda tracionada o manual para em um limite de tração que **não está impresso**. O limite inferido no W250x73 (flexão da placa com largura bf, K1) **não vale nos outros perfis**: a tabela do manual fica acima dele (ex.: W200x59 N = 0: manual 83,9; fórmula com o limite inferido 71,7; EN 133,2). A tração da EN (T-stub, 2 chumbadores) é bem maior que a do manual.
- **O limite de 55 % de FC,Rd é empírico**: foi fixado abaixo do último ponto que concorda com o manual em UM perfil (W250x73, N = 369 kN, 57 %, +3 %). **Não se sustenta nos demais perfis** (acima).
- **Dentro do domínio liberado pelo portão:** Gerdau PBE (6 perfis, só estes pontos). **Fora (4 e 3 chumbadores por fileira):** P398 E.1 e Oliveira. **Independentes do manual Gerdau:** JRC 2.3.7 e CBFEM 10.1 (este último não é base com tração).
- **Ação:** nada alterado no domínio (regra do dono). O teste fixa o achado (inside = 19, unsafe = 12); a decisão de restringir ou desligar é do dono.

## L4: CBFEM 10.1 (soldada IPE 400 / HEB 300, S235) decomposta, produto × livro (p. 198–200)
Memória do produto (`STRUCTURA_L4_DUMP=1` no slot `cbfem_10_1_weldedEavesJoint`). Valores dos dois lados em cada parâmetro:

| Parâmetro | Produto | Livro | Observação |
|---|---|---|---|
| dc = hc − 2 tfc − 2 rc | 208 mm (r = 27) | não impresso | com r = 0 o produto dá k2 = 3,94 (Sj,ini 37,5): o raio é essencial |
| z = d − tfb | 386,5 mm | não impresso | Sj,ini publicado implica Σ1/ki = 0,4222 mm⁻¹ com z = 386,5 |
| Avc | 4743 mm² | não impresso | k1 = 4,663 (pub. 4,7): confere |
| beff,c,wc = tfb + 2√2 ap + 5 (tfc + s) | 268,96 mm (ap = 9 garganta, s = rc = 27) | não impresso | k2 = 9,957; o publicado (9,6; k2 implícito ≈ 9,63) pede beff ≈ 260 mm |
| ω, kwc, ρ | 0,815; 1,0; 1,0 (λp = 0,67) | não impresso | ρ = 1 e kwc = 1 não explicam a diferença |
| γ de escoamento | 1,10 (NBR 8800) | EN: 1,00 | com 1,00 o produto sobe a Mj,Rd para 219 (afasta do publicado) |
| Fc,wc,Rd = Ft,wc,Rd | 515,1 kN | implícito 478,7 kN (185/386,5) | Fc,fb = 684 kN e Vwp = 526 kN não governam |

- **k2 = k3 (+3,7 %) e Sj,ini (+1,7 %):** o parâmetro responsável é a **dimensão da solda em beff** (ap). Lendo o "9 mm" como perna (a = 9/√2 = 6,36 mm) o produto dá k2 = k3 = 9,68 (+0,8 %), Sj,ini = 74,5 (+0,3 %). O texto do livro diz "throat thickness 9 mm", que é a leitura do produto; a leitura da perna reproduz os números, mas **contraria o texto** (não demonstrado qual o livro usou). Nada foi alterado.
- **Mj,Rd (+7,6 %):** com a = 9/√2 o produto dá 195,4 (+5,6 %); o restante não vem da solda, de ρ, de kwc nem do raio. O livro mostra CM = 185 e CBFEM = 198 para a mesma junta (7 % entre si); **o produto (199,1) concorda com o CBFEM do livro em +0,5 %** e fica +7,6 % acima do CM do livro. O livro não imprime Fc,wc, beff nem ω de CM: não é possível apontar o parâmetro do CM publicado. A resistência da NBR usa γa1 = 1,10; com γ = 1,00 a divergência cresce.
- **Conclusão:** não é erro do produto demonstrável; é diferença de leitura da fonte (ap) mais valores de CM não impressos. Divergência mantida documentada (diverge), sem ajuste, sem alteração de golden.

## M1: inventário dos documentos novos (ligações mistas, emendas e tubulares) — rodada L/M
Lidos por extração de texto completa; tabelas e figuras de resultados renderizadas e conferidas (Tristão Tab. 7.4 e Bessa Tab. 7.6 e Yılmaz Tab. 3.1). Nada foi copiado além dos dados dos casos escolhidos. **Nada novo foi liberado ao usuário.**

| Documento | Fonte, ano | Tipo | Norma/edição | Traz | Entradas completas? | Serve a | Limitações |
|---|---|---|---|---|---|---|---|
| `2006DO_GustavoAlvesTristao.pdf` | Tristão, tese USP/EESC, 2006 (282 p.) | ensaio (5 monotônicos + cíclicos, IST Portugal) + MEF + método analítico | EC3 e EC4 | Sj,ini, momento máximo, capacidade de rotação, curva M–θ; Tab. 7.4 (exp × MEF × EC3) | geometria nos cap. 3–4 (a conferir caso a caso); curva em figura | 161–167 (viga mista–pilar de extremidade com cantoneiras de assento e alma) | EC3 analítico **ignora a força axial no pilar** (superestima 0,61–0,65 nos 2 ensaios com axial); Sj,ini tomada a 60 kN·m |
| `2009DO_WilliamOliveiraBessa.pdf` | Bessa, tese USP/EESC, 2009 (278 p.) | ensaio (protótipos isolados TNRSS/TRSS e pavimento tipo) + MEF + analítico | EC3/EC4 | Mrd e Sj,ini (Tab. 7.6) | parcial (geometria em cap. 4; resultado de pavimento tipo depende do modelo global) | 161–167 | ligação isolada × em pavimento muda a rigidez em 1,5 a 1,8× |
| `7082-22620-1-PB.pdf` | Duarte da Costa, Obiala, Odenbreit, ASCCS 2018 (Luxemburgo/UPV) | 8 ensaios + MEF (Abaqus) + método analítico novo | EN 1994-1-1 (Tab. A.1), EN 1993-1-8 | rigidez e **capacidade de rotação** (Tab. 1, 15 simulações); comprimento efetivo Lj proposto | **não**: geometria dos ensaios está na tese de origem [1], fora da pasta | 161–167 (parte da armadura e da laje; ligação é laje mista *slim-floor* CoSFB com chapa de extremidade, **não** cantoneiras) | só serve ao componente armadura e à capacidade de rotação |
| `index.pdf` | Yılmaz, dissertação METU, 2008 (79 p.) | ensaio (5 vigas IPN140, M6 8.8, 1 sem emenda) + MEF | AISC (projeto parcialmente resistente) | rigidez secante **do sistema** (kN/mm), amolecimento 18–52 % (Tab. 3.1) | geometria sim; **sem rigidez rotacional da emenda** | 3, 131, 136, 148 (qualitativo) | parafusos M6 em escala reduzida, parafusos justos; grandeza é do sistema, não Sj,ini |
| `1-s2.0-S0263823124007237-main.pdf` | Yan, Veljkovic, Silva, Thin-Walled Struct. 204, 2024 | ensaio (2 configurações, flexão em 4 pontos) + MEF + método dos componentes estendido | EN 1993-1-8 / CIDECT | CM × MEF de Sj,ini e resistência (Tab. 6 e 7: erro CM/FE até 38 %, em geral < 20 %) | geometria nas Tab. 1–2; CM sem exemplo resolvido passo a passo | evidência da qualidade do método para emendas com chapa de extremidade (3/131) | emendas de **pilar SHS assimétricas** (chapa de cobertura + chapa de extremidade): não são emendas de viga |
| `análise e classificação ... (2008).pdf` | Nardino et al., CONTECC 2016 (UFPR) | MEF (ANSYS), 5 modelos | NBR 8800:2008 (classificação) | rigidez e classificação de ligação **viga–pilar com talas de mesa e alma** | sim (base: Queiroz e Vilela 2012) mas só 5 MEF, sem ensaio nem exemplo calculado | **não é emenda de viga**; só como classificação | **erro evidente de impressão:** rigidezes de 3,08·10⁸ e 2,06·10⁸ kN·m/rad e "10¹²" são fisicamente implausíveis; não usar |
| `1-s2.0-S0141029626006681-main.pdf` | Ajwad et al., Eng. Struct. 359, 2026 (Salerno) | MEF validado em ensaios da literatura + 65 simulações + equações semiempíricas | EC3-1-8, CIDECT | rigidez inicial de juntas **T e X de banzo CHS com chapa longitudinal** | equações sim; não é exemplo resolvido | 186 → **não aplicável**: o ramal é uma **chapa soldada longitudinalmente**, não um tubo CHS (tipologia 186 é T/Y entre barras circulares) | serve como indício de que o EC3/CIDECT não dão rigidez de nós tubulares |
| `Initial_axial_stiffness_of_welded_RHS_T_joint_Revised.pdf` | Garifullin et al. (Tampere) | ensaios da literatura + MEF + equações novas | CIDECT DG3 / EN 1993-1-8 | rigidez axial de junta T **retangular**; CM superestima os ensaios em 1,1 a 2,1× (Tab. 4) | sim (Tab. 4) | só evidência da qualidade do método (RHS, não CHS) | rigidez axial, não rotacional |
| `Raphael Santos da Silva Pt 1.pdf` | Silva, dissertação UERJ, 2012 (95 p. nesta parte) | MEF (ANSYS) calibrado em ensaios da literatura | EC3-1-8, CIDECT 2ª ed., PN 02.125.03-004 (NBR 16239) | **resistência** de ligações K e T entre CHS (carga última) | geometria em tabelas; sem rigidez | 181–186 (resistência) | não traz rigidez inicial |

**Não fornecidos (registrados, não procurados):** UFMG 244 (mista), Demonceau e Ciutina (ULiège), Sousa (Coimbra, TX CHS).

**Estado atual no produto por família (conforme `PLANO_FASE10_COMPONENTES.md`):** mistas 161–167: modelo do Anexo O da NBR 8800:2024 implementado (catálogo), **não validado, continua ⊘ ao usuário**; emendas 3/131/136/148: só resistência (reaproveitam kSplice e kDoubleAngle), sem Sj,ini; tubulares 181–186: verificação de resistência; **nenhum modelo de rigidez**.

## M2: casos reproduzíveis por família (nenhum código novo ligado ao usuário)
**Mistas (161–167).** Casos: (1) Tristão CJUMF0-1, sem axial e sem enrijecedor: Sj,ini exp = 16 682 kN·m/rad, MEF 14 777, EC3 15 791 (EC3/exp = 0,95); Mrd(30 mrad) exp 139 kN·m. (2) Tristão CJSMF0-1, com enrijecedor: exp 20 141, EC3 19 084 (0,95). (3) Tristão CJUMF30-1 (com axial): exp 10 215, EC3 15 791 (**1,55×, contra a segurança**). (4) Bessa, pavimento tipo [1]: Mrd 64,62 kN·m, Sj,ini 15 500; TNRSS 10 398; TRSS 8 723. Fontes: Tristão Tab. 7.4 (PDF p. 218, impressa 210); Bessa Tab. 7.6 (PDF p. 221).
(a) Para reproduzir: componentes do Anexo O da NBR 8800:2024 (O.2.2–O.2.5, Tabelas O.1–O.3) com armadura, conectores e cantoneiras de assento e alma; a EN 1994-1-1 (Tab. A.1) não está na pasta; (b) o produto tem o Anexo O completo, mas **faltam**: as entradas de cada ensaio (extração das tabelas de geometria dos cap. 3–4 de Tristão) e a lei do efeito da força axial no painel. **Não reproduzido nesta rodada** (extrair e conferir as entradas de 3 ensaios é o passo seguinte). Duarte et al.: só o componente armadura e a capacidade de rotação (sem geometria completa).
**Emendas (3, 131, 136, 148).** Casos: Yılmaz Tab. 3.1 (kN/mm do sistema: 9,31 / 7,59 / 7,47 / 5,08 / 2,96; MEF 8,90 / 8,31 / 7,80 / 5,10 / 2,89); Yan Tab. 7 (CM × FE, SHS). (a) Para reproduzir Sj,ini de emenda: k11/k12 (contato do parafuso) e talas; (b) o produto **não tem Sj,ini de emenda**; (c) nenhum dos dois é Sj,ini de emenda de viga com talas: **fica ⊘**. Mantido.
**Tubulares (181–186).** Casos: Garifullin Tab. 4 (RHS axial, ensaio × CM); Silva 2012 (resistência K e T CHS, MEF). Ajwad: **não aplicável** a 186 (ramal em chapa). (a) Para rigidez de T/Y circular: fórmula do CIDECT DG9 (eq. 6.2 e 6.3) e 3 casos distintos; (b) o produto não tem rigidez de tubulares; os documentos novos não trazem exemplo resolvido de T/Y CHS. **Fica ⊘.**

**Critério proposto para ensaios (decisão do dono).** Regra de ouro adaptada: 3 ensaios de **pelo menos 2 fontes distintas**, no **mesmo domínio de aplicação** (sem a variável que o método não modela, p. ex. sem força axial no pilar), com Sj,ini do método dentro de **±15 %** da mediana dos ensaios e **nenhum caso com superestimação > 30 %** (lado contra a segurança para flecha e classificação). Motivo: o método dos componentes tende a **superestimar** a rigidez em relação a ensaios (CBFEM ensaio de base; Garifullin 1,1 a 2,1×; Tristão com axial 1,55×; sem axial: 0,95/0,95), então o critério deve fixar o domínio e tratar a superestimação como falha, não só o desvio médio. A decisão é do dono.

**Próximo passo mais barato e esforço (dias de trabalho humano):** mistas: extrair as entradas de 3 ensaios de Tristão/Bessa sem axial e reproduzir com o Anexo O — **4 a 6 dias**, destravar 161–167 com fonte independente adicional — **+3 a 5**; emendas com talas: sem exemplo nem ensaio de Sj,ini; implementar k11/k12 e um MEF com contato — **≥ 10 dias**; tubulares CHS T/Y: implementar DG9 e obter 2 casos independentes (MEF de casca provado) — **5 a 10 dias**.
O que um caso exigir e a norma de 2024 não cobrir (Anexo O): a força axial no painel da alma e a laje *slim-floor* (CoSFB) **não** estão no Anexo O.

## N1: liberação das bases com tração DESLIGADA (decisão do dono, 06/12/2026)
Onde acima se lê "liberado", "domínio liberado" ou "limite de 55 % de FC,Rd" (K1, K2, L3), vale: **não liberado: 12 de 19 pontos contra a segurança no PBE (L3)**. O usuário vê ⊘ LIMITE DO MÉTODO. Resumo: W200x59 +58,8 % (N = 76, 0); W200x100 +15,5 % (N = 475); W250x44,8 +16,8 %; W250x38,5 +16,4 %; W150x37,1 +15,2 %. As linhas do `EVIDENCIA_BASES.csv` "dominio liberado" passam a "função desligada (não liberada)". Ponto de controle: `BaseResistanceService::releasedToUser`.

## N2: causa do desvio das bases com tração (sem religar nada, sem calibrar)
**O que o capítulo 11 do manual imprime (p. 235–237):** verificações "tensão no concreto" (NBR 8800:2008, 6.6.5, A2/A1), "flexão da placa de base: tc ≥ √(6 Mmax / (1,25 fy/1,1)), Mmax = momento fletor máximo de cálculo na placa" e "verificação do chumbador": dc ≥ √(4 Td/(nc fy/1,1)) e √(4 Td/(0,75 nc fu/1,35)); Td = fc·Apb·Bpb/4 − Nd (casos 3 e 4); nota "a carga axial deverá ser sempre de compressão". **Não impresso:** a seção, a largura e o braço do Mmax da placa tracionada; o valor de nc; a razão de a tabela parar de crescer no lado tracionado.
**Componente que governa no produto nos 12 pontos contra a segurança:** sempre os **chumbadores (modo 3 do T-stub, FT = 507 kN com 2 × ø1½″; 352 kN com 2 × ø1¼″; 225 kN com 2 × ø1″)**; a flexão da placa (modos 1 e 2) não governa.
**Observação nos dados do manual (105 pontos, 5 perfis):** o Td do manual em N = 0 (= Mdmax/(braço + A/3)) depende **só da espessura da placa**: t = 50 → 473,5 kN (W200x100 e W250x73); t = 37,5 → 266 kN (W200x59, W250x44,8, W250x38,5); t = 31,5 → 188 kN (W150x37,1), na razão (t/t')².
**Hipóteses simples, sem parâmetro livre (19 pontos do L3, antes e depois; "conservador" = produto ≤ manual + 2 %):**
| Hipótese | Contra a segurança | Pior desvio |
|---|---|---|
| Produto (T-stub EN + chumbadores) | 12 de 19 | +58,8 % |
| H1 limite pelos chumbadores tracionados | 12 de 19 (não muda: já é o que governa) | +58,8 % |
| H2 flexão da placa na face da mesa, largura bf (limite inferido no K1) | **0 de 19** | −10,4 % (conservador −10 % a −43 %) |
| H3 Td ≤ 4 (t²/6)(1,25 fy/1,1) (forma do manual; constante 4 fixada no W250x73 do K1, **não ajustada** aos outros) | 1 de 19 (W200x100 N = 475, +9,8 %) | +9,8 % |
| H4 pressão no concreto sem confinamento (A2/A1 = 1) | 12 de 19 (não muda: tração governa) | +58,8 % |
**H3 aplicada à tabela inteira reproduz 105 de 105 pontos (|erro| < 1 %) dos 5 perfis:** a regra do lado tracionado do manual é, empiricamente, Td ≤ 4 (t²/6)(1,25 fy/1,1) (unidades N e mm), independente do perfil, do braço e de bf. **A constante 4 é adimensional** (razão largura/braço, b/a = 4; ver P1).
**Conclusão (N2c): causa determinada quanto ao componente, não quanto ao certo e errado.** A EN (T-stub, 6.2.6.11, leff da Tabela 6.6) deixa o chumbador governar; o manual limita a tração por uma verificação de flexão da placa mais conservadora, não impressa. **Nada no texto da EN 1993-1-8 ou da NBR 8800:2024 demonstra erro do produto**; o manual (2008, de fabricante) não é verdade física e só um MEF independente de base com 2 chumbadores arbitraria quem tem razão. Nenhuma correção proposta ao usuário; a liberação continua desligada.
**Critério de religação (proposta, decisão do dono):** nenhum ponto contra a segurança acima de +5 % em pelo menos 5 perfis do PBE e pelo menos 3 casos independentes do manual Gerdau dentro do domínio. Caminho: MEF de base com tração (esforço estimado 5 a 8 dias) ou adotar a verificação de flexão da placa como limite adicional declarado (decisão do dono; H2 já cumpre o critério, com folga de 10 a 43 %).

## N3: L4 refeito, CBFEM 10.1 (soldada IPE 400 / HEB 300, S235), completo
Texto conferido: EN 1993-1-8:2005, 6.2.6.2 (PDF p. 74–75): (6.9) Fc,wc,Rd = ω kwc beff,c,wc twc fy,wc/γM0, mas ≤ ω kwc ρ beff,c,wc twc fy,wc/γM1; (6.10) beff,c,wc = tfb + 2√2 ab + 5 (tfc + s), "ab e ac como na Figura 6.6"; s = rc (laminado); (6.13) ρ = 1 se λp ≤ 0,72, λp = 0,932 √(beff,c,wc dwc fy,wc/(E twc²)), dwc = hc − 2 (tfc + rc) (laminado).
- **(a) mesmo γ:** Fc,wc,Rd do produto = 515,1 kN (γ = 1,10), 566,6 kN com γ = 1,00 (a = 9) e 556,0 kN (a = 9/√2). O implícito do livro (185 kN·m ÷ 386,5 mm) = 478,7 kN. **Desvio real com o mesmo γ = 1,00: +18,4 % (a = 9) e +16,1 % (a = 9/√2)**; com γ = 1,10: +7,6 % e +5,6 %. O livro fica **abaixo** da fórmula da EN mesmo sem o γ da NBR: o Fc,wc do livro tem algo não impresso.
- **(b) ρ:** λp = 0,932 √(268,96 × 208 × 235 / (210 000 × 11²)) = **0,670 ≤ 0,72 → ρ = 1,0** (fy = 235 MPa no livro e no produto). Para ρ < 1 o produto beff·dwc teria de ser 15,5 % maior. **Não é erro do produto.** (β = 1 → ω = ω1 = 0,815; kwc = 1, sem tensão axial informada.)
- **(c) solda:** pela EN 4.5.2(1) o símbolo a é a **espessura efetiva de garganta** (altura do maior triângulo inscrito); logo a = 9 mm como garganta, que é a leitura do produto e o que o livro escreve ("throat thickness 9 mm"). A leitura 9 mm = perna (a = 6,36) reproduz k2 = 9,68 e Sj,ini = 74,5, mas **contraria o texto** da norma e do livro. Não ajustado.
- **(d) parâmetro do +3,7 % de k2 = k3 e do Mj,Rd:** para k2 = k3 o parâmetro é o **a** em beff (produto 9 mm garganta, beff = 268,96; o k2 publicado, ≈ 9,63, implica beff ≈ 260; livro: **não impresso**). Para o Mj,Rd o produto (199,1) concorda com o CBFEM do livro (198, +0,5 %); o CM do livro (185) implica Fc,wc = 478,7 kN, **abaixo** da fórmula da EN com qualquer a e qualquer γ testado: beff, ω e demais parâmetros do CM do livro **não impressos** (dc, z, Avc, kwc e ρ do livro não são informados; os do produto: 208 mm, 386,5 mm, 4743 mm², 1,0 e 1,0). Conclusão: diferença de dados não impressos do CM do livro, sem erro demonstrável no produto; nada alterado; golden das tipologias 7, 135, 144–147 não tocado.

## P1: fechamento do N2
**(a) Origem da constante 4.** Não vem de expressão impressa no manual. No K1 a flexão da placa tracionada foi calculada com largura bf e braço a = (chumbador − d/2); no W250x73 isso dá bf/a = 254/63,5 = **4,0** e reproduziu os 3 últimos pontos. A constante foi **fixada nesse único perfil** e **depois aplicada sem ajuste** aos outros 5 perfis (onde bf/a vale 3,4 a 4,7 e a espessura muda), reproduzindo 105 de 105 pontos: é **validação fora da amostra de uma lei do manual** (não do produto).
**(b) Unidade.** Com Td em N e t em mm, o 4 é adimensional (b/a = 4: largura ÷ braço); o texto anterior "largura efetiva de 4 mm" estava errado e foi corrigido.
**(c) Como modo 1 do T-stub (EN Tabela 6.2): FT,1,Rd = 4 Mpl,Rd/m, Mpl,Rd = 0,25 Σleff tp² fy/γM0, logo FT,1,Rd = Σleff tp² fy/(γM0 m).** O manual (Td = 4 (t²/6)(1,25 fy/1,1) = 0,758 t² fy) implica **leff/m = 0,833** (com γM0 = 1,10 e o módulo elástico × 1,25 em vez do plástico). O produto usa: W200x59 leff = 200 mm, m = 60 mm (3,33); W200x100 200/75,5 (2,65); W250x44,8 175/47 (3,72); W250x38,5 175/49 (3,57); W150x37,1 125/37,6 (3,32); FT,1 do produto = 1065, 1505, 1190, 1141 e 750 kN contra 266, 473, 266, 266 e 188 kN do manual. **A diferença é de comprimento efetivo/braço** (o manual implica leff 3,2 a 4,5 vezes menor que o do produto, no mesmo m) além do módulo da seção; **não se conclui quem tem razão**.
**(d) H2 candidata à religação, não aplicada** (decisão do dono: decidir quando houver ≥ 3 casos independentes do manual Gerdau dentro do domínio). Casos de evidência conhecidos dentro do domínio (4 chumbadores, 2 por fileira, N ≤ 0): **PBE do manual Gerdau (6 perfis, não independentes entre si)**; **JRC 2.3.7** tem uma fileira de 2 parafusos e dá FT,3, FT,1-2 e Sj,ini, mas **não dá Mj,Rd com N e M** (é evidência de componente, não ponto de Mj,Rd); P398 E.1 (4 por fileira) e Oliveira (3 por fileira) ficam fora. **Independentes do Gerdau com Mj,Rd dentro do domínio: 0; faltam 3.**

## P2 / O4: tubulares CHS (resistência), código DESLIGADO
**Implementado** (`src/design/TubularEn.h/.cpp`, `TE::releasedToUser = false`, nenhuma tipologia o chama): EN 1993-1-8:2005, 7.4, Tabela 7.1 (portão: 0,2 ≤ d_i/d0 ≤ 1,0; 10 ≤ d0/t0 ≤ 50; d_i/t_i ≤ 50; g ≥ t1 + t2; fora = ⊘ LIMITE DO MÉTODO) e Tabela 7.2 (T/Y, X, K/N com afastamento, kg, kp, puncionamento), conferidas na página renderizada (PDF p. 110–111). Teste: `TestTubularPublishedExamples`; golden separado `src/tests/golden/modelos_desligados.txt`.
**(a) Exemplos resolvidos encontrados:** CIDECT Design Guide 1 (2008), cap. 11.1 (truss uniplanar), Tabela 11.5 e texto, PDF p. 91–93: juntas K com afastamento (banzo 219,1×7,1, fy0 355; diagonais 139,7×4,5 e 88,9×3,6, fy 275, θ = 38,66°). Os demais (11.2 Vierendeel, 11.3 multiplanar, 11.4 achatada) não são casos da Tabela 7.2. Silva 2012 e Garifullin: não usados nesta rodada (esforço: 1 a 2 dias cada para extrair casos).
**(c) Tabela por caso (N1*/(A1 fy1), A1 fy1 = 525,5 kN):**
| Caso | publicado | produto | erro | lado |
|---|---|---|---|---|
| Junta 2, g = 12,8 t0, n = −0,52 | 0,76 | 0,599 | −21,1 % | conservador |
| Junta 3, g = 12,8 t0, n = −0,68 | 0,68 | 0,516 | −24,1 % | conservador |
| Junta 2 modificada, g = 3,0 t0, n = −0,59 | 0,84 | 0,727 | −13,5 % | conservador |
| Junta 2 modificada, ação K isolada, n = −0,24 | 0,97 | 0,921 | −5,0 % | conservador (no limite do critério de 5 %) |
**Leitura:** só o caso de menor |n| fica no critério de 5 %. Nos demais o produto (EN, kp) fica 13 a 24 % abaixo do CIDECT (Qf = (1−|n|)^C1 e CK da Tabela 4.7): kp da EN é menor que Qf para o mesmo n (0,72 contra 0,80 em n = −0,59) e kg da EN decai mais com o afastamento que o CK. **A causa não foi isolada além disso; nada foi ajustado.** Nenhum caso é contra a segurança. Contam como **diverge documentado (conservador)**, exceto o último (validado no limite).
**(b) NBR 16239:** [superado na rodada T: a norma está em `normas/` e a Tabela 2 foi implementada; ver a seção "Rodada T"]. **Fora do escopo implementado:** K/N com sobreposição (Tabela 7.2 não conferida), RHS (Tabelas 7.8–7.14), momentos (7.5), T/Y e X sem exemplo resolvido (só a fórmula, sem caso publicado: sem validação), classe 1/2 das diagonais comprimidas.
**(d) Rigidez de tubular circular T/Y:** ⊘, sem fórmula validada nem exemplo resolvido na EN (7.4 não dá rigidez).
**Tabela de prontidão (P5), família tubular CHS K-gap:** 4 casos de 1 fonte; 1 validado (≤ 5 %), 3 divergem de 13 a 24 % no lado conservador; 0 ensaios. T/Y e X: 0 casos. **Pergunta ao dono: liberar sim/não?** Recomendação: não (1 de 4 casos e 1 fonte; T/Y e X sem caso).

## Rodada Q (06/12/2026)

### Q1(a) Leissmann (UFMG 2017, Tabela 7.1) e Gonçalves (UNL 2014, cap. 4 e anexo A): NÃO REPRODUZÍVEIS pelo fluxo do produto
- **Leissmann (PDF p. 54–56 e 72–73, impressas 43–45 e 61–62):** os dados de entrada estão completos no Anexo A (viga PS 350×150×9,5×6,3, fy 345/fu 450; pilar PS 314×307×22,2×11,9, r = 0; chapa 475 × 200, A36, a1 = a3 = 50, a2 = 50; 6 parafusos A325 ø25,4, fub 825; filetes 8). Publicado (Tabela 7.1, uma linha por espessura): tp = 6,35 / 9,53 / 12,70 / 15,88 / 19,05 / 22,2 / 25,4 mm → **MRd = 11,84 / 26,17 / 45,35 / 68,85 / 95,89 / 125,76 / 158,64 kN·m; Sj,ini = 0,995 / 2,17 / 3,04 / 3,54 / 3,80 / 3,94 / 4,02 × 10⁶ kN·cm/rad**. **Motivo da não reprodução:** a fileira 2 está **abaixo da mesa tracionada** (primeira fileira interna, Tabela 6.6 com α da Figura 6.11, que é gráfico) e o modelo derivado do produto só tem fileiras **na extensão** (`deriveExtensionRows`: todas com h > d − tf/2; teste `productRowsAreAllInTheExtension`). Ler α do gráfico é proibido como entrada; 2πm sozinho não é o caso. A convenção do autor também difere da EN (hr = 390,5 e 290,5 mm implica centro de compressão na face interna da mesa inferior: 11,84 = 17,39 kN × 0,681 m). Não é erro do produto, é domínio do modelo. **O tipo 7 não regride (nenhum código tocado).** Esforço para cobrir: fileira interna com α em forma fechada validada (3 a 5 dias).
- **Gonçalves (`content.pdf`, anexo A, Quadros A.5–A.8):** compara o **cálculo à mão** com um **programa de cálculo** (C.M. × P.C., erro 0 a 3 %, k10 12,7 %, solda 96,9 %): ambos pela EN, **não é evidência independente do método**; 4 linhas de parafusos com linhas internas (4+3+2 linhas): mesma limitação. Resultado: **não reproduzível (mesmo motivo)**; a divergência de 96,9 % na solda é entre planilha e programa do autor, não do produto.

### Q1(b) CBFEM book 10.2 (IPE 330 / HEB 200, tp = 15, M24 8.8): decomposição
**O que o livro imprime:** CM k1 = 3,0; keq = 10,8; 2/3 Mj,Rd = 71; Sj,ini = 40,2 MNm/rad; Mj,Rd = 107 kNm; CBFEM Sj,ini = 36,2 (Tab. 10.2.3; 41,2 a 50 kNm na Tab. 10.2.2) e Mj,Rd = 109,5. Entradas: chapa 450 × 200 × 15; enrijecedores do pilar 15 × 95 (k2 = k3 = ∞); **nervura na chapa 10 × 90 (não impressa no CM)**; filetes af = 8, aw = 5 (garganta); gabarito dos parafusos na Fig. 10.2.3 (PDF p. 206): 5 fileiras de 2, 50 mm de borda, 41 mm acima da mesa, passo 75, **gauge e a distância da fileira 2 à mesa não fecham (cotas somam 380 de 450 mm)** (duas leituras possíveis, 134,5 ou 152,5 mm da face superior). **O que NÃO imprime:** k4/k5 e leff por fileira, ex.: keq vem pronto; z; γM0 (inferido 1,0); a fileira interna exige α.
**Componentes que o produto calcula (teste `cbfem102PanelShearAndMissingVwpAdd`):** Avc = 2483 mm²; Vwp,Rd = 0,9 fy Avc/(√3 γM0) = **303,2 kN** (EN 6.7), igual ao produto. O Mj,Rd de 107 kN·m é **o painel**: (Vwp,Rd + **Vwp,add,Rd** = 4 Mpl,fc,Rd/ds = 33,2 kN, EN 6.2.6.1(4) eq. 6.8) × z = 336,4 × 0,3185 = **107,1 kN·m (+0,1 %)**. **O produto NÃO aplica Vwp,add** (alma enrijecida): daria **96,6 kN·m (−9,7 %, conservador)**. A EN diz "pode ser aumentada", logo é omissão conservadora, não erro; **nada alterado** (mudar exigiria autorização por mexer em golden das tipologias completas).
**Consistência interna do CM do livro:** com k1 = 3,0 e keq = 10,8, Sj,ini = E z²/(1/k1 + 1/keq) = 40,2 implica **z = 285,5 mm**, mas k1 = 0,38 Avc/(β z) = 3,0 implica **z = 314,5 mm** (e Sj,ini = 48,8 com este z): os números impressos **não fecham entre si em ~21 % de Sj,ini**. Logo a diferença CM 40,2 × CBFEM 36,2 (+11 %) **não pode ser atribuída ao produto nem ao CBFEM com os dados impressos**: o CM do livro está internamente inconsistente (z de k1 ≠ z de Sj,ini); o produto não reproduz o Sj,ini (fileira interna, ver (a)). Registro: **não avaliado (geometria ambígua + CM inconsistente)**. A tabela de resistência por fileira é o que falta para fechar.

### Q1(c) Evidência por tipologia liberada (6 completas + bases sem tração)
Critério: ≥ 3 casos **independentes** (fontes distintas, não mCalcLIG, não manual Gerdau). "Validado" = erro ≤ 5 % sem premissa; lado = do produto em relação ao publicado.
| Tipologia liberada | Casos independentes (fonte, grandeza, desvio, lado) | Fontes indep. | Lacuna |
|---|---|---|---|
| **144** viga–pilar soldada | CBFEM 10.1 (livro): k1 −0,6 %, k2 = k3 +3,7 % (beff, parâmetro não impresso), Sj,ini +1,6 % (75,5 contra 74,3 CM; −7,9 % contra CBFEM 82,0), Mj,Rd +7,6 % contra CM 185 (+0,6 % contra CBFEM 198; **contra a segurança** contra o CM) | 1 | **< 3** (1 fonte, 1 caso) |
| **145, 146** (tala simples/dupla) | os de 144 (a mesma base de painel e mesas); alma por tala: nada independente | 1 (herdada) | **< 3**, nenhuma própria |
| **7, 147** chapa de extremidade (viga–pilar, flangeada) | exemplo SCIA (calculado à mão, EN): Sj,ini 11 596 e Mj,Rd 34,91 reproduzidos (`TestJointClassification` 899–960, leff do publicado); SCI P398 C2: k10 8,01, k1 2,91, Sj 102 MN·m/rad (fórmulas, `TestJointClassification` 963); CBFEM 10.2: **não reproduzível** (Q1b); Leissmann/Gonçalves: **fora do domínio** (Q1a) | 2 parciais (SCIA, P398), 0 completos independentes fora do domínio com leff do publicado | **< 3**; leff de grupo e fileira interna sem exemplo |
| **135** emenda com chapa de topo | Python independente (`TestBeamSplice`, **não publicado**); mesma base de chapa de 7 | 0 publicados | **0 casos publicados** |
| **Bases 4, 172, 173 sem tração** | JRC 2.3.7: Sj,ini −1,2 %; FT,3 e FT,1-2 ≤ 0,01 %; P398 E.1: 6 grandezas ≤ 0,3 %; CBFEM 10.1/10.3 (não base de I); Oliveira: descartado para Sj,ini; Gerdau PBR (manual): 24 pontos de Ndmax, 10 dentro de 5 %, 14 divergem (12 com NBR 2024: até +24 %, **contra a segurança**) | JRC, P398 (2 independentes) | **< 3** independentes para Sj,ini (1: JRC); ancoragem ⊘ |
**Lacunas:** todas as tipologias liberadas têm **menos de 3 casos independentes completos**; as mais fracas são 135 (0 publicados), 145/146 (sem caso próprio) e 144 (1 fonte). Ação mais barata: rodar `CASOS_A_RODAR.csv` no mCalcLIG executado (ação do usuário) e/ou extrair 2 exemplos resolvidos de viga–pilar com chapa de extremidade com leff impresso (JRC cap. 3, P398).

### Q2 Manual Gerdau (NBR 8800:2008): famílias restantes
**Mapeamento por família funcional** (o catálogo não numera por família Gerdau; "7" = viga–pilar com chapa de extremidade, assumido; os números de 0, 1, 101–116 não foram mapeados um a um). Os "exemplos de utilização" do manual são **consultas de tabela** (reação de cálculo contra Vd,max tabelado): o "publicado" é o valor da tabela, não um cálculo desenvolvido. Páginas dos exemplos: LCPP/LCSP 22; LCHE 65; LCHS 96; LMPA 113; LMSS 143; LT/LMTS 159; EP 190; LMMI 347–355.
| Família | Tipologia no produto | Estado | Exemplo (pág.) | 2024 mantém / altera |
|---|---|---|---|---|
| LCPP / LCSP (cantoneiras) | kDoubleAngle (152 e família de cisalhamento) | resistência (NBR 8800:2024) | 22: W360×51 → 266 kN; W360×39 → 301 kN | **altera:** corte do parafuso 0,45 Ab fub/γa2 (6.3.3.2) contra 0,40 do manual (+12,5 %); contato 2,4 d t fu/γa2 (6.3.3.3) **igual**; Ft,Rd 0,75 Abe fub/γa2 (6.3.3.1) igual |
| LCHE (chapa de extremidade flexível) | FlexEndPlate 107, 108 | resistência | 65: W250×28,4: 93 kN e Nd 22 kN | mesmas cláusulas 6.3.3; flexão da chapa: critério do manual, sem equivalente impresso em 2024 |
| LCHS (chapa simples) | kShearTab | resistência | 96: W310, 2 ø3/4 → 60 kN; 3 ø3/4 → 120 kN | idem 6.3.3; c de grupo (AISC 13) sem equivalente em 2024 |
| LMPA (chapa de cabeça assimétrica) | 7 (kEndPlate) | modelo (tipo 7) | 113: W460×89: Nd 360, Vd 240, Md 321 kN·m | 6.3.3 e 6.3.5 (alavanca); flexão: mesmo ponto de Q1(a) |
| LMSS (soldada simétrica) | 144 | modelo | 143: W610×155: Vd 598, Md 1511 | solda de penetração: sem mudança de método |
| LT / LMTS (perfis T) | 143 | só Mj,Rd (⁇ Sj,ini) | 159 (tabela) | O1 não reproduzido |
| EP 1 / EP 2 (emenda de pilares) | 136 | só resistência (talas) | 190 (só escolha de tabela) | sem número publicado |
| LMMI (mistas padronizadas) | 161–167 | modelo desligado | 347–355 | **altera:** Anexo O de 2008 (R.2.3) para o de 2024 (O.2.3); conectores e armadura |
**(b) Reproduzido pelo fluxo do produto (um caso, indicativo):** LCPP, W360×51, sem recorte, 3 ø3/4" A325N, cantoneira L 76×76×6,4×230 (p. 33): **manual 329 kN** (= 2,4 d tw fu Np/1,35 com tw = 7,2 e fu = 450, **reproduzido à mão em 329,1 kN**); **produto Vmax 189,3 kN (−42,5 %, conservador)**, governa o contato/rasgamento da alma da viga. Geometria **parcialmente inferida** (cota dos furos na aba e distância da extremidade da alma não impressas), e o produto aplica a excentricidade V·a aos parafusos, que a fórmula do manual não tem: **resultado indicativo, não validação**. Teste `gerdauLcpp_w360x51_noNotch`. Os demais exemplos são consultas de tabela de famílias sem cálculo dos estados-limite em memorial: só listados.
**Esforço (dias, por família, para reproduzir o exemplo pelo produto):** LCPP/LCSP 2 (geometria da tabela + parâmetros do produto), LCHE 2, LCHS 2, LMPA 3 (depende da fileira interna), LMSS 2, LMMI 4 a 6, EP 2.

### Q3 Tubulares CHS (código desligado)
**(a) Implementação contra a EN × método EN contra o CIDECT (separados).**
- **Implementação contra a EN:** segundo caminho independente em `docs/validacao_mcalclig/scripts/en_chs_table72_independente.py` (escrito só do texto da Tabela 7.2, sem usar o código C++): **diferença produto × script = 0,000 %** nos 4 casos (N1,Rd 314 922 / 271 329 / 381 988 / 484 134 N). Ressalva: o script e o código foram escritos pelo mesmo leitor da tabela; a leitura da página renderizada é a base comum. **Além disso, Silva (2012, p. 93) imprime N1,Rd pela EN = 1474,55 kN para o K3 (CHS-K 406,4×16 / 195,1×16, θ = 45°, g/d0 = 0,33): produto 1470,1 kN (−0,3 %)**: segunda fonte da implementação contra a EN (teste `silva2012_k3_enCalculation`).
- **Método EN contra CIDECT (2ª ed.):** o CIDECT dá 1749,51 kN para o K3 da Silva (**EN −16,0 % abaixo**; o texto da Silva: CIDECT "cerca de 16 % superior"; EN e o PN 02.125.03-004 idênticos), e nos 4 casos do cap. 11.1 o produto fica 5 a 24 % abaixo. **A diferença é de método (kp × Qf; kg × CK), não de implementação.** O CIDECT não imprime o resultado pela EN.
**(b) NBR 16239:** [superado na rodada T: o texto está na pasta e foi lido; a NBR 8800:2024, 6.1.14 (PDF p. 90), manda aplicá-la às ligações tubulares]. A Silva (2012) cita o PN 02.125.03-004 com resultado idêntico ao da EN (p. 93); a conferência com a NBR 16239 publicada está na rodada T.
**(c) Silva (2012), parte 1 (95 p.):** MEF (ANSYS, SHELL181) "calibrado" por **curvas em figura** (CHS-T contra o ensaio EX-01/EX-02: "razoável concordância", **sem erro numérico impresso**; K3 contra Van der Vegte: diferença da ordem de **10 % na fase plástica**). **MEF provado ≤ 20 %: não demonstrado numericamente** (T: só gráfico) → **indicativo**. Valores do K3: EN 1474,55 / CIDECT 1749,51 / MEF 2030 (3 % d0) / pico 2137,6 kN. Tabelas 10 a 20 (paramétricas) estão na **parte 2, ausente da pasta**. Garifullin (RHS, rigidez axial): só evidência do método, não valida CHS. **Lacuna que impede a liberação: T/Y e X: 0 casos resolvidos de resistência com valor publicado** (o T da Silva só tem curva em figura).
**(d) Prontidão tubular (implementação × método):**
| Família | Implementação contra a EN | Método EN contra CIDECT/MEF | Lado | ⊘ |
|---|---|---|---|---|
| CHS K-gap | 5 casos: 4 (script independente, 0,000 %) + Silva K3 −0,3 % (impresso); **validado** | 4 casos CIDECT 11.1: 1 no limite (−5,0 %), 3 de −13,5 a −24,1 %; K3: −16,0 % (CIDECT) e −27,6 % (MEF 3 % d0) | todos conservadores | NBR 16239, sobreposição, RHS |
| CHS T/Y, X | formula implementada, **0 casos publicados** | — | — | sem exemplo resolvido |
**Pergunta ao dono: liberar sim/não?** Recomendação **não** (decisão já registrada: mantém desligado).

## Rodada R

**R1 — tubulares CHS, FMM da prEN 1993-1-8:2020 (CBFEM book 7.1, Tabs. 7.1.3 a 7.1.8).** Implementado (DESLIGADO, `TubularEn::chsFmm2020`): eqs. 7.1.1 a 7.1.5 (T/Y, X, K gap, puncionamento, cisalhamento do banzo em X) e a Tabela 7.1.2 de validade. Cf = Qf = γM5 = 1,0 reproduz os resultados impressos (banzo sem carga, S355), usado só nesse domínio; esse FMM é só comparação (o método de resistência é o da NBR 16239). A eq. 7.1.6 (interação com tensão no banzo) não é usada: nenhum exemplo carrega o banzo. K gap: só N1,Rd (diagonais iguais, β = d1/d0); N2,Rd impresso não existe.
Casos: 6 T/Y, 17 X (o pedido citava 18; as tabelas de resultado do livro que li imprimem 17 linhas — a 18ª não foi encontrada) e 10 K gap; planilha em `dados/cbfem71_fmm2020_casos.csv`.
- Implementação contra o FMM impresso: pior desvio 0,08 % (33 de 33 ≤ 0,1 %). Critério (≤ 5 %): atendido. As entradas de d1 das duas últimas linhas X (30°) foram relidas como 168,3 mm (t0 = 8,0 e 12,5), única leitura que reproduz 669,1 e 1527,7 kN.
- Método contra o CBFEM (|FMM − CBFEM|): T/Y 6 de 6 ≤ 20 %, 2 acima do MEF (pior +13,9 %, conservador pior −6,5 %); X 17 de 17, 7 acima (pior +10,0 %; conservador −12,7 %); K 10 de 10, 5 acima (pior +11,5 %; conservador −7,1 %). Nenhum acima de +20 %. Ressalva do livro: o CBFEM do capítulo foi verificado só contra a fórmula (< 14 %), não contra ensaios.
- Fora da Tabela 7.1.2 (só comparação, `bypassRange`): T/Y 1, X 4, K 10 de 10 (K: g < t1 + t2 e/ou t_i > t0); o produto devolveria ⊘ LIMITE DO MÉTODO nesses.
- FMM 2020 contra EN 2005 (mesmos casos): T/Y −10,2 % a +0,9 % (média −4,7 %); X −7,1 % a +10,1 % (média +1,8 %); K −46,2 % a +14,7 % (média −14,4 %). Coeficientes: T/Y 2,6 + 17,7β² (2020, com γ^0,2) contra 2,8 + 14,2β² (2005, com γ^0,2); X (2,6 + 2,6β)/(1 − 0,7β) com γ^0,15 contra 5,2/(1 − 0,81β); K 1,65 + 13,2β^1,6 com γ^0,3 e fator de afastamento 1 + 1/(1,2 + (g/t0)^0,8) contra 1,8 + 10,2 d1/d0 com kg.
- Prontidão (tubulares CHS): casos 33 (FMM contra CBFEM) + 4 (CIDECT 11.1, EN 2005) + 1 (Silva K3); fontes distintas 3 (CBFEM, CIDECT, Silva), mas o CBFEM é verificado só contra a fórmula, então **independência real: 2 (CIDECT e Silva)**; lado: FMM 2020 até +13,9 % acima do MEF; ⊘: sobreposição em K, RHS, momentos, rigidez; NBR 16239 ausente; diferença entre o rascunho de 2020 e a EN 1993-1-8:2024 final não está na pasta. **Pergunta ao dono:** liberar a resistência CHS T/Y, X e K gap pelo FMM 2020? Código segue DESLIGADO.

**R2 — bases com tração (CBFEM 8.2, HEB 240, placa 330 × 440 × 20 S235, 4 × M20 8.8, C20/25).** A figura 8.2.2/8.2.3 mostra 4 chumbadores (2 por fileira, um par de cada lado), dentro do portão geométrico; **a posição (distância ao eixo) não é impressa em nenhum texto da seção 8.2**, só desenhada. Pelo critério "não inferir", os pontos −1, 0, 1, 2, 3 **não foram rodados**. O ponto 4 (N = −1700 kN, M = 0) é de compressão pura (CM 1701 kN, CBFEM 1683 kN no 8.1.5). Contam como caso independente? Não até a geometria dos chumbadores ser impressa; o critério de religação (≥ 3 independentes, nenhum ponto > +5 % em ≥ 5 perfis do PBE) segue não atendido. 10.3 (Sj,ini CM 29 MNm/rad): a geometria impressa (placa 350 × 350 × 20 S420, SHS 150 × 16, 4 × M20, cabeça 60, graute 30, bloco 750 × 750 × 800) não imprime as distâncias de borda e dos chumbadores (a Fig. 10.3 só as mostra), logo falta dado para reproduzir 29 MNm/rad pelo fluxo do produto. Cone de concreto (EN 1992-4; NRd,c 141,7 e 67,2 kN): a EN 1992-4 **não está na pasta** `normas/`; a verificação depende do texto e foi parada. Proposta (decisão do dono, nada implementado): método complementar de cone de concreto da EN 1992-4 quando o texto estiver disponível.

**R4 — 143 (T-stub).** CBFEM 5.1.8 (S235, tf 20, tw 20, bf 300, b 100, 2 × M24 8.8, w 165): FT,Rd publicado 174 kN (CM = CBFEM). Núcleo TStub com leff = b = 100 mm: modo 1 governa, **153,6 kN (−11,7 %, conservador)**; f2 = 249,8 e f3 = 406,7 kN. O livro não imprime o leff usado (174 kN implicaria leff ≈ 113 mm); não calibrado. Evidência contra validar a rigidez do T-stub: Tab. 5.1.2, CM = 484 727 e CBFEM = 117 240 kN/m (razão 4,13). Sj,ini do 143 segue ⁇.

**R3 — ligações simples e emendas à tração:** **não executado nesta rodada** (tempo/contexto consumidos por R1, R2, R4, R7); permanece pendente, sem alteração de estado mecânico.

## Rodada T
Ver a seção "Rodada T" de MAPA_LIBERACAO.md (NBR 16239, Tabela 2: 33 casos CBFEM, CIDECT 11.1, Silva K3/T; CBFEM 5.2: 13 casos). A regra geral é: **onde a NBR e a EN divergirem, prevalece a NBR.**

## Rodada U
Correção: a NBR 16239, 6.1.2, exige θ ≥ 30°, g ≥ t1+t2, q/p ≥ 0,25, t ≥ 2,5 mm e γn = 1,1 para fy > 350 MPa (a rodada T havia usado só a 6.2.1). Resultados, tabela por tipo e mapa tipologia × NBR 16239: seção "Rodada U" de MAPA_LIBERACAO.md. JRC 2.2.8 (chapa de cisalhamento) pelo produto: `dados/jrc228_chapa_cisalhamento_produto.csv`; T-stub CBFEM 5.1 (indicativo): `dados/cbfem51_tstub_indicativo.csv`.

## Rodada V

- NBR 16239:2013, Tabela 2 (modo A e D, CHS X) e 6.1.2 g): X liberado só para fy > 350 MPa; fy ≤ 350 = LIMITE DO MÉTODO.
- JRC 2015, 2.1.8 (p. 195–200): cantoneira dupla L80×6, 5 M20 6.8, N = 580 kN: Fv,Rd = 141,1; Fb,Rd = 98,9 / 132,4; Nu,Rd = 589,7; ligação 595,0 kN.
- JRC 2015, 2.2.6 (p. 207): solda da cantoneira dupla (a = 4 mm; 65,3 e 175,3 mm): não comparada (eletrodo não impresso).
- SCI P398, exemplo D.1 (folhas 1–12): emenda de viga 457×191×67 UKB S275, M20 8.8: 94,1 (parafuso); 547 (mesa líquida); 582 (flambagem); 850 (alma cisalhamento); 1040 (bloco de alma).
- CBFEM (Wald), 5.3 (MRd = 31 kNm), 5.5 (FRd = 320 kN) e 5.6 (NRd = 527 kN): ver MAPA_LIBERACAO, Rodada V.

## Rodada W

- Cálculo independente pela NBR 8800:2024 (6.3.3.2, 6.3.3.3-a, 6.5.5, 6.5.6, 5.2.4.1-a, Tabela 3, Tabela 14): `scripts/nbr8800_w1_casos_independentes.py`. Produto = NBR nos três casos (JRC 2.1.8 contato 105,17 kN; P398 D.1 cisalhamento das talas 976,71 kN e bloco 1310,22 kN). Os valores publicados (98,9; 850; 1040 kN) divergem por diferença de norma, não por defeito: **diferença de norma, NBR prevalece**, não validação por exemplo publicado.
- CBFEM 5.6 (Fig. 5.6.8): 7 parafusos M20 10.9 em grade 3×3 menos 2 (e1 = 45, p1 = 70, p2 = 60), chapa 450×410×8: padrão irregular, não executável no produto; escoamento NBR de Whitmore × γa1 = 529,5 kN contra 527 kN publicados.
- P398 D.1: fator 1,27 do cisalhamento bruto das talas (folha 10) sem equivalente na NBR 6.5.5.
- X circular a 350 MPa (VMB 350): ⊘ por falta de evidência.
- Rodada X1: P398 D.1 bloco de cisalhamento por uma coluna = 939,70 kN com Cts = 1,0 (dentro de 0,5 %); duas colunas com Cts = 0,5 = 1009,56 kN (NBR 8800:2024, 6.5.6, Figura 16).
- Rodada Y: `scripts/nbr8800_y1_rasgamento.py` (escrito do texto da 6.5.6, 5.2.4.1-a e Figura 16), 17 casos de rasgamento, produto = independente dentro de 0,5 % depois de dois consertos (gusset com 1 linha; chapa de extremidade flexível). A Figura 16-b admite Cts = 1,0 no bloco central de duas linhas tracionadas; o produto mantém 0,5 até decisão do dono (MAPA_LIBERACAO, rodada Y).
