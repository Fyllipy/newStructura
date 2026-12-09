# CBFEM — casos e entradas para rodar no IDEA StatiCa (preparação do M5)

Fonte de todas as entradas: Wald et al., *Component-based finite element design of steel connections* (2021), em `normas/`. As páginas citadas são as **impressas**; os valores foram transcritos olhando a página, não o texto extraído. Nada do livro é versionado além destes números.

## Regras

- **Só entra o que está impresso.** O que falta aparece como `NÃO IMPRESSO`: quem rodar escolhe, **anota o valor escolhido** e não o trata como dado do livro.
- O IDEA e o livro são réguas de comparação, nunca fonte de calibração.
- **Antes de tudo, ler a licença do IDEA** (comparação, armazenamento e publicação de resultados). Arquivos e resultados do IDEA ficam **fora do repositório**; ao git só vão tabelas numéricas, com sua autorização.
- Registrar em cada caso: versão do IDEA, norma e fatores γ, ajustes de malha, limite de deformação plástica, resistência, componente e modo que governam, rigidez inicial.

Conferência: cada linha tem uma caixa "conferido" para quem revisar a entrada contra a página.

## Entradas comuns ao T-stub (5.1, p. 76 a 83)

Dois T-stubs unidos mesa contra mesa por **2 parafusos**, tracionados pelas almas (Fig. 5.1.11).

| Dado | Valor |
|---|---|
| Aço | S235: fy = 235 MPa, fu = 360 MPa, E = 210 000 MPa |
| Módulo dos parafusos | 210 000 MPa |
| Alma tw / largura da mesa bf / comprimento b | 20 / 300 / 100 mm |
| Solda | filete duplo, garganta aw da tabela; "as soldas não são o componente mais fraco" |
| Esforço | tração pura, crescente até o limite |
| Critério do livro | deformação plástica máxima de 5 % |
| Norma do livro | EN 1993-1-8:2005 |
| Altura (comprimento) da alma | NÃO IMPRESSO |
| Diâmetro do furo | NÃO IMPRESSO |
| Arruela | NÃO IMPRESSO |
| γM0 e γM2 | NÃO IMPRESSO |
| Metal da solda | NÃO IMPRESSO |
| Protensão | NÃO IMPRESSO (o texto não menciona) |

## Prioridade 1 — T-stub de 10 e de 25 mm, e o exemplo 5.1.8

| Caso | tf | aw | w | e1 | m | e = n | Parafusos | Resultado do livro: CM / CBFEM / RM (kN; modo) | Rigidez inicial CM / CBFEM / RM (kN/mm) | Conferido |
|---|---|---|---|---|---|---|---|---|---|---|
| tf10 | 10 | 10 | 165 | 50 | 61,19 | 67,5 | M24 8.8 | 44 (1) / 55 (1) / 115 (1) | 80,0 / 33,0 / 53,6 | ☐ |
| tf25 | 25 | 13,5 | 165 | 50 | 57,23 | 67,5 | M24 8.8 | 279 (2) / 250 (1) / 310,3 (2) | 789,3 / 156,6 / 297,8 | ☐ |

Exemplo 5.1.8 (p. 83): tf = 20, aw = 10, tw = 20, bf = 300, b = 100, w = 165, 2 × M24 8.8, S235. Saídas impressas: FT,Rd = **174 kN**; modo de escoamento total da mesa com 5 %; utilização dos parafusos **92,6 %**; das soldas **47,4 %**. ☐

## Prioridade 2 — demais amostras do 5.1 (Tab. 5.1.1, p. 77; Tab. 5.1.3, p. 79)

Unidades: mm e kN. `—` = o livro não calculou.

