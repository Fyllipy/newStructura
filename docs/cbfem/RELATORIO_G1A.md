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

---

# Relatório da rodada M2 (09/12/2026)

Estado: **M2 implementado e testado; nada ligado à `mefs.dll`, à interface ou a flag de liberação.** Nenhuma parada obrigatória aberta. A parada anterior (resultado > 20 % contra a segurança) está resolvida pelas decisões do dono (`DECISOES_DO_DONO.md`).

## Correções

### Iteração local (item 5): busca em linha

O resíduo local é o gradiente de um potencial incremental convexo; a direção de Newton (regularizada com 1e-9 vezes a rigidez elástica, com reserva elástica quando não é de descida) passa por busca em linha pelo sinal da derivada direcional (falsa posição de Illinois). Estados fora de faixa (deformação > 100 % ou não finitos) são rejeitados de imediato com `outOfRange`, que o motor trata como não convergência.

| Verificação | Antes | Depois |
|---|---|---|
| Grupo `iteracao-local`: 6400 avaliações aleatórias de plasticidade perfeita (4 formas, t 2 e 10, Lobatto 3 e Simpson 5, 1 a 100 εy, dois passos) | 434 falhas (média 6,7 iterações, máximo 25) | **0 falhas** (média 4,70; máximo 9) |
| Placa com furo, solver de teste do G1a, malha grossa | 16 076 falhas | 15, **nenhuma genuína**; montagem 6,6 → 5,3 s |
| Idem, malha fina | 1 958 210 | 1 674, nenhuma genuína; montagem 268 → 55,7 s |
| Carga / (seção líquida · fy), grossa / fina | 1,0444 / 1,0278 | inalterado |
| Motor, placa com furo | 0 de 389 792 | 0 |

Mutações: busca em linha desligada → o grupo falha (1). **Sobrevivente declarada:** retirar a regularização de 1e-9 não muda nada (0 falhas, média 4,69). Ela é redundante com a direção elástica de reserva nos 6400 estados; fica como proteção contra matriz exatamente singular, que o teste aleatório não gera.

### Integração na espessura (item 3)

T-stub, malha de 4 mm, referência Lobatto 9:

| Regra | tf 10 | tf 25 | Observação |
|---|---|---|---|
| Lobatto 9 (referência) | 47,8 kN | 274,9 kN | |
| Lobatto 7 | 47,1 (−1,5 %) | 272,7 (−0,8 %) | |
| **Lobatto 5** | **45,0 (−5,9 %)** | **263,5 (−4,1 %)** | do lado da segurança |
| Simpson 5 | 48,9 (+2,3 %) | 279,1 (+1,5 %) | contra a segurança |
| Ponto médio 6 | 49,0 (+2,6 %) | 282,3 (+2,7 %) | contra a segurança |

**PROVISÓRIO: Lobatto 5** (`kDefaultThicknessRule`), a única das de 5 pontos sem viés contra a segurança no T-stub. Ressalva honesta: na flexão pura parcialmente plástica de uma seção Lobatto 5 ainda excede o momento em até 6,4 % (Simpson 5: 9,1 %); só Lobatto 9 (2,2 %) fica abaixo de 5 % nesse teste, com cerca de 30 % mais custo por avaliação plástica. Se o dono quiser a margem de 5 % também na seção: `kDefaultThicknessRule` e o número de camadas. Se reverter para Simpson 5: T-stub 1,5 a 2,3 % contra a segurança, tf 20 com alma +7,8 % contra Lobatto 5.

Com a regra nova a tabela do livro (malha 4 mm) mudou: ver abaixo.

## Estudo da medida de deformação (item 2)

Medidas (comprimentos fixados **antes** de ver resultados; nada calibrado):

- **(a)** pico por ponto de Gauss (atual);
- **(b)** média ponderada por área, na mesma camada, num raio R de cada ponto: R = t/2, R = t, e R = t/2 excluindo os pontos a menos de t/4 do bordo do furo e da linha engastada ou soldada (singulares);
- **(c)** média no elemento e através da espessura.

O critério continua 5 % de deformação plástica equivalente. Resistência (kN) com Lobatto 5; a diferença é contra a malha de 2 mm da mesma medida.

