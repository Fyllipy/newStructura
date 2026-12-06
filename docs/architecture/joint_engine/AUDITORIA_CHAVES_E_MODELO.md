# Auditoria das chaves obrigatórias por tipologia e do que o modelo entrega

Gerada por `TestRequiredKeys::writeKeyAuditWhenAsked` (variável `STRUCTURA_KEYS_AUDIT=<pasta>`) a partir de `ConnectionRequiredKeysData.cpp` (lista aprovada em `P1_LISTA_CHAVES_OBRIGATORIAS.md`). Nada nesta tabela é estimativa: cada dado foi removido de uma ligação criada pelo programa e o programa foi perguntado se o modelo o devolve.

## Classes

- **(i) Derivável do modelo**: a seção, o aço da barra ou a barra de apoio entregam o valor. Entra sozinho na verificação (origem "do modelo" na ficha) e é gravado por "Usar as dimensões do modelo". O que o usuário já gravou nunca é sobrescrito.
- **(ii) Padrão sem decisão do usuário**: o valor presumido é o conservador ou o padrão do projeto; a ligação mostra aviso visível ("Valor presumido…").
- **(iii) Decisão do usuário**: geometria de projeto, escolha de método, material da chapa, dado de concreto/chumbador. Faltando, a ligação fica ⊘ NÃO VERIFICÁVEL com a mensagem "Falta informar: <campo> (aba, grupo). <por quê>" e a ação "Ir para o campo".

Total de pares tipologia×dado: 1929 — (i) 400, (ii) 63, (iii) 1466.

## Resumo por tipologia

| Tipo | Nome | Dados | (i) do modelo | (ii) padrão com aviso | (iii) decisão do usuário |
|---|---|---|---|---|---|
| 0 | Chapa de cisalhamento | 29 | 14: Altura da viga (0 = não verifica), Altura do perfil de apoio d, Comprimento destravado do apoio ℓ (0 = mesas contidas), Espessura da alma da viga, Espessura da alma tw, Espessura da mesa tf, Espessura da peça de apoio no ponto da ligação, Largura da mesa bf, Posição da ligação no perfil de apoio, Raio de concordância mesa–alma, fu da viga, fu do apoio, fy da viga, fy do apoio | 1: fw do metal da solda | 14 |
| 1 | Cantoneira dupla | 28 | 14: Altura da viga (0 = não verifica), Altura do perfil de apoio d, Comprimento destravado do apoio ℓ (0 = mesas contidas), Espessura da alma da viga, Espessura da alma tw, Espessura da mesa tf, Espessura da peça de apoio no ponto da ligação, Largura da mesa bf, Posição da ligação no perfil de apoio, Raio de concordância mesa–alma, fu da viga, fu do apoio, fy da viga, fy do apoio | 0 | 14 |
| 2 | Chapa de nó (gusset) | 36 | 10: Altura do perfil de apoio d, Comprimento destravado do apoio ℓ (0 = mesas contidas), Espessura da alma tw, Espessura da mesa tf, Espessura do apoio (banzo/pilar), Largura da mesa bf, Posição da ligação no perfil de apoio, Raio de concordância mesa–alma, fu do apoio, fy do apoio | 1: fw do metal da solda | 25 |
| 3 | Emenda de viga | 29 | 6: Altura da viga, Espessura da alma, Espessura da mesa, Largura da mesa, fu da viga, fy da viga | 0 | 23 |
| 4 | Base de pilar | 18 | 6: Altura do perfil d, Espessura da alma tw, Espessura da mesa tf, Largura da mesa bf, fu do pilar, fy do pilar | 1: fw do metal da solda | 11 |
| 6 | Perfil formado a frio (NBR 14762) | 36 | 1: Espessura da arruela | 1: Plano de corte do parafuso comum | 34 |
| 7 | Ligação rígida viga–pilar (chapa de extremidade) | 36 | 15: Altura da viga, Altura do perfil de apoio d, Comprimento destravado do apoio ℓ (0 = mesas contidas), Espessura da alma, Espessura da alma tw, Espessura da mesa, Espessura da mesa tf, Largura da mesa, Largura da mesa bf, Posição da ligação no perfil de apoio, Raio de concordância mesa–alma, fu da viga, fu do pilar, fy da viga, fy do pilar | 1: fw do metal da solda | 20 |
| 101 | Viga–viga soldada com tala simples de alma | 28 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 1: fw (eletrodo) | 15 |
| 102 | Viga–viga parafusada com tala simples de alma | 34 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 2: Plano de corte, fw (eletrodo) | 20 |
| 103 | Viga–pilar parafusada com tala simples (alma do pilar) | 33 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 2: Plano de corte, fw (eletrodo) | 19 |
| 104 | Viga–pilar parafusada com tala simples (mesa do pilar) | 33 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 2: Plano de corte, fw (eletrodo) | 19 |
| 105 | Viga–pilar soldada com tala simples (alma do pilar) | 27 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 1: fw (eletrodo) | 14 |
| 106 | Viga–pilar soldada com tala simples (mesa do pilar) | 27 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 1: fw (eletrodo) | 14 |
| 107 | Viga–pilar com chapa de extremidade flexível (mesa do pilar) | 31 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 2: Plano de corte, fw (eletrodo) | 17 |
| 108 | Viga–pilar com chapa de extremidade flexível (alma do pilar) | 31 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 2: Plano de corte, fw (eletrodo) | 17 |
| 111 | Viga–viga parafusada com dupla tala de alma | 34 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 2: Plano de corte, fw (eletrodo) | 20 |
| 112 | Viga–viga soldada com dupla tala de alma | 28 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 1: fw (eletrodo) | 15 |
| 113 | Viga–pilar parafusada com dupla tala (mesa do pilar) | 33 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 2: Plano de corte, fw (eletrodo) | 19 |
| 114 | Viga–pilar parafusada com dupla tala (alma do pilar) | 33 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 2: Plano de corte, fw (eletrodo) | 19 |
| 115 | Viga–pilar soldada com dupla tala (mesa do pilar) | 27 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 1: fw (eletrodo) | 14 |
| 116 | Viga–pilar soldada com dupla tala (alma do pilar) | 27 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 1: fw (eletrodo) | 14 |
| 121 | Nó de treliça soldado: peças soldadas direto no banzo | 50 | 6: Altura do perfil do banzo, Espessura da alma do banzo, Espessura da mesa do banzo, Largura da mesa do banzo, fu do banzo, fy do banzo | 1: fw (eletrodo) | 43 |
| 122 | Nó de treliça soldado: gousset com solda de topo no banzo | 58 | 6: Altura do perfil do banzo, Espessura da alma do banzo, Espessura da mesa do banzo, Largura da mesa do banzo, fu do banzo, fy do banzo | 1: fw (eletrodo) | 51 |
| 123 | Nó de treliça soldado: gousset com filetes no banzo | 60 | 6: Altura do perfil do banzo, Espessura da alma do banzo, Espessura da mesa do banzo, Largura da mesa do banzo, fu do banzo, fy do banzo | 2: Filetes, fw (eletrodo) | 52 |
| 124 | Nó de treliça parafusado: gousset com solda de topo no banzo | 69 | 6: Altura do perfil do banzo, Espessura da alma do banzo, Espessura da mesa do banzo, Largura da mesa do banzo, fu do banzo, fy do banzo | 2: Plano de corte, fw (eletrodo) | 61 |
| 125 | Nó de treliça parafusado: gousset parafusado ao banzo | 72 | 6: Altura do perfil do banzo, Espessura da alma do banzo, Espessura da mesa do banzo, Largura da mesa do banzo, fu do banzo, fy do banzo | 2: Plano de corte, fw (eletrodo) | 64 |
| 131 | Emenda entre perfis U | 29 | 6: Altura da viga, Espessura da alma, Espessura da mesa, Largura da mesa, fu da viga, fy da viga | 0 | 23 |
| 132 | Emenda de perfis à tração (chapas com cobrejuntas duplas) | 19 | 0 | 1: Plano de corte | 18 |
| 133 | Emenda entre cantoneiras | 20 | 0 | 1: Plano de corte | 19 |
| 134 | Emenda entre tubos (chapas de extremidade parafusadas) | 14 | 0 | 2: Plano de corte, fw (eletrodo) | 12 |
| 135 | Emenda de vigas I com chapa de topo | 22 | 6: Altura da viga, Espessura da alma, Espessura da mesa, Largura da mesa, fu da viga, fy da viga | 1: fw do metal da solda | 15 |
| 136 | Emenda de pilares | 29 | 6: Altura da viga, Espessura da alma, Espessura da mesa, Largura da mesa, fu da viga, fy da viga | 0 | 23 |
| 137 | Emenda entre chapas (cobrejunta simples) | 19 | 0 | 1: Plano de corte | 18 |
| 143 | Viga–pilar rígida com perfis T (e tala de alma) | 43 | 6: Altura da viga, Espessura da alma, Espessura da mesa, Largura da mesa, fu da viga, fy da viga | 3: Enrijecedores transversais alinhados às mesas da viga, Plano de corte, fw (eletrodo) | 34 |
| 144 | Viga–pilar soldada (mesas e alma) | 18 | 6: Altura da viga, Espessura da alma, Espessura da mesa, Largura da mesa, fu da viga, fy da viga | 2: Enrijecedores transversais alinhados às mesas da viga, fw (eletrodo) | 10 |
| 145 | Viga–pilar rígida com simples tala de alma | 30 | 6: Altura da viga, Espessura da alma, Espessura da mesa, Largura da mesa, fu da viga, fy da viga | 3: Enrijecedores transversais alinhados às mesas da viga, Plano de corte, fw (eletrodo) | 21 |
| 146 | Viga–pilar rígida com dupla tala de alma | 30 | 6: Altura da viga, Espessura da alma, Espessura da mesa, Largura da mesa, fu da viga, fy da viga | 3: Enrijecedores transversais alinhados às mesas da viga, Plano de corte, fw (eletrodo) | 21 |
| 147 | Viga–pilar flangeada fora do nó | 27 | 6: Altura da viga, Espessura da alma, Espessura da mesa, Largura da mesa, fu da viga, fy da viga | 2: fw do metal da solda | 19 |
| 148 | Viga–pilar com talas fora do nó | 34 | 6: Altura da viga, Espessura da alma, Espessura da mesa, Largura da mesa, fu da viga, fy da viga | 1: fw – resistência do metal da solda | 27 |
| 152 | Viga–viga flexível com cantoneiras | 28 | 14: Altura da viga (0 = não verifica), Altura do perfil de apoio d, Comprimento destravado do apoio ℓ (0 = mesas contidas), Espessura da alma da viga, Espessura da alma tw, Espessura da mesa tf, Espessura da peça de apoio no ponto da ligação, Largura da mesa bf, Posição da ligação no perfil de apoio, Raio de concordância mesa–alma, fu da viga, fu do apoio, fy da viga, fy do apoio | 0 | 14 |
| 161 | Ligação mista com pilar de apoio: chapa de extremidade de altura total | 79 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 2: Plano de corte, fw (eletrodo) | 65 |
| 162 | Ligação mista com pilar de apoio: cantoneiras na alma e na mesa inferior | 86 | 10: Altura da viga (0 = não verifica), Altura do perfil de apoio d, Espessura da alma da viga, Espessura da alma tw, Espessura da mesa tf, Largura da mesa bf, fu da viga, fu do apoio, fy da viga, fy do apoio | 0 | 76 |
| 163 | Ligação mista com viga de apoio: cantoneiras na alma e na mesa inferior | 84 | 10: Altura da viga (0 = não verifica), Altura do perfil de apoio d, Espessura da alma da viga, Espessura da alma tw, Espessura da mesa tf, Largura da mesa bf, fu da viga, fu do apoio, fy da viga, fy do apoio | 0 | 74 |
| 164 | Ligação mista com pilar de apoio: chapa simples na alma e cantoneira na mesa inferior | 93 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 2: Plano de corte, fw (eletrodo) | 79 |
| 165 | Ligação mista com viga de apoio: chapa simples na alma e cantoneira na mesa inferior | 92 | 12: Altura da viga, Altura do perfil de apoio, Espessura da alma, Espessura da alma do apoio, Espessura da mesa, Espessura da mesa do apoio, Largura da mesa, Largura da mesa do apoio, fu da viga, fu do apoio, fy da viga, fy do apoio | 2: Plano de corte, fw (eletrodo) | 78 |
| 166 | Ligação mista com pilar de apoio: cantoneira apenas na mesa inferior | 58 | 0 | 0 | 58 |
| 167 | Ligação mista com viga de apoio: cantoneira apenas na mesa inferior | 56 | 0 | 0 | 56 |
| 172 | Base de pilar rígida com chapa de enrijecimento | 23 | 6: Altura do perfil d, Espessura da alma tw, Espessura da mesa tf, Largura da mesa bf, fu do pilar, fy do pilar | 1: fw do metal da solda | 16 |
| 173 | Base de pilar engastada | 23 | 6: Altura do perfil d, Espessura da alma tw, Espessura da mesa tf, Largura da mesa bf, fu do pilar, fy do pilar | 1: fw do metal da solda | 16 |
| 191 | Chapa ligada por pino – corte duplo (entre duas chapas) | 13 | 0 | 0 | 13 |
| 192 | Chapa ligada por pino – corte simples | 13 | 0 | 0 | 13 |

## Dados da classe (iii) por tipologia (campo, aba e grupo)

### Tipo 0 — Chapa de cisalhamento

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do parafuso | Parafusos | sim |
| Espaçamento vertical | Parafusos | sim |
| Furo extremo – extremidade (vertical) | Parafusos | sim |
| Linha de furos – borda livre da chapa | Chapa e solda | sim |
| Linha de furos – face do apoio (excentricidade) | Chapa e solda | sim |
| Folga da extremidade da viga | Chapa e solda | sim |
| Espessura da chapa | Chapa e solda | sim |
| Perna do filete de solda | Chapa e solda | sim |
| Parafusos na coluna | Parafusos | sim |
| Chapa soldada na | Perfil de apoio (verificação local da mesa/alma) | sim |
| Chapas de enchimento (Ce) | Parafusos | sim |
| fy da chapa | Chapa e solda | sim |
| fu da chapa | Chapa e solda | sim |
| Inclinação da barra em relação à normal da face do apoio | Perfil de apoio (verificação local da mesa/alma) | sim |

### Tipo 1 — Cantoneira dupla

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do parafuso | Parafusos | sim |
| Espaçamento vertical | Parafusos | sim |
| Furo extremo – extremidade (vertical) | Parafusos | sim |
| Linha de furos – aresta, aba da alma | Cantoneiras | sim |
| Linha de furos – aresta, aba do apoio | Cantoneiras | sim |
| Linha de furos da alma – extremidade da viga | Cantoneiras | sim |
| Linha de furos do apoio – borda da aba | Cantoneiras | sim |
| Espessura da cantoneira | Cantoneiras | sim |
| Parafusos na coluna | Parafusos | sim |
| Chapa soldada na | Perfil de apoio (verificação local da mesa/alma) | sim |
| Chapas de enchimento (Ce) | Parafusos | sim |
| fy da cantoneira | Cantoneiras | sim |
| fu da cantoneira | Cantoneiras | sim |
| Inclinação da barra em relação à normal da face do apoio | Perfil de apoio (verificação local da mesa/alma) | sim |

