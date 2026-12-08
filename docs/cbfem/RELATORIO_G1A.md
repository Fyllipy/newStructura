# CBFEM — relatório do portão G1a (08/12/2026)

Escopo: casca elastoplástica (D1), benchmarks elásticos, patch tests, retorno de tensão, tangentes e custo. Nada foi ligado à `mefs.dll`, à interface ou a flag de liberação.

## O que foi feito

| Arquivo | Conteúdo |
|---|---|
| `Femdll/src/cbfem/plane_stress_j2.*` | von Mises em estado plano, encruamento isotrópico linear, retorno implícito projetado e tangente consistente |
| `Femdll/src/cbfem/shell_ep.*` | Q4 com modos incompatíveis como variáveis internas (condensação consistente), Mindlin, cisalhamento MITC4 e rotação no plano elásticos, Gauss–Lobatto com 3, 5, 7 ou 9 pontos; grava as duas medidas de deformação da D6 |
| `Femdll/tests/cbfem_tests.cpp` | verificação abaixo; `--custo` mede o elemento; um nome de grupo roda só aquele grupo |
| `Femdll/CMakeLists.txt` | `cbfem_core` (estática) e `cbfem_tests`, acrescentados ao fim |

Rodar (depois de `tools/preparar_worktree.ps1`): `cmake --build build-dev/_solvers/src/Femdll/build --config Release --target cbfem_tests` e executar `build/bin/Release/cbfem_tests.exe`. Leva cerca de 6 minutos, 5 deles na placa com furo de malha fina.

Hipóteses do elemento: pequenos deslocamentos; sem flambagem; cisalhamento transversal elástico (não entra no escoamento).

## Resultados

58 verificações aprovadas, 0 falhas.

| Verificação | Obtido | Critério |
|---|---|---|
| Retorno subincrementado × integração explícita independente (erro / fy) | 1,5e-4 | 2e-3 |
| Tangente do material × diferenças finitas | 1,2e-9 | 1e-5 |
| Tangente condensada do elemento × diferenças finitas | 1,1e-11 | 1e-5 |
| Rigidez elástica × `fem_core` (4 formas, 3 espessuras, 4 camadas) | 3,8e-16 | 1e-8 |
| Patch de membrana e de flexão, elástico e em escoamento, malha distorcida | ≤ 1e-14 | 1e-8 / 1e-6 |
| Primeira plastificação fora do plano (Wel·fy), 3 a 9 camadas | exato | – |
| Flexão pura no plano: Wel·fy e Z·fy, 4 a 16 elementos na altura | ≤ 0,82 % | 2 % |
| Balanço no plano, seção livre para contrair, malha fina (Z·fy / L) | +1,96 % | 2 % |
| Placa com furo: concentração de tensão (Howland) | 0,29 % | 3 % |
| Placa com furo: carga limite (seção líquida × fy) | +2,8 % | 3 % |
| Placas de Mindlin apoiada e engastada (Timoshenko) | 0,02 % e 0,33 % | 2 % |

"Casos de `fem_tests` com o elemento novo" foi atendido pela igualdade da rigidez elemento a elemento, e não repetindo cada modelo.

O erro de **um passo** do retorno, em carregamento com mudança de direção, é de 29 % de fy com incremento de 3 deformações de escoamento, 12 % com 1 e 0,4 % com 0,1. O motor não linear (G1b) precisa limitar o incremento.

## Pontos que dependem do dono

### 1. Número de camadas (D1): 5 não atende 2 % na flexão plástica fora do plano

| Camadas de Lobatto | Momento de colapso / (Z·fy) | Custo plástico por avaliação | Histórico por elemento |
|---|---|---|---|
| 3 | 0,667 | 27 µs | 384 B |
| **5 (D1)** | **0,913** | 32 µs | 640 B |
| 7 | 0,960 | 37 µs | 896 B |
| 9 | 0,977 | 42 µs | 1152 B |

O valor medido é exatamente o da integral numérica de ∫\|z\| dz: é limitação da quadratura, não da malha. É conservador. Atinge diretamente chapa em flexão (T-stub, chapa de extremidade). Nem 9 camadas chega a 2 %.

Opções: (a) manter 5, que é o que o livro CBFEM descreve, e declarar o viés; (b) 9 camadas, −2,3 %; (c) trocar a regra de integração, por exemplo ponto médio composto com número par de camadas, que integra ∫\|z\| exatamente e erra um pouco a rigidez elástica. A (c) **não foi implementada nem medida**.