| Caso | tf | aw | b | w | e1 | m | e | n | Parafuso | CM (modo) | CBFEM (modo) | RM (modo) | Conferido |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| tf12 | 12 | 10 | 100 | 165 | 50 | 61,19 | 67,5 | 67,5 | M24 8.8 | 63 (1) | 74 (1) | 144 (1) | ☐ |
| tf15 | 15 | 10 | 100 | 165 | 50 | 61,19 | 67,5 | 67,5 | M24 8.8 | 98 (1) | 108 (1) | 199,7 (1) | ☐ |
| tf20 | 20 | 10 | 100 | 165 | 50 | 61,19 | 67,5 | 67,5 | M24 8.8 | 174 (1) | 174 (1) | 268,8 (2) | ☐ |
| tf30 | 30 | 13,5 | 100 | 165 | 50 | 57,23 | 67,5 | 67,5 | M24 8.8 | 305 (2) | 289 (2) | 328,7 (2) | ☐ |
| tf35 | 35 | 13,5 | 100 | 165 | 50 | 57,23 | 67,5 | 67,5 | M24 8.8 | 335 (2) | 320 (2) | 347,3 (2) | ☐ |
| tf40 | 40 | 13,5 | 100 | 165 | 50 | 57,23 | 67,5 | 67,5 | M24 8.8 | 371 (2) | 359 (2) | 370,7 (2) | ☐ |
| tf45 | 45 | 13,5 | 100 | 165 | 50 | 57,23 | 67,5 | 67,5 | M24 8.8 | 407 (3) | 387 (2) | 400 (2) | ☐ |
| tf50 | 50 | 13,5 | 100 | 165 | 50 | 57,23 | 67,5 | 67,5 | M24 8.8 | 407 (3) | 406 (3) | 407 (3) | ☐ |
| M16 8.8 | 25 | 10 | 100 | 165 | 50 | 61,19 | 67,5 | 67,5 | M16 8.8 | 152 (2) | 149 (2) | — | ☐ |
| M20 8.8 | 25 | 10 | 100 | 165 | 50 | 61,19 | 67,5 | 67,5 | M20 8.8 | 205 (2) | 199 (2) | — | ☐ |
| M24 8.8 | 25 | 10 | 100 | 165 | 50 | 61,19 | 67,5 | 67,5 | M24 8.8 | 270 (2) | 252 (1) | — | ☐ |
| M27 8.8 | 25 | 10 | 100 | 165 | 50 | 61,19 | 67,5 | 67,5 | M27 8.8 | 278 (1) | 262 (1) | — | ☐ |
| M24 4.8 | 25 | 10 | 100 | 165 | 50 | 61,19 | 67,5 | 67,5 | M24 4.8 | 164 (2) | 160 (2) | — | ☐ |
| M24 5.8 | 25 | 10 | 100 | 165 | 50 | 61,19 | 67,5 | 67,5 | M24 5.8 | 190 (2) | 186 (2) | — | ☐ |
| M24 6.8 | 25 | 10 | 100 | 165 | 50 | 61,19 | 67,5 | 67,5 | M24 6.8 | 217 (2) | 211 (2) | — | ☐ |
| M24 10.9 | 25 | 10 | 100 | 165 | 50 | 61,19 | 67,5 | 67,5 | M24 10.9 | 273 (1) | 264 (1) | — | ☐ |
| w110 | 20 | 7 | 100 | 110 | 50 | 37,08 | 95 | 46,35 | M24 8.8 | 282 (2) | 282 (1) | 344 (2) | ☐ |
| w150 | 20 | 7 | 100 | 150 | 50 | 57,08 | 75 | 71,35 | M24 8.8 | 188 (1) | 194 (1) | 281 (2) | ☐ |
| w200 | 20 | 7 | 100 | 200 | 50 | 82,08 | 50 | 50 | M24 8.8 | 129 (1) | 135 (1) | 222 (2) | ☐ |
| w240 | 20 | 7 | 100 | 240 | 50 | 102,1 | 30 | 30 | M24 8.8 | 107 (1) | 108 (1) | 163 (2) | ☐ |
| b100 | 20 | 7 | 100 | 110 | 50 | 37,08 | 95 | 46,35 | M24 10.9 | 314 (1) | 301 (1) | 407 (2) | ☐ |
| b250 | 20 | 7 | 250 | 110 | 125 | 37,08 | 95 | 46,35 | M24 10.9 | 423 (2) | 448 (2) | 480,5 (2) | ☐ |
| b300 | 20 | 7 | 300 | 110 | 150 | 37,08 | 95 | 46,35 | M24 10.9 | 433 (2) | 463 (2) | 486 (2) | ☐ |
| b400 | 20 | 7 | 400 | 110 | 200 | 37,08 | 95 | 46,35 | M24 10.9 | 433 (2) | 483 (2) | 494 (2) | ☐ |

Não há valor de ensaio impresso no 5.1: o RM é um modelo numérico de sólidos que o livro declara validado em ensaios.

## Prioridade 3 — emenda dupla em cisalhamento (5.2, p. 84 a 87)

S235, tração. Não impresso em todos: posição transversal dos furos, comprimento das chapas, folga entre as chapas ligadas, diâmetro do furo, γ.

**Exemplo 5.2.4:** chapa ligada 200 × 10; 2 talas 200 × 10; 3 × M16 8.8; e1 = 40, p = 55. Saída: FRd = **258 kN**, esmagamento da chapa ligada. ☐

