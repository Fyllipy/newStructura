# CBFEM — dívida de mutação (Adendo 11-C)

Mutação = trocar um operador no código e exigir que algum teste falhe. "Sobrevivente" = mutante que nenhum teste derrubou. A rodada dos Adendos 10/11 foi interrompida por custo em 12/12/2026. Este arquivo diz o que ela provou e o que falta. Paga-se primeiro o selo e a classificação, dentro do teto do 11-C (25 por arquivo, 120 por rodada, 4 h).

## O que a rodada interrompida provou

| Arquivo (commit) | Executados (compilam) | Mortos | Sobreviventes | Não compilaram | Reconfirmados depois | Falta reconfirmar |
|---|---|---|---|---|---|---|
| `reference.cpp` (`ea00643`) | 39 de 40 previstos | 12 | 27 | 2 | 0 | **27** (selo) |
| `rigidity.cpp` (`3bf5052`) | 18 de 40 previstos | 9 | 9 | 0 | 4 mortos | 4 reais + 1 equivalente declarado |
| `weld.cpp` (`09f3216`) | 0 | — | — | — | — | não iniciado |
| `plate_mesh.cpp` (`c26cbc9`) | 0 | — | — | — | — | não iniciado |
| `mesher.cpp` (`09f3216`) | 0 | — | — | — | — | não iniciado |
| `joint_analysis.cpp` (`45deeff`) | 0 | — | — | — | — | não iniciado |
| `elements.cpp` (`09f3216`) | 0 | — | — | — | — | não iniciado |
| `joint_model.cpp` (`09f3216`) | 0 | — | — | — | — | não iniciado |
| `templates/connection_templates.cpp` (base, `ea00643`) | 0 | — | — | — | — | não iniciado |

Soma conferida: 12 + 27 = 39; 9 + 9 = 18.

## `rigidity.cpp`, sobrevivente a sobrevivente

| Linha | Mutante | Situação |
|---|---|---|
| 16 | `: 1.0` → `: 2` | reconfirmado morto (`rigidez-curva`) |
| 35 | `designMoment >= 0.0` → `>= 1` | reconfirmado morto |
| 64 | `<=` → `<` em `medReached` | reconfirmado morto |
| 149 | `*eta > 0.0` → `>= 0.0` | reconfirmado morto |
| 35 | `\|\|` → `&&` | real; teste escrito, não reconfirmado |
| 48 | `p.moment > 0.0` → `>= 0.0` | real; teste escrito, não reconfirmado |
| 65 | `1e-12` → `1e-13` | real; teste escrito, não reconfirmado |
| 145 | `*eta > 0.0` → `>= 0.0` | real; teste escrito, não reconfirmado |
| 133 | remove `c.kind = SemiRigid` | **equivalente**: é o valor inicial do campo |

## `reference.cpp` (selo)

Os 27 sobreviventes são anteriores ao grupo de teste `referencia-selo-assinatura`; nenhum foi reexecutado. Os testes novos deste grupo, mais os dois de fronteira da folga de 1e-9 (linhas 278 e 282), foram escritos para eles. Candidatos a equivalente, a confirmar na reexecução: L202 `>` → `>=` (o `normalized()` do Eigen devolve o vetor nulo quando a norma é zero) e L298 `i = 0` → `i = 1` (a primeira característica é constante dentro de cada tipologia, então não muda o caso mais próximo).

**Enquanto esta dívida do selo não for paga, o 11-C manda o selo mostrar INDICATIVO.**

Registros brutos (fora do repositório, pasta temporária da sessão): `mut_a10_reference.log`, `mut_a10_rigidity.log`, `reconf_rigidity.log`.

## Rodada de 14/12/2026 (Adendo 17, item 5; código em `b624b1e`)

120 mutantes compiláveis em 162 min, no teto do 11-C (25 por arquivo, 120 por rodada).