Recomendação: medir a (c) antes de decidir, no começo do G1b.

### 2. Balanço: qual apoio vale como referência

Com engaste total a carga fica **6,5 % acima** de Z·fy / L na malha fina (1,139 → 1,087 → 1,065), porque o engaste impede a contração lateral, que a teoria de viga permite. O critério de 2 % foi aplicado ao caso com a seção livre para contrair (1,074 → 1,041 → 1,020). **Essa escolha é minha**; o caso engastado fica só registrado.

A convergência com a malha é lenta nos dois: com 4 elementos na altura o excesso é de 7 a 14 %, **contra a segurança**.

### 3. Placa com furo: margem pequena

2,8 % contra critério de 3 %, acima da seção líquida (não conservador). Na malha grossa são 4,4 %.

## Defeito conhecido, aberto: iteração local não converge com plasticidade perfeita

Na placa com furo de malha fina, **1 958 210 de cerca de 3,4 milhões** de avaliações de elemento (58 %) não convergiram na iteração dos modos incompatíveis em 25 tentativas (média de 15). Na malha grossa foram 16 076. Nos demais casos, nenhuma.

- Os resultados não são afetados: um passo global só é aceito com todos os elementos convergidos.
- O custo é alto: 62 passos divididos e 265 s de montagem.
- Tentei busca em linha com tangente regularizada: ficou **muito mais lenta** (parei com mais de 19 minutos contra 5) e foi desfeita. A causa não está diagnosticada.

Tem de ser resolvido no G1b, junto com o motor não linear: um modelo de ligação real passa por esse regime.

## Custo

| Item | Medida |
|---|---|
| Avaliação elástica (5 camadas) | 18 µs, igual à rigidez do `fem_core` (18 µs) |
| Avaliação plástica (5 camadas, 4 iterações locais) | 32 µs |
| Balanço, 1536 elementos, 60 passos, 3 camadas | montagem 18 s, solução linear 6 s |
| Placa com furo, 896 elementos, 80 passos | montagem 265 s, solução linear 32 s (efeito do defeito acima) |

Montagem em um único núcleo. Solução linear com `SimplicialLDLT` (D5), com o solver de teste, que não é o motor do G1b.

## Próximo portão

G1b (motor não linear, contato nó-nó, parafuso) **não foi iniciado**.

---

# Relatório do M1 — portões G1b e G1c (08/12/2026)

**Estado: parado por parada obrigatória** (resultado contra a segurança acima de 20 %, ver "Parada obrigatória"). O M2 não foi iniciado. Nada foi ligado à `mefs.dll`, à interface ou a flag de liberação.

