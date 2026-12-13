# CBFEM — casos e entradas para rodar no IDEA StatiCa (preparação do M5)

> **Adendo 16 (12/12/2026) substitui o aviso abaixo sobre a licença.** O dono **tem** licença do IDEA StatiCa; ela **não cobre a API**. O IDEA é executado **só à mão, pelo dono**. Nenhum executável, endpoint `/api/` ou assembly do IDEA é chamado; `idea_client.py`, `idea_execucao.py` e `rodar_todos.py` saem ao serem carregados. Entradas: IOM XML gerado por `tools/validacao_idea/iom_gerar.py` (ver `IDEA_IMPORT_LOG.md`). No repositório entram só as nossas entradas e as tabelas numéricas que o dono entregar.

> **A1 (IDEA StatiCa): CANCELADO por tempo indeterminado — SEM LICENÇA (decisão do dono, Adendo 8).** Nenhuma execução nem consulta ao IDEA. As ferramentas em `tools/validacao_idea/` ficam sem uso. A validação passa a ser pelo cálculo manual: ver `CASOS_REFERENCIA.md`.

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

## Como montar via API (IDEA StatiCa 26.1, Connection API 5.0)

Mapa geral das operações do serviço REST local (rotas sob `/api/5/projects/{projectId}/connections/{connectionId}/`; nomes tirados do OpenAPI publicado pelo próprio serviço). **A montagem ainda não foi executada** (ver `RELATORIO_G1A.md`, bloqueio do serviço): a coluna "API" abaixo é o **plano**, a confirmar na primeira execução.

| Elemento do caso | Operação ou rota |
|---|---|
| Projeto, norma, aço | `POST /projects` (corpo `ConProjectData`, norma EN); `POST materials/steel`, `materials/bolt-grade`, `materials/welding` |
| Seções (HEB, IPE, UPE, SHS, CHS, L, soldadas) | `POST materials/cross-sections` (biblioteca, por nome MPRL); `POST materials/cross-sections/parametric` (formas `Iw`, `Tw`, ...) |
| Barras e posição | `POST members` (`ConMember`: seção, `isBearing`, `position`, `connectedBy`) |
| Chapa solta (chapa de extremidade, enrijecedor, chapa de nó) | operação `stiffening-plate`, `work-plane` + `plate-cut`, `negative-plate` |
| Parafusos | `bolt-grid` (`boltAssemblyId`, geometria da grade, itens ligados); `POST materials/bolt-assemblies` |
| Soldas | `weld` (`firstMemberOrPlate`, `secondMemberOrPlate`, `ConWeldData`: garganta, tipo); `weld-sizing` |
| Contato | `contact`, `contact-grid` |
| Chumbadores e base | `anchor-grid`, bloco de concreto (material `concrete`) |
| Esforços | `POST load-effects` (`ConLoadEffect` com `memberLoadings`: N, Vy, Vz, Mx, My, Mz por barra) |
| Parâmetros | `POST parameters`, `parameters/links` |
| γM0 e demais fatores | `PUT /projects/{id}/settings` (chave documentada: `calculation/Analysis/CodeFactors/EN/GammaM0`; demais por `GET .../settings`) |
| Cálculo e leitura | `POST .../calculate`, `POST .../rawresults-text`; malha de resultado: método `GetResultMesh` documentado no `.xml`, **rota não publicada no OpenAPI 5.0** |

Coluna **"Exige do núcleo"**: o que o `JointModel` do M2 ainda não tem para o caso (itens da A2: momento e esforço combinado na extremidade da barra, mais de um caso de carga, contato chapa-chapa, soldas em vários trechos, chapas recortadas).

## Prioridade 1 a 4: como montar via API (casos acima)

| Caso | API | Exige do núcleo |
|---|---|---|
| T-stub 5.1 (todas as amostras) | duas barras com seção paramétrica `Tw` (ou duas chapas como barras retangulares) com as mesas face a face; `bolt-grid` com 2 parafusos M24 8.8 nas mesas; `weld` mesa–alma (garganta da tabela); `load-effects` com N de tração nas duas almas; γM0 = 1,0 por `settings` | nada (família já coberta pelo template) |
| Emenda dupla 5.2 | duas barras retangulares (chapas) + duas chapas de emenda; `bolt-grid` atravessando as três chapas; `load-effects` N | parafuso entre duas chapas malhadas; contato chapa-chapa; cisalhamento do parafuso |
| 10.1 e 10.2 | pilar e viga em seções de biblioteca; `stiffening-plate` (enrijecedores), chapa de extremidade por `work-plane`; `bolt-grid`; `weld`; `load-effects` com M | barras de perfil I, momento na extremidade, vários trechos de solda, chapas recortadas |