| Arquivo | Grupos de teste | Executados | Mortos | Sobreviventes | Candidatos não executados |
|---|---|---|---|---|---|
| `reference.cpp` (dívida do selo) | `referencia-selo*`, `mutantes` | 25 | 21 | 4 | 2 da dívida e 8 linhas novas |
| `coupling.cpp` (RBE3) | `rbe3`, `contato-chapas`, `solda-distribuida` | 25 | 22 | 3 | 103 |
| `buckling.cpp` | `flambagem`, `flambagem-ligacao` | 25 | 10 | 15 | 166 |
| `shell_ep.cpp` (rigidez geométrica) | `flambagem`, `flambagem-ligacao` (ver nota) | 25 | 17 | 8 | 9 |
| `elements.cpp` (L1/L2) | `parafuso-*` | 20 (+1 que não compilou) | 12 | 8 | 9 |
| `joint_analysis.cpp` | — | 0 | — | — | 318 (não iniciado) |
| **Total** | | **120** | **82** | **38** | |

Nota: a primeira passada de `shell_ep.cpp` usou os grupos de espessura, que não chamam `shellEpGeometricStiffness` (0 de 25). Os 25 foram reexecutados com os testes de flambagem (17 mortos, 8 sobreviventes); vale este número.

**Selo: a dívida NÃO está paga.**

| Item | Mutante | Situação |
|---|---|---|
| `dir` com carga nula | `force.norm() > 0.0` → `>= 0.0` | candidato a equivalente (vetor nulo normalizado continua nulo) |
| domínio | laço das características a partir de 1 | candidato a equivalente (a primeira é constante na tipologia) |
| `dir` sem carga | `&&` → `\|\|` | sobrevivente; só muda em modelo degenerado, sem caso de carga |
| assinatura | sentinela de `numerics.thickness` ausente `-1.0` → `-2` | sobrevivente real |
| assinatura | remover `h.add(m.mesh.holeDivisions)` | não executado nesta rodada (teto de 25) |
| assinatura | remover `h.add(p.axisU)` | não executado nesta rodada (teto de 25) |

Sobreviventes de `rigidity.cpp` da rodada anterior continuam sem reconfirmação. Pelo 11-C o selo deveria mostrar INDICATIVO; o código ainda mostra VALIDADO/ATENÇÃO (decisão do dono pendente). O espelho `build-cbfem-mut/` e os registros ficam fora do repositório.

## 14/12/2026, segunda parte: dívida do selo PAGA

Por decisão do dono o selo saiu INDICATIVO (tela, memorial e JSON) até a dívida ser paga (`kSealDebtPaid` em `reference.h`). Depois de paga, a porta foi reaberta.

| Item | Resultado com os testes novos |
|---|---|
| `rigidity.cpp`, 4 reais | 4 mortos (`rigidez-curva`) |
| `reference.cpp`: `&&` → `\|\|`, sentinela `-1.0` → `-2`, laço do domínio a partir de 1 | 3 mortos (`referencia-selo-assinatura`) |
| `reference.cpp`: `holeDivisions` e `axisU` (não executados) | 2 mortos |
| `reference.cpp`: linhas novas | 11 executados e mortos; 3 não compilam |
| `reference.cpp`: `force.norm() > 0.0` → `>= 0.0` | **equivalente**: o vetor nulo normalizado pelo Eigen continua nulo |

**Nenhum sobrevivente real em `reference.cpp` nem em `rigidity.cpp`.**

`buckling.cpp` (grupo novo `flambagem-limites`): 8 reais mortos; 7 equivalentes: tamanho do subespaço (L193), semente aleatória (L197, L198, L199), critério de parada pelo segundo autovalor (L219), sentinela `-1` da coluna (L58), 30 → 31 iterações de Newton (L105).

`elements.cpp` (grupo novo `parafuso-lei-limites`): 4 reais mortos; 4 equivalentes: 60 → 61 iterações da bisseção (duas formas), fronteira `elastic <= 1` e `outside(kBeyond) < 2` (a bisseção converge para o mesmo estágio).

`coupling.cpp` (3) e `shell_ep.cpp` (8) seguem como na rodada anterior.

## 14/12/2026, `joint_analysis.cpp` (aberta)

Linhas novas desde `6122a40`: 318 candidatos, 25 mutantes compilaveis, **5 mortos, 20 sobreviventes**.
Classificacao por leitura do codigo (nao confirmada por teste):