| Bloco (Tab. 5.2.1, p. 85) | Geometria impressa | Variável → AM / CBFEM (kN) | Conferido |
|---|---|---|---|
| Material do parafuso | chapas 150/10; talas 2 × 150/6; 2 × M20; p = 70, e1 = 50 | 4.8: 157/152 · 5.8: 196/188 · 6.8: 218/214 · 8.8: 218/218 · 10.9: 218/218 | ☐ |
| Espessura t | "splice width 200 mm", "plates 2×200/t"; 3 × M16 8.8; p = 55, e1 = 40 | 4: 104/104 · 6: 156/156 · 8: 208/207 · 10: 259/258 · 12: 311/309 · 15: 362/350 · 20: 362/349 | ☐ |
| Diâmetro | chapas 120/10; talas 2 × 120/6; 2 parafusos 8.8 | M16 (p 55, e1 40): 171/170 · M20 (70, 50): 218/219 · M24 (80, 60): 244/241 · M27 (90, 70): 233/236 · M30 (100, 75): 226/231 | ☐ |
| Distâncias | chapas 200/6; talas 2 × 200/3; 3 × M16 8.8 | p 40, e1 25: 98/98 · p 55, e1 40: 156/155 · p 70, e1 55: 207/206 | ☐ |

No bloco "Espessura t", a espessura da chapa ligada **não está impressa na tabela**: só a linha t = 10 fica determinada, pelo exemplo 5.2.4. As demais são ambíguas.

## Prioridade 4 — viga–pilar, rigidez e resistência (cap. 10)

### 10.1 soldada (p. 198 a 200)

| Dado | Valor |
|---|---|
| Aço / pilar / viga | S235 / HEB 300 / IPE 400 |
| Soldas | filete duplo; mesas af = 9 mm; alma aw = 5 mm |
| "Column offset" s | 150 mm |
| Carregamento | momento fletor |
| Comprimentos das barras, γ, metal da solda | NÃO IMPRESSO |

Saídas do livro (CBFEM): Mj,Rd = **198 kNm**; a 2/3 Mj,Rd = 132 kNm, Sj,ini = 82,0 MNm/rad; em Mj,Rd, φ = 44,5 mrad e Sj = 4,5 MNm/rad. CM: Mj,Rd = 185 kNm; Sj,ini = 74,3 MNm/rad. Governa: alma do pilar. ☐

### 10.2 parafusada com chapa de extremidade (p. 201 a 204)

| Dado | Valor |
|---|---|
| Aço / pilar / viga | S235 / HEB 200 / IPE 330 |
| "Column offset" s | 200 mm |
| Chapa de extremidade | tp = 15, hp = 450, bp = 200 mm |
| Parafusos | M24 8.8; colunas a 50 / 41 / 41 / 50 mm na largura; linhas, de cima para baixo: 50, 41 (mesa), 32, 75, 75, 75, 32 mm (Fig. 10.2.3) |
| Soldas | mesas 8 mm; alma 5 mm; enrijecedores do pilar 6 mm; enrijecedor da chapa 5 mm |
| Enrijecedores do pilar | ts = 15, bs = 95 mm, nas duas mesas da viga |
| Enrijecedor da chapa | tst = 10, hst = 90 mm |
| Furo, comprimentos das barras, γ, metal da solda | NÃO IMPRESSO |

Saídas do livro (CBFEM): Mj,Rd = **109,5 kNm**; Mj,Ed = 73 kNm; φ = 1,6 mrad (impresso nas saídas do 10.2.6); Sj,ini = 36,2 MNm/rad. CM: Mj,Rd = 107 kNm; Sj,ini = 40,2. ☐

**Inconsistência do livro:** a Tab. 10.2.2 termina em 105 kNm (φ = 27,7 mrad), diferente dos 109,5 kNm da Tab. 10.2.3 e do 10.2.6. Registrar o IDEA contra os dois.

## Fora desta lista

4.x (soldas), 5.3 a 5.7, 6 a 9 e 11 a 13: **ainda não avaliados** quanto a dados impressos. 5.5 (atrito) não é verificável pela NBR e 8.2 (bases) não é reproduzível (ver `PLANO_VALIDACAO.md`). Pendência minha: levantar esses capítulos antes do M5, 1 a 2 dias.

## Planilha de resultados (preencher fora do repositório)

`caso; versão; norma; γ; malha; limite de deformação; resistência; modo/componente; rigidez inicial; premissas escolhidas para os NÃO IMPRESSO; data; quem rodou`