Os testes agora rodam a partir de `build-cbfem\` (ver `REPRODUCAO_WORKTREE.md`); o caminho `build-dev/_solvers` citado no G1a não vale mais.

## Parada obrigatória

| Caso (T-stub tf = 10 mm, modo 1) | Resistência | Contra o mecanismo (44,5 kN) | Contra a malha de 2 mm |
|---|---|---|---|
| malha 2 mm | 45,9 kN | +3 % | – |
| malha 4 mm | 48,9 kN | +10 % | +6,5 % |
| malha 8 mm | 52,0 kN | +17 % | +13 % |
| **malha 16 mm** | **56,2 kN** | **+26 %** | **+22 %** |

Malha grossa superestima a resistência. Não há ligação com o usuário, mas qualquer template futuro precisa de uma regra de malha **antes** de produzir número. Contra o modelo de pesquisa do livro (RM) os valores ficam abaixo em tf = 10 mm (cerca da metade), o que não torna a dependência de malha aceitável.

Perto do limite, sem ultrapassar: tf = 25 mm, malha 8 mm, **+19,4 %** sobre o CBFEM do livro; tf = 10 mm, +18 % sobre o CM do livro.

Proposta em `PLANO_VALIDACAO.md`, "Regra de malha". **Não adotada**: parada obrigatória não admite decisão provisória.

## Camadas na espessura (decisão do G1a)

| Regra (pontos) | 1ª plastificação / Wel·fy | Colapso / Z·fy | Erro da rigidez elástica | Plastificação parcial: pior excesso / falta |
|---|---|---|---|---|
| Lobatto 3 | 1 | 0,667 | 0 | 0 / −33,3 % |
| Lobatto 5 | 1 | 0,913 | 0 | +6,4 / −8,7 % |
| Lobatto 7 | 1 | 0,960 | 0 | +3,5 / −4,0 % |
| Lobatto 9 | 1 | 0,977 | 0 | +2,2 / −2,3 % |
| **Simpson nas metades, 5** | **1** | **1** | **0** | **+9,1 / −4,7 %** |
| Simpson nas metades, 9 | 1 | 1 | 0 | +2,5 / −1,1 % |
| Ponto médio 4 | 0,938 | 1 | −6,3 % | +2,4 / −6,3 % |
| Ponto médio 6 | 0,972 | 1 | −2,8 % | +1,2 / −2,8 % |
| Ponto médio 8 | 0,984 | 1 | −1,6 % | +0,6 / −1,6 % |

Custo por avaliação elástica / plástica: 3 pontos 17 / 27 µs; 5: 18 / 33; 7: 19 / 37; 9: 20 / 43 (`fem_core`: 18). Histórico: 56 bytes por ponto (5 camadas: 1120 bytes por elemento).

**PROVISÓRIO:** Simpson com 5 pontos. Ressalva: superestima o momento em até 9,1 % na plastificação parcial. Alternativa: ponto médio 6. No T-stub, ponto médio 6 e Simpson 9 diferem de Simpson 5 em menos de 0,5 %; Lobatto 5 dá −7,3 %.

## G1b — motor não linear, contato e parafuso

`cbfem_engine_tests`: **99 verificações aprovadas, 0 falhas** (inclui a placa com furo resolvida pelo motor).

| Item | Verificação | Resultado |
|---|---|---|
| Controle de carga e de deslocamento, cutbacks, três critérios | grupos `carga`, `deslocamento`, `entrada` | aprovados |
| Limite do incremento de deformação | diferença de força contra 0,125 εy | 1 εy: −0,005 % (36 passos, 224 montagens; referência: 247 passos, 1191 montagens) |
| Contato nó-nó com descolamento (penalidade 1e3 / 1e4 / 1e5) | erro na ponta | 0,036 / 0,0064 / 0,0013 %; comprimento descolado 750 / 780 / 790 mm (rígido: 800) |
| Parafuso: tração, cisalhamento, interação, protensão | diagrama do livro §3.5–3.7 | aprovados |

O critério de comprimento descolado só é aplicado com penalidade a partir de 1e4 (**escolha minha**); o valor de 1e3 fica registrado.

Mutações, todas detectadas (nº de falhas): contato em tração 5; interação 1,2 no lugar de 1,4: 2; limite elástico do parafuso 5; protensão sem travar 6; limite de incremento ignorado 5; passo aceito sem critérios 8; não convergência informada como completa 1; sinal do deslocamento imposto 1 (a primeira versão sobreviveu: resultado certo, 12 vezes mais lento; foi acrescentado um teto de montagens); peso de Simpson 6.

Limites declarados: parafuso sem descarga elástica (só carregamento monotônico); atrito não modelado (M2); rigidez ao cisalhamento é dado de entrada.

## G1c — solda e T-stub

`cbfem_tstub_tests`: **61 verificações aprovadas, 0 falhas** no conjunto rápido.

Solda: interface elastoplástica com √(σ² + b(τt² + τl²)) ≤ Y. Modo produto (NBR 8800:2024, Tabela 9): b = 1, Y = 0,6 fw/γw2; o fator direcional de 6.2.5.2 **não** é aplicado. Modo comparação (EN): b = 3, Y = fu/(βw γM2). Cordão longo: pico elástico 20 vezes a média, redistribui até 98 % e não há equilíbrio a 103 %.

Mutações: fator de cisalhamento (1 falha), rigidez normal (2), tangente (1), excentricidade (1), critério de deformação (1), linha de nós da malha (1), contato em tração no T-stub (5), deformação plástica não guardada (sobreviveu; acrescentado teste de descarga; agora 1). O limite elástico do parafuso **não** é detectado pelos três modos do T-stub; é detectado no G1b.

### T-stub elementar, três modos (malha 8 mm)

| tf | Elementos / gdl | MEF | Mecanismo | Razão | Modo MEF / mecanismo | Montagem / solução |
|---|---|---|---|---|---|---|
| 10 mm | 133 / 996 | 52,0 kN | 44,5 kN | 1,170 | 1 / 1 | 1,04 / 0,94 s |
| 30 mm | 126 / 948 | 329,6 kN | 304,9 kN | 1,081 | 2 / 2 | 0,48 / 0,41 s |
| 50 mm | 126 / 948 | 402,4 kN | 406,7 kN | 0,990 | 3 / 3 | 0,11 / 0,10 s |

Sem meta de ajuste (plano de validação). Com malha de 3 mm ou menor, o caso tf = 30 mm passa a ser classificado como modo 1: a classificação também depende da malha.

### Livro CBFEM, 5.1 (Tabela 5.1.3), malha 8 mm

| tf (mm) | MEF elementar (kN) | MEF com alma e solda (kN) | CBFEM do livro | CM | RM | MEF/CBFEM | MEF/CM | MEF/RM |
|---|---|---|---|---|---|---|---|---|
| 10 | 52,0 | 52,1 | 55 | 44 | 115 | 0,95 | 1,18 | 0,45 |
| 12 | 74,4 | 74,5 | 74 | 63 | 144 | 1,01 | 1,18 | 0,52 |
| 15 | 114,4 | 114,6 | 108 | 98 | 199,7 | 1,06 | 1,17 | 0,57 |
| 20 | 189,7 | 190,1 | 174 | 174 | 268,8 | 1,09 | 1,09 | 0,71 |
| 25 | 298,6 | 298,4 | 250 | 279 | 310,3 | 1,19 | 1,07 | 0,96 |
| 30 | 329,6 | 329,0 | 289 | 305 | 328,7 | 1,14 | 1,08 | 1,00 |
| 35 | 366,7 | 366,5 | 320 | 335 | 347,3 | 1,15 | 1,09 | 1,06 |
| 40 | 406,5 | 406,5 | 359 | 371 | 370,7 | 1,13 | 1,10 | 1,10 |
| 45 | 406,4 | 405,3 | 387 | 407 | 400 | 1,05 | 1,00 | 1,02 |
| 50 | 402,4 | 402,8 | 406 | 407 | 407 | 0,99 | 0,99 | 0,99 |

Razões da variante elementar. Em tf = 25 mm o modo é 2 (livro: 1) e em 45 mm é 3 (livro: 2).

### Sensibilidade (D13), tf = 20 mm, base 189,7 kN

| Premissa | Efeito na resistência |
|---|---|
| Furo 25 / 27 mm | −0,05 / −0,17 % |
| Arruela: acoplamento até 44 / 37 mm | +3,5 / 0 % |
| **γM0 = 1,10** | **−7,7 %** |
| γM2 = 1,35 | −1,0 % |
| Comprimento do parafuso +15 mm | −0,2 % |
| Altura da alma 200 / 50 mm (variante com alma) | 0 % |
| Garganta 13,5 mm (dado impresso; muda m) | +8,1 % |
| Encruamento E/10000 | −1,4 % |
| Deformação limite 2 / 8 % | −3,1 / +1,9 % |
| Penalidade de contato ×10 / ÷10 | +0,1 / −0,2 % |
| Incremento 0,25 / 4 εy | ±0,01 % |

Como γ não está impresso e γM0 muda mais de 5 %, **o caso 5.1 fica INDICATIVO**. γM0 = 1,0 e γM2 = 1,25 reproduzem a coluna CM impressa, mas isso não é dado impresso. A rigidez inicial depende da alma: 490,7 kN/mm sem alma, 337,1 com alma, 312 a 351 conforme a altura; rigidez também é indicativa.

### D5 — solucionador linear (3006 gdl, 148 366 não-zeros, 282 montagens)

| Solucionador | Montagem | Solução linear | Resultado |
|---|---|---|---|
| SimplicialLDLT | 3,22 s | 5,47 s | 318,4 kN |
| SparseLU | 3,22 s | 7,96 s | 318,4 kN |

**PROVISÓRIO:** LDLT quando a tangente é simétrica; SparseLU com cisalhamento de parafuso (tangente não simétrica). Ambos do Eigen (MPL 2.0), sem dependência nova.

### Memória de pico medida (processo inteiro)

Três modos 9 MB; D5 24 MB; estudo de malha até 10 890 gdl 64 MB; placa com furo fina pelo motor 17 MB.

## Iteração local (item 4 do G1a)

Histórico de resíduo gravado com `CBFEM_TRACE=<arquivo>`. Falhas contadas no solver de teste do G1a e separadas pelo deslocamento que o elemento recebeu:

| Caso | Falhas locais | Com deslocamento plausível (< 10 mm) | Motor novo |
|---|---|---|---|
| Furo, malha grossa | 16 076 | 19 | **0 em 389 792** |
| Furo, malha fina | 1 958 210 | 948 | **0 em 3 146 514** |

- A grande maioria vinha do Newton **global** divergido do solver de teste (deslocamentos de 1e4 mm ou NaN), não do elemento.
- Há falhas reais no elemento: um registro com |u| = 0,2 mm estaciona em resíduo 0,88 enquanto α cresce sem limite, com os 12 pontos plásticos. A iteração local continua **sem globalização**.
- Com o motor (limite de incremento e cutback quando o elemento não converge) nenhuma falha ocorreu nesses casos. Isso não prova que não ocorrerá em outros.
- Das hipóteses pedidas, a tolerância não explica os resíduos observados (0,5 a 0,9); chaveamento da tangente, α de partida e α congelado **não foram isolados**.
- **PROVISÓRIO:** manter os modos incompatíveis como estão. Pendência minha: busca em linha na iteração local, 1 a 2 dias, antes do primeiro template.

## Confirmações pedidas

**(a)** A mudança que impede o app de desenvolvimento de abrir os `.enc` da raiz (commit `8b44c1a`) está dentro de `#if defined(STRUCTURA_DEV_BUILD)`. Removendo os blocos de desenvolvimento de `src/main.cpp` antes e depois, a única diferença é a linha `#include <QRandomGenerator>`. É prova sobre o fonte que o compilador de release recebe, **não** comparação de binários do aplicativo. A biblioteca do cliente não mudou (só um teste manual).

