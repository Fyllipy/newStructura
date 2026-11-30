# P1 — Lista de chaves OBRIGATÓRIAS por tipologia (REVISADA, para a sua aprovação)

**Status: aguardando a sua aprovação. Nada foi implementado** (P1 e P11 param aqui).

A regra (opção a para aço, dimensão e geometria; neutro só onde o valor presumido não muda o cálculo) está aprovada. Esta revisão aplica as suas correções à classificação automática anterior (que tinha erros). O inventário bruto continua o mesmo (58 tipologias); mudou a **classe revisada** e a coluna **pode vir do modelo**.

Regra de leitura: chave ausente no arquivo + barra no modelo + dimensão que o `MemberLookup` entrega → usa o modelo, com a origem visível. Só vira **NÃO VERIFICÁVEL "Dados ausentes"** quando nem o arquivo nem o modelo têm o valor.

## Correções aplicadas

- **`weldFw`** (resistência do eletrodo) é material: tratada como o aço do projeto (origem visível "padrão do projeto"; aviso quando ausente). Deixou de ser geometria.
- **Base de pilar** (tipos 4, 172, 173): `fck` e `mu` obrigatórios; `gammaC` neutro.
- **Escolhas que mudam o cálculo** (`supType`, `supEnd`, `kindT`, `braceKind`, `hidden`, `mode`, `cParallel`, `cTwo`, `cSalient`, `cont`, `weldEnd`): obrigatórias. As demais escolhas (`b1on`…, `cm*`, `flFillet`, `machined`, `panelStiff`, `rot`, `supWeldKind`, `cFour`) também alteram o cálculo e estão como "obrigatória (a confirmar)": preciso do seu aval uma a uma. Só `supConfirmed` é apresentação (neutra).
- **Neutros que não são neutros** (seção abaixo): `fillers`, `bothSides`, `supLb`, `skew`, `thread`.

## Valores presumidos contra a segurança

| Chave | Valor presumido hoje | Efeito | Proposta |
|---|---|---|---|
| `fillers` | 0 = nenhuma ou uma chapa de enchimento (Ce = 1,0) | Se há duas ou mais, a resistência ao deslizamento/contato cai a 0,85: o cálculo superestima | **Obrigatória** |
| `bothSides` | 0 = só uma viga no pilar | Com viga dos dois lados (momentos de mesmo sentido) a demanda na alma do pilar sobe: subestima | **Obrigatória** |
| `supLb` | 0 = mesas do apoio contidas (dispensa 5.7.5) | A flambagem lateral da alma sob compressão localizada deixa de ser verificada | **Obrigatória** (0 é aceito se declarado) |
| `skew` | 0° = barra normal à face | Esforços no plano da face (N cos α + V sen α) e ângulo de solda mudam; presumir 0 subestima em banzos inclinados | **Obrigatória; pode vir do modelo** (a inclinação já é calculada do modelo) |
| `thread` | 1 = plano de corte pela rosca (0,4) | É o valor **conservador**: presumi-lo nunca superestima | **Neutra com aviso visível** ("corte pela rosca presumido") |

## Tabela por tipologia

Colunas: chave · classe automática anterior · **classe revisada** · pode vir do modelo · observação.

