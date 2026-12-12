# Memorial de cálculo da ligação (CBFEM)

## Resumo

| Item | Valor |
| --- | --- |
| Situação da análise | concluído |
| Selo | ATENÇÃO (caso tstub-tf10-m4, diferença -5,5 %) |
| Aproveitamento | 57,6 % |
| Fator de carga no limite | 1,735 |
| Componente governante | plate:mesa\|1 |
| Caso governante | ELU |
| Motor (versão do núcleo) | 0.2 |
| Resumo da entrada (hash) | abc123 |

Não verificável: weld: sintetico

## Entradas

| Material | fy (MPa) | fu (MPa) | E (MPa) |
| --- | --- | --- | --- |
| aco&lt;x&gt; | 250 | 400 | 200000 |

| Chapa | Material | Largura (mm) | Altura (mm) | Espessura (mm) | Furos |
| --- | --- | --- | --- | --- | --- |
| mesa\|1 | aco&lt;x&gt; | 200,0 | 100,0 | 10,00 | 1 |

| Caso | Chapa | Força x/y/z (kN) | Momento x/y/z (kN·m) |
| --- | --- | --- | --- |
| ELU | alma | 0,00 / 0,00 / 1,00 | 0,00 / 0,00 / 0,00 |

## Malha e medida

| Item | Valor |
| --- | --- |
| Tamanho de elemento (mm) | 10,00 |
| Divisões no furo | 16 |
| Elementos | 703 |
| Graus de liberdade | 4770 |
| Regra na espessura | lobatto5 |
| Medida de deformação | equivalentPlasticNonlocalMean |
| Limite de deformação plástica | 5,0 % |

## Chapas

| Chapa governante | Aproveitamento |
| --- | --- |
| mesa\|1 | 57,6 % |

## Parafusos

| Caso | Parafuso | Força (kN) | Aproveitamento |
| --- | --- | --- | --- |
| ELU | g1 #0 | 46,9 | 71,0 % |

## Soldas

| Solda | ε pl máx. | Aproveitamento |
| --- | --- | --- |
| s1 | 0,01000 | 20,0 % |

## Momento-rotação (INDICATIVO)

Caso ELU: Mj,Rd = 100,00 kN·m; Sj,ini = 100000,0 kN·m/rad; φCd = 2,000 mrad

| Momento (kN·m) | Rotação (mrad) |
| --- | --- |
| 0,00 | 0,000 |
| 100,00 | 2,000 |

## Lista de materiais (peças do modelo)

| Peça | Qtd. | Descrição | Massa (kg) |
| --- | --- | --- | --- |
| Chapa mesa\|1 | 1 | aco&lt;x&gt;, t = 10,00 mm | 1,498 |
| Parafuso g1 | 2 | d = 16,0 mm, fub = 800 MPa, aperto 30,0 mm | ⊘ |
| Solda s1 | 1 | garganta 5,0 mm, comprimento ⊘ | ⊘ |
| Total das chapas |  |  | 1,498 |

Massa calculada com 7850 kg/m³, já descontados furos e recortes. Com simetria, a lista traz só a parte modelada (ver premissas).

## Premissas e avisos

&lt;script&gt;alert(1)&lt;/script&gt;

aviso sintetico