## Prioridade 5 — soldas (cap. 4) e ligações parafusadas (5.3 a 5.7)

Dados dos exemplos de referência (os "Inputs" e "Outputs" de cada capítulo). **Geometria que só aparece em figura está marcada `FIGURA`:** quem rodar tira da figura e anota. Resultado do livro é a coluna CBFEM; os demais métodos entram só quando impressos.

| Caso (cap.) | Entradas impressas | Saída impressa (CBFEM) | API | Exige do núcleo |
|---|---|---|---|---|
| 4.2 cantoneira soldada, filetes paralelos | 2×L80×10, distância entre cantoneiras 10 mm; chapa tp 10, bp 240; garganta aw 3, comprimento Lw 50; aço e γ: **NÃO conferidos neste levantamento** (a Tab. 4.2.1 do capítulo deve trazê-los; os capítulos vizinhos usam S235, fu 360, γM0 1,0, γM2 1,25) | FRd = **112 kN** (tração) | cantoneiras por seção de biblioteca; `weld` ×2; N | seção em L; soldas em dois trechos |
| 4.3 chapa de ligação (fin plate) soldada ao pilar | S235, HEB 400; fin plate tp 15, hp 175; filete duplo aw 3; esforço: momento (carga de flexão) | MRd = **11,4 kNm** | `stiffening-plate`; `weld` duplo; M | momento; chapa soldada ao pilar |
| 4.4 viga soldada ao pilar, excentricidade | S235, pilar HEB 400, viga IPE 160, excentricidade x = 400 mm; aw 3 (enrijecedores do pilar: FIGURA) | VRd = **111 kN** | barras I; `weld`; V com excentricidade | momento e cortante combinados |
| 4.5 chapa soldada a mesa não enrijecida | S235, RHS 200/200/5; chapa tp 5, bp 190; filete duplo aw 3 | NRd = **52 kN** | seção RHS; `weld` | seção oca |
| 5.3 chapa de extremidade, eixo fraco | S235, pilar HEB 300, viga IPE 240, **6×M16 8.8**, solda 5 mm, chapa tp 18; "geometria modificada da Fig. 5.3.1" (FIGURA) | MRd = **31 kNm**, governa a alma do pilar em flexão | `work-plane`; `bolt-grid`; `weld`; M | momento; chapa recortada |
| 5.4 interação cisalhamento e tração | S355, vigas HEA 300, chapa de extremidade tp 40, 300×330; **4×M24 8.8**, e1 85, p1 160, w1 75, w 150 mm | MRd = **93 kNm**; VRd = **291** (impresso "kNm"; por ser cortante, provável erro de impressão da unidade, a confirmar) ; modo: parafuso em interação | `bolt-grid`; `weld`; N e V | parafuso com cisalhamento e tração; momento |
| 5.5 emenda por atrito | S235, emenda 200×12; **3×M20 8.8**, e1 50, p 70, coeficiente de atrito 0,5; duas chapas 480×200×20 | FRd = **320 kN**, modo: escorregamento | `bolt-grid` com resistência por atrito | atrito (a **NBR 8800 não é reproduzível aqui**: sem verificação equivalente no núcleo) |
| 5.6 rasgamento (block shear) | S235, 2×UPE 200 (modelo N-Vy-Vz), chapa de nó 450×410×8 (barra de apoio, N-Vy-Vz), **7×M20 10.9**, e1 45, p1 70, p2 60 | NRd = **527 kN**, crítica: deformação plástica da chapa de nó | `bolt-grid`; chapa como barra de apoio | rasgamento por malha de chapa (já na casca); seção UPE |
| 5.7 chapa de extremidade, 4 parafusos por linha (ENS20) | S450; pilar h 360, b 350, tf 30, tw 12; viga h 340, b 350, tf 20, tw 12; chapa 540×350×20; **16×M20 8.8**; e1 50, p1,1 120, p1,2 200, e2 50, p2,1 100, p2,2 75 mm | Mj,Rd = **384 kNm**, cortante correspondente 129 kN; críticos: parafusos com alavanca | `work-plane`; `bolt-grid`; M | momento; perfis soldados |