| tf | Medida | 2 mm | 4 mm | 8 mm | 16 mm | Dep. 4 / 8 / 16 mm |
|---|---|---|---|---|---|---|
| 10 | (a) pico | 42,4 | 45,0 | 47,7 | 51,5 | +6,2 / +12,7 / **+21,5 %** |
| 10 | (b) R = t/2 | 44,5 | 45,6 | 47,7 | 51,5 | +2,5 / +7,2 / +15,6 % |
| 10 | (b) R = t | 46,4 | 46,8 | 48,4 | 51,5 | +0,8 / +4,1 / +10,8 % |
| 10 | (b) R = t/2 sem singulares | 47,7 | 47,2 | 48,7 | 51,8 | −0,9 / +2,2 / +8,7 % |
| 10 | (c) elemento e espessura | 44,7 | 46,9 | 49,2 | 53,0 | +4,9 / +10,1 / +18,5 % |
| 25 | (a) pico | 246,7 | 263,5 | 280,7 | 301,5 | +6,8 / +13,8 / **+22,2 %** |
| 25 | (b) R = t/2 | 276,8 | 278,7 | 285,1 | 301,5 | +0,7 / +3,0 / +8,9 % |
| 25 | (b) R = t | 289,0 | 291,2 | 295,1 | 301,5 | +0,8 / +2,1 / +4,3 % |
| 25 | (b) R = t/2 sem singulares | 295,3 (parafuso) | 296,0 | 297,5 | 301,5 | +0,3 / +0,8 / +2,1 % |
| 25 | (c) elemento e espessura | 264,2 | 275,0 | 290,8 | 301,5 | +4,1 / +10,1 / +14,1 % |

Contra o livro (não há valor de **ensaio** impresso; as referências são CM, CBFEM e RM, o RM sendo o modelo sólido do próprio livro):

| tf | Medida (malha 2 mm) | / CBFEM | / CM | / RM |
|---|---|---|---|---|
| 10 | (a) | 0,77 | 0,96 | 0,37 |
| 10 | (b) R = t/2 | 0,81 | 1,01 | 0,39 |
| 10 | (b) R = t | 0,84 | 1,05 | 0,40 |
| 10 | (c) | 0,81 | 1,02 | 0,39 |
| 25 | (a) | 0,99 | 0,88 | 0,80 |
| 25 | (b) R = t/2 | 1,11 | 0,99 | 0,89 |
| 25 | (b) R = t | 1,16 | 1,04 | 0,93 |
| 25 | (c) | 1,06 | 0,95 | 0,85 |

Leitura:

1. Em malha ≥ 8 mm as medidas (b) e (a) coincidem em boa parte (R = t/2 = 5 mm é menor que o elemento): a menor dependência de (b) vem em parte de o valor fino subir, não de o grosso descer. A diferença **absoluta** entre 2 e 16 mm continua 15,6 % em (b) R = t/2 para tf 10.
2. A malha de 2 mm **não está provada convergida**: (a) ainda diminui de 3 para 2 mm (3,3 %), então as dependências acima são contra uma referência que ainda se move.
3. Com (b) o modo de ruptura no tf 25 muda de chapa para parafuso (sem singulares, já em 2 mm): a medida muda **quem governa**, não só o valor.
4. (b) sobe a resistência em relação a (a) (tf 10, 2 mm: +5 % com R = t/2, +9 % com R = t, +13 % sem singulares; tf 25: +12, +17, +20 %). Não é ajuste: é consequência de a medida suavizar o pico.
5. (c) fica entre (a) e (b), com dependência quase igual à de (a) até 8 mm.

**Recomendação (a decisão é do dono): (b) com R = t/2, sem tratamento de singulares.** É a de comprimento físico mais curto que reduz a dependência abaixo de 8 % até 8 mm, eleva a resistência menos que R = t, e não exige definir geometricamente "ponto singular" (a exclusão eleva mais e precisa de regra por tipologia). **Regra de malha da medida (b), R = t/2, registrada:** elementos de até 8 mm e de até 0,8 t, o que dá no máximo +7,2 % contra 2 mm nas duas espessuras (< 20 %). Vale só para este T-stub, medida em duas espessuras; **não adotada no código**: o produto segue com (a) e a regra de 4 mm. Implementação das medidas em `strain_measure.{h,cpp}`, rodada pelo grupo `medida`.

## Livro CBFEM 5.1 com Lobatto 5, malha 4 mm

| tf (mm) | MEF elementar | com alma e solda | CBFEM | CM | RM | MEF/CBFEM | MEF/CM | MEF/RM |
|---|---|---|---|---|---|---|---|---|
| 10 | 45,0 | 45,1 | 55 | 44 | 115 | 0,82 | 1,02 | 0,39 |
| 12 | 64,0 | 64,3 | 74 | 63 | 144 | 0,87 | 1,02 | 0,44 |
| 15 | 98,2 | 98,7 | 108 | 98 | 199,7 | 0,91 | 1,00 | 0,49 |
| 20 | 168,2 | 168,7 | 174 | 174 | 268,8 | 0,97 | 0,97 | 0,63 |
| 25 | 263,5 | 265,3 | 250 | 279 | 310,3 | 1,05 | 0,94 | 0,85 |
| 30 | 306,9 | 314,1 | 289 | 305 | 328,7 | 1,06 | 1,01 | 0,93 |
| 35 | 337,9 | 344,3 | 320 | 335 | 347,3 | 1,06 | 1,01 | 0,97 |
| 40 | 372,9 | 378,5 | 359 | 371 | 370,7 | 1,04 | 1,01 | 1,01 |
| 45 | 406,2 | 405,6 | 387 | 407 | 400 | 1,05 | 1,00 | 1,02 |
| 50 | 402,4 | 402,8 | 406 | 407 | 407 | 0,99 | 0,99 | 0,99 |