**(b)** As `rds.*` e `mefs.*` versionadas na raiz são as **protegidas de release** (seções `.s0` a `.s5`, sem diretório de depuração, sem a marca do ramo de desenvolvimento; os `.enc` não são executáveis em claro), alteradas pela última vez em `6e32974`.

| Arquivo | SHA-256 |
|---|---|
| `rds.dll` | `ac958424041009d6a546e12778d692cc88e71559b653ee3ba332d27a552111b5` |
| `rds.enc` | `9af4063e75696902b0a0b3853e649fb5a892ca0c3f4a88378c746d11306d1701` |
| `rds.lib` | `7ce8e23cd39c7839cc967dc30bf471a8ea1fc4c974fd6266cde46994e87258fa` |
| `mefs.dll` | `f13ab701818383a138ded0e08701eeb761a22424c364e809850f9ec351bdac97` |
| `mefs.enc` | `56c9c3f5f96f158b6c0359352a7f57d45aaaec23823a264511736274ea55fca2` |
| `mefs.lib` | `3f0351df2fcc854f1f237556991e2dda8ad9c45fdbd77b6d4d0de8044c16f11f` |

## Decisões PROVISÓRIAS (o que muda se revertidas)

| Decisão | Onde | Se revertida |
|---|---|---|
| Simpson 5 | `kDefaultThicknessRule` | Lobatto 5: −7,3 % no T-stub tf 20 |
| Incremento máximo de 1 εy | `SolverSettings` | 0,25 a 4 εy: ±0,01 % no T-stub; muda o custo |
| Rigidez da solda E/a e G/a, sem fator direcional | `weldLaw` | muda rigidez e redistribuição |
| Deformação limite da solda 5 % | `WeldLaw::strainLimit` | muda a capacidade quando a solda governa |
| Encruamento E/1000 no T-stub | teste | E/10000: −1,4 % |
| Parafuso sem descarga (monotônico) | `BoltElement` | necessário para cargas não monotônicas |
| Penalidade de contato E·A/t | modelo do T-stub | ×10 ou ÷10: até 0,23 % |
| δv,Rd = 3 δv,el | lei do parafuso | muda a ductilidade ao cisalhamento |
| LDLT / LU automático | `LinearSolver::Auto` | só tempo |

## Pendências

| Pendência | Dono | Estimativa |
|---|---|---|
| Regra de malha (bloqueia o M2) | dono decide; estudo é meu | 2 a 3 dias |
| γ do caso 5.1 (aceitar 1,0 / 1,25 como premissa ou manter indicativo) | dono | decisão |
| Confirmar Simpson 5 e as demais provisórias | dono | decisão |
| Globalização da iteração local | eu | 1 a 2 dias |
| M2 (`JointModel` e templates) | eu, depois da regra de malha | não estimado |
