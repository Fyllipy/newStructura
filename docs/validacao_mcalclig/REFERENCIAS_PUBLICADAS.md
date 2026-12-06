# Referências publicadas adicionadas à pasta `normas/` (somente leitura)

Regra: fontes de terceiros; nada é calibrado para bater; divergência é analisada pelo texto da norma e relatada. Aqui só entram dados de entrada e resultados dos casos escolhidos, com fonte e página — nada de tabelas ou trechos inteiros.

Estado desta rodada (06/12/2026): **G1 (inventário) feito; G2 e G7 parcialmente**: contas feitas em Python e lidas nas fontes; o teste em C++ está escrito mas **não foi compilado nem executado** (ver "Situação" no fim). **G3 a G6 não foram feitos**; o que já se sabe de cada fonte está no inventário.

## G1. Inventário

| Arquivo | Fonte, ano | Norma e edição | O que traz | Dados completos para reproduzir? | Serve a |
|---|---|---|---|---|---|
| `290.pdf` | Oliveira, tese UFMG, 2015 (acadêmica) | EN 1993-1-8:2005 (método dos componentes) | Cap. 5–6: pórticos com ligações semirrígidas; ex. 3 (6.4): base com 6 espessuras de placa; ex. 2.1/2.2: chapa de extremidade estendida com 6 espessuras. Tabelas com Mj,Rd, Sj,ini, FT,Rd, FC,Rd, modo de falha, curvas M–θ | **Parcial**: geometria da base na Figura 6.13 (lida); Ec, Lb, γ do chumbador e o comprimento do graute/arruela/porca **não estão** | 4, 172, 173 (com tração); 7 (chapa estendida) |
| `TF Espees Versão FINAL.pdf` | Leissmann, trabalho final UFMG, 2017 (acadêmica) | EN 1993-1-8:2005 e NBR 8800:2008 | Cap. 7: chapa de extremidade, 7 espessuras (6,35 a 25,4 mm), sem e com enrijecedor no pilar; Tabelas 7.1 a 7.4 (Sj,ini, Mj,Rd, classificação); exemplo 4.2.4 de Queiroz e Vilela (2012) | **Parcial**: tabelas e figuras são imagens; geometria da chapa e dos parafusos só nas figuras | 7 e variantes com enrijecedor |
| `content.pdf` | Gonçalves, dissertação UNL, 2014 (acadêmica) | EN 1993-1-8 (Eurocódigo 3) | Cap. 4: dois casos de estudo (chapa de extremidade não reforçada e reforçada) calculados à mão e no Powerconnect, erros relatados (<1 % no global do caso 1; "diferenças significativas" no caso 2: 15,76 % na resistência do banzo e alma da viga à compressão, 12,66 % na rigidez dos parafusos tracionados, ~100 % na solda ao corte). Quadros A.1 a A.10 | **Parcial**: quadros em imagem (equações 4.209–4.214 também) | 7 e variantes com enrijecedor |
| `2000ME_YuriIvanMaggi.pdf` | Maggi, dissertação USP-São Carlos, 2000 (acadêmica) | NBR 8800 (versão da época) e EC3 | Cap. 5–6: MEF de ligação viga-coluna com chapa de topo; tensões na viga, chapa e parafusos; comparação com os ensaios de Ribeiro (tese) | **Não** reproduz Sj,ini por componentes; serve como MEF/ensaio | 7 (comportamento, sem Sj,ini por componente) |
| `Manual Ligações para Estruturas de Aço.pdf` | Gerdau, 7ª ed., 2018 (oficial de fabricante) | NBR 8800:2008 | Catálogo de ligações LCPP/LCSP, LCHE, LCHS, LMPA, LMSS, LT/LMTS, EP1/EP2, PBR, PBE, LMMI, com "exemplos de utilização", fórmulas e tabelas de resistência de cálculo por perfil | **Sim** nos exemplos (ex.: PBE, cap. 11.3: W 250x73 com N = 1900 kN, M = 45 kN·m; tabela dá Md,max = 49,6 kN·m) | 0, 1, 152, 143, 136, 144, 4, 172, 173, 161–167 |
| `osmanilimasoaresjunior.pdf` | TCC UFJF, 2025 | NBR 8800:2024 | Ferramenta de dimensionamento de duas ligações viga-pilar (flexível e rígida) | a verificar | fonte **secundária**: nunca valida sozinha |
| `František Wald et al. - CBFEM book ... libgen.li.pdf` | Wald et al., IDEA StatiCa, 2021 (oficial: benchmarks do fabricante do programa) | EN 1993-1-8:2005, EN 1992-4 | Cap. 10: rigidez (CM × CBFEM); 3.8 e 3.9: chumbador e bloco de concreto; 5.7, 7.1–7.4, 12.2: chapa com 4 parafusos por linha, nós tubulares, ensaios de chapa. **O CBFEM é um MEF por componentes de terceiro, não um ensaio.** Único ensaio: base HEB 240 (Bajer et al., 2014) | ver G7 | 4, 172, 173; 144, 7; tubulares |