### Tipo 0 — Chapa de cisalhamento (39 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `a` | dimensão | obrigatória | não |  |
| `setback` | dimensão | obrigatória | não |  |
| `plateT` | dimensão | obrigatória | não |  |
| `weldLeg` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamDepth` | dimensão | obrigatória | sim: MemberLookup |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `rows` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `supType` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `skew` | neutro | obrigatória (proposta) | sim | ver seção 'Valores presumidos contra a segurança' |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 1 — Cantoneira dupla (38 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `angleFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `angleFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `gaugeWeb` | dimensão | obrigatória | não |  |
| `gaugeSupport` | dimensão | obrigatória | não |  |
| `webEnd` | dimensão | obrigatória | não |  |
| `supEdge` | dimensão | obrigatória | não |  |
| `angleT` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamDepth` | dimensão | obrigatória | sim: MemberLookup |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `rows` | geometria | obrigatória | não |  |
| `supType` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `skew` | neutro | obrigatória (proposta) | sim | ver seção 'Valores presumidos contra a segurança' |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 2 — Chapa de nó (gusset) (46 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `barFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `barFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `gFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `gFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `endLeg` | dimensão | obrigatória | não |  |
| `edgeLeg` | dimensão | obrigatória | não |  |
| `endG` | dimensão | obrigatória | não |  |
| `edgeG` | dimensão | obrigatória | não |  |
| `barArea` | dimensão | obrigatória | sim: MemberLookup |  |
| `legT` | dimensão | obrigatória | não |  |
| `ec` | dimensão | obrigatória | não |  |
| `gT` | dimensão | obrigatória | não |  |
| `gWidth` | dimensão | obrigatória | não |  |
| `freeL` | dimensão | obrigatória | não |  |
| `weldLeg` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `bars` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `weldAngle` | geometria | obrigatória | não |  |
| `supType` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `skew` | neutro | obrigatória (proposta) | sim | ver seção 'Valores presumidos contra a segurança' |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 3 — Emenda de viga (39 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `beamFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `beamFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `db` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `bfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tw` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamArea` | dimensão | obrigatória | sim: MemberLookup |  |
| `gap` | dimensão | obrigatória | não |  |
| `fPitch` | dimensão | obrigatória | não |  |
| `fGauge` | dimensão | obrigatória | não |  |
| `fEnd` | dimensão | obrigatória | não |  |
| `fEdge` | dimensão | obrigatória | não |  |
| `opW` | dimensão | obrigatória | não |  |
| `opT` | dimensão | obrigatória | não |  |
| `ipT` | dimensão | obrigatória | não |  |
| `ipW` | dimensão | obrigatória | não |  |
| `wPitch` | dimensão | obrigatória | não |  |
| `wGauge` | dimensão | obrigatória | não |  |
| `wEdgeH` | dimensão | obrigatória | não |  |
| `wEdgeV` | dimensão | obrigatória | não |  |
| `wpT` | dimensão | obrigatória | não |  |
| `fRows` | geometria | obrigatória | não |  |
| `fLines` | geometria | obrigatória | não |  |
| `wRows` | geometria | obrigatória | não |  |
| `wCols` | geometria | obrigatória | não |  |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 4 — Base de pilar (19 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `colFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `colFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `anchorFub` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `colD` | dimensão | obrigatória | sim: MemberLookup |  |
| `colBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `colTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `colTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `anchorD` | dimensão | obrigatória | não |  |
| `plateT` | dimensão | obrigatória | não |  |
| `blockN` | dimensão | obrigatória | não |  |
| `blockB` | dimensão | obrigatória | não |  |
| `weldLeg` | dimensão | obrigatória | não |  |
| `anchors` | geometria | obrigatória | não |  |
| `fck` | geometria | obrigatória | não | base de pilar: fck e μ obrigatórios |
| `gammaC` | geometria | neutra | não | γc: valor normativo, não depende do projeto |
| `mu` | geometria | obrigatória | não | base de pilar: fck e μ obrigatórios |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |

### Tipo 5 — Ligação tubular (CHS) (18 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `fy0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fu0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy1` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy2` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `d0` | dimensão | obrigatória | não |  |
| `t0` | dimensão | obrigatória | não |  |
| `d1` | dimensão | obrigatória | não |  |
| `t1` | dimensão | obrigatória | não |  |
| `d2` | dimensão | obrigatória | não |  |
| `t2` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `ecc` | dimensão | obrigatória | não |  |
| `th1` | geometria | obrigatória | não |  |
| `th2` | geometria | obrigatória | não |  |
| `overlap` | geometria | obrigatória | não |  |
| `kindT` | escolha | obrigatória | não | escolha que muda o cálculo |
| `braceKind` | escolha | obrigatória | não | escolha que muda o cálculo |
| `hidden` | escolha | obrigatória | não | escolha que muda o cálculo |

### Tipo 6 — Perfil formado a frio (NBR 14762) (36 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `fy1` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fu1` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy2` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fu2` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fub` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `t1` | dimensão | obrigatória | não |  |
| `t2` | dimensão | obrigatória | não |  |
| `d` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `end1` | dimensão | obrigatória | não |  |
| `end2` | dimensão | obrigatória | não |  |
| `edge` | dimensão | obrigatória | não |  |
| `dh` | dimensão | obrigatória | não |  |
| `dw` | dimensão | obrigatória | não |  |
| `tw` | dimensão | obrigatória | sim: MemberLookup |  |
| `leg` | dimensão | obrigatória | não |  |
| `lLong` | dimensão | obrigatória | não |  |
| `lTrans` | dimensão | obrigatória | não |  |
| `cRe` | dimensão | obrigatória | não |  |
| `cW1` | dimensão | obrigatória | não |  |
| `cW2` | dimensão | obrigatória | não |  |
| `cH` | dimensão | obrigatória | não |  |
| `memberNRd` | geometria | obrigatória | não |  |
| `n` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `planes` | geometria | obrigatória | não |  |
| `fss` | geometria | obrigatória | não |  |
| `fts` | geometria | obrigatória | não |  |
| `tens` | geometria | obrigatória | não |  |
| `fw` | geometria | obrigatória | não |  |
| `mode` | escolha | obrigatória | não | escolha que muda o cálculo |
| `cParallel` | escolha | obrigatória | não | escolha que muda o cálculo |
| `cTwo` | escolha | obrigatória | não | escolha que muda o cálculo |
| `cSalient` | escolha | obrigatória | não | escolha que muda o cálculo |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |

### Tipo 7 — Ligação rígida viga–pilar (chapa de extremidade) (45 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `beamFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `beamFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `firstRow` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `plateW` | dimensão | obrigatória | não |  |
| `plateT` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `bfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tw` | dimensão | obrigatória | sim: MemberLookup |  |
| `weldF` | dimensão | obrigatória | não |  |
| `weldW` | dimensão | obrigatória | não |  |
| `contT` | dimensão | obrigatória | não |  |
| `contW` | dimensão | obrigatória | não |  |
| `doubler` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `tRows` | geometria | obrigatória | não |  |
| `sRows` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `cont` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supType` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `bothSides` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `skew` | neutro | obrigatória (proposta) | sim | ver seção 'Valores presumidos contra a segurança' |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `supConfirmed` | neutro | neutra | não | apresentação/confirmação de interface |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 101 — Viga–viga soldada com tala simples de alma (28 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `plateH` | dimensão | obrigatória | não |  |
| `plateL` | dimensão | obrigatória | não |  |
| `weldWeb` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `copeC` | dimensão | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `weldEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |

### Tipo 102 — Viga–viga parafusada com tala simples de alma (44 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `a` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `copeC` | dimensão | obrigatória | não |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 103 — Viga–pilar parafusada com tala simples (alma do pilar) (43 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `a` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 104 — Viga–pilar parafusada com tala simples (mesa do pilar) (43 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `a` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 105 — Viga–pilar soldada com tala simples (alma do pilar) (27 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `plateH` | dimensão | obrigatória | não |  |
| `plateL` | dimensão | obrigatória | não |  |
| `weldWeb` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `weldEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |

### Tipo 106 — Viga–pilar soldada com tala simples (mesa do pilar) (27 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `plateH` | dimensão | obrigatória | não |  |
| `plateL` | dimensão | obrigatória | não |  |
| `weldWeb` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `weldEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |

### Tipo 111 — Viga–viga parafusada com dupla tala de alma (44 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `a` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `copeC` | dimensão | obrigatória | não |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 112 — Viga–viga soldada com dupla tala de alma (28 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `plateH` | dimensão | obrigatória | não |  |
| `plateL` | dimensão | obrigatória | não |  |
| `weldWeb` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `copeC` | dimensão | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `weldEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |

### Tipo 113 — Viga–pilar parafusada com dupla tala (mesa do pilar) (43 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `a` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 114 — Viga–pilar parafusada com dupla tala (alma do pilar) (43 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `a` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 115 — Viga–pilar soldada com dupla tala (mesa do pilar) (27 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `plateH` | dimensão | obrigatória | não |  |
| `plateL` | dimensão | obrigatória | não |  |
| `weldWeb` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `weldEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |

### Tipo 116 — Viga–pilar soldada com dupla tala (alma do pilar) (27 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `plateH` | dimensão | obrigatória | não |  |
| `plateL` | dimensão | obrigatória | não |  |
| `weldWeb` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `weldEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |

### Tipo 107 — Viga–pilar com chapa de extremidade flexível (mesa do pilar) (39 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `plateH` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `weldWeb` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `rows` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 108 — Viga–pilar com chapa de extremidade flexível (alma do pilar) (39 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `plateH` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `weldWeb` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `rows` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 161 — Ligação mista com pilar de apoio: chapa de extremidade de altura total (95 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFys` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmStudFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `plateH` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `weldWeb` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `cmD` | dimensão | obrigatória | não |  |
| `cmBf` | dimensão | obrigatória | não |  |
| `cmTf` | dimensão | obrigatória | não |  |
| `cmTw` | dimensão | obrigatória | não |  |
| `cmR` | dimensão | obrigatória | não |  |
| `cmA` | dimensão | obrigatória | não |  |
| `cmWeld` | dimensão | obrigatória | não |  |
| `cmTc` | dimensão | obrigatória | não |  |
| `cmHf` | dimensão | obrigatória | não |  |
| `cmRibW` | dimensão | obrigatória | não |  |
| `cmSpan` | dimensão | obrigatória | não |  |
| `cmLSpan` | dimensão | obrigatória | não |  |
| `cmRSpan` | dimensão | obrigatória | não |  |
| `cmLSp` | dimensão | obrigatória | não |  |
| `cmRSp` | dimensão | obrigatória | não |  |
| `cmPhi` | dimensão | obrigatória | não |  |
| `cmSbar` | dimensão | obrigatória | não |  |
| `cmY` | dimensão | obrigatória | não |  |
| `cmTrans` | dimensão | obrigatória | não |  |
| `cmStudD` | dimensão | obrigatória | não |  |
| `cmStudEmh` | dimensão | obrigatória | não |  |
| `cmSstud` | dimensão | obrigatória | não |  |
| `cmKr` | dimensão | obrigatória | não |  |
| `cmHa` | dimensão | obrigatória | não |  |
| `cmBc` | dimensão | obrigatória | não |  |
| `cmA1` | dimensão | obrigatória | não |  |
| `cmStiffA` | dimensão | obrigatória | não |  |
| `cmFw` | dimensão | obrigatória | não |  |
| `cmSpos` | dimensão | obrigatória | não |  |
| `rows` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `cmIa` | geometria | obrigatória | não |  |
| `cmFck` | geometria | obrigatória | não |  |
| `cmBars` | geometria | obrigatória | não |  |
| `cmEpsSu` | geometria | obrigatória | não |  |
| `cmStudRows` | geometria | obrigatória | não |  |
| `cmStudRib` | geometria | obrigatória | não |  |
| `cmN` | geometria | obrigatória | não |  |
| `cmBeta` | geometria | obrigatória | não |  |
| `cmMpos` | geometria | obrigatória | não |  |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `cmWelded` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmKind` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmStiff` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmCjp` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmLoad` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmShored` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 162 — Ligação mista com pilar de apoio: cantoneiras na alma e na mesa inferior (104 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `angleFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `angleFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFys` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmStudFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmAFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmAFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `gaugeWeb` | dimensão | obrigatória | não |  |
| `gaugeSupport` | dimensão | obrigatória | não |  |
| `webEnd` | dimensão | obrigatória | não |  |
| `supEdge` | dimensão | obrigatória | não |  |
| `angleT` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamDepth` | dimensão | obrigatória | sim: MemberLookup |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `cmD` | dimensão | obrigatória | não |  |
| `cmBf` | dimensão | obrigatória | não |  |
| `cmTf` | dimensão | obrigatória | não |  |
| `cmTw` | dimensão | obrigatória | não |  |
| `cmR` | dimensão | obrigatória | não |  |
| `cmA` | dimensão | obrigatória | não |  |
| `cmWeld` | dimensão | obrigatória | não |  |
| `cmTc` | dimensão | obrigatória | não |  |
| `cmHf` | dimensão | obrigatória | não |  |
| `cmRibW` | dimensão | obrigatória | não |  |
| `cmSpan` | dimensão | obrigatória | não |  |
| `cmLSpan` | dimensão | obrigatória | não |  |
| `cmRSpan` | dimensão | obrigatória | não |  |
| `cmLSp` | dimensão | obrigatória | não |  |
| `cmRSp` | dimensão | obrigatória | não |  |
| `cmPhi` | dimensão | obrigatória | não |  |
| `cmSbar` | dimensão | obrigatória | não |  |
| `cmY` | dimensão | obrigatória | não |  |
| `cmTrans` | dimensão | obrigatória | não |  |
| `cmStudD` | dimensão | obrigatória | não |  |
| `cmStudEmh` | dimensão | obrigatória | não |  |
| `cmSstud` | dimensão | obrigatória | não |  |
| `cmKr` | dimensão | obrigatória | não |  |
| `cmHa` | dimensão | obrigatória | não |  |
| `cmBc` | dimensão | obrigatória | não |  |
| `cmA1` | dimensão | obrigatória | não |  |
| `cmStiffA` | dimensão | obrigatória | não |  |
| `cmDb` | dimensão | obrigatória | não |  |
| `cmS` | dimensão | obrigatória | não |  |
| `cmGauge` | dimensão | obrigatória | não |  |
| `cmEnd` | dimensão | obrigatória | não |  |
| `cmLegH` | dimensão | obrigatória | não |  |
| `cmLegV` | dimensão | obrigatória | não |  |
| `cmT` | dimensão | obrigatória | não |  |
| `cmLever` | dimensão | obrigatória | não |  |
| `cmSpos` | dimensão | obrigatória | não |  |
| `rows` | geometria | obrigatória | não |  |
| `cmIa` | geometria | obrigatória | não |  |
| `cmFck` | geometria | obrigatória | não |  |
| `cmBars` | geometria | obrigatória | não |  |
| `cmEpsSu` | geometria | obrigatória | não |  |
| `cmStudRows` | geometria | obrigatória | não |  |
| `cmStudRib` | geometria | obrigatória | não |  |
| `cmN` | geometria | obrigatória | não |  |
| `cmRowsL` | geometria | obrigatória | não |  |
| `cmVBolts` | geometria | obrigatória | não |  |
| `cmBeta` | geometria | obrigatória | não |  |
| `cmMpos` | geometria | obrigatória | não |  |
| `supType` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `cmWelded` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmKind` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmStiff` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmLoad` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmShored` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `skew` | neutro | obrigatória (proposta) | sim | ver seção 'Valores presumidos contra a segurança' |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 163 — Ligação mista com viga de apoio: cantoneiras na alma e na mesa inferior (102 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `angleFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `angleFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFys` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmStudFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmAFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmAFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `gaugeWeb` | dimensão | obrigatória | não |  |
| `gaugeSupport` | dimensão | obrigatória | não |  |
| `webEnd` | dimensão | obrigatória | não |  |
| `supEdge` | dimensão | obrigatória | não |  |
| `angleT` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamDepth` | dimensão | obrigatória | sim: MemberLookup |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `cmD` | dimensão | obrigatória | não |  |
| `cmBf` | dimensão | obrigatória | não |  |
| `cmTf` | dimensão | obrigatória | não |  |
| `cmTw` | dimensão | obrigatória | não |  |
| `cmR` | dimensão | obrigatória | não |  |
| `cmA` | dimensão | obrigatória | não |  |
| `cmWeld` | dimensão | obrigatória | não |  |
| `cmTc` | dimensão | obrigatória | não |  |
| `cmHf` | dimensão | obrigatória | não |  |
| `cmRibW` | dimensão | obrigatória | não |  |
| `cmSpan` | dimensão | obrigatória | não |  |
| `cmLSpan` | dimensão | obrigatória | não |  |
| `cmRSpan` | dimensão | obrigatória | não |  |
| `cmLSp` | dimensão | obrigatória | não |  |
| `cmRSp` | dimensão | obrigatória | não |  |
| `cmPhi` | dimensão | obrigatória | não |  |
| `cmSbar` | dimensão | obrigatória | não |  |
| `cmY` | dimensão | obrigatória | não |  |
| `cmTrans` | dimensão | obrigatória | não |  |
| `cmStudD` | dimensão | obrigatória | não |  |
| `cmStudEmh` | dimensão | obrigatória | não |  |
| `cmSstud` | dimensão | obrigatória | não |  |
| `cmKr` | dimensão | obrigatória | não |  |
| `cmHa` | dimensão | obrigatória | não |  |
| `cmBc` | dimensão | obrigatória | não |  |
| `cmA1` | dimensão | obrigatória | não |  |
| `cmDb` | dimensão | obrigatória | não |  |
| `cmS` | dimensão | obrigatória | não |  |
| `cmGauge` | dimensão | obrigatória | não |  |
| `cmEnd` | dimensão | obrigatória | não |  |
| `cmLegH` | dimensão | obrigatória | não |  |
| `cmLegV` | dimensão | obrigatória | não |  |
| `cmT` | dimensão | obrigatória | não |  |
| `cmLever` | dimensão | obrigatória | não |  |
| `cmSpos` | dimensão | obrigatória | não |  |
| `rows` | geometria | obrigatória | não |  |
| `cmIa` | geometria | obrigatória | não |  |
| `cmFck` | geometria | obrigatória | não |  |
| `cmBars` | geometria | obrigatória | não |  |
| `cmEpsSu` | geometria | obrigatória | não |  |
| `cmStudRows` | geometria | obrigatória | não |  |
| `cmStudRib` | geometria | obrigatória | não |  |
| `cmN` | geometria | obrigatória | não |  |
| `cmRowsL` | geometria | obrigatória | não |  |
| `cmVBolts` | geometria | obrigatória | não |  |
| `cmBeta` | geometria | obrigatória | não |  |
| `cmMpos` | geometria | obrigatória | não |  |
| `supType` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `cmWelded` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmKind` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmLoad` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmShored` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `skew` | neutro | obrigatória (proposta) | sim | ver seção 'Valores presumidos contra a segurança' |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 164 — Ligação mista com pilar de apoio: chapa simples na alma e cantoneira na mesa inferior (111 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFys` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmStudFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmAFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmAFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `a` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `cmD` | dimensão | obrigatória | não |  |
| `cmBf` | dimensão | obrigatória | não |  |
| `cmTf` | dimensão | obrigatória | não |  |
| `cmTw` | dimensão | obrigatória | não |  |
| `cmR` | dimensão | obrigatória | não |  |
| `cmA` | dimensão | obrigatória | não |  |
| `cmWeld` | dimensão | obrigatória | não |  |
| `cmTc` | dimensão | obrigatória | não |  |
| `cmHf` | dimensão | obrigatória | não |  |
| `cmRibW` | dimensão | obrigatória | não |  |
| `cmSpan` | dimensão | obrigatória | não |  |
| `cmLSpan` | dimensão | obrigatória | não |  |
| `cmRSpan` | dimensão | obrigatória | não |  |
| `cmLSp` | dimensão | obrigatória | não |  |
| `cmRSp` | dimensão | obrigatória | não |  |
| `cmPhi` | dimensão | obrigatória | não |  |
| `cmSbar` | dimensão | obrigatória | não |  |
| `cmY` | dimensão | obrigatória | não |  |
| `cmTrans` | dimensão | obrigatória | não |  |
| `cmStudD` | dimensão | obrigatória | não |  |
| `cmStudEmh` | dimensão | obrigatória | não |  |
| `cmSstud` | dimensão | obrigatória | não |  |
| `cmKr` | dimensão | obrigatória | não |  |
| `cmHa` | dimensão | obrigatória | não |  |
| `cmBc` | dimensão | obrigatória | não |  |
| `cmA1` | dimensão | obrigatória | não |  |
| `cmStiffA` | dimensão | obrigatória | não |  |
| `cmDb` | dimensão | obrigatória | não |  |
| `cmS` | dimensão | obrigatória | não |  |
| `cmGauge` | dimensão | obrigatória | não |  |
| `cmEnd` | dimensão | obrigatória | não |  |
| `cmLegH` | dimensão | obrigatória | não |  |
| `cmLegV` | dimensão | obrigatória | não |  |
| `cmT` | dimensão | obrigatória | não |  |
| `cmLever` | dimensão | obrigatória | não |  |
| `cmSpos` | dimensão | obrigatória | não |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `cmIa` | geometria | obrigatória | não |  |
| `cmFck` | geometria | obrigatória | não |  |
| `cmBars` | geometria | obrigatória | não |  |
| `cmEpsSu` | geometria | obrigatória | não |  |
| `cmStudRows` | geometria | obrigatória | não |  |
| `cmStudRib` | geometria | obrigatória | não |  |
| `cmN` | geometria | obrigatória | não |  |
| `cmRowsL` | geometria | obrigatória | não |  |
| `cmVBolts` | geometria | obrigatória | não |  |
| `cmBeta` | geometria | obrigatória | não |  |
| `cmMpos` | geometria | obrigatória | não |  |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `cmWelded` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmKind` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmStiff` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmSlot` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmPre` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmLoad` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmShored` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 165 — Ligação mista com viga de apoio: chapa simples na alma e cantoneira na mesa inferior (110 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFys` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmStudFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmAFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmAFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `a` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `copeC` | dimensão | obrigatória | não |  |
| `cmD` | dimensão | obrigatória | não |  |
| `cmBf` | dimensão | obrigatória | não |  |
| `cmTf` | dimensão | obrigatória | não |  |
| `cmTw` | dimensão | obrigatória | não |  |
| `cmR` | dimensão | obrigatória | não |  |
| `cmA` | dimensão | obrigatória | não |  |
| `cmWeld` | dimensão | obrigatória | não |  |
| `cmTc` | dimensão | obrigatória | não |  |
| `cmHf` | dimensão | obrigatória | não |  |
| `cmRibW` | dimensão | obrigatória | não |  |
| `cmSpan` | dimensão | obrigatória | não |  |
| `cmLSpan` | dimensão | obrigatória | não |  |
| `cmRSpan` | dimensão | obrigatória | não |  |
| `cmLSp` | dimensão | obrigatória | não |  |
| `cmRSp` | dimensão | obrigatória | não |  |
| `cmPhi` | dimensão | obrigatória | não |  |
| `cmSbar` | dimensão | obrigatória | não |  |
| `cmY` | dimensão | obrigatória | não |  |
| `cmTrans` | dimensão | obrigatória | não |  |
| `cmStudD` | dimensão | obrigatória | não |  |
| `cmStudEmh` | dimensão | obrigatória | não |  |
| `cmSstud` | dimensão | obrigatória | não |  |
| `cmKr` | dimensão | obrigatória | não |  |
| `cmHa` | dimensão | obrigatória | não |  |
| `cmBc` | dimensão | obrigatória | não |  |
| `cmA1` | dimensão | obrigatória | não |  |
| `cmDb` | dimensão | obrigatória | não |  |
| `cmS` | dimensão | obrigatória | não |  |
| `cmGauge` | dimensão | obrigatória | não |  |
| `cmEnd` | dimensão | obrigatória | não |  |
| `cmLegH` | dimensão | obrigatória | não |  |
| `cmLegV` | dimensão | obrigatória | não |  |
| `cmT` | dimensão | obrigatória | não |  |
| `cmLever` | dimensão | obrigatória | não |  |
| `cmSpos` | dimensão | obrigatória | não |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `cmIa` | geometria | obrigatória | não |  |
| `cmFck` | geometria | obrigatória | não |  |
| `cmBars` | geometria | obrigatória | não |  |
| `cmEpsSu` | geometria | obrigatória | não |  |
| `cmStudRows` | geometria | obrigatória | não |  |
| `cmStudRib` | geometria | obrigatória | não |  |
| `cmN` | geometria | obrigatória | não |  |
| `cmRowsL` | geometria | obrigatória | não |  |
| `cmVBolts` | geometria | obrigatória | não |  |
| `cmBeta` | geometria | obrigatória | não |  |
| `cmMpos` | geometria | obrigatória | não |  |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `cmWelded` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmKind` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmSlot` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmPre` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmLoad` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmShored` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 166 — Ligação mista com pilar de apoio: cantoneira apenas na mesa inferior (66 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `cmFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFys` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmStudFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmAFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmAFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmD` | dimensão | obrigatória | não |  |
| `cmBf` | dimensão | obrigatória | não |  |
| `cmTf` | dimensão | obrigatória | não |  |
| `cmTw` | dimensão | obrigatória | não |  |
| `cmR` | dimensão | obrigatória | não |  |
| `cmA` | dimensão | obrigatória | não |  |
| `cmWeld` | dimensão | obrigatória | não |  |
| `cmTc` | dimensão | obrigatória | não |  |
| `cmHf` | dimensão | obrigatória | não |  |
| `cmRibW` | dimensão | obrigatória | não |  |
| `cmSpan` | dimensão | obrigatória | não |  |
| `cmLSpan` | dimensão | obrigatória | não |  |
| `cmRSpan` | dimensão | obrigatória | não |  |
| `cmLSp` | dimensão | obrigatória | não |  |
| `cmRSp` | dimensão | obrigatória | não |  |
| `cmPhi` | dimensão | obrigatória | não |  |
| `cmSbar` | dimensão | obrigatória | não |  |
| `cmY` | dimensão | obrigatória | não |  |
| `cmTrans` | dimensão | obrigatória | não |  |
| `cmStudD` | dimensão | obrigatória | não |  |
| `cmStudEmh` | dimensão | obrigatória | não |  |
| `cmSstud` | dimensão | obrigatória | não |  |
| `cmKr` | dimensão | obrigatória | não |  |
| `cmHa` | dimensão | obrigatória | não |  |
| `cmBc` | dimensão | obrigatória | não |  |
| `cmA1` | dimensão | obrigatória | não |  |
| `cmStiffA` | dimensão | obrigatória | não |  |
| `cmDb` | dimensão | obrigatória | não |  |
| `cmS` | dimensão | obrigatória | não |  |
| `cmGauge` | dimensão | obrigatória | não |  |
| `cmEnd` | dimensão | obrigatória | não |  |
| `cmLegH` | dimensão | obrigatória | não |  |
| `cmLegV` | dimensão | obrigatória | não |  |
| `cmT` | dimensão | obrigatória | não |  |
| `cmLever` | dimensão | obrigatória | não |  |
| `cmSpos` | dimensão | obrigatória | não |  |
| `cmIa` | geometria | obrigatória | não |  |
| `cmFck` | geometria | obrigatória | não |  |
| `cmBars` | geometria | obrigatória | não |  |
| `cmEpsSu` | geometria | obrigatória | não |  |
| `cmStudRows` | geometria | obrigatória | não |  |
| `cmStudRib` | geometria | obrigatória | não |  |
| `cmN` | geometria | obrigatória | não |  |
| `cmRowsL` | geometria | obrigatória | não |  |
| `cmVBolts` | geometria | obrigatória | não |  |
| `cmBeta` | geometria | obrigatória | não |  |
| `cmMpos` | geometria | obrigatória | não |  |
| `cmWelded` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmKind` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmStiff` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmLoad` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmShored` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 167 — Ligação mista com viga de apoio: cantoneira apenas na mesa inferior (64 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `cmFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmFys` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmStudFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmAFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmAFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `cmD` | dimensão | obrigatória | não |  |
| `cmBf` | dimensão | obrigatória | não |  |
| `cmTf` | dimensão | obrigatória | não |  |
| `cmTw` | dimensão | obrigatória | não |  |
| `cmR` | dimensão | obrigatória | não |  |
| `cmA` | dimensão | obrigatória | não |  |
| `cmWeld` | dimensão | obrigatória | não |  |
| `cmTc` | dimensão | obrigatória | não |  |
| `cmHf` | dimensão | obrigatória | não |  |
| `cmRibW` | dimensão | obrigatória | não |  |
| `cmSpan` | dimensão | obrigatória | não |  |
| `cmLSpan` | dimensão | obrigatória | não |  |
| `cmRSpan` | dimensão | obrigatória | não |  |
| `cmLSp` | dimensão | obrigatória | não |  |
| `cmRSp` | dimensão | obrigatória | não |  |
| `cmPhi` | dimensão | obrigatória | não |  |
| `cmSbar` | dimensão | obrigatória | não |  |
| `cmY` | dimensão | obrigatória | não |  |
| `cmTrans` | dimensão | obrigatória | não |  |
| `cmStudD` | dimensão | obrigatória | não |  |
| `cmStudEmh` | dimensão | obrigatória | não |  |
| `cmSstud` | dimensão | obrigatória | não |  |
| `cmKr` | dimensão | obrigatória | não |  |
| `cmHa` | dimensão | obrigatória | não |  |
| `cmBc` | dimensão | obrigatória | não |  |
| `cmA1` | dimensão | obrigatória | não |  |
| `cmDb` | dimensão | obrigatória | não |  |
| `cmS` | dimensão | obrigatória | não |  |
| `cmGauge` | dimensão | obrigatória | não |  |
| `cmEnd` | dimensão | obrigatória | não |  |
| `cmLegH` | dimensão | obrigatória | não |  |
| `cmLegV` | dimensão | obrigatória | não |  |
| `cmT` | dimensão | obrigatória | não |  |
| `cmLever` | dimensão | obrigatória | não |  |
| `cmSpos` | dimensão | obrigatória | não |  |
| `cmIa` | geometria | obrigatória | não |  |
| `cmFck` | geometria | obrigatória | não |  |
| `cmBars` | geometria | obrigatória | não |  |
| `cmEpsSu` | geometria | obrigatória | não |  |
| `cmStudRows` | geometria | obrigatória | não |  |
| `cmStudRib` | geometria | obrigatória | não |  |
| `cmN` | geometria | obrigatória | não |  |
| `cmRowsL` | geometria | obrigatória | não |  |
| `cmVBolts` | geometria | obrigatória | não |  |
| `cmBeta` | geometria | obrigatória | não |  |
| `cmMpos` | geometria | obrigatória | não |  |
| `cmWelded` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmKind` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmLoad` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cmShored` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 191 — Chapa ligada por pino – corte duplo (entre duas chapas) (21 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `pinFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `pinFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `plateB` | dimensão | obrigatória | não |  |
| `plateA` | dimensão | obrigatória | não |  |
| `pinD` | dimensão | obrigatória | não |  |
| `holeD` | dimensão | obrigatória | não |  |
| `otherT` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `rot` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `machined` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 192 — Chapa ligada por pino – corte simples (21 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `pinFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `pinFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateT` | dimensão | obrigatória | não |  |
| `plateB` | dimensão | obrigatória | não |  |
| `plateA` | dimensão | obrigatória | não |  |
| `pinD` | dimensão | obrigatória | não |  |
| `holeD` | dimensão | obrigatória | não |  |
| `otherT` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `rot` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `machined` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 148 — Viga–pilar com talas fora do nó (44 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `beamFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `beamFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `db` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `bfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tw` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamArea` | dimensão | obrigatória | sim: MemberLookup |  |
| `gap` | dimensão | obrigatória | não |  |
| `fPitch` | dimensão | obrigatória | não |  |
| `fGauge` | dimensão | obrigatória | não |  |
| `fEnd` | dimensão | obrigatória | não |  |
| `fEdge` | dimensão | obrigatória | não |  |
| `opW` | dimensão | obrigatória | não |  |
| `opT` | dimensão | obrigatória | não |  |
| `ipT` | dimensão | obrigatória | não |  |
| `ipW` | dimensão | obrigatória | não |  |
| `wPitch` | dimensão | obrigatória | não |  |
| `wGauge` | dimensão | obrigatória | não |  |
| `wEdgeH` | dimensão | obrigatória | não |  |
| `wEdgeV` | dimensão | obrigatória | não |  |
| `wpT` | dimensão | obrigatória | não |  |
| `outDist` | dimensão | obrigatória | não |  |
| `supWeldLegF` | dimensão | obrigatória | não |  |
| `supWeldLegW` | dimensão | obrigatória | não |  |
| `fRows` | geometria | obrigatória | não |  |
| `fLines` | geometria | obrigatória | não |  |
| `wRows` | geometria | obrigatória | não |  |
| `wCols` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `supWeldKind` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 152 — Viga–viga flexível com cantoneiras (38 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `angleFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `angleFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `gaugeWeb` | dimensão | obrigatória | não |  |
| `gaugeSupport` | dimensão | obrigatória | não |  |
| `webEnd` | dimensão | obrigatória | não |  |
| `supEdge` | dimensão | obrigatória | não |  |
| `angleT` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamDepth` | dimensão | obrigatória | sim: MemberLookup |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `rows` | geometria | obrigatória | não |  |
| `supType` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `skew` | neutro | obrigatória (proposta) | sim | ver seção 'Valores presumidos contra a segurança' |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 172 — Base de pilar rígida com chapa de enrijecimento (24 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `colFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `colFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `anchorFub` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `colD` | dimensão | obrigatória | sim: MemberLookup |  |
| `colBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `colTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `colTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `anchorD` | dimensão | obrigatória | não |  |
| `plateT` | dimensão | obrigatória | não |  |
| `blockN` | dimensão | obrigatória | não |  |
| `blockB` | dimensão | obrigatória | não |  |
| `weldLeg` | dimensão | obrigatória | não |  |
| `ribT` | dimensão | obrigatória | não |  |
| `ribH` | dimensão | obrigatória | não |  |
| `ribL` | dimensão | obrigatória | não |  |
| `ribW` | dimensão | obrigatória | não |  |
| `anchors` | geometria | obrigatória | não |  |
| `fck` | geometria | obrigatória | não | base de pilar: fck e μ obrigatórios |
| `gammaC` | geometria | neutra | não | γc: valor normativo, não depende do projeto |
| `mu` | geometria | obrigatória | não | base de pilar: fck e μ obrigatórios |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `ribs` | geometria | obrigatória | não |  |

### Tipo 173 — Base de pilar engastada (24 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `colFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `colFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `anchorFub` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `colD` | dimensão | obrigatória | sim: MemberLookup |  |
| `colBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `colTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `colTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `anchorD` | dimensão | obrigatória | não |  |
| `plateT` | dimensão | obrigatória | não |  |
| `blockN` | dimensão | obrigatória | não |  |
| `blockB` | dimensão | obrigatória | não |  |
| `weldLeg` | dimensão | obrigatória | não |  |
| `ribT` | dimensão | obrigatória | não |  |
| `ribH` | dimensão | obrigatória | não |  |
| `ribL` | dimensão | obrigatória | não |  |
| `ribW` | dimensão | obrigatória | não |  |
| `anchors` | geometria | obrigatória | não |  |
| `fck` | geometria | obrigatória | não | base de pilar: fck e μ obrigatórios |
| `gammaC` | geometria | neutra | não | γc: valor normativo, não depende do projeto |
| `mu` | geometria | obrigatória | não | base de pilar: fck e μ obrigatórios |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `ribs` | geometria | obrigatória | não |  |

### Tipo 143 — Viga–pilar rígida com perfis T (e tala de alma) (51 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `stF` | dimensão | obrigatória | não |  |
| `stT` | dimensão | obrigatória | não |  |
| `stW` | dimensão | obrigatória | não |  |
| `stPitch` | dimensão | obrigatória | não |  |
| `stGauge` | dimensão | obrigatória | não |  |
| `stB` | dimensão | obrigatória | não |  |
| `stA` | dimensão | obrigatória | não |  |
| `stBeamP` | dimensão | obrigatória | não |  |
| `stBeamE` | dimensão | obrigatória | não |  |
| `stBeamG` | dimensão | obrigatória | não |  |
| `plateT` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `a` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `doubler` | dimensão | obrigatória | não |  |
| `stCols` | geometria | obrigatória | não |  |
| `stRows` | geometria | obrigatória | não |  |
| `stBeam` | geometria | obrigatória | não |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `colN` | geometria | obrigatória | não |  |
| `colV` | geometria | obrigatória | não |  |
| `panelStiff` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `bothSides` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 144 — Viga–pilar soldada (mesas e alma) (18 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `flWeld` | dimensão | obrigatória | não |  |
| `webWeldLeg` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `doubler` | dimensão | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `colN` | geometria | obrigatória | não |  |
| `colV` | geometria | obrigatória | não |  |
| `flFillet` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `panelStiff` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `bothSides` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |

### Tipo 145 — Viga–pilar rígida com simples tala de alma (38 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `flWeld` | dimensão | obrigatória | não |  |
| `plateT` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `a` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `doubler` | dimensão | obrigatória | não |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `colN` | geometria | obrigatória | não |  |
| `colV` | geometria | obrigatória | não |  |
| `flFillet` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `panelStiff` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `bothSides` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 146 — Viga–pilar rígida com dupla tala de alma (38 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `webFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `flWeld` | dimensão | obrigatória | não |  |
| `plateT` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `edgeH` | dimensão | obrigatória | não |  |
| `a` | dimensão | obrigatória | não |  |
| `weldSup` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamBf` | dimensão | obrigatória | não |  |
| `beamTf` | dimensão | obrigatória | não |  |
| `webT` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamR` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `doubler` | dimensão | obrigatória | não |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `colN` | geometria | obrigatória | não |  |
| `colV` | geometria | obrigatória | não |  |
| `flFillet` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `panelStiff` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `bothSides` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 132 — Emenda de perfis à tração (chapas com cobrejuntas duplas) (27 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `barFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `barFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `covFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `covFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `area` | dimensão | obrigatória | não |  |
| `bw` | dimensão | obrigatória | não |  |
| `t` | dimensão | obrigatória | não |  |
| `covT` | dimensão | obrigatória | não |  |
| `covW` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `endD` | dimensão | obrigatória | não |  |
| `edgeD` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `covN` | geometria | obrigatória | não |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 137 — Emenda entre chapas (cobrejunta simples) (27 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `barFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `barFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `covFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `covFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `area` | dimensão | obrigatória | não |  |
| `bw` | dimensão | obrigatória | não |  |
| `t` | dimensão | obrigatória | não |  |
| `covT` | dimensão | obrigatória | não |  |
| `covW` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `endD` | dimensão | obrigatória | não |  |
| `edgeD` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `covN` | geometria | obrigatória | não |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 133 — Emenda entre cantoneiras (28 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `barFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `barFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `covFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `covFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `area` | dimensão | obrigatória | não |  |
| `bw` | dimensão | obrigatória | não |  |
| `t` | dimensão | obrigatória | não |  |
| `ec` | dimensão | obrigatória | não |  |
| `covT` | dimensão | obrigatória | não |  |
| `covW` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `endD` | dimensão | obrigatória | não |  |
| `edgeD` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `covN` | geometria | obrigatória | não |  |
| `rows` | geometria | obrigatória | não |  |
| `lines` | geometria | obrigatória | não |  |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 134 — Emenda entre tubos (chapas de extremidade parafusadas) (22 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `tubeFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `tubeFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `tubeD` | dimensão | obrigatória | não |  |
| `tubeT` | dimensão | obrigatória | não |  |
| `plateD` | dimensão | obrigatória | não |  |
| `plateT` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `bc` | dimensão | obrigatória | não |  |
| `weldLeg` | dimensão | obrigatória | não |  |
| `nb` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 135 — Emenda de vigas I com chapa de topo (38 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `beamFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `beamFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `firstRow` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `plateW` | dimensão | obrigatória | não |  |
| `plateT` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `bfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tw` | dimensão | obrigatória | sim: MemberLookup |  |
| `weldF` | dimensão | obrigatória | não |  |
| `weldW` | dimensão | obrigatória | não |  |
| `tRows` | geometria | obrigatória | não |  |
| `sRows` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `bothSides` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `skew` | neutro | obrigatória (proposta) | sim | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 147 — Viga–pilar flangeada fora do nó (43 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `beamFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `beamFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `outDist` | dimensão | obrigatória | não |  |
| `supWeldLegF` | dimensão | obrigatória | não |  |
| `supWeldLegW` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `pitch` | dimensão | obrigatória | não |  |
| `gauge` | dimensão | obrigatória | não |  |
| `firstRow` | dimensão | obrigatória | não |  |
| `edgeV` | dimensão | obrigatória | não |  |
| `plateW` | dimensão | obrigatória | não |  |
| `plateT` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `bfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tw` | dimensão | obrigatória | sim: MemberLookup |  |
| `weldF` | dimensão | obrigatória | não |  |
| `weldW` | dimensão | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `tRows` | geometria | obrigatória | não |  |
| `sRows` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `supWeldKind` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `bothSides` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `skew` | neutro | obrigatória (proposta) | sim | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 121 — Nó de treliça soldado: peças soldadas direto no banzo (50 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `b1fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b1fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b2fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b2fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b3fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b3fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b1area` | dimensão | obrigatória | não |  |
| `b1b` | dimensão | obrigatória | não |  |
| `b1t` | dimensão | obrigatória | não |  |
| `b1ec` | dimensão | obrigatória | não |  |
| `b1w` | dimensão | obrigatória | não |  |
| `b1lh` | dimensão | obrigatória | não |  |
| `b1lt` | dimensão | obrigatória | não |  |
| `b2area` | dimensão | obrigatória | não |  |
| `b2b` | dimensão | obrigatória | não |  |
| `b2t` | dimensão | obrigatória | não |  |
| `b2ec` | dimensão | obrigatória | não |  |
| `b2w` | dimensão | obrigatória | não |  |
| `b2lh` | dimensão | obrigatória | não |  |
| `b2lt` | dimensão | obrigatória | não |  |
| `b3area` | dimensão | obrigatória | não |  |
| `b3b` | dimensão | obrigatória | não |  |
| `b3t` | dimensão | obrigatória | não |  |
| `b3ec` | dimensão | obrigatória | não |  |
| `b3w` | dimensão | obrigatória | não |  |
| `b3lh` | dimensão | obrigatória | não |  |
| `b3lt` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `b1ang` | geometria | obrigatória | não |  |
| `b1n` | geometria | obrigatória | não |  |
| `b2ang` | geometria | obrigatória | não |  |
| `b2n` | geometria | obrigatória | não |  |
| `b3ang` | geometria | obrigatória | não |  |
| `b3n` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `b1on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b1right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b2on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b2right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b3on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b3right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |

### Tipo 122 — Nó de treliça soldado: gousset com solda de topo no banzo (58 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `b1fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b1fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b2fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b2fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b3fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b3fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `gFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `gFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b1area` | dimensão | obrigatória | não |  |
| `b1b` | dimensão | obrigatória | não |  |
| `b1t` | dimensão | obrigatória | não |  |
| `b1ec` | dimensão | obrigatória | não |  |
| `b1w` | dimensão | obrigatória | não |  |
| `b1lh` | dimensão | obrigatória | não |  |
| `b1lt` | dimensão | obrigatória | não |  |
| `b2area` | dimensão | obrigatória | não |  |
| `b2b` | dimensão | obrigatória | não |  |
| `b2t` | dimensão | obrigatória | não |  |
| `b2ec` | dimensão | obrigatória | não |  |
| `b2w` | dimensão | obrigatória | não |  |
| `b2lh` | dimensão | obrigatória | não |  |
| `b2lt` | dimensão | obrigatória | não |  |
| `b3area` | dimensão | obrigatória | não |  |
| `b3b` | dimensão | obrigatória | não |  |
| `b3t` | dimensão | obrigatória | não |  |
| `b3ec` | dimensão | obrigatória | não |  |
| `b3w` | dimensão | obrigatória | não |  |
| `b3lh` | dimensão | obrigatória | não |  |
| `b3lt` | dimensão | obrigatória | não |  |
| `gT` | dimensão | obrigatória | não |  |
| `gW` | dimensão | obrigatória | não |  |
| `gH` | dimensão | obrigatória | não |  |
| `freeL` | dimensão | obrigatória | não |  |
| `ex` | dimensão | obrigatória | não |  |
| `ey` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `b1ang` | geometria | obrigatória | não |  |
| `b1n` | geometria | obrigatória | não |  |
| `b2ang` | geometria | obrigatória | não |  |
| `b2n` | geometria | obrigatória | não |  |
| `b3ang` | geometria | obrigatória | não |  |
| `b3n` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `b1on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b1right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b2on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b2right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b3on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b3right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |

### Tipo 123 — Nó de treliça soldado: gousset com filetes no banzo (60 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `b1fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b1fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b2fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b2fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b3fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b3fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `gFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `gFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b1area` | dimensão | obrigatória | não |  |
| `b1b` | dimensão | obrigatória | não |  |
| `b1t` | dimensão | obrigatória | não |  |
| `b1ec` | dimensão | obrigatória | não |  |
| `b1w` | dimensão | obrigatória | não |  |
| `b1lh` | dimensão | obrigatória | não |  |
| `b1lt` | dimensão | obrigatória | não |  |
| `b2area` | dimensão | obrigatória | não |  |
| `b2b` | dimensão | obrigatória | não |  |
| `b2t` | dimensão | obrigatória | não |  |
| `b2ec` | dimensão | obrigatória | não |  |
| `b2w` | dimensão | obrigatória | não |  |
| `b2lh` | dimensão | obrigatória | não |  |
| `b2lt` | dimensão | obrigatória | não |  |
| `b3area` | dimensão | obrigatória | não |  |
| `b3b` | dimensão | obrigatória | não |  |
| `b3t` | dimensão | obrigatória | não |  |
| `b3ec` | dimensão | obrigatória | não |  |
| `b3w` | dimensão | obrigatória | não |  |
| `b3lh` | dimensão | obrigatória | não |  |
| `b3lt` | dimensão | obrigatória | não |  |
| `gT` | dimensão | obrigatória | não |  |
| `gW` | dimensão | obrigatória | não |  |
| `gH` | dimensão | obrigatória | não |  |
| `freeL` | dimensão | obrigatória | não |  |
| `cWeld` | dimensão | obrigatória | não |  |
| `ex` | dimensão | obrigatória | não |  |
| `ey` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `b1ang` | geometria | obrigatória | não |  |
| `b1n` | geometria | obrigatória | não |  |
| `b2ang` | geometria | obrigatória | não |  |
| `b2n` | geometria | obrigatória | não |  |
| `b3ang` | geometria | obrigatória | não |  |
| `b3n` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `b1on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b1right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b2on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b2right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b3on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b3right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `cFour` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |

### Tipo 124 — Nó de treliça parafusado: gousset com solda de topo no banzo (77 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `b1fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b1fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b2fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b2fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b3fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b3fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `gFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `gFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b1area` | dimensão | obrigatória | não |  |
| `b1b` | dimensão | obrigatória | não |  |
| `b1t` | dimensão | obrigatória | não |  |
| `b1ec` | dimensão | obrigatória | não |  |
| `b1pitch` | dimensão | obrigatória | não |  |
| `b1gauge` | dimensão | obrigatória | não |  |
| `b1end` | dimensão | obrigatória | não |  |
| `b1edge` | dimensão | obrigatória | não |  |
| `b2area` | dimensão | obrigatória | não |  |
| `b2b` | dimensão | obrigatória | não |  |
| `b2t` | dimensão | obrigatória | não |  |
| `b2ec` | dimensão | obrigatória | não |  |
| `b2pitch` | dimensão | obrigatória | não |  |
| `b2gauge` | dimensão | obrigatória | não |  |
| `b2end` | dimensão | obrigatória | não |  |
| `b2edge` | dimensão | obrigatória | não |  |
| `b3area` | dimensão | obrigatória | não |  |
| `b3b` | dimensão | obrigatória | não |  |
| `b3t` | dimensão | obrigatória | não |  |
| `b3ec` | dimensão | obrigatória | não |  |
| `b3pitch` | dimensão | obrigatória | não |  |
| `b3gauge` | dimensão | obrigatória | não |  |
| `b3end` | dimensão | obrigatória | não |  |
| `b3edge` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `gT` | dimensão | obrigatória | não |  |
| `gW` | dimensão | obrigatória | não |  |
| `gH` | dimensão | obrigatória | não |  |
| `freeL` | dimensão | obrigatória | não |  |
| `ex` | dimensão | obrigatória | não |  |
| `ey` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `b1ang` | geometria | obrigatória | não |  |
| `b1n` | geometria | obrigatória | não |  |
| `b1rows` | geometria | obrigatória | não |  |
| `b1lines` | geometria | obrigatória | não |  |
| `b2ang` | geometria | obrigatória | não |  |
| `b2n` | geometria | obrigatória | não |  |
| `b2rows` | geometria | obrigatória | não |  |
| `b2lines` | geometria | obrigatória | não |  |
| `b3ang` | geometria | obrigatória | não |  |
| `b3n` | geometria | obrigatória | não |  |
| `b3rows` | geometria | obrigatória | não |  |
| `b3lines` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `b1on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b1right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b2on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b2right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b3on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b3right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 125 — Nó de treliça parafusado: gousset parafusado ao banzo (80 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `b1fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b1fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b2fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b2fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b3fy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b3fu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `gFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `gFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `supFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `b1area` | dimensão | obrigatória | não |  |
| `b1b` | dimensão | obrigatória | não |  |
| `b1t` | dimensão | obrigatória | não |  |
| `b1ec` | dimensão | obrigatória | não |  |
| `b1pitch` | dimensão | obrigatória | não |  |
| `b1gauge` | dimensão | obrigatória | não |  |
| `b1end` | dimensão | obrigatória | não |  |
| `b1edge` | dimensão | obrigatória | não |  |
| `b2area` | dimensão | obrigatória | não |  |
| `b2b` | dimensão | obrigatória | não |  |
| `b2t` | dimensão | obrigatória | não |  |
| `b2ec` | dimensão | obrigatória | não |  |
| `b2pitch` | dimensão | obrigatória | não |  |
| `b2gauge` | dimensão | obrigatória | não |  |
| `b2end` | dimensão | obrigatória | não |  |
| `b2edge` | dimensão | obrigatória | não |  |
| `b3area` | dimensão | obrigatória | não |  |
| `b3b` | dimensão | obrigatória | não |  |
| `b3t` | dimensão | obrigatória | não |  |
| `b3ec` | dimensão | obrigatória | não |  |
| `b3pitch` | dimensão | obrigatória | não |  |
| `b3gauge` | dimensão | obrigatória | não |  |
| `b3end` | dimensão | obrigatória | não |  |
| `b3edge` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `gT` | dimensão | obrigatória | não |  |
| `gW` | dimensão | obrigatória | não |  |
| `gH` | dimensão | obrigatória | não |  |
| `freeL` | dimensão | obrigatória | não |  |
| `db` | dimensão | obrigatória | não |  |
| `cPitch` | dimensão | obrigatória | não |  |
| `ex` | dimensão | obrigatória | não |  |
| `ey` | dimensão | obrigatória | não |  |
| `supT` | dimensão | obrigatória | não |  |
| `supD` | dimensão | obrigatória | sim: MemberLookup |  |
| `supBf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTf` | dimensão | obrigatória | sim: MemberLookup |  |
| `supTw` | dimensão | obrigatória | sim: MemberLookup |  |
| `supR` | dimensão | obrigatória | sim: MemberLookup |  |
| `b1ang` | geometria | obrigatória | não |  |
| `b1n` | geometria | obrigatória | não |  |
| `b1rows` | geometria | obrigatória | não |  |
| `b1lines` | geometria | obrigatória | não |  |
| `b2ang` | geometria | obrigatória | não |  |
| `b2n` | geometria | obrigatória | não |  |
| `b2rows` | geometria | obrigatória | não |  |
| `b2lines` | geometria | obrigatória | não |  |
| `b3ang` | geometria | obrigatória | não |  |
| `b3n` | geometria | obrigatória | não |  |
| `b3rows` | geometria | obrigatória | não |  |
| `b3lines` | geometria | obrigatória | não |  |
| `cBolts` | geometria | obrigatória | não |  |
| `weldFw` | geometria | material (aço do projeto) | sim: padrão do projeto, com origem visível e aviso se ausente | resistência do eletrodo; não é geometria |
| `b1on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b1right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b2on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b2right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b3on` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `b3right` | escolha | obrigatória (a confirmar) | não | escolha com efeito no cálculo; confirmar uma a uma |
| `supEnd` | escolha | obrigatória | não | escolha que muda o cálculo |
| `thread` | neutro | neutra com aviso visível (proposta) | não | presumido: pela rosca (0,4): conservador |
| `supLb` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 181 — Reticulado tubular: diagonal–diagonal (18 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `fy0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fu0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy1` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy2` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `d0` | dimensão | obrigatória | não |  |
| `t0` | dimensão | obrigatória | não |  |
| `d1` | dimensão | obrigatória | não |  |
| `t1` | dimensão | obrigatória | não |  |
| `d2` | dimensão | obrigatória | não |  |
| `t2` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `ecc` | dimensão | obrigatória | não |  |
| `th1` | geometria | obrigatória | não |  |
| `th2` | geometria | obrigatória | não |  |
| `overlap` | geometria | obrigatória | não |  |
| `kindT` | escolha | obrigatória | não | escolha que muda o cálculo |
| `braceKind` | escolha | obrigatória | não | escolha que muda o cálculo |
| `hidden` | escolha | obrigatória | não | escolha que muda o cálculo |

### Tipo 182 — Reticulado tubular: diagonal–diagonal com afastamento (gap) (18 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `fy0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fu0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy1` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy2` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `d0` | dimensão | obrigatória | não |  |
| `t0` | dimensão | obrigatória | não |  |
| `d1` | dimensão | obrigatória | não |  |
| `t1` | dimensão | obrigatória | não |  |
| `d2` | dimensão | obrigatória | não |  |
| `t2` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `ecc` | dimensão | obrigatória | não |  |
| `th1` | geometria | obrigatória | não |  |
| `th2` | geometria | obrigatória | não |  |
| `overlap` | geometria | obrigatória | não |  |
| `kindT` | escolha | obrigatória | não | escolha que muda o cálculo |
| `braceKind` | escolha | obrigatória | não | escolha que muda o cálculo |
| `hidden` | escolha | obrigatória | não | escolha que muda o cálculo |

### Tipo 183 — Reticulado tubular: diagonal–diagonal com sobreposição (overlap) (18 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `fy0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fu0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy1` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy2` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `d0` | dimensão | obrigatória | não |  |
| `t0` | dimensão | obrigatória | não |  |
| `d1` | dimensão | obrigatória | não |  |
| `t1` | dimensão | obrigatória | não |  |
| `d2` | dimensão | obrigatória | não |  |
| `t2` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `ecc` | dimensão | obrigatória | não |  |
| `th1` | geometria | obrigatória | não |  |
| `th2` | geometria | obrigatória | não |  |
| `overlap` | geometria | obrigatória | não |  |
| `kindT` | escolha | obrigatória | não | escolha que muda o cálculo |
| `braceKind` | escolha | obrigatória | não | escolha que muda o cálculo |
| `hidden` | escolha | obrigatória | não | escolha que muda o cálculo |

### Tipo 184 — Reticulado tubular: diagonal–montante–diagonal (18 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `fy0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fu0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy1` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy2` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `d0` | dimensão | obrigatória | não |  |
| `t0` | dimensão | obrigatória | não |  |
| `d1` | dimensão | obrigatória | não |  |
| `t1` | dimensão | obrigatória | não |  |
| `d2` | dimensão | obrigatória | não |  |
| `t2` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `ecc` | dimensão | obrigatória | não |  |
| `th1` | geometria | obrigatória | não |  |
| `th2` | geometria | obrigatória | não |  |
| `overlap` | geometria | obrigatória | não |  |
| `kindT` | escolha | obrigatória | não | escolha que muda o cálculo |
| `braceKind` | escolha | obrigatória | não | escolha que muda o cálculo |
| `hidden` | escolha | obrigatória | não | escolha que muda o cálculo |

### Tipo 185 — Reticulado tubular: diagonal–diagonal (tipo knee) (18 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `fy0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fu0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy1` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy2` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `d0` | dimensão | obrigatória | não |  |
| `t0` | dimensão | obrigatória | não |  |
| `d1` | dimensão | obrigatória | não |  |
| `t1` | dimensão | obrigatória | não |  |
| `d2` | dimensão | obrigatória | não |  |
| `t2` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `ecc` | dimensão | obrigatória | não |  |
| `th1` | geometria | obrigatória | não |  |
| `th2` | geometria | obrigatória | não |  |
| `overlap` | geometria | obrigatória | não |  |
| `kindT` | escolha | obrigatória | não | escolha que muda o cálculo |
| `braceKind` | escolha | obrigatória | não | escolha que muda o cálculo |
| `hidden` | escolha | obrigatória | não | escolha que muda o cálculo |

### Tipo 186 — Reticulado tubular: diagonal–banzo (18 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `fy0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fu0` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy1` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `fy2` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `d0` | dimensão | obrigatória | não |  |
| `t0` | dimensão | obrigatória | não |  |
| `d1` | dimensão | obrigatória | não |  |
| `t1` | dimensão | obrigatória | não |  |
| `d2` | dimensão | obrigatória | não |  |
| `t2` | dimensão | obrigatória | não |  |
| `gap` | dimensão | obrigatória | não |  |
| `ecc` | dimensão | obrigatória | não |  |
| `th1` | geometria | obrigatória | não |  |
| `th2` | geometria | obrigatória | não |  |
| `overlap` | geometria | obrigatória | não |  |
| `kindT` | escolha | obrigatória | não | escolha que muda o cálculo |
| `braceKind` | escolha | obrigatória | não | escolha que muda o cálculo |
| `hidden` | escolha | obrigatória | não | escolha que muda o cálculo |

### Tipo 131 — Emenda entre perfis U (39 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `beamFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `beamFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `db` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `bfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tw` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamArea` | dimensão | obrigatória | sim: MemberLookup |  |
| `gap` | dimensão | obrigatória | não |  |
| `fPitch` | dimensão | obrigatória | não |  |
| `fGauge` | dimensão | obrigatória | não |  |
| `fEnd` | dimensão | obrigatória | não |  |
| `fEdge` | dimensão | obrigatória | não |  |
| `opW` | dimensão | obrigatória | não |  |
| `opT` | dimensão | obrigatória | não |  |
| `ipT` | dimensão | obrigatória | não |  |
| `ipW` | dimensão | obrigatória | não |  |
| `wPitch` | dimensão | obrigatória | não |  |
| `wGauge` | dimensão | obrigatória | não |  |
| `wEdgeH` | dimensão | obrigatória | não |  |
| `wEdgeV` | dimensão | obrigatória | não |  |
| `wpT` | dimensão | obrigatória | não |  |
| `fRows` | geometria | obrigatória | não |  |
| `fLines` | geometria | obrigatória | não |  |
| `wRows` | geometria | obrigatória | não |  |
| `wCols` | geometria | obrigatória | não |  |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

### Tipo 136 — Emenda de pilares (39 chaves)

| Chave | Antes | Revisada | Pode vir do modelo | Obs. |
|---|---|---|---|---|
| `beamFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `beamFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFy` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `plateFu` | aço | obrigatória | sim: aço da barra ou padrão do projeto |  |
| `db` | dimensão | obrigatória | não |  |
| `beamD` | dimensão | obrigatória | sim: MemberLookup |  |
| `bfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tfl` | dimensão | obrigatória | sim: MemberLookup |  |
| `tw` | dimensão | obrigatória | sim: MemberLookup |  |
| `beamArea` | dimensão | obrigatória | sim: MemberLookup |  |
| `gap` | dimensão | obrigatória | não |  |
| `fPitch` | dimensão | obrigatória | não |  |
| `fGauge` | dimensão | obrigatória | não |  |
| `fEnd` | dimensão | obrigatória | não |  |
| `fEdge` | dimensão | obrigatória | não |  |
| `opW` | dimensão | obrigatória | não |  |
| `opT` | dimensão | obrigatória | não |  |
| `ipT` | dimensão | obrigatória | não |  |
| `ipW` | dimensão | obrigatória | não |  |
| `wPitch` | dimensão | obrigatória | não |  |
| `wGauge` | dimensão | obrigatória | não |  |
| `wEdgeH` | dimensão | obrigatória | não |  |
| `wEdgeV` | dimensão | obrigatória | não |  |
| `wpT` | dimensão | obrigatória | não |  |
| `fRows` | geometria | obrigatória | não |  |
| `fLines` | geometria | obrigatória | não |  |
| `wRows` | geometria | obrigatória | não |  |
| `wCols` | geometria | obrigatória | não |  |
| `slip` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `slipClass` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fillers` | neutro | obrigatória (proposta) | não | ver seção 'Valores presumidos contra a segurança' |
| `fatOn` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCycles` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatRange` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatBolts` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPitch` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatPreload` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatStress` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |
| `fatCase` | neutro | neutra | não | valor presumido não altera o cálculo (opção b) |

## Impacto nos arquivos existentes

Método: leitura da seção `[CONNECTIONS]` de cada `.dat` do repositório (fora `ref_perfis`) e comparação das chaves gravadas com as obrigatórias da lista revisada, sem alterar nenhum arquivo. "Mudariam para Dados ausentes" = falta alguma chave obrigatória que o modelo não entrega; "usariam o modelo" = faltam só chaves que o modelo entrega (estado não muda, origem visível).

Os exemplos de distribuição (`dist/Structura/Examples/*.dat`) **não contêm ligações**; as ligações do repositório estão nos 9 projetos de `docs/architecture/joint_engine/visual/`.

| Projeto | Ligações | Mudariam para Dados ausentes | Usariam o modelo |
|---|---|---|---|
| `docs/architecture/joint_engine/visual/inc3_anteriores/fluxo_projeto.dat` | 1 | 0 | 0 |
| `docs/architecture/joint_engine/visual/inc4_anteriores/inc4_declarado_1fileira_projeto.dat` | 1 | 0 | 0 |
| `docs/architecture/joint_engine/visual/inc4_anteriores/inc4_sem_declaracao_projeto.dat` | 1 | 0 | 0 |
| `docs/architecture/joint_engine/visual/inc5_anteriores/inc5_atende_projeto.dat` | 1 | 0 | 0 |
| `docs/architecture/joint_engine/visual/inc5_anteriores/inc5_basico_projeto.dat` | 1 | 0 | 0 |
| `docs/architecture/joint_engine/visual/inc5_anteriores/inc5_declara_e_nao_projeto.dat` | 1 | 0 | 0 |
| `docs/architecture/joint_engine/visual/inc5_anteriores/inc5_emenda_projeto.dat` | 1 | 0 | 0 |
| `docs/architecture/joint_engine/visual/inc6_t143_projeto.dat` | 1 | 0 | 0 |
| `docs/architecture/joint_engine/visual/inc6_t147_projeto.dat` | 1 | 0 | 0 |
| **Total** | 9 | 0 | 0 |