### Tipo 2 — Chapa de nó (gusset)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do parafuso | Parafusos | sim |
| Espaçamento ao longo da força | Parafusos | sim |
| Espaçamento entre linhas | Parafusos | sim |
| Furo extremo – extremidade da diagonal | Parafusos | sim |
| Linha de furos – borda da aba da diagonal | Parafusos | sim |
| Furo extremo – ponta da chapa | Parafusos | sim |
| Linha extrema – borda lateral da chapa | Parafusos | sim |
| Espessura da aba ligada | Diagonal | sim |
| Excentricidade da ligação ec (centroide – face) | Diagonal | sim |
| Espessura da chapa | Chapa de nó | sim |
| Largura da chapa na solda ao apoio | Chapa de nó | sim |
| Distância do apoio aos parafusos mais próximos | Chapa de nó | sim |
| Perna do filete | Solda ao apoio | sim |
| Parafusos ao longo da força | Parafusos | sim |
| Linhas de parafusos | Parafusos | sim |
| Peças da diagonal (1 simples, 2 com a chapa entre elas) | Diagonal | sim |
| Ângulo entre a força e a solda (90° = perpendicular) | Solda ao apoio | sim |
| Chapa soldada na | Perfil de apoio (verificação local da mesa/alma) | sim |
| Chapas de enchimento (Ce) | Parafusos | sim |
| fy da diagonal | Diagonal | sim |
| fu da diagonal | Diagonal | sim |
| fy da chapa | Chapa de nó | sim |
| fu da chapa | Chapa de nó | sim |
| Área bruta de uma peça | Diagonal | sim |
| Inclinação da barra em relação à normal da face do apoio | Perfil de apoio (verificação local da mesa/alma) | sim |

### Tipo 3 — Emenda de viga

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do parafuso | Parafusos | sim |
| Folga entre as extremidades | Viga | sim |
| Espaçamento ao longo da viga | Talas de mesa | sim |
| Espaçamento na largura | Talas de mesa | sim |
| Furo extremo – extremidade da tala | Talas de mesa | sim |
| Furo – borda lateral | Talas de mesa | sim |
| Largura da tala externa | Talas de mesa | sim |
| Espessura da tala externa | Talas de mesa | sim |
| Espessura das talas internas (0 = sem) | Talas de mesa | sim |
| Largura de cada tala interna | Talas de mesa | sim |
| Espaçamento vertical | Talas de alma (duas) | sim |
| Espaçamento entre colunas | Talas de alma (duas) | sim |
| Coluna extrema – borda da tala | Talas de alma (duas) | sim |
| Furo extremo – borda superior/inferior | Talas de alma (duas) | sim |
| Espessura de cada tala de alma | Talas de alma (duas) | sim |
| Parafusos ao longo da viga (cada lado) | Talas de mesa | sim |
| Parafusos na largura | Talas de mesa | sim |
| Parafusos na vertical | Talas de alma (duas) | sim |
| Colunas de parafusos (cada lado) | Talas de alma (duas) | sim |
| Chapas de enchimento (Ce) | Parafusos | sim |
| fy das talas | Talas de mesa | sim |
| fu das talas | Talas de mesa | sim |
| Área bruta da viga | Viga | sim |

### Tipo 4 — Base de pilar

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do chumbador | Chumbadores (ASTM A36, Tabela 18) | sim |
| Espessura da placa | Placa de base | sim |
| Comprimento do bloco Nb (0 = mínimo da Tabela 18) | Concreto e argamassa (NBR 6118) | sim |
| Largura do bloco Bb (0 = mínimo) | Concreto e argamassa (NBR 6118) | sim |
| Perna do filete | Solda pilar–placa | sim |
| Número de chumbadores (4 a 8) | Chumbadores (ASTM A36, Tabela 18) | sim |
| fck do concreto | Concreto e argamassa (NBR 6118) | sim |
| Coeficiente de atrito placa–argamassa | Concreto e argamassa (NBR 6118) | sim |
| fub do chumbador | Chumbadores (ASTM A36, Tabela 18) | sim |
| fy da placa | Placa de base | sim |
| fu da placa | Placa de base | sim |