- Equivalentes (4): L114, L131, L690, L756.
- Sem efeito observavel por teste (1): L253, leitura fora do vetor.
- Reais, sem teste (15): L95, L104 (recorte do contorno da chapa), L411 (centro do furo guardado no parafuso),
  L435 (fator direcional da solda no produto), L461, L470 (area tributaria do cordao), L487, L490 (ancoragem
  RBE3 da solda), L602, L603, L605 (acoplamento rigido do no mestre), L670, L797, L807 (interpolacao no estado
  limite), L700 (alphaCr menor que 1).

Prioridade sugerida: L435, L602/L603/L605, L461/L470, L700. Este arquivo nao condiciona o selo
(a condicao vale para `reference.cpp` e `rigidity.cpp`).

## 14/12/2026, `joint_analysis.cpp`: L435 e os prioritarios

**Regra (dono):** `joint_analysis.cpp` condiciona o selo das soldas ate o mutante L435 (fator direcional da solda no modo produto) morrer.
**Cumprida em 14/12/2026:** L435 morre em `solda-direcoes`.

- L435: sobrevive a `solda-angulos` (o grupo do caso 1.3). Era **falta de cobertura**: nenhum caso carregava o cordao em cisalhamento. No teste novo, o longitudinal cai 29,3 % (1/raiz de 2) e o mutante morre.
- L602, L603, L605 (borda carregada condensada): o teste so imprimia a comparacao com a penalidade. Agora verifica; os tres morrem em `borda-condensada`.
- L461, L470: **ja morriam** em `solda-distribuida` (lento), que nao estava no conjunto de grupos da rodada anterior. A contagem de 20 sobreviventes incluia esses dois indevidamente.
- L700: morre em `flambagem-ligacao` (caso novo com alphaCr menor que 1).

Restam 8 reais sem teste: L95, L104, L411, L487, L490, L670, L797, L807. Eles podem, como L461 e L470, ja morrer em um grupo lento fora do conjunto usado; nao foi conferido.

## L2b (14/12/2026): linhas novas

20 mutantes em `analysis.cpp`, `joint_analysis.cpp` e `joint_model.cpp`, contra `varias-cargas`, `folga`, `esforcos-combinados`, `borda-condensada`, `flambagem-ligacao` e `validacao`. Morreram 15 (o do sinal do momento só depois de um caso com momento). Sobrevivem 5:

| Mutante | Leitura |
|---|---|
| `residualAlone > 0` para `>= 0` | equivalente (só difere com resíduo exatamente zero) |
| limiar do ruído sem o fator 1/1000 | **sem teste**: nenhum caso distingue aceitar no nível da tolerância |
| `momentScale +=` para `=` | muda só a escala do erro (menos de 2 vezes com duas barras) |
| `momentKnown = false` para `true` | caminho defensivo (apoio em nó sem posição), não alcançado |
| rotação da curva com momento nulo (`> 0` para `>= 0`) | **sem teste**: só a marca de rotação da curva |

## `joint_analysis.cpp`: os 8 reais sem teste (registro de 14/12/2026)

Linhas da versão `9d7b020`. Todos identificados por leitura e sobreviventes na rodada de 25; nenhum foi conferido contra os grupos lentos.

| Linha | O que o mutante toca |
|---|---|
| L95 | recorte do contorno da chapa |
| L104 | recorte do contorno da chapa |
| L411 | centro do furo guardado no parafuso |
| L487 | ancoragem RBE3 da solda |
| L490 | ancoragem RBE3 da solda |
| L670 | interpolação no estado limite |
| L797 | interpolação no estado limite |
| L807 | interpolação no estado limite |

## Correção do parafuso (15/12/2026): linhas novas e as 5 sobreviventes da L2b

25 mutantes (20 das linhas novas de `elements.cpp`, `joint_analysis.cpp` e `reference.cpp`; A2, A3, J8, J13 e J14 da L2b). Primeira rodada: 15 mortos, 10 sobreviventes. Com testes novos (giro rígido com eixo inclinado, cortante com momento aplicado, ausência da ressalva da solda no modo produto) morrem também E6, C5 e C8: **18 mortos, 7 sobreviventes**. A3 e J14, sobreviventes na L2b, agora morrem.