Fontes já em uso antes desta rodada: JRC 2015 (ex. 2.3.7, cap. 3), SCI P398 (apêndices C a F), CIDECT DG 9, EN 1993-1-8:2005, NBR 8800:2024, NBR 6118:2023.

## G2. Oliveira (2015), exemplo 3, item 6.4 — base com seis espessuras de placa

Fonte: `290.pdf`, Figura 6.13 e Tabelas 6.9 e 6.10 (PDF p. 210–213; numeração do trabalho 193–196). **Anotação da inconsistência:** o texto escreve "16,88 mm" e as tabelas e a Figura 6.14 mostram "#15,88"; as chapas comerciais são 15,875 mm (5/8″) e a sequência 15,875 / 19,05 / 22,23 / 25,4 / 28,58 / 31,75 é a de múltiplos de 1/8″. **Vale 15,88 mm** (as tabelas); "16,88" é erro de digitação do texto.

Entradas: W150x29,8 A572 (d 157, bf 153, tf 9,3, tw 6,6); placa 340 × 280 mm A36 (fy 250); 4 chumbadores Ø1″ (fu 380 MPa) a 240 mm (no plano do momento) e 180 mm (paralelo às mesas), bordas de 50 mm; solda de filete 6 mm; fck 30 MPa; graute 30 MPa.

Premissas (o que a figura e o texto não definem): graute de **50 mm** sob a placa (cota "50" da figura; há uma cota "5" que não se identifica); concreto Ec = 30 000 MPa (NBR 6118:2023, 8.2.8: 5600 √fck = 30 672 MPa; outras leituras dão de 26 000 a 33 000 MPa); arruela de 4 mm e porca de 22,2 mm (1″); chumbador com comprimento livre de 8 d.

### Reprodução (contas em Python; `build-dev/tmp/f10/ol.py`, `fc.py`, `sj.py`, não versionados)

