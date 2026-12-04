# Rigidez inicial das bases de pilar (tipos 4, 172, 173): validação e portão

Data: 04/12/2026. **Resultado: o portão NÃO abriu.** As bases continuam sem Sj,ini, curva, classificação e comparação com o requerido (⁇).

## Critério de liberação (definido antes das contas)

1. Exemplo publicado (JRC 2.3.7) reproduzido com erro ≤ 5 %; **e**
2. casos MEF com |erro| ≤ 20 % em Sj,ini; antes disso, o MEF precisa reproduzir o JRC 2.3.7 dentro de 20 %.

Para o domínio restrito "sem tração nos chumbadores", o critério é |erro| ≤ 20 % em (a), (c) e (d), com o JRC ≤ 5 %. O caso (d) foi definido antes de qualquer conta.

## Protocolo MEF (`mef_base.py`, CalculiX 2.21, sem interface)

`python mef_base.py <pasta de trabalho> [caso ...]` (nesta rodada: `build-dev/tmp/mef_bases/`). Resumo dos resultados em `resultados.json`.

- Meio modelo (simetria em y = 0); pilar I, placa e bloco em sólidos C3D8I elásticos (aço 210000 MPa, ν 0,3; concreto Ec, ν 0,2); base do bloco engastada; graute com o mesmo Ec.
- Contato unilateral sem atrito (μ = 0) placa–bloco, rigidez de penalidade 30000 N/mm³.
- Chumbadores: mola só de tração, k = E As / Lb, ligada à média dos nós sob a arruela (lado 2 db) e a um ponto fixo; sem protensão.
- Sem furos. Solda de filete como degrau retangular perna × perna (limite superior da rigidez do cordão): 6 mm nos casos (a) a (d), a mesma que o programa usa em m = a1 − 0,8 × perna; 8,5 mm no JRC. M e N proporcionais no topo de um trecho de pilar de altura 2h.
- θ = inclinação da seção do pilar a uma altura h acima da placa menos a rotação elástica do trecho (M h / EI); Sj = M / θ.
- Malha de 15 mm sob a placa, crescente fora dela.

**Premissa que não é independente:** a rigidez do chumbador usa o comprimento de alongamento Lb da EN (aderência não modelada). O MEF confere a placa, o concreto, a alavanca e a montagem; não confere Lb.

## Conta do programa (EN 1993-1-8)

k13, k15, k16 (Tabela 6.11), montagem da Tabela 6.12, leff pela Tabela 6.6 (fileira fora da mesa: m = a1 − 0,8 × perna da solda; e = ex = a1), c = 1,25 tp na zona comprimida, comprimento do T comprimido = menor entre bf + 2c e a largura da placa. Só cobre 4 chumbadores (2 por fileira): a Tabela 6.6 não trata 3 ou 4 parafusos por fileira.

## Resultados (Sj em kN·m/rad)

Os valores anteriores desta pasta foram calculados **sem** a solda no MEF, enquanto a conta da EN a considerava. O modelo foi corrigido e todos os casos foram refeitos.

| Caso | Descrição | Referência | Programa | Erro | Critério | Passa |
|---|---|---|---|---|---|---|
| JRC 2.3.7, comprimentos do exemplo | HE 200 B, placa 420×420×30, 4 M22 | publicado 37902 | 37444 | −1,2 % | ≤ 5 % | sim |
| JRC 2.3.7, comprimento comprimido bf + 2c | idem | publicado 37902 | 39239 | +3,5 % | ≤ 5 % | sim |
| MEF no JRC 2.3.7 | prova do modelo MEF | publicado 37902 | MEF 36621 | −3,4 % | ≤ 20 % | sim |
| (a) compressão e momento, sem tração | d 310 × bf 165, placa 25, 4 Ø25, N −500 kN, M 30 | MEF 163924 | 127490 | **−22,2 %** | ≤ 20 % | **não** |
| (b) tração com alavanca | d 258 × bf 146, placa 12,5, 4 Ø32, N −50 kN, M 40 | MEF 10529 | 16563 | **+57,3 %** | ≤ 20 % | **não** |
| (c) placa espessa | d 200 × bf 200, placa 37,5, 4 Ø32, N −300 kN, M 80 | MEF 42161 | 41775 | −0,9 % | ≤ 20 % | sim |
| (d) sem tração, terceira geometria | d 250 × bf 170, placa 31,5, 4 Ø25, N −900 kN, M 60 | MEF 103980 | 77808 | **−25,2 %** | ≤ 20 % | **não** |

O (c) não tem alavanca, mas **tem** tração nos chumbadores (158 kN). Os casos sem tração são (a) e (d).

Convergência de malha: (a) 163924 → 163221 (−0,4 %); (b) 10529 → 10476 (−0,5 %, fator 0,75); (c) 42161 → 42060 (−0,2 %); (d) 103980 → 103579 (−0,4 %). As reprovações não são de malha. Sem a solda, (d) daria 98516 (−21,0 %): reprovaria do mesmo jeito.