Observação do 5.7: o capítulo compara o resultado com **ensaio** (Fig. 5.7.4); o valor numérico do ensaio está só na figura (`FIGURA`), não no texto.

## Prioridade 6 — placas esbeltas e estabilidade (cap. 6)

Exigem análise de flambagem (fator crítico αcr), que o núcleo **não tem**. Entradas e saídas impressas:

| Caso | Entradas | Saídas |
|---|---|---|
| 6.1 mísula triangular | S355; mesas tf 10, bf 120; alma tw 3, hw 300; mísula tw 3, 400×400 | M(5 % deformação) = 93 kNm; MCBFEM = **31 kNm**; αcr = 0,66; αult,k = 3,00 |
| 6.2 painel da alma do pilar em cisalhamento | S235; viga IPE 600; pilar tf 10, bf 250, tw 4, hw 800, h 820, sobreposição 20; enrijecedores tw 19, hw 250, aw 7; 24 elementos na maior alma | M(5 %) = 285; MCBFEM = **189 kNm**; αcr = 1,14; αult,k = 1,51 |
| 6.3 enrijecedor de alma esbelto | S235; viga tf 20, bf 400, tw 12, hw 600; pilar tf 20, bf 400, tw 12, hw 560, h 600; enrijecedor superior tw 20, hw 400; inferior tw 3, hw 400 | M(5 %) = 592 (e 594 no texto); MCBFEM = **304 kNm**; αcr = 0,94; αult,k = 1,95 |

Inconsistência do livro registrada: 592 contra 594 kNm em 6.3. API: viga e pilar por seção paramétrica `Iw`, enrijecedores por `stiffening-plate`, cálculo com a **análise de flambagem** ligada.

## Prioridade 7 — seções ocas (cap. 7)

Resultados do CBFEM contra o método dos modos de falha (FMM); IDEA tem as seções CHS e SHS na biblioteca. Núcleo: **fora** (seção oca e solda de topo ao redor da barra; malha por superfície curva).

| Caso | Entradas | Saída |
|---|---|---|
| 7.1 CHS, junta T | banzo CHS 219,1/5,0 S355; montante CHS 48,3/5,0 a 90°; solda de topo; 64 elementos na superfície | NRd = **60,2 kN** compressão; plastificação do banzo |
| 7.1 CHS, junta X | banzo CHS 219,1/6,3; montante CHS 60,3/5,0 a 90° | NRd = **88,7 kN** |
| 7.1 CHS, junta K | banzo CHS 219,1/4,5; montante CHS 139,7/10 a 60° | NRd = **229,6 kN** |
| 7.2 SHS, T | banzo SHS 200×200×6,3 S275; montante SHS 70×70×8,0 a 90°; 16 elementos | NRd = **66,0 kN**; face do banzo |
| 7.2 SHS, X | idem banzo; montantes SHS 140×140×12,5 | NRd = **137,0 kN** |
| 7.2 SHS, K | banzo SHS 200×200×8,0; montantes SHS 160×160×16,0 a 45° | NRd = **571,7 kN** |
| 7.3 chapa em CHS, T | banzo CHS 219,1/4,5 S355; chapa 80/15 a 90°; solda de topo | NRd = **77,3 kN** |
| 7.4 RHS sobre perfil I | banzo IPE 270 S235; montante RHS 140×70×10; filete aw 10 | Fc,Rd = **426,0 kN**; plastificação da alma do banzo |

## Prioridade 8 — bases de pilar (cap. 8)

Concreto e chumbadores: **fora** do núcleo (sem bloco de concreto, sem verificação do concreto). Servem só a quem for ampliar.