| Grandeza | Resultado | Leitura |
|---|---|---|
| m = 36,7 mm e leff = 140 mm | **reproduzidos** (m = 120 − 78,5 − 0,8·6; leff = 0,5·bp = 140 mm, o menor dos limites da Tabela 6.6) | o modo 1-2 em t = 25,40 sai com **2·Mpl/m = 307,6 kN**, igual ao publicado |
| FT,Rd, modo 2 (t = 15,88; 19,05; 22,23) | **reproduzidos a 0,01 %** (229,6; 253,1; 280,9 kN) com ΣFt = 317,2 kN (inferido do modo 3 publicado) e n = 45,875 mm; Mj,Rd = 44,5; 49,1; 54,5 kN·m idem | confirma a equação do modo 2 e n = min(e; 1,25 m) **se se aceitar ΣFt = 317,2 kN** |
| FT,Rd, modo 3 (t ≥ 28,58) | publicado 317,2 kN = 2 × 158,6 kN. Com 0,9·fub·As/γM2: γM2 = 1,25 e As = 506,7 mm² dá 277,3 kN (**−12,6 %**); só γM2 = 1,10 dá 315,0 kN (−0,7 %). **O texto não diz γM2 = 1,10** | divergência **inexplicada**; registrada como hipótese |
| FC,Rd, t = 15,88 a 25,40 | **reproduzidos** com fjd = 17,0 MPa (0,85·30/1,5; os quatro valores dão 16,99 a 17,00) | |
| FC,Rd, t = 28,58 e 31,75 | publicado 617,0 kN nos dois; a equação 6.5 sem limite dá 645 e 708 kN (+4,5 % e +14,7 %). Há um limite no autor que o texto não descreve | **inexplicado** |
| Mj,Rd = FT·z, z = 120 + 73,85 = 193,85 mm | confere (229,6 × 0,19385 = 44,5 kN·m) | |
| **Sj,ini** | publicado 1,38·10⁵ a 1,44·10⁵ kN·m/rad (t ≤ 22,23) e 1,24–1,25·10⁵ (t ≥ 25,4). Pela EN 6.3.4 / Tabela 6.11 o programa dá **1,44·10⁴ a 2,05·10⁴** (**−84 % a −90 %**, teste executado). O teto da EN (k15 e k16 → ∞, só k13) é 8,6·10⁴ a 1,27·10⁵: o publicado fica de 0,98 a 1,6 vez o teto, isto é, **equivale a uma ligação sem flexibilidade da placa e dos chumbadores**; a EN completa dá só 16 a 18 % do teto | **não reproduzido**: o valor publicado só é compatível com k15 e k16 muito maiores que os da Tabela 6.11. Nenhuma premissa razoável de Ec, Lb ou graute explica |
| Salto 1,44 → 1,24 (t = 22,23 → 25,40) | a **direção** (queda quando some a alavanca: k15 de 0,85 para 0,425 e k16 de 1,6 para 2,0) é a da EN; o texto do autor descreve o sentido invertido ("reduz de 0,85 para 0,425 ... conduzindo a valores maiores"), o que é erro de redação. A razão publicada (0,86) não é reproduzida em magnitude porque o nível absoluto já não fecha | **não reproduzido** |
| Alavanca | o publicado indica alavanca até t = 22,23. Pela condição Lb ≤ 8,8 m³ As/(leff tp³) com Lb pela EN (8d + graute + placa + arruela + meia porca ≈ 285 mm) só há alavanca em t = 15,88; o publicado exige Lb ≤ 143 mm. O autor deve ter usado Lb menor (por exemplo sem o termo 8 d) | **inexplicado** |

Consequência: **FT,Rd e Mj,Rd reproduzem nos 6 casos a 0,01 % a 1,7 %** (t = 25,40: 307,6 kN exato com modo 1-2 sem alavanca), **desde que** ΣFt = 317,2 kN (inferido do próprio modo 3 publicado, não calculável com os dados do texto: −12,6 % com γM2 = 1,25) e que a decisão de alavanca seja a do autor (a condição de Lb pela EN não a reproduz). Sem essas duas premissas, só 3 dos 6 casos (t = 25,40; 28,58; 31,75) reproduzem sem premissa extra. **Sj,ini do Oliveira não confirma a rigidez da EN**: é uma contradição de método ou de dado, não uma diferença pequena.

Estado: `TestBasePublishedExamples` compilado e executado (8 slots, 8 passam); o CSV de evidência sai com `STRUCTURA_BASES_EVIDENCE`. Correções ao texto anterior: o teto (só k13) não é 5,4·10⁴, e sim 8,6·10⁴ a 1,27·10⁵; o valor da EN completa é −84 % a −90 %, não −85 % a −90 %; FT,Rd e Mj,Rd com a alavanca calculada pela EN (Lb de 8d…) saem −31,6 % (t = 19,05) e −16,2 % (t = 22,23) contra o publicado.

### O que isso significa para o critério A (fidelidade à EN, ≤ 5 % em exemplo publicado)