Maior excesso contra CBFEM: +8,7 % (tf 30 com alma). **O caso 5.1 permanece INDICATIVO** (item 4): γM0 não está impresso e γM0 = 1,10 muda o resultado em −8,0 a −8,4 % (> 5 %). Sensibilidade a 4 mm (tf 20): furo ±0,2 %; arruela até +4,5 %; γM2 1,35: −0,9 %; garganta 13,5: +7,0 %; encruamento E/10000: −1,5 %; limite 2 / 8 %: −6,7 / +1,9 %; penalidade ×10 / ÷10: +0,1 / −1,5 %; incremento 0,25 e 4 εy: ±0,01 %. Regra por tf 20: Simpson 5 +7,8 %, Lobatto 9 +5,6 %, ponto médio 6 +8,1 % contra Lobatto 5.

Viés de malha (regra de 4 mm contra 2 mm, Lobatto 5): **+6,2 % (tf 10), +6,8 % (tf 25), +7,8 % (tf 30)** — confirma "cerca de 7 %", contra a segurança, declarado em toda saída. A classificação do modo também depende da malha (tf 30: modo 1 até 4 mm, modo 2 a partir de 6 mm).

## Worktree antigo (`newStructura-cbfem`) — item 6

Não foi removido. Os 16 arquivos sem commit foram comparados com as versões commitadas e copiados, sem sobrescrever nada, para `D:\Backup\newStructura-cbfem-wip-2026-12-09\` (com `COMPARACAO.csv` e hashes conferidos).

| Resultado | Arquivos |
|---|---|
| **7 idênticos** ao commitado | `shell_ep.cpp`, `shell_ep.h`, `elements.cpp`, `elements.h`, `weld.cpp`, `weld.h`, `cbfem_test_util.h` |
| **4 obsoletos**, com superconjunto commitado | `analysis.cpp`, `analysis.h`, `plate_mesh.cpp`, `plate_mesh.h` |
| **5 obsoletos**, com linhas reescritas depois | `Femdll/CMakeLists.txt`, `cbfem_tests.cpp`, `cbfem_engine_tests.cpp`, `cbfem_tstub_tests.cpp`, `run_slow.cmake` |
| Com conteúdo único | **nenhum** |

(Correção: a mensagem intermediária desta rodada disse "6 idênticos e 10 anteriores"; o certo é 7 e 9.) O dono remove o worktree quando quiser.

## Avanço: M2

Código novo em `Femdll/src/cbfem/` (biblioteca `cbfem_core`, `cbfem_templates`, `cbfem_json`, executável `cbfem_host`), nada tocando `mefs.dll`, `fem_core`, `fem_api` ou `Structuradll`.

| Item | Arquivos | Testes (grupo) | Mutações detectadas / total |
|---|---|---|---|
| `JointModel` e validação (⊘ FALTA INFORMAR, DADO INVÁLIDO, LIMITE DO MÉTODO, com o caminho do campo) | `joint_model.*` | `validacao`, 14 verificações | 2 / 2 |
| `IMesher` paramétrico: linhas comuns para contato nó-nó e solda, regra de malha | `mesher.*` | `malha`, 6 | 1 / 1 |
| Análise genérica (cascas, contato com plano rígido, parafuso, solda, apoios, garra, critério, equilíbrio) | `joint_analysis.*` | `manual` (teste obrigatório da arquitetura: chapa + 2 parafusos + 1 solda, sem template) e `template` | 5 / 5 (2 só depois de acrescentar casos de modo 3) |
| Template do T-stub em tração (D13), único lugar que conhece a tipologia | `templates/tstub_template.*` | `template` | 1 / 1 |
| Campos VTU (D14): XML com bloco binário, `.pvd`, versão do esquema e viés em `FieldData` | `vtu.*` | `vtu`; arquivo aberto sem erro pelo leitor do VTK 9.5 (pontos 796, células 718, todos os vetores) | 2 / 2 |
| `cbfem_host --job`: JSON versionado, campo desconhecido recusado, Job Object com limite de memória, progresso em linhas JSON, `result.json` por renomeação e por último, resultado antigo apagado, saídas 0/2/4/5 | `host/*` | `cbfem_host_tests`: 30 verificações, processo real, caminho com acento e espaço, limite de memória, cancelamento por encerramento | 5 / 5 |

Contagem: `cbfem_joint_tests` 52 verificações, `cbfem_host_tests` 30, 0 falhas.

Resultado do template: T-stub tf 10, malha 4 mm: **45,15 kN** contra 45,0 do banco de testes montado à mão (0,33 %); equilíbrio 2e-12; 703 elementos, 4770 gdl. Modo 3 (tf 50): capacidade igual a 2 Ft,Rd em ambos os modos (comparação 0,9 fub As/1,25; produto Abe fub/1,35), governando o parafuso. Modelo montado à mão: equilíbrio 9e-14, parafusos simétricos com forças iguais.

**Fase vermelha:** nos arquivos novos o "vermelho" foi obtido por mutação do espelho de build (17 mutações no M2 e na busca em linha, 14 detectadas de imediato, 2 depois de acrescentar casos, 1 sobrevivente declarada), não por teste escrito antes do código. Uma falha real do meu teste foi corrigida: com mesa de 50 mm a mesa descola inteira, sem pressão de contato; o teste do VTU passou a usar 20 mm.

Mutações que sobreviveram à primeira rodada e viraram teste: fração do parafuso sobre o plano de simetria e o Ft,Rd do modo produto (ambos só aparecem quando o parafuso governa).

### Limites declarados do M2 (⊘ LIMITE DO MÉTODO na saída, nunca aproximação)

- chapas retangulares com furos circulares; solda reta de filete simples; um só caso e uma só carga, força num eixo global numa borda (sem momento);
- contato só com plano rígido; parafuso só atravessando uma chapa malhada (`otherPlate` recusado); sem cisalhamento do parafuso nesta fase; sem atrito;
- o módulo de elasticidade do parafuso vem do aço da chapa e a rigidez é 2·E·As/Lb (declarado nas premissas);
- **sem licença, sem credenciais por pipe, sem ligação à `mefs.dll`** (código de saída 3 reservado). O `KILL_ON_JOB_CLOSE` do job é do aplicativo, não do host;
- a medida de deformação do modelo é só (a); a medida (b) existe no estudo, não no `JointModel`;
- o nome do critério no JSON é `equivalentPlasticPointPeak` (a arquitetura previa `equivalentPlasticMaxLayer`);
- resultados com regra de malha provisória saem `indicative = true`, com o viés em `assumptions`.

Dependência nova: **nenhuma**. `nlohmann/json` 3.12.0 (MIT) já estava versionado em `Structuradll/libs` e é usado só no host; `bcrypt.dll` (SHA-256 do hash da entrada) é do Windows.

## Casos para o IDEA StatiCa

`docs/cbfem/CASOS_IDEA.md`: regras, T-stub de 10 e 25 mm, amostras 5.1, emendas 5.2, 10.1 e 10.2 com geometria, aço, parafusos, soldas, esforços e resultado impresso, marcando o que **não** está impresso. Nada do IDEA entra no repositório. Levantamento dos demais capítulos (4, 5.3–5.7, 6–9, 11–13): pendência minha.

## Verificações da rodada

| Verificação | Resultado |
|---|---|
| `ctest` ON | **71 de 71**, 95,7 s; memória livre mínima 8,5 GB; CPU média 18 % (máx. 49 %) |
| `ctest` OFF | **72 de 72**, 94,3 s, 9 marcados como não executados; memória mínima 8,5 GB; CPU 17 % (máx. 47 %) |
| `fem_tests` | 31 ok |
| `cbfem_tests` / `cbfem_engine_tests` / `cbfem_tstub_tests` | 72 / 99 / 61 ok |
| `cbfem_joint_tests` / `cbfem_host_tests` | 52 / 30 ok |
| Lentos (`-L lento`) | `cbfem_engine_lento` 116 s e `cbfem_lento` 71 s aprovados |
| Estudos (`malha-tstub`, `livro`, `sensibilidade`, `d5`, `medida`, `espessura`) | 0 falhas |
| Golden e solvers versionados desde 07ef979 | diff **vazio** |
| `mefs.dll` de release | SHA `2E890B13ADAD548B`, igual ao de referência, sem ramo de desenvolvimento |

As suítes do módulo ficam na árvore dos solvers, fora do `ctest` principal (por isso 71/72 não mudaram).

## Decisões PROVISÓRIAS desta rodada (o que muda se revertidas)

| Decisão | Onde | Se revertida |
|---|---|---|
| Malha de até 4 mm na mesa do T-stub, viés ≈ 7 % | `kTStubMaximumFlangeElement` | 2 mm: −6 a −8 % de resistência (10 000 gdl, ~10 vezes o tempo); 8 mm: +13 % |
| Lobatto 5 na espessura | `kDefaultThicknessRule` | Simpson 5: +1,5 a +2,3 % no T-stub, contra a segurança; Lobatto 9: +4 a +6 % |
| Medida (a), pico por ponto | `Criterion` | (b) R = t/2: +5 a +12 % em malha fina, muda o componente que governa em tf 25 |
| Encruamento E/1000, penalidade E·A/t, solda E/a e 5 % | como no G1c | ver tabela do G1c |
| Lobatto 5 mantém excesso de até 6,4 % na flexão parcial de seção | idem | só Lobatto 9 fica < 5 % |

## Pendências

| Pendência | Dono | Estimativa |
|---|---|---|
| **Conferir, no primeiro build de release depois deste merge (M6/M7), que o `Structura.exe` de release não mudou de comportamento** (a prova foi no fonte) | dono | no release |
| Decidir a medida de deformação (recomendação (b) R = t/2 acima) e, se adotada, implementar no `JointModel` | dono decide; eu implemento | decisão; 1 dia |
| Decidir se Lobatto 9 (ou 7) vale o custo para fechar 5 % na flexão de seção | dono | decisão |
| Remover o worktree antigo | dono | quando quiser |
| Rodar os casos de `CASOS_IDEA.md` no IDEA StatiCa (validação M5) e dizer se resultados podem ser versionados | dono | a combinar |
| γ do caso 5.1 (manter indicativo) | dono | decisão |
| Levantamento dos demais capítulos do livro para `CASOS_IDEA.md` | eu | 1 a 2 dias |
| Licença, credenciais e ligação à `mefs.dll` / gate (M3) | eu, depois da D9 | não estimado |
| Segunda tipologia, contato entre chapas, parafuso entre duas chapas, momento na garra | eu | não estimado |

---

## Rodada de 09/12/2026 (M2 aprovado): relatório parcial

### Feito
- **C1, malha fina (grupo lento `malha-fina`, ctest `cbfem_tstub_lento`).** Resistência FE (kN) e variação para a malha anterior, Lobatto 5: tf10 43,8 (3 mm), 42,4 (−3,24 %), 41,4 (1,5 mm; −2,33 %); tf25 256,3, 246,7 (−3,74 %), 241,3 (−2,22 %); tf30 294,6, 284,7 (−3,36 %), 279,5 (−1,81 %). **A referência de 2 mm não convergiu**: o refino ainda reduz a resistência cerca de 2 %. O viés contra a segurança da malha de 4 mm é maior que os 6 a 8 % medidos contra 2 mm. Nada decidido (depende da medida de deformação; protocolo em `PROTOCOLO_IDEA.md`).
- **C2.** Grupos novos de comportamento nos arquivos do M2: `validacao-mais`, `malha-limites`, `analise-mais`, `vtu-mais` (joint) e `contrato` (host). Fase vermelha: o `contrato` achou um defeito real (hash incluía limites e campos), corrigido; os demais foram escritos depois do código e passaram, então a fase vermelha deles é **só por mutação** (declarado).
- **A2.2, vários casos de carga.** `JointModel::loadCases`; cada caso é resolvido sozinho, vale o de maior aproveitamento (`governingCase`); falha ou dado inválido em qualquer caso tira o resultado da ligação; `result.json` traz `cases[]` e um índice de campos por caso. **Fase vermelha por teste escrito antes** (grupos `casos` em joint e host) e confirmada por mutação (3 de 4 detectadas; a 4ª, equivalente, declarada). Mudança de contrato do JSON: `loadCase` virou `loadCases` (módulo ainda sem flag; sem consumidores).
- **C3.** `CASOS_IDEA.md` completo (cap. 4 a 13) com a coluna "como montar via API" e "o que exige do núcleo". A API é plano, **não executado**.
- **A5.** `D9_LICENCA_DO_MODULO.md` (só texto; servidor e instalador intactos).
- **A1, parcial.** `tools/validacao_idea/idea_client.py` (biblioteca padrão apenas, só localhost).

### Não feito nesta rodada (honesto)
- **A1 execução:** bloqueada. `connect-client` do serviço do IDEA 26.1 não responde porque o serviço tenta `https://tokenization.ideastatica.com/api/1.0/quota-status`; é consulta de cota/licença que exige rede e decisão do dono. Não contornei. Sem resultados do IDEA, não há tabela derivada nem aplicação do protocolo.
- **A2.1, A2.3 a A2.5** (momento e esforço combinado, contato chapa-chapa, solda multi-trecho, furos e recortes), **A3** e **A4**: não iniciados. Sem eles a segunda família não pode ser escrita. Estimativa: A2 inteiro 4 a 6 dias; A3 3 a 4 dias; A4 4 a 5 dias.

### Decisões provisórias (e o que muda se reverter)
- Lobatto 5 na espessura (Lobatto 9 e Simpson 5 por parâmetro). **Risco conhecido:** excesso de até 6,4 % na flexão parcial da seção. Reverter: trocar `kDefaultThicknessRule`.
- Malha de 4 mm: provisória e, pelo C1, **mais contra a segurança que o medido antes**.
- Caso 5.1 do livro indicativo.

### Testes (09/12/2026)
ctest ON 71/71, OFF 72/72; fem 31, cbfem 72, engine 99, tstub 61, joint 113 (inclui `casos`); host nos ctest. Memória livre mínima 7,5 GB, CPU média 10 a 12 %, máxima 26 %. Sem diff em golden e solvers versionados. Arquivos compartilhados tocados: nenhum.

### Adendo 4, primeira parte (09/12/2026)
**Concluídos e commitados (fc679e2, ec61f1e):** D9 servidor (`modules`, `/license/module-token`, `MODULE_NOT_LICENSED`, botão no painel; 18 testes, mutação 6 de 7 detectadas, 1 equivalente), D9 cliente C++ (`VerifyModuleToken`, `RequestModuleToken`, interoperabilidade servidor para C++), distribuição do host só na Comercial (`cmake/Distribute.cmake`, `installer/structura.nsi`, teste `cmake/tests/distribute_host_test.cmake`), roteiro do A1 com servidor falso (14 testes; achou e corrigiu a checagem de localhost por prefixo). Suíte do servidor: 232 passam; 4 falhas `test_cpp_*` em `test_m2_integrity.py` são do g++ do ambiente e não tocam arquivos alterados.
**Escrito e NÃO compilado (não commitado):** verificação do token no `cbfem_host` (`--require-entitlement`, stdin, saída 3; `entitlement.*`, `vendor/`), A2.1 (`RigidLinkElement`, nó mestre, controle de deslocamento, `Load::point`) com seus testes, C1b (`medida-fina`).
**Motivo:** memória livre de 3,5 a 4,4 GB durante toda a sessão, abaixo da regra de 6 GB (uso de outros programas do dono; nada encerrado). O script esperou 10 min três vezes.
**Não iniciados:** A2.3 a A2.5, A3, A4. Motivo técnico: dependem de compilar e rodar o núcleo (mesher e análise), e o A4 exige compilar o aplicativo com Qt e VTK, mais pesado que o módulo.
**Não feito (decisão do dono):** A1 execução (rede do IDEA), C2 refeito (testes das quatro suítes só após compilar).

### Adendo 4, segunda parte (memória liberada)
- **Host com direito (D9):** `--require-entitlement`, token por stdin, saída 3 sem `result.json`; 13 cenários (válido, vazio, lixo, assinatura, domínio, adulterado, typ, vencido, emissão futura, outra máquina, módulo, motor, campo ausente) mais o modo sem a opção; grupo `licenca` 0 falhas. `entitlement.*` e cópia de TweetNaCl em `host/vendor` (domínio público; ver LEIA-ME.txt). Limite: o fingerprint chega pelo aplicativo, não é lido pelo host.
- **A2.1 (esforços combinados):** `RigidLinkElement`, nó mestre, controle de deslocamento, `Load::point`. Benchmarks: momento puro em balanço, rigidez 1,008 de E I/L, Mrd/Mp 1,057; excentricidade de 30 mm resulta em 0,564 da capacidade centrada (interação retangular M/Mp + (N/Np)² = 1,05); equilíbrio vetorial < 1e-8; momento fora do plano com rigidez E I/L (10 %). Mutação: 7 de 7 detectadas após o teste fora do plano. **Limite registrado:** força axial pura plástica pelo mestre não converge (a borda rígida impede a contração lateral); a rigidez elástica coincide com a da garra (0,7 %). Flexão fina fora do plano pode não atingir 5 % no controle de 1 rad (não é resistência). Os testes antigos de LIMITE DO MÉTODO para momento e carga inclinada foram substituídos pelos do grupo `esforcos-combinados`.
- **C1b:** ver a tabela de dependência de malha das medidas (a), (b) e (c) no resumo; em tf25 e tf30 as medidas (b) são governadas pelo parafuso.
- **Gates:** ctest ON 71/71 e OFF 72/72; fem 31, cbfem 72, engine 99, tstub 61, joint 133; memória mínima livre 8,9 GB, CPU média 11 a 13 %, máxima 32 %; golden sem diferença.
- **Não iniciados (motivo técnico):** A2.3 (contato chapa-chapa), A2.4 (solda em vários trechos: o mesher só solda pela borda V0 da chapa soldada; exige malha da chapa soldada por outras bordas), A2.5 (recortes: o mesher só gera retângulos com furos), A3 (depende de A2.3 a A2.5 para a emenda ou chapa de extremidade), A4 (exige compilar o aplicativo com Qt e VTK e editar arquivos compartilhados da interface). C2 refeito: não feito.

## Adendo 6 (09/12/2026): D9 mantido, IDEA automatizado, A2.3 a A2.5, A4, C2

### D9
Mantido como está (fc679e2, ec61f1e); a pergunta ao dono sobre `modules` e o botão do painel e a prova de que o `cbfem_host` não abre socket (dumpbin: sem importação de socket, WSA, WinHTTP nem WinINet) estão em `D9_LICENCA_DO_MODULO.md`, seção 7.

### IDEA: automação sem tela (aguardando autorização)
- **Fonte única:** `tools/validacao_idea/casos_idea.json` (27 casos T-stub do cap. 5.1 com geometria, resultados do livro e malha, mais as tabelas dos demais capítulos como dados brutos), gerado por `md_para_json.py` a partir de `CASOS_IDEA.md`. As premissas nossas (furo 26, γ, solda etc.) estão no próprio JSON e um teste confere que são as de `Femdll/tests/tstub_book.h`.
- **Caminho escolhido (2 linhas):** o IOM público (developer.ideastatica.com e `ideastatica-public`) só documenta o modelo de objetos C#; não há esquema XML nem exemplo serializado, e parafusos, soldas e contato estão marcados "WiP". Por isso o caminho direto é o das operações REST (bolt-grid, weld, load-effects, calculate) do OpenAPI do serviço local, no mesmo script (`gerador_idea.py`, `idea_execucao.py`).
- **Executor:** `rodar_todos.py` (um comando): autorização por arquivo (`D:\Validacao_IDEA\AUTORIZADO_1.txt` permite só o tf10, `AUTORIZADO_LOTE.txt` o lote), cache por hash das entradas, um cálculo por vez, memória livre ≥ 6 GB antes de cada um, tempo limite, log completo em arquivo e só o resumo (≤ 20 linhas) na saída; para na primeira ocorrência de login, ativação, cota, cobrança ou licença Basic; recusa pastas dentro do repositório.
- **Comparação:** `comparar.py` (resistência, forças por parafuso, componente governante, campo a campo em pontos homólogos, matriz do protocolo pré-registrado sem escolher variante) e tabela derivada só com caso, razão, erro, componente.
- **Testes:** 48 de Python (33 novos, 1 `IdeaSmoke` marcado `requer-idea-autorizado`: aparece como NÃO EXECUTADO com motivo). Mutação: 16 mutantes aplicados, 16 detectados depois de 2 testes acrescentados (média do parafuso e quebra de linha vinda do IDEA); 1 padrão não se aplicou (chave renomeada).
- **Execução do IDEA:** AGUARDANDO AUTORIZAÇÃO (nenhum dos dois arquivos existe). Nenhum endereço foi consultado.
- **Limite honesto:** o lado nosso real do executor lê uma tabela (`--nossos`); o `cbfem_host` só expõe a medida (a) e Lobatto 5. A matriz (b), (c), Lobatto 9 e Simpson 5 existe só no código de teste (`medida-fina`); ligar o host às variantes exige um campo novo na entrada (decisão do dono, porque muda o JSON).
- **Chaves a confirmar na primeira execução:** corpos de `materials/steel`, grade de parafusos, posição das barras, nome do ajuste de γ e formato dos resultados brutos (`idea_plan.py` e `bolt_forces` marcam CONFIRMAR).

### A2.3 contato chapa-chapa
`Contact.plateB` agora liga nós coincidentes de duas chapas paralelas (só compressão, sem atrito); folga = distância entre as superfícies médias − (tA + tB)/2 + folga inicial. Chapas não paralelas, a mesma chapa e malhas sem nós coincidentes são LIMITE DO MÉTODO ou DADO INVÁLIDO. Benchmarks: em compressão a chapa apoiada na outra é 247,7 vezes mais rígida que sozinha; em tração e com folga de 5 mm o resultado é idêntico ao da chapa sozinha (erro 0). Mutação: 9 mutantes, 2 sobreviventes (sinal da normal e folga inicial) fecharam com testes novos.

### A2.4 solda em trechos
A chapa soldada pode ser mais estreita que a linha da base e várias chapas podem ocupar a mesma linha sem se sobrepor; as pontas do trecho viram linhas de nós na base. Comprimentos tributários somam exatamente o trecho (24 mm e 2 × 20 mm nos testes). Sobreposição, trecho fora da base e chapas soldadas em cadeia são LIMITE DO MÉTODO. Mutação: 5 mutantes, 2 sobreviventes (linha v e fora da largura) fecharam.

### A2.5 recortes
`Plate.cutouts` (retângulos alinhados: canto, entalhe de borda, janela): áreas exatas (2700, 3200, 3600 − 23 × 17), chapa recortada 63 % menos rígida em flexão no teste, equilíbrio 7e-14. Limites: bloco de furo tocando o recorte, solda atravessando o recorte, chapa soldada com recorte. JSON aceita `cutouts`. Mutação: 9 mutantes; 1 sobrevivente real (linhas de grade) fechou; 1 equivalente declarado (centro de célula a menos de 1 mm da borda do recorte não existe em malhas de 2 mm ou mais).

### A2.1: por que Mrd/Mp = 1,057 (assunto fechado no Adendo 8, 1.5)
**Correção (Adendo 7, 1.2):** a explicação anterior (excesso do Lobatto 5 na espessura) está ERRADA. O momento é no plano da chapa e a deformação não varia na espessura, então a regra de integração não o afeta: Mrd/Mp = 1,0575 idêntico com Lobatto 5, Lobatto 9 e Simpson 5 (diferença < 1e-6). A causa é o encruamento E/1000 somado ao limite de deformação de 5 % (sem encruamento 1,0285; limite 1 %: 1,0070; sem encruamento e limite 1 %: 1,0014). Os 6,4 % do Lobatto 5 valem só para a flexão através da espessura (teste de seção). O teste agora exige 1,0 ≤ Mrd/Mp < 1,084. Muda com a escolha do dono entre Lobatto 5, Lobatto 9 e Simpson (decisão D1, provisória).

### A4 visualizador
`tools/cbfem_viewer` (VTK, fora do aplicativo e do instalador, `-DSTRUCTURA_CBFEM_VIEWER=ON`, padrão OFF; não toca em `src/ui/`). Lê `.vtu`, `fields.pvd` ou a pasta do trabalho; `--list`, `--array`, `--scale`, `--png` (fora da tela). Testado com arquivos sintéticos e com o `.vtu` real do `cbfem_host` (T-stub de 25 mm: 796 pontos, 718 células, banda de deformação plástica na solda visível em PNG). A mutação achou um defeito real: `argv` ANSI no Windows derruba o VTK com caminhos acentuados; corrigido com `wmain`. Mutação: 8 mutantes, 8 detectados (1 equivalente descartado).

### A3 segunda família: NÃO FEITO (prova do motivo técnico)
Os dois caminhos exigem núcleo que não existe:
- emenda em cisalhamento (cap. 5.2): parafuso entre duas chapas malhadas é recusado no núcleo, `joint_analysis.cpp:179`: `LIMITE DO METODO: parafuso entre duas chapas malhadas ainda nao implementado`; o benchmark (258 kN, esmagamento) depende dele;
- chapa de extremidade em momento: a solda só segue linhas paralelas ao eixo u da base (`mesher.cpp:187`: `plate.axisU.dot(base.axisU)`), então a alma da viga (linha vertical) não pode ser soldada.
Estimativa: parafuso entre chapas com esmagamento no furo, 3 a 4 dias; solda em linha vertical (transposição no mesher) mais template, 2 a 3 dias.

### C2 (declaração por arquivo)
Os quatro grupos (`validacao-mais`, `malha-limites`, `analise-mais`, `vtu-mais`) e os três novos estão em `Femdll/tests/cbfem_joint_tests.cpp`; é o único arquivo de testes alterado.
- Método: mutação por remoção de linha em `joint_model.cpp` (39 mutantes), `mesher.cpp` (11), `vtu.cpp` (21) e `joint_analysis.cpp`; cada sobrevivente virou teste de comportamento novo, escrito **depois** do mutante e não antes do código (a fase vermelha aqui é o mutante que sobrevive; o teste só entra quando mata o mutante). Não houve teste vermelho escrito antes de código existente, porque o código já existia.
- Resultado por arquivo-fonte (mutantes que sobreviveram antes e morreram depois): `joint_model.cpp` 7 (ids, chapa do grupo, casos de carga, momento e ponto não finitos, divisões radiais), `mesher.cpp` 3 (soldas em cadeia, chapa soldada com furo e girada), `vtu.cpp` 2 (offsets e fim do texto), `joint_analysis.cpp` 6 (premissas declaradas); nos demais, os mutantes já eram detectados. Fora do alcance: `plate_mesh.cpp` e `elements.cpp` não foram mutados por linha nesta rodada.
- Testes novos: `premissas` (9: encruamento, contato com plano rígido, contato chapa-chapa com 49 pares, parafusos e solda declarados, fator de penalidade informado), `validacao-lacunas` (9: id de chapa, chapa do grupo de parafusos, casos de carga ausentes, repetidos ou sem id, momento e ponto não finitos, carga em todas as bordas, divisões radiais), `malha-lacunas` (3: soldas em cadeia, chapa soldada com furo, chapa soldada girada) e, no `vtu-mais`, offsets (4 e 2 por célula, terminando na conectividade) e fim de texto em zero.
- Armadilha achada: o `robocopy` devolve a cópia com data antiga e um objeto de mutante anterior deixava de ser recompilado (falsas detecções); o executor agora atualiza as datas e confere uma linha de base limpa antes de cada rodada.

## Rodada do Adendo 9 (11/12/2026): nota sobre os commits locais

O commit `3bf5052` (1.4 e 2.5), isolado, pode NAO compilar: ao montar o indice por commit, os hunks de classificacao de `host/joint_json.cpp` foram aplicados deslocados (hunks da mola de rotacao ficaram para o commit seguinte). Por decisao do revisor (Adendo 9, item 1), os commits `49b5e45`, `3bf5052` e `b0fca8b` NAO foram reescritos (regra do dono: sem rebase/reset). O estado testado e o de `b0fca8b` em diante; commits isolados nao foram compilados.