| Caso | Entradas impressas | Saída |
|---|---|---|
| 8.1 compressão | HEB 240 S235; placa tp 20, offsets topo 100 e esquerda 45; concreto C20/25, offsets 335 e 530, profundidade 800, argamassa 30; chumbador M20 8.8 | Nj,Rd = **−1683 kN** |
| 8.2 flexão, eixo forte | idem; chumbador M20 8.8, ancoragem 300, arruela circular 40, offsets 50 e −10, plano de cisalhamento na rosca; solda 8; bloco profundidade 900, transferência por atrito; N = −853 kN, My = 100 kNm | chumbadores 42,1 % (NEd,g 51,5 ≤ NRd,c 122,4 kN); concreto 99,6 % (26,7 ≤ 26,8 MPa) |
| 8.3 flexão, eixo fraco | idem; N = −708 kN, Mz = 73 kNm | chumbadores 97,5 % (138,2 ≤ 141,7 kN); concreto 85,9 %; chapas ε = 0,6 %; solda 99,2 % (357,3 ≤ 360 MPa) |
| 8.4 SHS | SHS 150×16 S420; placa tp 20, offsets 100 e 100; solda de topo; chumbador M20 8.8, arruela 60, offsets 50 e −20; concreto offset 200, prof. 800; N = −762 kN, My = 56 kNm | chapas 0,6 %; chumbadores 97,7 % (65,6 ≤ 67,2 kN); concreto 91,1 %; Sj,s = 10,8 MNm/rad |

Inconsistência do livro: 10.3.4 repete o 8.4 com N = −756 kN (contra −762 kN) e mesmos resultados.

## Prioridade 9 — pórticos (cap. 9)

| Caso | Entradas | Saídas |
|---|---|---|
| 9.1 ligação soldada de cumeeira | S235, pilar HEB 260, viga IPE 140; enrijecedores do pilar ts 10, bs 160, opostos às mesas; filete das mesas af 9, da alma aw 5 | VRd = **25 kN**; MRd = **25 kNm** |
| 9.2 ligação parafusada de cumeeira | S235, viga IPE 330, pilar HEB 300; chapa 450 (50-103-75-75-75-73) × 200 (50-100-50), tp 15; enrijecedores do pilar 15×300; da chapa 10×90; af 8, aw 5; M24 8.8 | MRd = **207 kNm**, cortante 207 kN; governa o enrijecedor da viga na mesa superior; parafusos 90,0 %; soldas 99,0 % |

Cortante impresso "207 kN" igual ao momento em kNm: possível erro de impressão do livro; registrar o valor do IDEA e não comparar.

## Prioridade 10 — capacidade de deformação (cap. 11)

Critério de deformação limite de **15 %** (não 5 %), com fy aumentado por γov: **não é o critério do módulo**; caso só informativo.

| Caso | Entradas | Saídas |
|---|---|---|
| 11.1 soldada | S235, pilar HEB 300, viga HEB 260, filete duplo: mesa af 11, alma aw 6 | Mj,Rd (ε = 15 %) = **146 kNm**; φCd = 103,1 mrad |
| 11.2 parafusada | S235, pilar HEB 200, viga IPE 330, offset s 200; af 8, aw 5; chapa tp 15, hp 450, bp 200, M24 8.8; enrijecedores do pilar ts 15, bs 95, as 6; da chapa tst 10, hst 90, ast 5 | Mj,Rd (ε = 15 %) = **110 kNm**; φCd = 70,7 mrad |

## Prioridade 11 — fadiga (cap. 13) e ligações sísmicas (cap. 12)

Cap. 12 (EQUALJOINTS): **sem exemplo de referência com entradas completas**; cap. 13 (fadiga): análise de faixa de tensão, outra verificação; ambos fora do escopo atual.

| Caso | Entradas | Saídas |
|---|---|---|
| 13.1 emenda parafusada | chapas B1, B2 300×20 S355; duas talas 280×10 S355; M16 5.8 (arranjo: FIGURA); N mínimo 20 kN, máximo 480 kN | tensão normal na tala 13,6 e **350,7 MPa**; parafusos: cisalhamento mínimo 8,1 MPa (máximo: FIGURA/texto cortado) |
| 13.2 vigas em esquadria | IPE 200 S355; corte em esquadria e solda de topo, aw 6; N 50 e 600 kN com M 10 kNm | tensão normal 62,1 e **235 MPa** |

## Planilha de resultados (preencher fora do repositório)

`caso; versão; norma; γ; malha; limite de deformação; resistência; modo/componente; rigidez inicial; premissas escolhidas para os NÃO IMPRESSO; data; quem rodou`