### Tipo 6 — Perfil formado a frio (NBR 14762)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura do perfil t1 | Perfil formado a frio | sim |
| Espessura da chapa t2 | Chapa de ligação | sim |
| Diâmetro nominal d | Parafusos (comuns ou autoatarraxantes) | sim |
| Espaçamento ao longo da força | Parafusos (comuns ou autoatarraxantes) | sim |
| Espaçamento entre linhas | Parafusos (comuns ou autoatarraxantes) | sim |
| Furo extremo – extremidade do perfil | Parafusos (comuns ou autoatarraxantes) | sim |
| Furo extremo – extremidade da chapa | Parafusos (comuns ou autoatarraxantes) | sim |
| Furo – borda transversal | Parafusos (comuns ou autoatarraxantes) | sim |
| Diâmetro da cabeça dh (autoatarraxante) | Parafusos (comuns ou autoatarraxantes) | sim |
| Diâmetro da arruela dw (0 = sem) | Parafusos (comuns ou autoatarraxantes) | sim |
| Perna do filete | Solda de filete | sim |
| Comprimento de filetes paralelos à força | Solda de filete | sim |
| Comprimento de filetes normais à força | Solda de filete | sim |
| Raio externo de dobramento re | Filete em superfície curva (10.2.4, usa L// ou L⟂ acima) | sim |
| Perna w1 (face saliente) | Filete em superfície curva (10.2.4, usa L// ou L⟂ acima) | sim |
| Perna w2 (face saliente) | Filete em superfície curva (10.2.4, usa L// ou L⟂ acima) | sim |
| Altura h do enrijecedor (0 = menor que L) | Filete em superfície curva (10.2.4, usa L// ou L⟂ acima) | sim |
| Resistência de cálculo da barra (0 = sem mínimo de 50 %) | Meio de ligação | sim |
| Parafusos ao longo da força | Parafusos (comuns ou autoatarraxantes) | sim |
| Linhas de parafusos | Parafusos (comuns ou autoatarraxantes) | sim |
| Planos de corte do parafuso comum | Parafusos (comuns ou autoatarraxantes) | sim |
| F_ss,Rk do autoatarraxante (fabricante, 0 = não informado) | Parafusos (comuns ou autoatarraxantes) | sim |
| F_ts,Rk do autoatarraxante (fabricante, 0 = não informado) | Parafusos (comuns ou autoatarraxantes) | sim |
| Tração total nos parafusos | Parafusos (comuns ou autoatarraxantes) | sim |
| fw do metal da solda | Solda de filete | sim |
| Meio de ligação | Meio de ligação | sim |
| Solicitação em relação ao eixo da solda | Filete em superfície curva (10.2.4, usa L// ou L⟂ acima) | sim |
| Superfícies curvas ligadas | Filete em superfície curva (10.2.4, usa L// ou L⟂ acima) | sim |
| Face externa do filete | Filete em superfície curva (10.2.4, usa L// ou L⟂ acima) | sim |
| fy do perfil | Perfil formado a frio | sim |
| fu do perfil | Perfil formado a frio | sim |
| fy da chapa | Chapa de ligação | sim |
| fu da chapa | Chapa de ligação | sim |
| fub do parafuso comum (Tabela 16) | Parafusos (comuns ou autoatarraxantes) | sim |

### Tipo 7 — Ligação rígida viga–pilar (chapa de extremidade)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do parafuso | Parafusos | sim |
| Espaçamento entre fileiras | Parafusos | sim |
| Gabarito entre as colunas de parafusos | Parafusos | sim |
| Face externa da mesa – 1ª fileira (b + solda) | Parafusos | sim |
| Última fileira – borda da chapa | Parafusos | sim |
| Largura da chapa | Chapa de extremidade | sim |
| Espessura da chapa | Chapa de extremidade | sim |
| Perna do filete das mesas | Soldas viga–chapa | sim |
| Perna do filete da alma | Soldas viga–chapa | sim |
| Espessura do enrijecedor | Pilar: enrijecedores e reforço (5.7.7 e 5.7.9) | sim |
| Largura de cada enrijecedor | Pilar: enrijecedores e reforço (5.7.7 e 5.7.9) | sim |
| Chapa de reforço da alma do pilar (0 = nenhuma) | Pilar: enrijecedores e reforço (5.7.7 e 5.7.9) | sim |
| Fileiras tracionadas (2 parafusos cada) | Parafusos | sim |
| Fileiras de cortante, zona comprimida (2 parafusos cada) | Parafusos | sim |
| Enrijecedores horizontais alinhados com as mesas da viga | Pilar: enrijecedores e reforço (5.7.7 e 5.7.9) | sim |
| Chapa soldada na | Perfil de apoio (verificação local da mesa/alma) | sim |
| Viga também do outro lado do pilar (momentos de mesmo sentido) | Pilar: enrijecedores e reforço (5.7.7 e 5.7.9) | sim |
| fy da chapa | Chapa de extremidade | sim |
| fu da chapa | Chapa de extremidade | sim |
| Inclinação da barra em relação à normal da face do apoio | Perfil de apoio (verificação local da mesa/alma) | sim |

### Tipo 101 — Viga–viga soldada com tala simples de alma

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da tala | Tala | sim |
| Altura da tala (0 = automática) | Tala | sim |
| Comprimento soldado à alma | Tala | sim |
| Perna do filete tala–alma da viga | Soldas | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da alma onde a tala se solda | Viga de apoio (viga principal) | sim |
| Folga do recorte das mesas | Viga de apoio (viga principal) | sim |
| Filete vertical na extremidade | Tala | sim |
| Ligação na extremidade do apoio | Viga de apoio (viga principal) | sim |
| Comprimento destravado do apoio (0 = contido) | Viga de apoio (viga principal) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| Raio de concordância do apoio | Viga de apoio (viga principal) | sim |

### Tipo 102 — Viga–viga parafusada com tala simples de alma

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da tala | Tala | sim |
| Diâmetro do parafuso | Parafusos na alma da viga | sim |
| Espaçamento vertical | Parafusos na alma da viga | sim |
| Espaçamento entre linhas (g) | Parafusos na alma da viga | sim |
| Distância do furo extremo à borda (vertical) | Parafusos na alma da viga | sim |
| Distância da última linha à borda livre | Parafusos na alma da viga | sim |
| Primeira linha de furos – face do apoio | Parafusos na alma da viga | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da alma onde a tala se solda | Viga de apoio (viga principal) | sim |
| Folga do recorte das mesas | Viga de apoio (viga principal) | sim |
| Parafusos por linha | Parafusos na alma da viga | sim |
| Linhas de parafusos | Parafusos na alma da viga | sim |
| Ligação na extremidade do apoio | Viga de apoio (viga principal) | sim |
| Comprimento destravado do apoio (0 = contido) | Viga de apoio (viga principal) | sim |
| Chapas de enchimento | Ligação por atrito (opcional) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| Raio de concordância do apoio | Viga de apoio (viga principal) | sim |

### Tipo 103 — Viga–pilar parafusada com tala simples (alma do pilar)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da tala | Tala | sim |
| Diâmetro do parafuso | Parafusos na alma da viga | sim |
| Espaçamento vertical | Parafusos na alma da viga | sim |
| Espaçamento entre linhas (g) | Parafusos na alma da viga | sim |
| Distância do furo extremo à borda (vertical) | Parafusos na alma da viga | sim |
| Distância da última linha à borda livre | Parafusos na alma da viga | sim |
| Primeira linha de furos – face do apoio | Parafusos na alma da viga | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da alma onde a tala se solda | Pilar de apoio (ligação na alma) | sim |
| Parafusos por linha | Parafusos na alma da viga | sim |
| Linhas de parafusos | Parafusos na alma da viga | sim |
| Ligação na extremidade do apoio | Pilar de apoio (ligação na alma) | sim |
| Comprimento destravado do apoio (0 = contido) | Pilar de apoio (ligação na alma) | sim |
| Chapas de enchimento | Ligação por atrito (opcional) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| Raio de concordância do apoio | Pilar de apoio (ligação na alma) | sim |

### Tipo 104 — Viga–pilar parafusada com tala simples (mesa do pilar)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da tala | Tala | sim |
| Diâmetro do parafuso | Parafusos na alma da viga | sim |
| Espaçamento vertical | Parafusos na alma da viga | sim |
| Espaçamento entre linhas (g) | Parafusos na alma da viga | sim |
| Distância do furo extremo à borda (vertical) | Parafusos na alma da viga | sim |
| Distância da última linha à borda livre | Parafusos na alma da viga | sim |
| Primeira linha de furos – face do apoio | Parafusos na alma da viga | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da mesa onde a tala se solda | Pilar de apoio (ligação na mesa) | sim |
| Parafusos por linha | Parafusos na alma da viga | sim |
| Linhas de parafusos | Parafusos na alma da viga | sim |
| Ligação na extremidade do apoio | Pilar de apoio (ligação na mesa) | sim |
| Comprimento destravado do apoio (0 = contido) | Pilar de apoio (ligação na mesa) | sim |
| Chapas de enchimento | Ligação por atrito (opcional) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| Raio de concordância do apoio | Pilar de apoio (ligação na mesa) | sim |

### Tipo 105 — Viga–pilar soldada com tala simples (alma do pilar)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da tala | Tala | sim |
| Altura da tala (0 = automática) | Tala | sim |
| Comprimento soldado à alma | Tala | sim |
| Perna do filete tala–alma da viga | Soldas | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da alma onde a tala se solda | Pilar de apoio (ligação na alma) | sim |
| Filete vertical na extremidade | Tala | sim |
| Ligação na extremidade do apoio | Pilar de apoio (ligação na alma) | sim |
| Comprimento destravado do apoio (0 = contido) | Pilar de apoio (ligação na alma) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| Raio de concordância do apoio | Pilar de apoio (ligação na alma) | sim |

### Tipo 106 — Viga–pilar soldada com tala simples (mesa do pilar)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da tala | Tala | sim |
| Altura da tala (0 = automática) | Tala | sim |
| Comprimento soldado à alma | Tala | sim |
| Perna do filete tala–alma da viga | Soldas | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da mesa onde a tala se solda | Pilar de apoio (ligação na mesa) | sim |
| Filete vertical na extremidade | Tala | sim |
| Ligação na extremidade do apoio | Pilar de apoio (ligação na mesa) | sim |
| Comprimento destravado do apoio (0 = contido) | Pilar de apoio (ligação na mesa) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| Raio de concordância do apoio | Pilar de apoio (ligação na mesa) | sim |

### Tipo 107 — Viga–pilar com chapa de extremidade flexível (mesa do pilar)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da chapa | Chapa de extremidade | sim |
| Altura da chapa (0 = automática) | Chapa de extremidade | sim |
| Diâmetro do parafuso | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Espaçamento vertical | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Entre as duas colunas (g) | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Furo extremo – borda superior/inferior | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Coluna de parafusos – borda lateral | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Perna dos filetes chapa–alma (dois lados) | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio | Viga ligada | sim |
| Espessura da mesa do pilar | Pilar de apoio (ligação na mesa) | sim |
| Parafusos por coluna | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Ligação na extremidade do apoio | Pilar de apoio (ligação na mesa) | sim |
| Comprimento destravado do apoio (0 = contido) | Pilar de apoio (ligação na mesa) | sim |
| fy da chapa | Chapa de extremidade | sim |
| fu da chapa | Chapa de extremidade | sim |
| Raio de concordância do apoio | Pilar de apoio (ligação na mesa) | sim |

### Tipo 108 — Viga–pilar com chapa de extremidade flexível (alma do pilar)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da chapa | Chapa de extremidade | sim |
| Altura da chapa (0 = automática) | Chapa de extremidade | sim |
| Diâmetro do parafuso | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Espaçamento vertical | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Entre as duas colunas (g) | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Furo extremo – borda superior/inferior | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Coluna de parafusos – borda lateral | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Perna dos filetes chapa–alma (dois lados) | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio | Viga ligada | sim |
| Espessura da alma do pilar | Pilar de apoio (ligação na alma) | sim |
| Parafusos por coluna | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Ligação na extremidade do apoio | Pilar de apoio (ligação na alma) | sim |
| Comprimento destravado do apoio (0 = contido) | Pilar de apoio (ligação na alma) | sim |
| fy da chapa | Chapa de extremidade | sim |
| fu da chapa | Chapa de extremidade | sim |
| Raio de concordância do apoio | Pilar de apoio (ligação na alma) | sim |

### Tipo 111 — Viga–viga parafusada com dupla tala de alma

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura de cada tala | Tala | sim |
| Diâmetro do parafuso | Parafusos na alma da viga | sim |
| Espaçamento vertical | Parafusos na alma da viga | sim |
| Espaçamento entre linhas (g) | Parafusos na alma da viga | sim |
| Distância do furo extremo à borda (vertical) | Parafusos na alma da viga | sim |
| Distância da última linha à borda livre | Parafusos na alma da viga | sim |
| Primeira linha de furos – face do apoio | Parafusos na alma da viga | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da alma onde a tala se solda | Viga de apoio (viga principal) | sim |
| Folga do recorte das mesas | Viga de apoio (viga principal) | sim |
| Parafusos por linha | Parafusos na alma da viga | sim |
| Linhas de parafusos | Parafusos na alma da viga | sim |
| Ligação na extremidade do apoio | Viga de apoio (viga principal) | sim |
| Comprimento destravado do apoio (0 = contido) | Viga de apoio (viga principal) | sim |
| Chapas de enchimento | Ligação por atrito (opcional) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| Raio de concordância do apoio | Viga de apoio (viga principal) | sim |

### Tipo 112 — Viga–viga soldada com dupla tala de alma

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura de cada tala | Tala | sim |
| Altura da tala (0 = automática) | Tala | sim |
| Comprimento soldado à alma | Tala | sim |
| Perna do filete tala–alma da viga | Soldas | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da alma onde a tala se solda | Viga de apoio (viga principal) | sim |
| Folga do recorte das mesas | Viga de apoio (viga principal) | sim |
| Filete vertical na extremidade | Tala | sim |
| Ligação na extremidade do apoio | Viga de apoio (viga principal) | sim |
| Comprimento destravado do apoio (0 = contido) | Viga de apoio (viga principal) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| Raio de concordância do apoio | Viga de apoio (viga principal) | sim |

### Tipo 113 — Viga–pilar parafusada com dupla tala (mesa do pilar)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura de cada tala | Tala | sim |
| Diâmetro do parafuso | Parafusos na alma da viga | sim |
| Espaçamento vertical | Parafusos na alma da viga | sim |
| Espaçamento entre linhas (g) | Parafusos na alma da viga | sim |
| Distância do furo extremo à borda (vertical) | Parafusos na alma da viga | sim |
| Distância da última linha à borda livre | Parafusos na alma da viga | sim |
| Primeira linha de furos – face do apoio | Parafusos na alma da viga | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da mesa onde a tala se solda | Pilar de apoio (ligação na mesa) | sim |
| Parafusos por linha | Parafusos na alma da viga | sim |
| Linhas de parafusos | Parafusos na alma da viga | sim |
| Ligação na extremidade do apoio | Pilar de apoio (ligação na mesa) | sim |
| Comprimento destravado do apoio (0 = contido) | Pilar de apoio (ligação na mesa) | sim |
| Chapas de enchimento | Ligação por atrito (opcional) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| Raio de concordância do apoio | Pilar de apoio (ligação na mesa) | sim |

### Tipo 114 — Viga–pilar parafusada com dupla tala (alma do pilar)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura de cada tala | Tala | sim |
| Diâmetro do parafuso | Parafusos na alma da viga | sim |
| Espaçamento vertical | Parafusos na alma da viga | sim |
| Espaçamento entre linhas (g) | Parafusos na alma da viga | sim |
| Distância do furo extremo à borda (vertical) | Parafusos na alma da viga | sim |
| Distância da última linha à borda livre | Parafusos na alma da viga | sim |
| Primeira linha de furos – face do apoio | Parafusos na alma da viga | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da alma onde a tala se solda | Pilar de apoio (ligação na alma) | sim |
| Parafusos por linha | Parafusos na alma da viga | sim |
| Linhas de parafusos | Parafusos na alma da viga | sim |
| Ligação na extremidade do apoio | Pilar de apoio (ligação na alma) | sim |
| Comprimento destravado do apoio (0 = contido) | Pilar de apoio (ligação na alma) | sim |
| Chapas de enchimento | Ligação por atrito (opcional) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| Raio de concordância do apoio | Pilar de apoio (ligação na alma) | sim |

### Tipo 115 — Viga–pilar soldada com dupla tala (mesa do pilar)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura de cada tala | Tala | sim |
| Altura da tala (0 = automática) | Tala | sim |
| Comprimento soldado à alma | Tala | sim |
| Perna do filete tala–alma da viga | Soldas | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da mesa onde a tala se solda | Pilar de apoio (ligação na mesa) | sim |
| Filete vertical na extremidade | Tala | sim |
| Ligação na extremidade do apoio | Pilar de apoio (ligação na mesa) | sim |
| Comprimento destravado do apoio (0 = contido) | Pilar de apoio (ligação na mesa) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| Raio de concordância do apoio | Pilar de apoio (ligação na mesa) | sim |

### Tipo 116 — Viga–pilar soldada com dupla tala (alma do pilar)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura de cada tala | Tala | sim |
| Altura da tala (0 = automática) | Tala | sim |
| Comprimento soldado à alma | Tala | sim |
| Perna do filete tala–alma da viga | Soldas | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da alma onde a tala se solda | Pilar de apoio (ligação na alma) | sim |
| Filete vertical na extremidade | Tala | sim |
| Ligação na extremidade do apoio | Pilar de apoio (ligação na alma) | sim |
| Comprimento destravado do apoio (0 = contido) | Pilar de apoio (ligação na alma) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| Raio de concordância do apoio | Pilar de apoio (ligação na alma) | sim |

### Tipo 121 — Nó de treliça soldado: peças soldadas direto no banzo

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Área bruta de uma peça | Diagonal 1 (barra 1) | sim |
| Largura da aba ligada (b) | Diagonal 1 (barra 1) | sim |
| Espessura da aba ligada | Diagonal 1 (barra 1) | sim |
| Excentricidade do centroide (ec) | Diagonal 1 (barra 1) | sim |
| Perna do filete | Diagonal 1 (barra 1) | sim |
| Comprimento do filete do calcanhar | Diagonal 1 (barra 1) | sim |
| Comprimento do filete da ponta | Diagonal 1 (barra 1) | sim |
| Área bruta de uma peça | Diagonal 2 (barra 2) | sim |
| Largura da aba ligada (b) | Diagonal 2 (barra 2) | sim |
| Espessura da aba ligada | Diagonal 2 (barra 2) | sim |
| Excentricidade do centroide (ec) | Diagonal 2 (barra 2) | sim |
| Perna do filete | Diagonal 2 (barra 2) | sim |
| Comprimento do filete do calcanhar | Diagonal 2 (barra 2) | sim |
| Comprimento do filete da ponta | Diagonal 2 (barra 2) | sim |
| Área bruta de uma peça | Montante (barra 3) | sim |
| Largura da aba ligada (b) | Montante (barra 3) | sim |
| Espessura da aba ligada | Montante (barra 3) | sim |
| Excentricidade do centroide (ec) | Montante (barra 3) | sim |
| Perna do filete | Montante (barra 3) | sim |
| Comprimento do filete do calcanhar | Montante (barra 3) | sim |
| Comprimento do filete da ponta | Montante (barra 3) | sim |
| Espessura da mesa onde se solda | Banzo | sim |
| Ângulo com o banzo | Diagonal 1 (barra 1) | sim |
| Peças por barra | Diagonal 1 (barra 1) | sim |
| Ângulo com o banzo | Diagonal 2 (barra 2) | sim |
| Peças por barra | Diagonal 2 (barra 2) | sim |
| Ângulo com o banzo | Montante (barra 3) | sim |
| Peças por barra | Montante (barra 3) | sim |
| Barra presente | Diagonal 1 (barra 1) | sim |
| Lado em relação ao nó | Diagonal 1 (barra 1) | sim |
| Barra presente | Diagonal 2 (barra 2) | sim |
| Lado em relação ao nó | Diagonal 2 (barra 2) | sim |
| Barra presente | Montante (barra 3) | sim |
| Lado em relação ao nó | Montante (barra 3) | sim |
| Nó na extremidade do banzo | Banzo | sim |
| Comprimento destravado (0 = contido) | Banzo | sim |
| fy da barra | Diagonal 1 (barra 1) | sim |
| fu da barra | Diagonal 1 (barra 1) | sim |
| fy da barra | Diagonal 2 (barra 2) | sim |
| fu da barra | Diagonal 2 (barra 2) | sim |
| fy da barra | Montante (barra 3) | sim |
| fu da barra | Montante (barra 3) | sim |
| Raio de concordância | Banzo | sim |

### Tipo 122 — Nó de treliça soldado: gousset com solda de topo no banzo

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Área bruta de uma peça | Diagonal 1 (barra 1) | sim |
| Largura da aba ligada (b) | Diagonal 1 (barra 1) | sim |
| Espessura da aba ligada | Diagonal 1 (barra 1) | sim |
| Excentricidade do centroide (ec) | Diagonal 1 (barra 1) | sim |
| Perna do filete | Diagonal 1 (barra 1) | sim |
| Comprimento do filete do calcanhar | Diagonal 1 (barra 1) | sim |
| Comprimento do filete da ponta | Diagonal 1 (barra 1) | sim |
| Área bruta de uma peça | Diagonal 2 (barra 2) | sim |
| Largura da aba ligada (b) | Diagonal 2 (barra 2) | sim |
| Espessura da aba ligada | Diagonal 2 (barra 2) | sim |
| Excentricidade do centroide (ec) | Diagonal 2 (barra 2) | sim |
| Perna do filete | Diagonal 2 (barra 2) | sim |
| Comprimento do filete do calcanhar | Diagonal 2 (barra 2) | sim |
| Comprimento do filete da ponta | Diagonal 2 (barra 2) | sim |
| Área bruta de uma peça | Montante (barra 3) | sim |
| Largura da aba ligada (b) | Montante (barra 3) | sim |
| Espessura da aba ligada | Montante (barra 3) | sim |
| Excentricidade do centroide (ec) | Montante (barra 3) | sim |
| Perna do filete | Montante (barra 3) | sim |
| Comprimento do filete do calcanhar | Montante (barra 3) | sim |
| Comprimento do filete da ponta | Montante (barra 3) | sim |
| Espessura | Chapa de nó (gousset) | sim |
| Largura (ao longo do banzo) | Chapa de nó (gousset) | sim |
| Altura | Chapa de nó (gousset) | sim |
| Distância do banzo ao primeiro parafuso/filete | Chapa de nó (gousset) | sim |
| Excentricidade ao longo do banzo (ex) | Ligação do gousset ao banzo | sim |
| Excentricidade normal ao banzo (ey) | Ligação do gousset ao banzo | sim |
| Espessura da mesa onde se solda | Banzo | sim |
| Ângulo com o banzo | Diagonal 1 (barra 1) | sim |
| Peças por barra | Diagonal 1 (barra 1) | sim |
| Ângulo com o banzo | Diagonal 2 (barra 2) | sim |
| Peças por barra | Diagonal 2 (barra 2) | sim |
| Ângulo com o banzo | Montante (barra 3) | sim |
| Peças por barra | Montante (barra 3) | sim |
| Barra presente | Diagonal 1 (barra 1) | sim |
| Lado em relação ao nó | Diagonal 1 (barra 1) | sim |
| Barra presente | Diagonal 2 (barra 2) | sim |
| Lado em relação ao nó | Diagonal 2 (barra 2) | sim |
| Barra presente | Montante (barra 3) | sim |
| Lado em relação ao nó | Montante (barra 3) | sim |
| Nó na extremidade do banzo | Banzo | sim |
| Comprimento destravado (0 = contido) | Banzo | sim |
| fy da barra | Diagonal 1 (barra 1) | sim |
| fu da barra | Diagonal 1 (barra 1) | sim |
| fy da barra | Diagonal 2 (barra 2) | sim |
| fu da barra | Diagonal 2 (barra 2) | sim |
| fy da barra | Montante (barra 3) | sim |
| fu da barra | Montante (barra 3) | sim |
| fy da chapa | Chapa de nó (gousset) | sim |
| fu da chapa | Chapa de nó (gousset) | sim |
| Raio de concordância | Banzo | sim |

### Tipo 123 — Nó de treliça soldado: gousset com filetes no banzo

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Área bruta de uma peça | Diagonal 1 (barra 1) | sim |
| Largura da aba ligada (b) | Diagonal 1 (barra 1) | sim |
| Espessura da aba ligada | Diagonal 1 (barra 1) | sim |
| Excentricidade do centroide (ec) | Diagonal 1 (barra 1) | sim |
| Perna do filete | Diagonal 1 (barra 1) | sim |
| Comprimento do filete do calcanhar | Diagonal 1 (barra 1) | sim |
| Comprimento do filete da ponta | Diagonal 1 (barra 1) | sim |
| Área bruta de uma peça | Diagonal 2 (barra 2) | sim |
| Largura da aba ligada (b) | Diagonal 2 (barra 2) | sim |
| Espessura da aba ligada | Diagonal 2 (barra 2) | sim |
| Excentricidade do centroide (ec) | Diagonal 2 (barra 2) | sim |
| Perna do filete | Diagonal 2 (barra 2) | sim |
| Comprimento do filete do calcanhar | Diagonal 2 (barra 2) | sim |
| Comprimento do filete da ponta | Diagonal 2 (barra 2) | sim |
| Área bruta de uma peça | Montante (barra 3) | sim |
| Largura da aba ligada (b) | Montante (barra 3) | sim |
| Espessura da aba ligada | Montante (barra 3) | sim |
| Excentricidade do centroide (ec) | Montante (barra 3) | sim |
| Perna do filete | Montante (barra 3) | sim |
| Comprimento do filete do calcanhar | Montante (barra 3) | sim |
| Comprimento do filete da ponta | Montante (barra 3) | sim |
| Espessura | Chapa de nó (gousset) | sim |
| Largura (ao longo do banzo) | Chapa de nó (gousset) | sim |
| Altura | Chapa de nó (gousset) | sim |
| Distância do banzo ao primeiro parafuso/filete | Chapa de nó (gousset) | sim |
| Perna do filete | Ligação do gousset ao banzo | sim |
| Excentricidade ao longo do banzo (ex) | Ligação do gousset ao banzo | sim |
| Excentricidade normal ao banzo (ey) | Ligação do gousset ao banzo | sim |
| Espessura da mesa onde se solda | Banzo | sim |
| Ângulo com o banzo | Diagonal 1 (barra 1) | sim |
| Peças por barra | Diagonal 1 (barra 1) | sim |
| Ângulo com o banzo | Diagonal 2 (barra 2) | sim |
| Peças por barra | Diagonal 2 (barra 2) | sim |
| Ângulo com o banzo | Montante (barra 3) | sim |
| Peças por barra | Montante (barra 3) | sim |
| Barra presente | Diagonal 1 (barra 1) | sim |
| Lado em relação ao nó | Diagonal 1 (barra 1) | sim |
| Barra presente | Diagonal 2 (barra 2) | sim |
| Lado em relação ao nó | Diagonal 2 (barra 2) | sim |
| Barra presente | Montante (barra 3) | sim |
| Lado em relação ao nó | Montante (barra 3) | sim |
| Nó na extremidade do banzo | Banzo | sim |
| Comprimento destravado (0 = contido) | Banzo | sim |
| fy da barra | Diagonal 1 (barra 1) | sim |
| fu da barra | Diagonal 1 (barra 1) | sim |
| fy da barra | Diagonal 2 (barra 2) | sim |
| fu da barra | Diagonal 2 (barra 2) | sim |
| fy da barra | Montante (barra 3) | sim |
| fu da barra | Montante (barra 3) | sim |
| fy da chapa | Chapa de nó (gousset) | sim |
| fu da chapa | Chapa de nó (gousset) | sim |
| Raio de concordância | Banzo | sim |

### Tipo 124 — Nó de treliça parafusado: gousset com solda de topo no banzo

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Área bruta de uma peça | Diagonal 1 (barra 1) | sim |
| Largura da aba ligada (b) | Diagonal 1 (barra 1) | sim |
| Espessura da aba ligada | Diagonal 1 (barra 1) | sim |
| Excentricidade do centroide (ec) | Diagonal 1 (barra 1) | sim |
| Espaçamento | Diagonal 1 (barra 1) | sim |
| Entre linhas | Diagonal 1 (barra 1) | sim |
| Distância do furo extremo à extremidade | Diagonal 1 (barra 1) | sim |
| Distância à borda da aba | Diagonal 1 (barra 1) | sim |
| Área bruta de uma peça | Diagonal 2 (barra 2) | sim |
| Largura da aba ligada (b) | Diagonal 2 (barra 2) | sim |
| Espessura da aba ligada | Diagonal 2 (barra 2) | sim |
| Excentricidade do centroide (ec) | Diagonal 2 (barra 2) | sim |
| Espaçamento | Diagonal 2 (barra 2) | sim |
| Entre linhas | Diagonal 2 (barra 2) | sim |
| Distância do furo extremo à extremidade | Diagonal 2 (barra 2) | sim |
| Distância à borda da aba | Diagonal 2 (barra 2) | sim |
| Área bruta de uma peça | Montante (barra 3) | sim |
| Largura da aba ligada (b) | Montante (barra 3) | sim |
| Espessura da aba ligada | Montante (barra 3) | sim |
| Excentricidade do centroide (ec) | Montante (barra 3) | sim |
| Espaçamento | Montante (barra 3) | sim |
| Entre linhas | Montante (barra 3) | sim |
| Distância do furo extremo à extremidade | Montante (barra 3) | sim |
| Distância à borda da aba | Montante (barra 3) | sim |
| Diâmetro do parafuso | Parafusos das barras | sim |
| Espessura | Chapa de nó (gousset) | sim |
| Largura (ao longo do banzo) | Chapa de nó (gousset) | sim |
| Altura | Chapa de nó (gousset) | sim |
| Distância do banzo ao primeiro parafuso/filete | Chapa de nó (gousset) | sim |
| Excentricidade ao longo do banzo (ex) | Ligação do gousset ao banzo | sim |
| Excentricidade normal ao banzo (ey) | Ligação do gousset ao banzo | sim |
| Espessura da mesa onde se solda | Banzo | sim |
| Ângulo com o banzo | Diagonal 1 (barra 1) | sim |
| Peças por barra | Diagonal 1 (barra 1) | sim |
| Parafusos ao longo da barra | Diagonal 1 (barra 1) | sim |
| Linhas de parafusos | Diagonal 1 (barra 1) | sim |
| Ângulo com o banzo | Diagonal 2 (barra 2) | sim |
| Peças por barra | Diagonal 2 (barra 2) | sim |
| Parafusos ao longo da barra | Diagonal 2 (barra 2) | sim |
| Linhas de parafusos | Diagonal 2 (barra 2) | sim |
| Ângulo com o banzo | Montante (barra 3) | sim |
| Peças por barra | Montante (barra 3) | sim |
| Parafusos ao longo da barra | Montante (barra 3) | sim |
| Linhas de parafusos | Montante (barra 3) | sim |
| Barra presente | Diagonal 1 (barra 1) | sim |
| Lado em relação ao nó | Diagonal 1 (barra 1) | sim |
| Barra presente | Diagonal 2 (barra 2) | sim |
| Lado em relação ao nó | Diagonal 2 (barra 2) | sim |
| Barra presente | Montante (barra 3) | sim |
| Lado em relação ao nó | Montante (barra 3) | sim |
| Nó na extremidade do banzo | Banzo | sim |
| Comprimento destravado (0 = contido) | Banzo | sim |
| fy da barra | Diagonal 1 (barra 1) | sim |
| fu da barra | Diagonal 1 (barra 1) | sim |
| fy da barra | Diagonal 2 (barra 2) | sim |
| fu da barra | Diagonal 2 (barra 2) | sim |
| fy da barra | Montante (barra 3) | sim |
| fu da barra | Montante (barra 3) | sim |
| fy da chapa | Chapa de nó (gousset) | sim |
| fu da chapa | Chapa de nó (gousset) | sim |
| Raio de concordância | Banzo | sim |

### Tipo 125 — Nó de treliça parafusado: gousset parafusado ao banzo

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Área bruta de uma peça | Diagonal 1 (barra 1) | sim |
| Largura da aba ligada (b) | Diagonal 1 (barra 1) | sim |
| Espessura da aba ligada | Diagonal 1 (barra 1) | sim |
| Excentricidade do centroide (ec) | Diagonal 1 (barra 1) | sim |
| Espaçamento | Diagonal 1 (barra 1) | sim |
| Entre linhas | Diagonal 1 (barra 1) | sim |
| Distância do furo extremo à extremidade | Diagonal 1 (barra 1) | sim |
| Distância à borda da aba | Diagonal 1 (barra 1) | sim |
| Área bruta de uma peça | Diagonal 2 (barra 2) | sim |
| Largura da aba ligada (b) | Diagonal 2 (barra 2) | sim |
| Espessura da aba ligada | Diagonal 2 (barra 2) | sim |
| Excentricidade do centroide (ec) | Diagonal 2 (barra 2) | sim |
| Espaçamento | Diagonal 2 (barra 2) | sim |
| Entre linhas | Diagonal 2 (barra 2) | sim |
| Distância do furo extremo à extremidade | Diagonal 2 (barra 2) | sim |
| Distância à borda da aba | Diagonal 2 (barra 2) | sim |
| Área bruta de uma peça | Montante (barra 3) | sim |
| Largura da aba ligada (b) | Montante (barra 3) | sim |
| Espessura da aba ligada | Montante (barra 3) | sim |
| Excentricidade do centroide (ec) | Montante (barra 3) | sim |
| Espaçamento | Montante (barra 3) | sim |
| Entre linhas | Montante (barra 3) | sim |
| Distância do furo extremo à extremidade | Montante (barra 3) | sim |
| Distância à borda da aba | Montante (barra 3) | sim |
| Diâmetro do parafuso | Ligação do gousset ao banzo | sim |
| Espessura | Chapa de nó (gousset) | sim |
| Largura (ao longo do banzo) | Chapa de nó (gousset) | sim |
| Altura | Chapa de nó (gousset) | sim |
| Distância do banzo ao primeiro parafuso/filete | Chapa de nó (gousset) | sim |
| Diâmetro do parafuso | Ligação do gousset ao banzo | sim |
| Espaçamento | Ligação do gousset ao banzo | sim |
| Excentricidade ao longo do banzo (ex) | Ligação do gousset ao banzo | sim |
| Excentricidade normal ao banzo (ey) | Ligação do gousset ao banzo | sim |
| Espessura da mesa onde se solda | Banzo | sim |
| Ângulo com o banzo | Diagonal 1 (barra 1) | sim |
| Peças por barra | Diagonal 1 (barra 1) | sim |
| Parafusos ao longo da barra | Diagonal 1 (barra 1) | sim |
| Linhas de parafusos | Diagonal 1 (barra 1) | sim |
| Ângulo com o banzo | Diagonal 2 (barra 2) | sim |
| Peças por barra | Diagonal 2 (barra 2) | sim |
| Parafusos ao longo da barra | Diagonal 2 (barra 2) | sim |
| Linhas de parafusos | Diagonal 2 (barra 2) | sim |
| Ângulo com o banzo | Montante (barra 3) | sim |
| Peças por barra | Montante (barra 3) | sim |
| Parafusos ao longo da barra | Montante (barra 3) | sim |
| Linhas de parafusos | Montante (barra 3) | sim |
| Número de parafusos (duas colunas) | Ligação do gousset ao banzo | sim |
| Barra presente | Diagonal 1 (barra 1) | sim |
| Lado em relação ao nó | Diagonal 1 (barra 1) | sim |
| Barra presente | Diagonal 2 (barra 2) | sim |
| Lado em relação ao nó | Diagonal 2 (barra 2) | sim |
| Barra presente | Montante (barra 3) | sim |
| Lado em relação ao nó | Montante (barra 3) | sim |
| Nó na extremidade do banzo | Banzo | sim |
| Comprimento destravado (0 = contido) | Banzo | sim |
| fy da barra | Diagonal 1 (barra 1) | sim |
| fu da barra | Diagonal 1 (barra 1) | sim |
| fy da barra | Diagonal 2 (barra 2) | sim |
| fu da barra | Diagonal 2 (barra 2) | sim |
| fy da barra | Montante (barra 3) | sim |
| fu da barra | Montante (barra 3) | sim |
| fy da chapa | Chapa de nó (gousset) | sim |
| fu da chapa | Chapa de nó (gousset) | sim |
| Raio de concordância | Banzo | sim |

### Tipo 131 — Emenda entre perfis U

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do parafuso | Parafusos | sim |
| Folga entre as extremidades | Viga | sim |
| Espaçamento ao longo da viga | Talas de mesa | sim |
| Espaçamento na largura | Talas de mesa | sim |
| Furo extremo – extremidade da tala | Talas de mesa | sim |
| Furo – borda lateral | Talas de mesa | sim |
| Largura da tala externa | Talas de mesa | sim |
| Espessura da tala externa | Talas de mesa | sim |
| Espessura das talas internas (0 = sem) | Talas de mesa | sim |
| Largura de cada tala interna | Talas de mesa | sim |
| Espaçamento vertical | Talas de alma (duas) | sim |
| Espaçamento entre colunas | Talas de alma (duas) | sim |
| Coluna extrema – borda da tala | Talas de alma (duas) | sim |
| Furo extremo – borda superior/inferior | Talas de alma (duas) | sim |
| Espessura de cada tala de alma | Talas de alma (duas) | sim |
| Parafusos ao longo da viga (cada lado) | Talas de mesa | sim |
| Parafusos na largura | Talas de mesa | sim |
| Parafusos na vertical | Talas de alma (duas) | sim |
| Colunas de parafusos (cada lado) | Talas de alma (duas) | sim |
| Chapas de enchimento (Ce) | Parafusos | sim |
| fy das talas | Talas de mesa | sim |
| fu das talas | Talas de mesa | sim |
| Área bruta da viga | Viga | sim |

### Tipo 132 — Emenda de perfis à tração (chapas com cobrejuntas duplas)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Área bruta | Barra (chapa) | sim |
| Largura | Barra (chapa) | sim |
| Espessura | Barra (chapa) | sim |
| Espessura de cada uma | Cobrejuntas | sim |
| Largura | Cobrejuntas | sim |
| Diâmetro do parafuso | Parafusos (de cada lado da junta) | sim |
| Espaçamento | Parafusos (de cada lado da junta) | sim |
| Entre linhas | Parafusos (de cada lado da junta) | sim |
| Furo extremo – extremidade da barra | Parafusos (de cada lado da junta) | sim |
| Linha de furos – borda | Parafusos (de cada lado da junta) | sim |
| Folga entre as barras | Parafusos (de cada lado da junta) | sim |
| Número de cobrejuntas | Cobrejuntas | sim |
| Parafusos ao longo da barra | Parafusos (de cada lado da junta) | sim |
| Linhas de parafusos | Parafusos (de cada lado da junta) | sim |
| fy da barra | Barra (chapa) | sim |
| fu da barra | Barra (chapa) | sim |
| fy | Cobrejuntas | sim |
| fu | Cobrejuntas | sim |

### Tipo 133 — Emenda entre cantoneiras

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Área bruta | Cantoneira | sim |
| Largura da aba ligada | Cantoneira | sim |
| Espessura | Cantoneira | sim |
| Excentricidade do centroide (ec) | Cantoneira | sim |
| Espessura de cada uma | Cobrejuntas | sim |
| Largura | Cobrejuntas | sim |
| Diâmetro do parafuso | Parafusos (de cada lado da junta) | sim |
| Espaçamento | Parafusos (de cada lado da junta) | sim |
| Entre linhas | Parafusos (de cada lado da junta) | sim |
| Furo extremo – extremidade da barra | Parafusos (de cada lado da junta) | sim |
| Linha de furos – borda | Parafusos (de cada lado da junta) | sim |
| Folga entre as barras | Parafusos (de cada lado da junta) | sim |
| Número de cobrejuntas | Cobrejuntas | sim |
| Parafusos ao longo da barra | Parafusos (de cada lado da junta) | sim |
| Linhas de parafusos | Parafusos (de cada lado da junta) | sim |
| fy da barra | Cantoneira | sim |
| fu da barra | Cantoneira | sim |
| fy | Cobrejuntas | sim |
| fu | Cobrejuntas | sim |

### Tipo 134 — Emenda entre tubos (chapas de extremidade parafusadas)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro externo | Tubo circular | sim |
| Espessura | Tubo circular | sim |
| Diâmetro da chapa | Chapas de extremidade | sim |
| Espessura | Chapas de extremidade | sim |
| Diâmetro do parafuso | Parafusos e solda | sim |
| Diâmetro do círculo de parafusos | Parafusos e solda | sim |
| Perna do filete tubo–chapa | Parafusos e solda | sim |
| Número de parafusos | Parafusos e solda | sim |
| fy do tubo | Tubo circular | sim |
| fu do tubo | Tubo circular | sim |
| fy da chapa | Chapas de extremidade | sim |
| fu da chapa | Chapas de extremidade | sim |

### Tipo 135 — Emenda de vigas I com chapa de topo

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do parafuso | Parafusos | sim |
| Espaçamento entre fileiras | Parafusos | sim |
| Gabarito entre as colunas de parafusos | Parafusos | sim |
| Face externa da mesa – 1ª fileira (b + solda) | Parafusos | sim |
| Última fileira – borda da chapa | Parafusos | sim |
| Largura da chapa | Chapa de extremidade | sim |
| Espessura da chapa | Chapa de extremidade | sim |
| Perna do filete das mesas | Soldas viga–chapa | sim |
| Perna do filete da alma | Soldas viga–chapa | sim |
| Fileiras tracionadas (2 parafusos cada) | Parafusos | sim |
| Fileiras de cortante, zona comprimida (2 parafusos cada) | Parafusos | sim |
| Viga também do outro lado do pilar (momentos de mesmo sentido) | Pilar: enrijecedores e reforço (5.7.7 e 5.7.9) | sim |
| fy da chapa | Chapa de extremidade | sim |
| fu da chapa | Chapa de extremidade | sim |
| Inclinação da barra em relação à normal da face do apoio | Perfil de apoio (verificação local da mesa/alma) | sim |

### Tipo 136 — Emenda de pilares

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do parafuso | Parafusos | sim |
| Folga entre as extremidades | Viga | sim |
| Espaçamento ao longo da viga | Talas de mesa | sim |
| Espaçamento na largura | Talas de mesa | sim |
| Furo extremo – extremidade da tala | Talas de mesa | sim |
| Furo – borda lateral | Talas de mesa | sim |
| Largura da tala externa | Talas de mesa | sim |
| Espessura da tala externa | Talas de mesa | sim |
| Espessura das talas internas (0 = sem) | Talas de mesa | sim |
| Largura de cada tala interna | Talas de mesa | sim |
| Espaçamento vertical | Talas de alma (duas) | sim |
| Espaçamento entre colunas | Talas de alma (duas) | sim |
| Coluna extrema – borda da tala | Talas de alma (duas) | sim |
| Furo extremo – borda superior/inferior | Talas de alma (duas) | sim |
| Espessura de cada tala de alma | Talas de alma (duas) | sim |
| Parafusos ao longo da viga (cada lado) | Talas de mesa | sim |
| Parafusos na largura | Talas de mesa | sim |
| Parafusos na vertical | Talas de alma (duas) | sim |
| Colunas de parafusos (cada lado) | Talas de alma (duas) | sim |
| Chapas de enchimento (Ce) | Parafusos | sim |
| fy das talas | Talas de mesa | sim |
| fu das talas | Talas de mesa | sim |
| Área bruta da viga | Viga | sim |

### Tipo 137 — Emenda entre chapas (cobrejunta simples)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Área bruta | Barra (chapa) | sim |
| Largura | Barra (chapa) | sim |
| Espessura | Barra (chapa) | sim |
| Espessura de cada uma | Cobrejuntas | sim |
| Largura | Cobrejuntas | sim |
| Diâmetro do parafuso | Parafusos (de cada lado da junta) | sim |
| Espaçamento | Parafusos (de cada lado da junta) | sim |
| Entre linhas | Parafusos (de cada lado da junta) | sim |
| Furo extremo – extremidade da barra | Parafusos (de cada lado da junta) | sim |
| Linha de furos – borda | Parafusos (de cada lado da junta) | sim |
| Folga entre as barras | Parafusos (de cada lado da junta) | sim |
| Número de cobrejuntas | Cobrejuntas | sim |
| Parafusos ao longo da barra | Parafusos (de cada lado da junta) | sim |
| Linhas de parafusos | Parafusos (de cada lado da junta) | sim |
| fy da barra | Barra (chapa) | sim |
| fu da barra | Barra (chapa) | sim |
| fy | Cobrejuntas | sim |
| fu | Cobrejuntas | sim |

### Tipo 143 — Viga–pilar rígida com perfis T (e tala de alma)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da aba do T (lado do pilar) | Perfis T (um em cada mesa) | sim |
| Espessura da alma do T | Perfis T (um em cada mesa) | sim |
| Largura do T | Perfis T (um em cada mesa) | sim |
| Espaçamento das fileiras | Perfis T (um em cada mesa) | sim |
| Gabarito dos parafusos da aba | Perfis T (um em cada mesa) | sim |
| Parafuso – face da alma do T (b) | Perfis T (um em cada mesa) | sim |
| Parafuso – borda da aba (a) | Perfis T (um em cada mesa) | sim |
| Espaçamento (mesa da viga) | Perfis T (um em cada mesa) | sim |
| Distância à extremidade do T | Perfis T (um em cada mesa) | sim |
| Entre colunas de parafusos (mesa da viga) | Perfis T (um em cada mesa) | sim |
| Espessura da tala de alma | Alma da viga | sim |
| Espaçamento vertical | Alma da viga | sim |
| Entre linhas | Alma da viga | sim |
| Furo extremo – borda (vertical) | Alma da viga | sim |
| Última linha – borda livre | Alma da viga | sim |
| Primeira linha – face do pilar | Alma da viga | sim |
| Perna do filete tala–pilar | Alma da viga | sim |
| Diâmetro do parafuso | Alma da viga | sim |
| Raio de concordância | Viga ligada | sim |
| Folga viga–pilar | Viga ligada | sim |
| Chapa de reforço da alma (soma dos dois lados) | Pilar (reforço do painel) | sim |
| Parafusos por fileira (aba) | Perfis T (um em cada mesa) | sim |
| Fileiras de cada lado da alma do T | Perfis T (um em cada mesa) | sim |
| Parafusos do T na mesa da viga | Perfis T (um em cada mesa) | sim |
| Parafusos por linha | Alma da viga | sim |
| Linhas de parafusos | Alma da viga | sim |
| Força axial no pilar (se o nó não for calculado) | Pilar (reforço do painel) | sim |
| Cortante do pilar (se o nó não for calculado) | Pilar (reforço do painel) | sim |
| Viga também do outro lado do pilar (momentos de mesmo sentido) | Pilar (reforço do painel) | sim |
| Comprimento destravado do pilar (0 = contido) | Pilar (reforço do painel) | sim |
| fy da tala | Alma da viga | sim |
| fu da tala | Alma da viga | sim |
| fy da tala | Alma da viga | sim |
| fu da tala | Alma da viga | sim |

### Tipo 144 — Viga–pilar soldada (mesas e alma)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Perna do filete das mesas | Mesas da viga | sim |
| Perna do filete da alma | Alma da viga | sim |
| Raio de concordância | Viga ligada | sim |
| Folga viga–pilar | Viga ligada | sim |
| Chapa de reforço da alma (soma dos dois lados) | Pilar (reforço do painel) | sim |
| Força axial no pilar (se o nó não for calculado) | Pilar (reforço do painel) | sim |
| Cortante do pilar (se o nó não for calculado) | Pilar (reforço do painel) | sim |
| Solda das mesas | Mesas da viga | sim |
| Viga também do outro lado do pilar (momentos de mesmo sentido) | Pilar (reforço do painel) | sim |
| Comprimento destravado do pilar (0 = contido) | Pilar (reforço do painel) | sim |

### Tipo 145 — Viga–pilar rígida com simples tala de alma

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Perna do filete das mesas | Mesas da viga | sim |
| Espessura da tala de alma | Alma da viga | sim |
| Espaçamento vertical | Alma da viga | sim |
| Entre linhas | Alma da viga | sim |
| Furo extremo – borda (vertical) | Alma da viga | sim |
| Última linha – borda livre | Alma da viga | sim |
| Primeira linha – face do pilar | Alma da viga | sim |
| Perna do filete tala–pilar | Alma da viga | sim |
| Diâmetro do parafuso | Alma da viga | sim |
| Raio de concordância | Viga ligada | sim |
| Folga viga–pilar | Viga ligada | sim |
| Chapa de reforço da alma (soma dos dois lados) | Pilar (reforço do painel) | sim |
| Parafusos por linha | Alma da viga | sim |
| Linhas de parafusos | Alma da viga | sim |
| Força axial no pilar (se o nó não for calculado) | Pilar (reforço do painel) | sim |
| Cortante do pilar (se o nó não for calculado) | Pilar (reforço do painel) | sim |
| Solda das mesas | Mesas da viga | sim |
| Viga também do outro lado do pilar (momentos de mesmo sentido) | Pilar (reforço do painel) | sim |
| Comprimento destravado do pilar (0 = contido) | Pilar (reforço do painel) | sim |
| fy da tala | Alma da viga | sim |
| fu da tala | Alma da viga | sim |

### Tipo 146 — Viga–pilar rígida com dupla tala de alma

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Perna do filete das mesas | Mesas da viga | sim |
| Espessura da tala de alma | Alma da viga | sim |
| Espaçamento vertical | Alma da viga | sim |
| Entre linhas | Alma da viga | sim |
| Furo extremo – borda (vertical) | Alma da viga | sim |
| Última linha – borda livre | Alma da viga | sim |
| Primeira linha – face do pilar | Alma da viga | sim |
| Perna do filete tala–pilar | Alma da viga | sim |
| Diâmetro do parafuso | Alma da viga | sim |
| Raio de concordância | Viga ligada | sim |
| Folga viga–pilar | Viga ligada | sim |
| Chapa de reforço da alma (soma dos dois lados) | Pilar (reforço do painel) | sim |
| Parafusos por linha | Alma da viga | sim |
| Linhas de parafusos | Alma da viga | sim |
| Força axial no pilar (se o nó não for calculado) | Pilar (reforço do painel) | sim |
| Cortante do pilar (se o nó não for calculado) | Pilar (reforço do painel) | sim |
| Solda das mesas | Mesas da viga | sim |
| Viga também do outro lado do pilar (momentos de mesmo sentido) | Pilar (reforço do painel) | sim |
| Comprimento destravado do pilar (0 = contido) | Pilar (reforço do painel) | sim |
| fy da tala | Alma da viga | sim |
| fu da tala | Alma da viga | sim |

### Tipo 147 — Viga–pilar flangeada fora do nó

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Distância da face do apoio à junta | Posição da junta | sim |
| Perna do filete das mesas | Solda da viga ao apoio | sim |
| Perna dos filetes da alma | Solda da viga ao apoio | sim |
| Diâmetro do parafuso | Parafusos | sim |
| Espaçamento entre fileiras | Parafusos | sim |
| Gabarito entre as colunas de parafusos | Parafusos | sim |
| Face externa da mesa – 1ª fileira (b + solda) | Parafusos | sim |
| Última fileira – borda da chapa | Parafusos | sim |
| Largura da chapa | Chapa de extremidade | sim |
| Espessura da chapa | Chapa de extremidade | sim |
| Perna do filete das mesas | Soldas viga–chapa | sim |
| Perna do filete da alma | Soldas viga–chapa | sim |
| Fileiras tracionadas (2 parafusos cada) | Parafusos | sim |
| Fileiras de cortante, zona comprimida (2 parafusos cada) | Parafusos | sim |
| Solda das mesas | Solda da viga ao apoio | sim |
| Viga também do outro lado do pilar (momentos de mesmo sentido) | Pilar: enrijecedores e reforço (5.7.7 e 5.7.9) | sim |
| fy da chapa | Chapa de extremidade | sim |
| fu da chapa | Chapa de extremidade | sim |
| Inclinação da barra em relação à normal da face do apoio | Perfil de apoio (verificação local da mesa/alma) | sim |

### Tipo 148 — Viga–pilar com talas fora do nó

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do parafuso | Parafusos | sim |
| Folga entre as extremidades | Viga | sim |
| Espaçamento ao longo da viga | Talas de mesa | sim |
| Espaçamento na largura | Talas de mesa | sim |
| Furo extremo – extremidade da tala | Talas de mesa | sim |
| Furo – borda lateral | Talas de mesa | sim |
| Largura da tala externa | Talas de mesa | sim |
| Espessura da tala externa | Talas de mesa | sim |
| Espessura das talas internas (0 = sem) | Talas de mesa | sim |
| Largura de cada tala interna | Talas de mesa | sim |
| Espaçamento vertical | Talas de alma (duas) | sim |
| Espaçamento entre colunas | Talas de alma (duas) | sim |
| Coluna extrema – borda da tala | Talas de alma (duas) | sim |
| Furo extremo – borda superior/inferior | Talas de alma (duas) | sim |
| Espessura de cada tala de alma | Talas de alma (duas) | sim |
| Distância da face do apoio à junta | Posição da junta | sim |
| Perna do filete das mesas | Solda da viga ao apoio | sim |
| Perna dos filetes da alma | Solda da viga ao apoio | sim |
| Parafusos ao longo da viga (cada lado) | Talas de mesa | sim |
| Parafusos na largura | Talas de mesa | sim |
| Parafusos na vertical | Talas de alma (duas) | sim |
| Colunas de parafusos (cada lado) | Talas de alma (duas) | sim |
| Solda das mesas | Solda da viga ao apoio | sim |
| Chapas de enchimento (Ce) | Parafusos | sim |
| fy das talas | Talas de mesa | sim |
| fu das talas | Talas de mesa | sim |
| Área bruta da viga | Viga | sim |

### Tipo 152 — Viga–viga flexível com cantoneiras

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do parafuso | Parafusos | sim |
| Espaçamento vertical | Parafusos | sim |
| Furo extremo – extremidade (vertical) | Parafusos | sim |
| Linha de furos – aresta, aba da alma | Cantoneiras | sim |
| Linha de furos – aresta, aba do apoio | Cantoneiras | sim |
| Linha de furos da alma – extremidade da viga | Cantoneiras | sim |
| Linha de furos do apoio – borda da aba | Cantoneiras | sim |
| Espessura da cantoneira | Cantoneiras | sim |
| Parafusos na coluna | Parafusos | sim |
| Chapa soldada na | Perfil de apoio (verificação local da mesa/alma) | sim |
| Chapas de enchimento (Ce) | Parafusos | sim |
| fy da cantoneira | Cantoneiras | sim |
| fu da cantoneira | Cantoneiras | sim |
| Inclinação da barra em relação à normal da face do apoio | Perfil de apoio (verificação local da mesa/alma) | sim |

### Tipo 161 — Ligação mista com pilar de apoio: chapa de extremidade de altura total

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da chapa | Chapa de extremidade | sim |
| Altura da chapa (0 = automática) | Chapa de extremidade | sim |
| Diâmetro do parafuso | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Espaçamento vertical | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Entre as duas colunas (g) | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Furo extremo – borda superior/inferior | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Coluna de parafusos – borda lateral | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Perna dos filetes chapa–alma (dois lados) | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio | Viga ligada | sim |
| Espessura da mesa do pilar | Pilar de apoio (ligação na mesa) | sim |
| Altura d | Perfil de aço da viga mista | sim |
| Largura da mesa | Perfil de aço da viga mista | sim |
| Espessura da mesa | Perfil de aço da viga mista | sim |
| Espessura da alma | Perfil de aço da viga mista | sim |
| Raio de concordância (perfil laminado) | Perfil de aço da viga mista | sim |
| Área do perfil (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| Filete mesa–alma (perfil soldado) | Perfil de aço da viga mista | sim |
| Altura do concreto (acima da forma) | Laje de concreto | sim |
| Altura da nervura da forma | Laje de concreto | sim |
| Largura média da nervura | Laje de concreto | sim |
| Vão da viga ligada (L) | Laje de concreto | sim |
| Vão adjacente à esquerda do nó | Laje de concreto | sim |
| Vão adjacente à direita do nó | Laje de concreto | sim |
| Distância à viga vizinha (esquerda) | Laje de concreto | sim |
| Distância à viga vizinha (direita) | Laje de concreto | sim |
| Diâmetro das barras (CA-50, mín. 12,5 mm) | Armadura da laje (momento negativo) | sim |
| Espaçamento das barras | Armadura da laje (momento negativo) | sim |
| Topo do perfil – centro da armadura (y) | Armadura da laje (momento negativo) | sim |
| Armadura transversal de cada lado do pilar | Armadura da laje (momento negativo) | sim |
| Diâmetro do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| Borda do pino – alma da nervura (emh) | Conectores de cisalhamento (região de momento negativo) | sim |
| Espaçamento longitudinal dos pinos | Conectores de cisalhamento (região de momento negativo) | sim |
| Rigidez kr de um pino (0 = tabela O.2.4.1) | Conectores de cisalhamento (região de momento negativo) | sim |
| Largura do apoio paralela à armadura (ha) | Apoio | sim |
| Largura do pilar transversal às vigas (bc) | Apoio | sim |
| Primeiro conector – face do apoio (a) | Apoio | sim |
| Área do par de enrijecedores | Apoio | sim |
| Perna do filete duplo | Mesa inferior soldada à chapa de extremidade | sim |
| Espaçamento dos conectores no vão (momento positivo) | Rotação necessária (O.4) | sim |
| Parafusos por coluna | Parafusos ao apoio (duas colunas simétricas em relação à alma) | sim |
| Momento de inércia Ia (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| fck do concreto | Laje de concreto | sim |
| Número de barras (na largura efetiva) | Armadura da laje (momento negativo) | sim |
| Deformação na ruptura da armadura isolada | Armadura da laje (momento negativo) | sim |
| Pinos por seção | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos por nervura (nervuras perpendiculares) | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos entre o momento máximo e o nulo (0 = automático) | Conectores de cisalhamento (região de momento negativo) | sim |
| βvm do momento positivo resistente | Rotação necessária (O.4) | sim |
| M+Rd da viga mista (0 = automático, NBR 8800:2024 L.2.3.1) | Rotação necessária (O.4) | sim |
| Ligação na extremidade do apoio | Pilar de apoio (ligação na mesa) | sim |
| Perfil soldado | Perfil de aço da viga mista | sim |
| Tipo de laje | Laje de concreto | sim |
| Par de enrijecedores na alma do pilar | Apoio | sim |
| Solda da mesa inferior | Mesa inferior soldada à chapa de extremidade | sim |
| Carregamento | Rotação necessária (O.4) | sim |
| Construção escorada | Rotação necessária (O.4) | sim |
| Comprimento destravado do apoio (0 = contido) | Pilar de apoio (ligação na mesa) | sim |
| fy da chapa | Chapa de extremidade | sim |
| fu da chapa | Chapa de extremidade | sim |
| fy do perfil | Perfil de aço da viga mista | sim |
| fu do perfil | Perfil de aço da viga mista | sim |
| fyk da armadura | Armadura da laje (momento negativo) | sim |
| fu do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| Raio de concordância do apoio | Pilar de apoio (ligação na mesa) | sim |

### Tipo 162 — Ligação mista com pilar de apoio: cantoneiras na alma e na mesa inferior

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do parafuso | Parafusos | sim |
| Espaçamento vertical | Parafusos | sim |
| Furo extremo – extremidade (vertical) | Parafusos | sim |
| Linha de furos – aresta, aba da alma | Cantoneiras | sim |
| Linha de furos – aresta, aba do apoio | Cantoneiras | sim |
| Linha de furos da alma – extremidade da viga | Cantoneiras | sim |
| Linha de furos do apoio – borda da aba | Cantoneiras | sim |
| Espessura da cantoneira | Cantoneiras | sim |
| Espessura da peça de apoio no ponto da ligação | Viga e apoio | sim |
| Altura d | Perfil de aço da viga mista | sim |
| Largura da mesa | Perfil de aço da viga mista | sim |
| Espessura da mesa | Perfil de aço da viga mista | sim |
| Espessura da alma | Perfil de aço da viga mista | sim |
| Raio de concordância (perfil laminado) | Perfil de aço da viga mista | sim |
| Área do perfil (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| Filete mesa–alma (perfil soldado) | Perfil de aço da viga mista | sim |
| Altura do concreto (acima da forma) | Laje de concreto | sim |
| Altura da nervura da forma | Laje de concreto | sim |
| Largura média da nervura | Laje de concreto | sim |
| Vão da viga ligada (L) | Laje de concreto | sim |
| Vão adjacente à esquerda do nó | Laje de concreto | sim |
| Vão adjacente à direita do nó | Laje de concreto | sim |
| Distância à viga vizinha (esquerda) | Laje de concreto | sim |
| Distância à viga vizinha (direita) | Laje de concreto | sim |
| Diâmetro das barras (CA-50, mín. 12,5 mm) | Armadura da laje (momento negativo) | sim |
| Espaçamento das barras | Armadura da laje (momento negativo) | sim |
| Topo do perfil – centro da armadura (y) | Armadura da laje (momento negativo) | sim |
| Armadura transversal de cada lado do pilar | Armadura da laje (momento negativo) | sim |
| Diâmetro do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| Borda do pino – alma da nervura (emh) | Conectores de cisalhamento (região de momento negativo) | sim |
| Espaçamento longitudinal dos pinos | Conectores de cisalhamento (região de momento negativo) | sim |
| Rigidez kr de um pino (0 = tabela O.2.4.1) | Conectores de cisalhamento (região de momento negativo) | sim |
| Largura do apoio paralela à armadura (ha) | Apoio | sim |
| Largura do pilar transversal às vigas (bc) | Apoio | sim |
| Primeiro conector – face do apoio (a) | Apoio | sim |
| Área do par de enrijecedores | Apoio | sim |
| Diâmetro dos parafusos | Cantoneira da mesa inferior | sim |
| Espaçamento S na direção da força | Cantoneira da mesa inferior | sim |
| Gabarito transversal | Cantoneira da mesa inferior | sim |
| Furo – borda | Cantoneira da mesa inferior | sim |
| Largura da aba horizontal (transversal à força) | Cantoneira da mesa inferior | sim |
| Altura da aba vertical | Cantoneira da mesa inferior | sim |
| Espessura da cantoneira | Cantoneira da mesa inferior | sim |
| Eixo dos parafusos – face da aba vertical | Cantoneira da mesa inferior | sim |
| Espaçamento dos conectores no vão (momento positivo) | Rotação necessária (O.4) | sim |
| Parafusos na coluna | Parafusos | sim |
| Momento de inércia Ia (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| fck do concreto | Laje de concreto | sim |
| Número de barras (na largura efetiva) | Armadura da laje (momento negativo) | sim |
| Deformação na ruptura da armadura isolada | Armadura da laje (momento negativo) | sim |
| Pinos por seção | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos por nervura (nervuras perpendiculares) | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos entre o momento máximo e o nulo (0 = automático) | Conectores de cisalhamento (região de momento negativo) | sim |
| Linhas de parafusos na aba horizontal (2 por linha) | Cantoneira da mesa inferior | sim |
| Parafusos da aba vertical (cortante em O.4) | Cantoneira da mesa inferior | sim |
| βvm do momento positivo resistente | Rotação necessária (O.4) | sim |
| M+Rd da viga mista (0 = automático, NBR 8800:2024 L.2.3.1) | Rotação necessária (O.4) | sim |
| Chapa soldada na | Perfil de apoio (verificação local da mesa/alma) | sim |
| Posição da ligação no perfil de apoio | Perfil de apoio (verificação local da mesa/alma) | sim |
| Perfil soldado | Perfil de aço da viga mista | sim |
| Tipo de laje | Laje de concreto | sim |
| Par de enrijecedores na alma do pilar | Apoio | sim |
| Carregamento | Rotação necessária (O.4) | sim |
| Construção escorada | Rotação necessária (O.4) | sim |
| Chapas de enchimento (Ce) | Parafusos | sim |
| Comprimento destravado do apoio ℓ (0 = mesas contidas) | Perfil de apoio (verificação local da mesa/alma) | sim |
| fy da cantoneira | Cantoneiras | sim |
| fu da cantoneira | Cantoneiras | sim |
| fy do perfil | Perfil de aço da viga mista | sim |
| fu do perfil | Perfil de aço da viga mista | sim |
| fyk da armadura | Armadura da laje (momento negativo) | sim |
| fu do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| fy da cantoneira | Cantoneira da mesa inferior | sim |
| fu da cantoneira | Cantoneira da mesa inferior | sim |
| Raio de concordância mesa–alma | Perfil de apoio (verificação local da mesa/alma) | não |
| Inclinação da barra em relação à normal da face do apoio | Perfil de apoio (verificação local da mesa/alma) | sim |

### Tipo 163 — Ligação mista com viga de apoio: cantoneiras na alma e na mesa inferior

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do parafuso | Parafusos | sim |
| Espaçamento vertical | Parafusos | sim |
| Furo extremo – extremidade (vertical) | Parafusos | sim |
| Linha de furos – aresta, aba da alma | Cantoneiras | sim |
| Linha de furos – aresta, aba do apoio | Cantoneiras | sim |
| Linha de furos da alma – extremidade da viga | Cantoneiras | sim |
| Linha de furos do apoio – borda da aba | Cantoneiras | sim |
| Espessura da cantoneira | Cantoneiras | sim |
| Espessura da peça de apoio no ponto da ligação | Viga e apoio | sim |
| Altura d | Perfil de aço da viga mista | sim |
| Largura da mesa | Perfil de aço da viga mista | sim |
| Espessura da mesa | Perfil de aço da viga mista | sim |
| Espessura da alma | Perfil de aço da viga mista | sim |
| Raio de concordância (perfil laminado) | Perfil de aço da viga mista | sim |
| Área do perfil (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| Filete mesa–alma (perfil soldado) | Perfil de aço da viga mista | sim |
| Altura do concreto (acima da forma) | Laje de concreto | sim |
| Altura da nervura da forma | Laje de concreto | sim |
| Largura média da nervura | Laje de concreto | sim |
| Vão da viga ligada (L) | Laje de concreto | sim |
| Vão adjacente à esquerda do nó | Laje de concreto | sim |
| Vão adjacente à direita do nó | Laje de concreto | sim |
| Distância à viga vizinha (esquerda) | Laje de concreto | sim |
| Distância à viga vizinha (direita) | Laje de concreto | sim |
| Diâmetro das barras (CA-50, mín. 12,5 mm) | Armadura da laje (momento negativo) | sim |
| Espaçamento das barras | Armadura da laje (momento negativo) | sim |
| Topo do perfil – centro da armadura (y) | Armadura da laje (momento negativo) | sim |
| Armadura transversal de cada lado do pilar | Armadura da laje (momento negativo) | sim |
| Diâmetro do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| Borda do pino – alma da nervura (emh) | Conectores de cisalhamento (região de momento negativo) | sim |
| Espaçamento longitudinal dos pinos | Conectores de cisalhamento (região de momento negativo) | sim |
| Rigidez kr de um pino (0 = tabela O.2.4.1) | Conectores de cisalhamento (região de momento negativo) | sim |
| Largura do apoio paralela à armadura (ha) | Apoio | sim |
| Largura do pilar transversal às vigas (bc) | Apoio | sim |
| Primeiro conector – face do apoio (a) | Apoio | sim |
| Diâmetro dos parafusos | Cantoneira da mesa inferior | sim |
| Espaçamento S na direção da força | Cantoneira da mesa inferior | sim |
| Gabarito transversal | Cantoneira da mesa inferior | sim |
| Furo – borda | Cantoneira da mesa inferior | sim |
| Largura da aba horizontal (transversal à força) | Cantoneira da mesa inferior | sim |
| Altura da aba vertical | Cantoneira da mesa inferior | sim |
| Espessura da cantoneira | Cantoneira da mesa inferior | sim |
| Eixo dos parafusos – face da aba vertical | Cantoneira da mesa inferior | sim |
| Espaçamento dos conectores no vão (momento positivo) | Rotação necessária (O.4) | sim |
| Parafusos na coluna | Parafusos | sim |
| Momento de inércia Ia (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| fck do concreto | Laje de concreto | sim |
| Número de barras (na largura efetiva) | Armadura da laje (momento negativo) | sim |
| Deformação na ruptura da armadura isolada | Armadura da laje (momento negativo) | sim |
| Pinos por seção | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos por nervura (nervuras perpendiculares) | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos entre o momento máximo e o nulo (0 = automático) | Conectores de cisalhamento (região de momento negativo) | sim |
| Linhas de parafusos na aba horizontal (2 por linha) | Cantoneira da mesa inferior | sim |
| Parafusos da aba vertical (cortante em O.4) | Cantoneira da mesa inferior | sim |
| βvm do momento positivo resistente | Rotação necessária (O.4) | sim |
| M+Rd da viga mista (0 = automático, NBR 8800:2024 L.2.3.1) | Rotação necessária (O.4) | sim |
| Chapa soldada na | Perfil de apoio (verificação local da mesa/alma) | sim |
| Posição da ligação no perfil de apoio | Perfil de apoio (verificação local da mesa/alma) | sim |
| Perfil soldado | Perfil de aço da viga mista | sim |
| Tipo de laje | Laje de concreto | sim |
| Carregamento | Rotação necessária (O.4) | sim |
| Construção escorada | Rotação necessária (O.4) | sim |
| Chapas de enchimento (Ce) | Parafusos | sim |
| Comprimento destravado do apoio ℓ (0 = mesas contidas) | Perfil de apoio (verificação local da mesa/alma) | sim |
| fy da cantoneira | Cantoneiras | sim |
| fu da cantoneira | Cantoneiras | sim |
| fy do perfil | Perfil de aço da viga mista | sim |
| fu do perfil | Perfil de aço da viga mista | sim |
| fyk da armadura | Armadura da laje (momento negativo) | sim |
| fu do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| fy da cantoneira | Cantoneira da mesa inferior | sim |
| fu da cantoneira | Cantoneira da mesa inferior | sim |
| Raio de concordância mesa–alma | Perfil de apoio (verificação local da mesa/alma) | não |
| Inclinação da barra em relação à normal da face do apoio | Perfil de apoio (verificação local da mesa/alma) | sim |

### Tipo 164 — Ligação mista com pilar de apoio: chapa simples na alma e cantoneira na mesa inferior

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da tala | Tala | sim |
| Diâmetro do parafuso | Parafusos na alma da viga | sim |
| Espaçamento vertical | Parafusos na alma da viga | sim |
| Espaçamento entre linhas (g) | Parafusos na alma da viga | sim |
| Distância do furo extremo à borda (vertical) | Parafusos na alma da viga | sim |
| Distância da última linha à borda livre | Parafusos na alma da viga | sim |
| Primeira linha de furos – face do apoio | Parafusos na alma da viga | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da mesa onde a tala se solda | Pilar de apoio (ligação na mesa) | sim |
| Altura d | Perfil de aço da viga mista | sim |
| Largura da mesa | Perfil de aço da viga mista | sim |
| Espessura da mesa | Perfil de aço da viga mista | sim |
| Espessura da alma | Perfil de aço da viga mista | sim |
| Raio de concordância (perfil laminado) | Perfil de aço da viga mista | sim |
| Área do perfil (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| Filete mesa–alma (perfil soldado) | Perfil de aço da viga mista | sim |
| Altura do concreto (acima da forma) | Laje de concreto | sim |
| Altura da nervura da forma | Laje de concreto | sim |
| Largura média da nervura | Laje de concreto | sim |
| Vão da viga ligada (L) | Laje de concreto | sim |
| Vão adjacente à esquerda do nó | Laje de concreto | sim |
| Vão adjacente à direita do nó | Laje de concreto | sim |
| Distância à viga vizinha (esquerda) | Laje de concreto | sim |
| Distância à viga vizinha (direita) | Laje de concreto | sim |
| Diâmetro das barras (CA-50, mín. 12,5 mm) | Armadura da laje (momento negativo) | sim |
| Espaçamento das barras | Armadura da laje (momento negativo) | sim |
| Topo do perfil – centro da armadura (y) | Armadura da laje (momento negativo) | sim |
| Armadura transversal de cada lado do pilar | Armadura da laje (momento negativo) | sim |
| Diâmetro do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| Borda do pino – alma da nervura (emh) | Conectores de cisalhamento (região de momento negativo) | sim |
| Espaçamento longitudinal dos pinos | Conectores de cisalhamento (região de momento negativo) | sim |
| Rigidez kr de um pino (0 = tabela O.2.4.1) | Conectores de cisalhamento (região de momento negativo) | sim |
| Largura do apoio paralela à armadura (ha) | Apoio | sim |
| Largura do pilar transversal às vigas (bc) | Apoio | sim |
| Primeiro conector – face do apoio (a) | Apoio | sim |
| Área do par de enrijecedores | Apoio | sim |
| Diâmetro dos parafusos | Cantoneira da mesa inferior | sim |
| Espaçamento S na direção da força | Cantoneira da mesa inferior | sim |
| Gabarito transversal | Cantoneira da mesa inferior | sim |
| Furo – borda | Cantoneira da mesa inferior | sim |
| Largura da aba horizontal (transversal à força) | Cantoneira da mesa inferior | sim |
| Altura da aba vertical | Cantoneira da mesa inferior | sim |
| Espessura da cantoneira | Cantoneira da mesa inferior | sim |
| Eixo dos parafusos – face da aba vertical | Cantoneira da mesa inferior | sim |
| Espaçamento dos conectores no vão (momento positivo) | Rotação necessária (O.4) | sim |
| Parafusos por linha | Parafusos na alma da viga | sim |
| Linhas de parafusos | Parafusos na alma da viga | sim |
| Momento de inércia Ia (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| fck do concreto | Laje de concreto | sim |
| Número de barras (na largura efetiva) | Armadura da laje (momento negativo) | sim |
| Deformação na ruptura da armadura isolada | Armadura da laje (momento negativo) | sim |
| Pinos por seção | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos por nervura (nervuras perpendiculares) | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos entre o momento máximo e o nulo (0 = automático) | Conectores de cisalhamento (região de momento negativo) | sim |
| Linhas de parafusos na aba horizontal (2 por linha) | Cantoneira da mesa inferior | sim |
| Parafusos da aba vertical (cortante em O.4) | Cantoneira da mesa inferior | sim |
| βvm do momento positivo resistente | Rotação necessária (O.4) | sim |
| M+Rd da viga mista (0 = automático, NBR 8800:2024 L.2.3.1) | Rotação necessária (O.4) | sim |
| Ligação na extremidade do apoio | Pilar de apoio (ligação na mesa) | sim |
| Perfil soldado | Perfil de aço da viga mista | sim |
| Tipo de laje | Laje de concreto | sim |
| Par de enrijecedores na alma do pilar | Apoio | sim |
| Furos pouco alongados no eixo da viga | Chapa simples da alma (O.2.5.1) | sim |
| Parafusos montados com pré-tensão | Chapa simples da alma (O.2.5.1) | sim |
| Carregamento | Rotação necessária (O.4) | sim |
| Construção escorada | Rotação necessária (O.4) | sim |
| Comprimento destravado do apoio (0 = contido) | Pilar de apoio (ligação na mesa) | sim |
| Chapas de enchimento | Ligação por atrito (opcional) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| fy do perfil | Perfil de aço da viga mista | sim |
| fu do perfil | Perfil de aço da viga mista | sim |
| fyk da armadura | Armadura da laje (momento negativo) | sim |
| fu do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| fy da cantoneira | Cantoneira da mesa inferior | sim |
| fu da cantoneira | Cantoneira da mesa inferior | sim |
| Raio de concordância do apoio | Pilar de apoio (ligação na mesa) | sim |

### Tipo 165 — Ligação mista com viga de apoio: chapa simples na alma e cantoneira na mesa inferior

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da tala | Tala | sim |
| Diâmetro do parafuso | Parafusos na alma da viga | sim |
| Espaçamento vertical | Parafusos na alma da viga | sim |
| Espaçamento entre linhas (g) | Parafusos na alma da viga | sim |
| Distância do furo extremo à borda (vertical) | Parafusos na alma da viga | sim |
| Distância da última linha à borda livre | Parafusos na alma da viga | sim |
| Primeira linha de furos – face do apoio | Parafusos na alma da viga | sim |
| Perna do filete tala–apoio | Soldas | sim |
| Raio de concordância alma–mesa | Viga ligada | sim |
| Folga entre a viga e o apoio (e) | Viga ligada | sim |
| Espessura da alma onde a tala se solda | Viga de apoio (viga principal) | sim |
| Folga do recorte das mesas | Viga de apoio (viga principal) | sim |
| Altura d | Perfil de aço da viga mista | sim |
| Largura da mesa | Perfil de aço da viga mista | sim |
| Espessura da mesa | Perfil de aço da viga mista | sim |
| Espessura da alma | Perfil de aço da viga mista | sim |
| Raio de concordância (perfil laminado) | Perfil de aço da viga mista | sim |
| Área do perfil (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| Filete mesa–alma (perfil soldado) | Perfil de aço da viga mista | sim |
| Altura do concreto (acima da forma) | Laje de concreto | sim |
| Altura da nervura da forma | Laje de concreto | sim |
| Largura média da nervura | Laje de concreto | sim |
| Vão da viga ligada (L) | Laje de concreto | sim |
| Vão adjacente à esquerda do nó | Laje de concreto | sim |
| Vão adjacente à direita do nó | Laje de concreto | sim |
| Distância à viga vizinha (esquerda) | Laje de concreto | sim |
| Distância à viga vizinha (direita) | Laje de concreto | sim |
| Diâmetro das barras (CA-50, mín. 12,5 mm) | Armadura da laje (momento negativo) | sim |
| Espaçamento das barras | Armadura da laje (momento negativo) | sim |
| Topo do perfil – centro da armadura (y) | Armadura da laje (momento negativo) | sim |
| Armadura transversal de cada lado do pilar | Armadura da laje (momento negativo) | sim |
| Diâmetro do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| Borda do pino – alma da nervura (emh) | Conectores de cisalhamento (região de momento negativo) | sim |
| Espaçamento longitudinal dos pinos | Conectores de cisalhamento (região de momento negativo) | sim |
| Rigidez kr de um pino (0 = tabela O.2.4.1) | Conectores de cisalhamento (região de momento negativo) | sim |
| Largura do apoio paralela à armadura (ha) | Apoio | sim |
| Largura do pilar transversal às vigas (bc) | Apoio | sim |
| Primeiro conector – face do apoio (a) | Apoio | sim |
| Diâmetro dos parafusos | Cantoneira da mesa inferior | sim |
| Espaçamento S na direção da força | Cantoneira da mesa inferior | sim |
| Gabarito transversal | Cantoneira da mesa inferior | sim |
| Furo – borda | Cantoneira da mesa inferior | sim |
| Largura da aba horizontal (transversal à força) | Cantoneira da mesa inferior | sim |
| Altura da aba vertical | Cantoneira da mesa inferior | sim |
| Espessura da cantoneira | Cantoneira da mesa inferior | sim |
| Eixo dos parafusos – face da aba vertical | Cantoneira da mesa inferior | sim |
| Espaçamento dos conectores no vão (momento positivo) | Rotação necessária (O.4) | sim |
| Parafusos por linha | Parafusos na alma da viga | sim |
| Linhas de parafusos | Parafusos na alma da viga | sim |
| Momento de inércia Ia (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| fck do concreto | Laje de concreto | sim |
| Número de barras (na largura efetiva) | Armadura da laje (momento negativo) | sim |
| Deformação na ruptura da armadura isolada | Armadura da laje (momento negativo) | sim |
| Pinos por seção | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos por nervura (nervuras perpendiculares) | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos entre o momento máximo e o nulo (0 = automático) | Conectores de cisalhamento (região de momento negativo) | sim |
| Linhas de parafusos na aba horizontal (2 por linha) | Cantoneira da mesa inferior | sim |
| Parafusos da aba vertical (cortante em O.4) | Cantoneira da mesa inferior | sim |
| βvm do momento positivo resistente | Rotação necessária (O.4) | sim |
| M+Rd da viga mista (0 = automático, NBR 8800:2024 L.2.3.1) | Rotação necessária (O.4) | sim |
| Ligação na extremidade do apoio | Viga de apoio (viga principal) | sim |
| Perfil soldado | Perfil de aço da viga mista | sim |
| Tipo de laje | Laje de concreto | sim |
| Furos pouco alongados no eixo da viga | Chapa simples da alma (O.2.5.1) | sim |
| Parafusos montados com pré-tensão | Chapa simples da alma (O.2.5.1) | sim |
| Carregamento | Rotação necessária (O.4) | sim |
| Construção escorada | Rotação necessária (O.4) | sim |
| Comprimento destravado do apoio (0 = contido) | Viga de apoio (viga principal) | sim |
| Chapas de enchimento | Ligação por atrito (opcional) | sim |
| fy da tala | Tala | sim |
| fu da tala | Tala | sim |
| fy do perfil | Perfil de aço da viga mista | sim |
| fu do perfil | Perfil de aço da viga mista | sim |
| fyk da armadura | Armadura da laje (momento negativo) | sim |
| fu do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| fy da cantoneira | Cantoneira da mesa inferior | sim |
| fu da cantoneira | Cantoneira da mesa inferior | sim |
| Raio de concordância do apoio | Viga de apoio (viga principal) | sim |

### Tipo 166 — Ligação mista com pilar de apoio: cantoneira apenas na mesa inferior

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Altura d | Perfil de aço da viga mista | sim |
| Largura da mesa | Perfil de aço da viga mista | sim |
| Espessura da mesa | Perfil de aço da viga mista | sim |
| Espessura da alma | Perfil de aço da viga mista | sim |
| Raio de concordância (perfil laminado) | Perfil de aço da viga mista | sim |
| Área do perfil (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| Filete mesa–alma (perfil soldado) | Perfil de aço da viga mista | sim |
| Altura do concreto (acima da forma) | Laje de concreto | sim |
| Altura da nervura da forma | Laje de concreto | sim |
| Largura média da nervura | Laje de concreto | sim |
| Vão da viga ligada (L) | Laje de concreto | sim |
| Vão adjacente à esquerda do nó | Laje de concreto | sim |
| Vão adjacente à direita do nó | Laje de concreto | sim |
| Distância à viga vizinha (esquerda) | Laje de concreto | sim |
| Distância à viga vizinha (direita) | Laje de concreto | sim |
| Diâmetro das barras (CA-50, mín. 12,5 mm) | Armadura da laje (momento negativo) | sim |
| Espaçamento das barras | Armadura da laje (momento negativo) | sim |
| Topo do perfil – centro da armadura (y) | Armadura da laje (momento negativo) | sim |
| Armadura transversal de cada lado do pilar | Armadura da laje (momento negativo) | sim |
| Diâmetro do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| Borda do pino – alma da nervura (emh) | Conectores de cisalhamento (região de momento negativo) | sim |
| Espaçamento longitudinal dos pinos | Conectores de cisalhamento (região de momento negativo) | sim |
| Rigidez kr de um pino (0 = tabela O.2.4.1) | Conectores de cisalhamento (região de momento negativo) | sim |
| Largura do apoio paralela à armadura (ha) | Apoio | sim |
| Largura do pilar transversal às vigas (bc) | Apoio | sim |
| Primeiro conector – face do apoio (a) | Apoio | sim |
| Área do par de enrijecedores | Apoio | sim |
| Diâmetro dos parafusos | Cantoneira da mesa inferior | sim |
| Espaçamento S na direção da força | Cantoneira da mesa inferior | sim |
| Gabarito transversal | Cantoneira da mesa inferior | sim |
| Furo – borda | Cantoneira da mesa inferior | sim |
| Largura da aba horizontal (transversal à força) | Cantoneira da mesa inferior | sim |
| Altura da aba vertical | Cantoneira da mesa inferior | sim |
| Espessura da cantoneira | Cantoneira da mesa inferior | sim |
| Eixo dos parafusos – face da aba vertical | Cantoneira da mesa inferior | sim |
| Espaçamento dos conectores no vão (momento positivo) | Rotação necessária (O.4) | sim |
| Momento de inércia Ia (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| fck do concreto | Laje de concreto | sim |
| Número de barras (na largura efetiva) | Armadura da laje (momento negativo) | sim |
| Deformação na ruptura da armadura isolada | Armadura da laje (momento negativo) | sim |
| Pinos por seção | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos por nervura (nervuras perpendiculares) | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos entre o momento máximo e o nulo (0 = automático) | Conectores de cisalhamento (região de momento negativo) | sim |
| Linhas de parafusos na aba horizontal (2 por linha) | Cantoneira da mesa inferior | sim |
| Parafusos da aba vertical (cortante em O.4) | Cantoneira da mesa inferior | sim |
| βvm do momento positivo resistente | Rotação necessária (O.4) | sim |
| M+Rd da viga mista (0 = automático, NBR 8800:2024 L.2.3.1) | Rotação necessária (O.4) | sim |
| Perfil soldado | Perfil de aço da viga mista | sim |
| Tipo de laje | Laje de concreto | sim |
| Par de enrijecedores na alma do pilar | Apoio | sim |
| Carregamento | Rotação necessária (O.4) | sim |
| Construção escorada | Rotação necessária (O.4) | sim |
| fy do perfil | Perfil de aço da viga mista | sim |
| fu do perfil | Perfil de aço da viga mista | sim |
| fyk da armadura | Armadura da laje (momento negativo) | sim |
| fu do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| fy da cantoneira | Cantoneira da mesa inferior | sim |
| fu da cantoneira | Cantoneira da mesa inferior | sim |

### Tipo 167 — Ligação mista com viga de apoio: cantoneira apenas na mesa inferior

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Altura d | Perfil de aço da viga mista | sim |
| Largura da mesa | Perfil de aço da viga mista | sim |
| Espessura da mesa | Perfil de aço da viga mista | sim |
| Espessura da alma | Perfil de aço da viga mista | sim |
| Raio de concordância (perfil laminado) | Perfil de aço da viga mista | sim |
| Área do perfil (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| Filete mesa–alma (perfil soldado) | Perfil de aço da viga mista | sim |
| Altura do concreto (acima da forma) | Laje de concreto | sim |
| Altura da nervura da forma | Laje de concreto | sim |
| Largura média da nervura | Laje de concreto | sim |
| Vão da viga ligada (L) | Laje de concreto | sim |
| Vão adjacente à esquerda do nó | Laje de concreto | sim |
| Vão adjacente à direita do nó | Laje de concreto | sim |
| Distância à viga vizinha (esquerda) | Laje de concreto | sim |
| Distância à viga vizinha (direita) | Laje de concreto | sim |
| Diâmetro das barras (CA-50, mín. 12,5 mm) | Armadura da laje (momento negativo) | sim |
| Espaçamento das barras | Armadura da laje (momento negativo) | sim |
| Topo do perfil – centro da armadura (y) | Armadura da laje (momento negativo) | sim |
| Armadura transversal de cada lado do pilar | Armadura da laje (momento negativo) | sim |
| Diâmetro do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| Borda do pino – alma da nervura (emh) | Conectores de cisalhamento (região de momento negativo) | sim |
| Espaçamento longitudinal dos pinos | Conectores de cisalhamento (região de momento negativo) | sim |
| Rigidez kr de um pino (0 = tabela O.2.4.1) | Conectores de cisalhamento (região de momento negativo) | sim |
| Largura do apoio paralela à armadura (ha) | Apoio | sim |
| Largura do pilar transversal às vigas (bc) | Apoio | sim |
| Primeiro conector – face do apoio (a) | Apoio | sim |
| Diâmetro dos parafusos | Cantoneira da mesa inferior | sim |
| Espaçamento S na direção da força | Cantoneira da mesa inferior | sim |
| Gabarito transversal | Cantoneira da mesa inferior | sim |
| Furo – borda | Cantoneira da mesa inferior | sim |
| Largura da aba horizontal (transversal à força) | Cantoneira da mesa inferior | sim |
| Altura da aba vertical | Cantoneira da mesa inferior | sim |
| Espessura da cantoneira | Cantoneira da mesa inferior | sim |
| Eixo dos parafusos – face da aba vertical | Cantoneira da mesa inferior | sim |
| Espaçamento dos conectores no vão (momento positivo) | Rotação necessária (O.4) | sim |
| Momento de inércia Ia (0 = pelas dimensões) | Perfil de aço da viga mista | sim |
| fck do concreto | Laje de concreto | sim |
| Número de barras (na largura efetiva) | Armadura da laje (momento negativo) | sim |
| Deformação na ruptura da armadura isolada | Armadura da laje (momento negativo) | sim |
| Pinos por seção | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos por nervura (nervuras perpendiculares) | Conectores de cisalhamento (região de momento negativo) | sim |
| Pinos entre o momento máximo e o nulo (0 = automático) | Conectores de cisalhamento (região de momento negativo) | sim |
| Linhas de parafusos na aba horizontal (2 por linha) | Cantoneira da mesa inferior | sim |
| Parafusos da aba vertical (cortante em O.4) | Cantoneira da mesa inferior | sim |
| βvm do momento positivo resistente | Rotação necessária (O.4) | sim |
| M+Rd da viga mista (0 = automático, NBR 8800:2024 L.2.3.1) | Rotação necessária (O.4) | sim |
| Perfil soldado | Perfil de aço da viga mista | sim |
| Tipo de laje | Laje de concreto | sim |
| Carregamento | Rotação necessária (O.4) | sim |
| Construção escorada | Rotação necessária (O.4) | sim |
| fy do perfil | Perfil de aço da viga mista | sim |
| fu do perfil | Perfil de aço da viga mista | sim |
| fyk da armadura | Armadura da laje (momento negativo) | sim |
| fu do pino | Conectores de cisalhamento (região de momento negativo) | sim |
| fy da cantoneira | Cantoneira da mesa inferior | sim |
| fu da cantoneira | Cantoneira da mesa inferior | sim |

### Tipo 172 — Base de pilar rígida com chapa de enrijecimento

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do chumbador | Chumbadores (ASTM A36, Tabela 18) | sim |
| Espessura da placa | Placa de base | sim |
| Comprimento do bloco Nb (0 = mínimo da Tabela 18) | Concreto e argamassa (NBR 6118) | sim |
| Largura do bloco Bb (0 = mínimo) | Concreto e argamassa (NBR 6118) | sim |
| Perna do filete | Solda pilar–placa | sim |
| Espessura | Nervuras de enrijecimento | sim |
| Altura sobre a placa | Nervuras de enrijecimento | sim |
| Comprimento a partir da mesa do pilar | Nervuras de enrijecimento | sim |
| Perna do filete | Nervuras de enrijecimento | sim |
| Número de chumbadores (4 a 8) | Chumbadores (ASTM A36, Tabela 18) | sim |
| fck do concreto | Concreto e argamassa (NBR 6118) | sim |
| Coeficiente de atrito placa–argamassa | Concreto e argamassa (NBR 6118) | sim |
| Número de nervuras | Nervuras de enrijecimento | sim |
| fub do chumbador | Chumbadores (ASTM A36, Tabela 18) | sim |
| fy da placa | Placa de base | sim |
| fu da placa | Placa de base | sim |

### Tipo 173 — Base de pilar engastada

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Diâmetro do chumbador | Chumbadores (ASTM A36, Tabela 18) | sim |
| Espessura da placa | Placa de base | sim |
| Comprimento do bloco Nb (0 = mínimo da Tabela 18) | Concreto e argamassa (NBR 6118) | sim |
| Largura do bloco Bb (0 = mínimo) | Concreto e argamassa (NBR 6118) | sim |
| Perna do filete | Solda pilar–placa | sim |
| Espessura | Nervuras de enrijecimento | sim |
| Altura sobre a placa | Nervuras de enrijecimento | sim |
| Comprimento a partir da mesa do pilar | Nervuras de enrijecimento | sim |
| Perna do filete | Nervuras de enrijecimento | sim |
| Número de chumbadores (4 a 8) | Chumbadores (ASTM A36, Tabela 18) | sim |
| fck do concreto | Concreto e argamassa (NBR 6118) | sim |
| Coeficiente de atrito placa–argamassa | Concreto e argamassa (NBR 6118) | sim |
| Número de nervuras | Nervuras de enrijecimento | sim |
| fub do chumbador | Chumbadores (ASTM A36, Tabela 18) | sim |
| fy da placa | Placa de base | sim |
| fu da placa | Placa de base | sim |

### Tipo 191 — Chapa ligada por pino – corte duplo (entre duas chapas)

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da chapa t | Chapa ligada por pino (NBR 8800:2024, 5.2.6) | sim |
| Largura da chapa b | Chapa ligada por pino (NBR 8800:2024, 5.2.6) | sim |
| Distância do furo à extremidade a | Chapa ligada por pino (NBR 8800:2024, 5.2.6) | sim |
| Diâmetro do pino dp | Pino e furo (6.4 e 6.6.2) | sim |
| Diâmetro do furo dh | Pino e furo (6.4 e 6.6.2) | sim |
| Espessura de cada chapa externa | Chapas externas (corte duplo) | sim |
| Folga entre chapas adjacentes | Chapas externas (corte duplo) | sim |
| Função do pino | Pino e furo (6.4 e 6.6.2) | sim |
| Furo | Pino e furo (6.4 e 6.6.2) | sim |
| fy da chapa | Chapa ligada por pino (NBR 8800:2024, 5.2.6) | sim |
| fu da chapa | Chapa ligada por pino (NBR 8800:2024, 5.2.6) | sim |
| fy do pino | Pino e furo (6.4 e 6.6.2) | sim |
| fu do pino | Pino e furo (6.4 e 6.6.2) | sim |

### Tipo 192 — Chapa ligada por pino – corte simples

| Campo | Grupo (aba Geometria) | Já vem preenchido na criação |
|---|---|---|
| Espessura da chapa t | Chapa ligada por pino (NBR 8800:2024, 5.2.6) | sim |
| Largura da chapa b | Chapa ligada por pino (NBR 8800:2024, 5.2.6) | sim |
| Distância do furo à extremidade a | Chapa ligada por pino (NBR 8800:2024, 5.2.6) | sim |
| Diâmetro do pino dp | Pino e furo (6.4 e 6.6.2) | sim |
| Diâmetro do furo dh | Pino e furo (6.4 e 6.6.2) | sim |
| Espessura da outra chapa | Outra chapa (corte simples) | sim |
| Folga entre chapas adjacentes | Outra chapa (corte simples) | sim |
| Função do pino | Pino e furo (6.4 e 6.6.2) | sim |
| Furo | Pino e furo (6.4 e 6.6.2) | sim |
| fy da chapa | Chapa ligada por pino (NBR 8800:2024, 5.2.6) | sim |
| fu da chapa | Chapa ligada por pino (NBR 8800:2024, 5.2.6) | sim |
| fy do pino | Pino e furo (6.4 e 6.6.2) | sim |
| fu do pino | Pino e furo (6.4 e 6.6.2) | sim |

## O que mudou nesta fase

- Passaram à classe (i) dados que o modelo já conhecia mas a verificação não usava: raio de concordância da viga (`beamR`) e do apoio (`supR`) e, nas bases de pilar (4, 172, 173), altura, mesa, alma, fy e fu do pilar. Entram **só quando faltam** (não geram divergência com o gravado).
- Continuam (iii) por natureza: aço da chapa/cantoneira/chapa de nó (o modelo não tem material de chapa), concreto e chumbadores, geometria de furação, soldas e escolhas de método.
- A inclinação do banzo (`skew`) é calculada na criação a partir da geometria do nó (`attachConnectionToSupport`); o `BeamInfo` não carrega a geometria do nó, então uma ligação antiga sem ela continua pedindo o dado (pendente: derivar na abertura).

## H5 — os 20 campos mais frequentes da classe (iii) (1466 itens)

Fonte: nova geração do CSV (`TestRequiredKeys::writeKeyAuditWhenAsked`, com `STRUCTURA_KEYS_AUDIT`), mesma contagem da primeira auditoria (400 / 63 / 1466). **Nada abaixo foi implementado; as derivações são propostas e dependem de aprovação.** "Contagem" = nº de tipologias em que o campo aparece (alguns rótulos se repetem em grupos diferentes).

| # | Campo (chave) | Contagem | Por que não vem do modelo nem de outro campo / proposta |
|---|---|---|---|
| 1 | Raio de concordância alma–mesa (`beamR`) | 17 | **Artefato da sonda**: o produto já preenche `r` da barra (Frente 2, `modelDims`, fillOnly); a sonda da auditoria entrega uma seção sem `r`. Proposta: acrescentar `r` à seção da sonda e reclassificar (esperado: sai da classe iii). |
| 2 | Perna do filete tala–apoio (`weldSup`) | 14 | É decisão de projeto da solda. Proposta: mostrar a perna mínima da NBR 8800:2024 (Tabela 8, pela espessura da parte mais grossa) como **sugestão que o usuário aceita**; nunca gravar sozinho. |
| 3 | Folga entre a viga e o apoio, e (`gap`) | 14 | Detalhe construtivo (folga de montagem), não é geometria do nó. Proposta: sugerir pela distância entre a extremidade da barra e a face do apoio no modelo, se a barra terminar nela; senão fica a cargo do usuário. |
| 4–5 | fy e fu da tala (`plateFy`, `plateFu`) | 14 + 14 | Aço da peça de ligação, escolhido pelo projetista, que pode diferir do da viga. Proposta: lista de aços (como no perfil) e opção "mesmo aço da viga", marcada pelo usuário. |
| 6 | Diâmetro do parafuso (`db`, grupo Parafusos) | 13 | Escolha de projeto. Proposta: lista padronizada (M16 a M30); sem valor inicial. |
| 7 | Chapas de enchimento, Ce (`fillers`) | 10 | Depende da diferença de espessura entre as partes na montagem real. Proposta: pergunta "há enchimento?" (sim/não); sem presumir. |
| 8 | Inclinação da barra em relação à normal da face do apoio (`skew`) | 9 | **Vem do modelo** (geometria do nó: barra e apoio); só é calculada na criação. Proposta H1: derivar na verificação, sem gravar (origem "do modelo"). |
| 9 | Espessura da tala (`plateT`) | 8 | Resultado do dimensionamento, não do modelo. Proposta (a verificar se o programa expõe a espessura mínima da tala nessa tipologia): oferecer o valor comercial seguinte à espessura mínima como sugestão. |
| 10 | Diâmetro do parafuso (`db`, parafusos na alma da viga) | 8 | Igual ao nº 6. |
| 11 | Espaçamento vertical (`pitch`) | 8 | Arranjo dos furos escolhido pelo projetista. Proposta: sugerir o mínimo da NBR 8800:2024 (3 db) e o usual (3 db a 4 db) com a altura da alma como limite superior. |
| 12 | Espaçamento entre linhas, g (`gauge`) | 8 | Idem. |
| 13 | Distância do furo extremo à borda, vertical (`edgeV`) | 8 | Idem: mínimo normativo por diâmetro e tipo de borda. |
| 14 | Distância da última linha à borda livre (`edgeH`) | 8 | Idem. |
| 15 | Primeira linha de furos – face do apoio (`a`) | 8 | Posição do furo, escolha de projeto; só o limite mínimo (folga para a chave) vem da norma e do apoio. |
| 16 | Parafusos por linha (`rows`) | 8 | Resultado do dimensionamento (quantos), não do modelo. Proposta: sugerir o menor número que atende. |
| 17 | Linhas de parafusos (`lines`) | 8 | Idem. |
| 18 | Chapas de enchimento (`fillers`, ligação por atrito) | 8 | Igual ao nº 7. |
| 19 | Ligação na extremidade do apoio (`supEnd`) | 7 | Condição de contorno do apoio (nó contínuo, de extremidade, etc.). Proposta: derivar da topologia do nó (o apoio termina no nó ou continua) e pedir confirmação. |
| 20 | Comprimento destravado do apoio (`supLb`) | 7 | Depende dos travamentos, que o modelo não tem. Proposta: sugerir o comprimento da barra de apoio como limite superior, com confirmação do usuário (0 = contido). |

Resumo: dos 20, **2 são do modelo e podem ser derivados sem escolha do usuário** (nº 1, artefato da sonda; nº 8, H1), 1 pode ser derivado da topologia com confirmação (nº 19), e os demais são **decisão de projeto** — o que a regra "nada de valor presumido" proíbe preencher; o máximo permitido é sugestão com aceite do usuário.