| Sobrevivente | Mutação | Situação |
|---|---|---|
| A2 | `residualAlone > 0` por `>= 0` | equivalente |
| R2 | `&&` por `\|\|` na ressalva da solda do selo | equivalente hoje: os casos do selo têm parafuso, e esse ramo vem antes |
| R4 | `==` por `!=` no modo da mesma ressalva | equivalente hoje, pelo mesmo motivo |
| C2 | posição do plano de corte comum (meia espessura da chapa da cabeça com sinal trocado) | **real, sem teste**: o equilíbrio fecha com qualquer plano comum; só muda a repartição do binário entre as chapas quando as rotações diferem. Falta um manual com essa repartição |
| C7 | reação em momento não copiada no caminho de vários casos | real, sem teste (só diagnóstico) |
| J8 | escala do erro de momento | real, sem teste |
| J13 | `momentKnown` | real, sem teste |


## Auditoria do núcleo e L3 em diante (17 a 18/12/2026)

Política 11-C, só linhas novas: 100 mutantes válidos na primeira rodada (52 mortos, 48 sobreviventes; 12 não compilaram), mais 20 no malhador reescrito (7 mortos, 12 sobreviventes, 1 não compilou). `elements.cpp` e `joint_model.cpp` **não foram mutados** (dívida). Com testes novos (`vl-no-geometria`, `vl-sigma`, `vl-furo`, `vl-malha-concava`, `vl-malha-arco`) morreram 13 sobreviventes: 8 da geometria do montador de nó, o esmagamento com e2 pequeno, a invariância por translação e dois do σeq da solda.

Classificação do que continua vivo:

| Grupo | Situação |
|---|---|
| Tolerâncias de fronteira (`<` por `<=` em 1e-6 e 1e-9), normalização posterior do eixo da solda, limiares de degeneração | equivalentes na prática |
| Convergência do retorno plástico da solda (só a velocidade) | equivalentes de resultado |
| `WeldElement::equivalentStress` e `stressRatio` | código morto, removido |
| Malhador reescrito: predicados de robustez (círculo circunscrito, desempates, guardas de laço) | dívida: só mudam a qualidade ou o caminho; a verificação final obrigatória (conformidade, convexidade, área) impede malha errada em silêncio |
| `share` diferente de 1, borda mais distante no esmagamento oblíquo, teto normal da solda sem caso que o ative, densidade de sementes, `weldLim` da penetração total com `weldStrength`, ramo de EPS | **lacunas reais, sem teste** |

## Segunda rodada: fidelidade, contrato e no inteiro (18/12/2026)

Politica 11-C, so linhas novas. `weld.cpp` (teto normal nos dois planos): 14 mutantes validos, 2 mortos; os 12 sobreviventes estao no retorno de tangente e nos limiares do recorte (so a velocidade de convergencia). `joint_analysis.cpp` (tensao da chapa, pico no concreto): 12 validos, 6 mortos; os 6 sobreviventes sao fronteiras `>` por `>=` em zero. `host/joint_json.cpp`: 8 validos, 5 mortos; sobram a segunda alternativa de `||` das checagens de elemento (391 e 477, o primeiro termo ja recusa) e a saida de `punchingRatio` (855, sem caso com puncao): **lacuna**. `templates/node_builder.cpp` (apoio por lado): 4 mortos pelo teste `vb-no-apoio` (indices de posicao e centro); 7 sobrevivem nas linhas 60 a 68, 104 e 548 (fronteiras de 1e-3 e termos do centro que nao mudam o resultado para viga horizontal): **dividas, nao analisadas como equivalentes**. `host/generate.cpp`: 3 mortos (eixo local, direcao, defaults) e 9 sobreviventes (valores por omissao do cardapio e heuristicas da escolha da barra de apoio, linhas 286 a 552): **lacuna real**, sem referencia normativa, e cada valor por omissao aparece em `model.assumptions` do resultado.

Nao mutado: `elements.cpp` e `shell_ep.cpp` (uma linha de cada). O trecho do deslizamento sob flexao fica fora do commit e, por isso, fora da mutacao.