A conta do programa nos quatro casos está fixada em `TestMechanicalDirections::baseStiffnessAgainstTheMefCasesKeepsTheGateClosed`.

**Domínio sem tração: não liberado.** Nenhum campo de entrada, guarda ou golden foi criado.

## Decomposição por componente (`mef_componentes.py` e `mef_decomposicao.py`)

`python mef_componentes.py <pasta>` e depois `python mef_decomposicao.py <pasta>`.

### Componentes isolados (k em mm)

| Componente | Caso | MEF | EN (programa) | MEF em relação à EN |
|---|---|---|---|---|
| k15, placa em flexão (tração pura) | (b) 12,5 mm | 0,637 | 0,989 | −36 % |
| k16, chumbador em tração | (b) | 2,22 | 2,81 | −21 % |
| k13, concreto em compressão (uma mesa) | (b) | 13,4 | 9,47 | +41 % |
| k15 | (c) 37,5 mm | 3,19 | 13,36 | −76 % |
| k16 | (c) | 3,29 | 3,46 | −5 % |
| k13 | (c) | 19,6 | 16,96 | +15 % |

Comprimento de alongamento do chumbador usado: Lb = 344 mm em (b) e 349 mm em (c) (8 db + graute + placa + arruela + meia porca). O MEF usa o mesmo Lb: k16 mede só o fator de alavanca (a EN usa 1,6 As/Lb; a mola dos dois chumbadores é 2 As/Lb) e a força real nos chumbadores. A razão força nos chumbadores / força na mesa foi 1,6 em (b) e 1,05 em (c).

O k15 de (c) medido isoladamente (as duas mesas puxadas) não representa o caso carregado, onde a parcela da placa é de 0,02 mm: não deve ser lido como erro de 76 % da fórmula no uso real.

### Caso (b) no carregamento real

| Parcela (deslocamento, mm) | MEF | EN | Parcela da diferença de rotação |
|---|---|---|---|
| chumbador | 0,222 | 0,180 | 10 % |
| placa (mesa menos arruela) | 0,660 | 0,511 | 34 % |
| compressão | 0,059 | 0,078 | −4 % |
| braço de alavanca (mm) | 249 (entre mesas) | 318 (chumbador à mesa comprimida) | **61 %** |
| rotação (rad) | 3,78·10⁻³ | 2,42·10⁻³ | 100 % |

Força nos chumbadores: 163,5 kN no MEF contra 106 kN do binário da EN (53,5 kN de alavanca na borda). Com os deslocamentos da própria EN divididos pelo braço entre mesas, Sj cairia de 16563 para 12942 (+23 % sobre o MEF). Em (c) a mesma troca de braço pioraria o resultado (30013 contra 42161): a idealização da EN funciona com placa rígida e deixa de funcionar com placa fina.

### Sensibilidades no (b) (Sj do MEF)

| Variação | Sj | Efeito |
|---|---|---|
| sem solda | 9335 | −11 % |
| protensão de 50 kN por chumbador | 12550 | +19 % |
| Lb pela metade | 12556 | +19 % |
| Ec dobrado | 10844 | +3 % |

### Hipóteses descartadas como causa única do erro em (b)

- malha (0,5 %);
- rigidez do concreto (Ec dobrado: 3 %);
- solda (agora incluída; vale 13 %);
- protensão (mesmo com 50 kN, a EN fica 32 % acima);
- comprimento do chumbador (mesmo pela metade, a EN fica 32 % acima);
- erro de programação: k13, k15, k16 e a montagem do programa reproduzem as fórmulas da EN e o exemplo JRC.

### Causa provável

- **(b):** idealização do método. A EN coloca o deslocamento do T tracionado na linha dos chumbadores e usa o braço até ela; com placa fina a placa se curva entre a mesa e o chumbador, e a rotação acontece com o braço entre mesas. Somam-se a placa mais flexível (leff limitado a metade da largura, 130 mm) e o chumbador mais solicitado pela alavanca. É uma conclusão **deste MEF**, que não foi validado contra ensaio de placa fina.
- **(a) e (d):** a EN é mais flexível que o MEF em compressão (k13 do MEF 15 % a 41 % maior). Hipótese **não conferida no texto da norma**: o coeficiente 1,275 de k13 embute uma redução pela qualidade da superfície e do graute, que o contato perfeito do MEF não tem. Nesse sentido o erro da EN é para menos rigidez, e o MEF é um limite superior.

Não se achou erro de componente no programa; nenhuma correção de cálculo é proposta. Nada foi ajustado para aproximar os resultados.

## O que faria o portão abrir

Uma referência experimental: ensaio publicado de base sem tração (com graute real) e de base com placa fina, com geometria e propriedades medidas. Baixar o critério de 20 % ou comparar contra um MEF "ajustado" não é validação.

Os campos de entrada (graute, porca, arruela, Ec) **não** foram criados: sem rigidez liberada eles não teriam uso, e a mensagem "dados ausentes" daria a entender que preenchê-los libera o cálculo.