- **Mj,Rd**: atendido em casos independentes? Os seis do Oliveira (uma fonte acadêmica, mesmo trabalho), condicionados às duas premissas acima. Fonte oficial: o SCI P398 E.1 e o JRC 2.3.7 reproduzem os T-stubs (FT,Rd: 812 kN e 205,1 kN; FC,Rd: 2193 kN; ver testes) e as razões publicadas de utilização (0,978 e 0,985). Total: **8 casos de resistência com tração, 2 fontes oficiais e 1 acadêmica**; os 6 do Oliveira dependem de premissa (3 só do ΣFt inferido, 3 também da decisão de alavanca).
- **Sj,ini**: **não atendido**. O JRC 2.3.7 reproduz Sj,ini (−1,2 %; um caso oficial) e o Oliveira não (−85 a −90 %). Um caso independente a favor e seis contra: não vale a regra de 3 casos.
- **O que isso não prova**: acerto contra o comportamento real. Os desvios do MEF (a) −22 %, (b) +57 %, (c) −0,9 %, (d) −25 % continuam declarados e o ensaio publicado do CBFEM (G7) dá Sj,ini medido menor que o da EN (ver abaixo).

### (d) Oliveira × MEF caso (b) (alavanca, +57 %)

O MEF (b) diz que a EN **superestima** a rigidez em 57 % quando há alavanca; o Oliveira publica uma rigidez **muito maior** que a da EN (6 a 10 vezes). As duas coisas apontam no mesmo sentido (a EN com alavanca não é conservadora), mas o Oliveira está tão acima da EN que não pode ser tomado como confirmação do MEF: é uma divergência de método do autor (provavelmente o seu programa soma os componentes de outra forma ou usa k13 maior), não uma diferença pequena. **Não há contradição lógica; há duas evidências, uma de erro de método.**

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
| JRC 2015, 2.3.7 | oficial | FT,3,Rd e FT,1-2,Rd | 205,1 e 417,4 kN | teste novo | esperado < 0,5 % (a executar) |
| SCI P398 E.1 | oficial | Fc,pl,Rd; FT,Rd; razões de utilização (s.1 e s.2) | 2193; 812 kN; 0,978; 0,985 | teste novo | esperado < 1 % (a executar) |
| Oliveira 2015 | acadêmica | m, leff, FT,Rd e Mj,Rd (6 espessuras, com ΣFt = 317,2 inferido), FC (4 casos) | ver acima | Python | ≤ 1,7 % (0,01 % em 5 dos 6) |
| Oliveira 2015 | acadêmica | FT modo 3, FC t ≥ 28,58 | 317,2; 617,0 | Python | −12,6 % (γM2 = 1,25) / −0,7 % (γM2 = 1,10, hipótese); +4,5 % e +14,7 % |
| Oliveira 2015 | acadêmica | Sj,ini | 1,24–1,44·10⁵ | teste executado | −84 % a −90 % |
| CBFEM book, ensaio Bajer 2014 | ensaio (via livro oficial) | Sj,ini | 10 MNm/rad medido | CM do livro: 29 | CM +190 % sobre o ensaio |
| CBFEM book, SHS 150×16 | MEF de terceiro | Sj,ini | CM 29 / CBFEM 10,4 | não reproduzido (tubular) | — |
| MEF desta pasta (a)–(d) | MEF provado em tipo 7 | Sj,ini | — | EN | −22 %, +57 %, −0,9 %, −25 % |

Conclusão sobre o critério A: **Mj,Rd com tração: atendido pelos casos oficiais (JRC, P398, esperado, a executar) e pelos 6 do Oliveira sob premissa; Sj,ini com tração: não atendido** (um caso oficial a favor; Oliveira, ensaio e MEF contra). **Nenhuma base é liberada.**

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

- **Compilado e executado:** `src/design/JointComponents.{h,cpp}` (funções desligadas `baseTensionTStubResistance`, `baseCompressionTStubResistance`, `baseMomentResistanceTensionCompression`) e `src/tests/TestBasePublishedExamples.cpp` (8 slots, 8 passam). Os testes não têm fase vermelha de comportamento: as funções não existiam (falha de compilação) e a primeira execução falhou no slot do Sj,ini por um erro meu de análise (teto), corrigido acima.
- **Ainda não feito:** G3 (Leissmann, Gonçalves, Maggi: tabelas e figuras são imagens), G4 (Gerdau), G5 (UFJF), G7 (e) completo e o teste do 10.1 no programa.
