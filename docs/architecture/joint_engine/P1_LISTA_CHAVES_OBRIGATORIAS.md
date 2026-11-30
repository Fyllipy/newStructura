# P1 — Lista de chaves OBRIGATÓRIAS por tipologia (para a sua revisão)

**Status: aguardando a sua aprovação. Nada foi implementado** (a P1 e a P11 param aqui, como você pediu).

Regra proposta (opção a): para a classe **dimensão / aço / geometria**, chave ausente no `.dat` = **NÃO VERIFICÁVEL "Dados ausentes"** (nenhum valor presumido). Para a classe **neutra** (opção b), vale o valor de hoje e a ausência só é avisada. As classes abaixo foram derivadas **automaticamente** de `ConnectionService::fields(tipo)` (todo o formulário da tipologia, `ConnectionCatalog::entries()` + 0–7): **revise cada linha**.

Classificação automática: **aço** = chave de fy/fu; **dimensão** = campo em mm; **geometria** = demais numéricos (contagens, fileiras, ângulos, razões); **escolha** = lista (o índice 0 vale hoje; proposta: tratar como obrigatória quando muda o cálculo, neutra quando é só apresentação); **neutro** = fadiga (`fat*`), `skew`, `bothSides`, `slip*`, `fillers`, `supLb`, `thread`, `supConfirmed`.


## Tipo 0 — Chapa de cisalhamento (39 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (16):** `db`, `pitch`, `edgeV`, `edgeH`, `a`, `setback`, `plateT`, `weldLeg`, `webT`, `beamDepth`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (2):** `rows`, `weldFw`
- **escolha (2):** `supType`, `supEnd`
- **neutro (13):** `slip`, `slipClass`, `fillers`, `skew`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 1 — Cantoneira dupla (38 chaves)

- **aço (6):** `angleFy`, `angleFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (16):** `db`, `pitch`, `edgeV`, `gaugeWeb`, `gaugeSupport`, `webEnd`, `supEdge`, `angleT`, `webT`, `beamDepth`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (1):** `rows`
- **escolha (2):** `supType`, `supEnd`
- **neutro (13):** `slip`, `slipClass`, `fillers`, `skew`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 2 — Chapa de nó (gusset) (46 chaves)

- **aço (6):** `barFy`, `barFu`, `gFy`, `gFu`, `supFy`, `supFu`
- **dimensão (20):** `db`, `pitch`, `gauge`, `endLeg`, `edgeLeg`, `endG`, `edgeG`, `barArea`, `legT`, `ec`, `gT`, `gWidth`, `freeL`, `weldLeg`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (5):** `rows`, `lines`, `bars`, `weldFw`, `weldAngle`
- **escolha (2):** `supType`, `supEnd`
- **neutro (13):** `slip`, `slipClass`, `fillers`, `skew`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 3 — Emenda de viga (39 chaves)

- **aço (4):** `beamFy`, `beamFu`, `plateFy`, `plateFu`
- **dimensão (20):** `db`, `beamD`, `bfl`, `tfl`, `tw`, `beamArea`, `gap`, `fPitch`, `fGauge`, `fEnd`, `fEdge`, `opW`, `opT`, `ipT`, `ipW`, `wPitch`, `wGauge`, `wEdgeH`, `wEdgeV`, `wpT`
- **geometria (4):** `fRows`, `fLines`, `wRows`, `wCols`
- **neutro (11):** `slip`, `slipClass`, `fillers`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 4 — Base de pilar (19 chaves)

- **aço (5):** `colFy`, `colFu`, `anchorFub`, `plateFy`, `plateFu`
- **dimensão (9):** `colD`, `colBf`, `colTw`, `colTf`, `anchorD`, `plateT`, `blockN`, `blockB`, `weldLeg`
- **geometria (5):** `anchors`, `fck`, `gammaC`, `mu`, `weldFw`

## Tipo 5 — Ligação tubular (CHS) (18 chaves)

- **aço (4):** `fy0`, `fu0`, `fy1`, `fy2`
- **dimensão (8):** `d0`, `t0`, `d1`, `t1`, `d2`, `t2`, `gap`, `ecc`
- **geometria (3):** `th1`, `th2`, `overlap`
- **escolha (3):** `kindT`, `braceKind`, `hidden`

## Tipo 6 — Perfil formado a frio (NBR 14762) (36 chaves)

- **aço (5):** `fy1`, `fu1`, `fy2`, `fu2`, `fub`
- **dimensão (18):** `t1`, `t2`, `d`, `pitch`, `gauge`, `end1`, `end2`, `edge`, `dh`, `dw`, `tw`, `leg`, `lLong`, `lTrans`, `cRe`, `cW1`, `cW2`, `cH`
- **geometria (8):** `memberNRd`, `n`, `lines`, `planes`, `fss`, `fts`, `tens`, `fw`
- **escolha (4):** `mode`, `cParallel`, `cTwo`, `cSalient`
- **neutro (1):** `thread`

## Tipo 7 — Ligação rígida viga–pilar (chapa de extremidade) (45 chaves)

- **aço (6):** `plateFy`, `plateFu`, `beamFy`, `beamFu`, `supFy`, `supFu`
- **dimensão (21):** `db`, `pitch`, `gauge`, `firstRow`, `edgeV`, `plateW`, `plateT`, `beamD`, `bfl`, `tfl`, `tw`, `weldF`, `weldW`, `contT`, `contW`, `doubler`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (3):** `tRows`, `sRows`, `weldFw`
- **escolha (3):** `cont`, `supType`, `supEnd`
- **neutro (12):** `bothSides`, `skew`, `supLb`, `supConfirmed`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 101 — Viga–viga soldada com tala simples de alma (28 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (18):** `plateT`, `plateH`, `plateL`, `weldWeb`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`, `copeC`
- **geometria (1):** `weldFw`
- **escolha (2):** `weldEnd`, `supEnd`
- **neutro (1):** `supLb`

## Tipo 102 — Viga–viga parafusada com tala simples de alma (44 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (21):** `plateT`, `db`, `pitch`, `gauge`, `edgeV`, `edgeH`, `a`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`, `copeC`
- **geometria (3):** `rows`, `lines`, `weldFw`
- **escolha (1):** `supEnd`
- **neutro (13):** `thread`, `supLb`, `slip`, `slipClass`, `fillers`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 103 — Viga–pilar parafusada com tala simples (alma do pilar) (43 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (20):** `plateT`, `db`, `pitch`, `gauge`, `edgeV`, `edgeH`, `a`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (3):** `rows`, `lines`, `weldFw`
- **escolha (1):** `supEnd`
- **neutro (13):** `thread`, `supLb`, `slip`, `slipClass`, `fillers`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 104 — Viga–pilar parafusada com tala simples (mesa do pilar) (43 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (20):** `plateT`, `db`, `pitch`, `gauge`, `edgeV`, `edgeH`, `a`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (3):** `rows`, `lines`, `weldFw`
- **escolha (1):** `supEnd`
- **neutro (13):** `thread`, `supLb`, `slip`, `slipClass`, `fillers`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 105 — Viga–pilar soldada com tala simples (alma do pilar) (27 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (17):** `plateT`, `plateH`, `plateL`, `weldWeb`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (1):** `weldFw`
- **escolha (2):** `weldEnd`, `supEnd`
- **neutro (1):** `supLb`

## Tipo 106 — Viga–pilar soldada com tala simples (mesa do pilar) (27 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (17):** `plateT`, `plateH`, `plateL`, `weldWeb`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (1):** `weldFw`
- **escolha (2):** `weldEnd`, `supEnd`
- **neutro (1):** `supLb`

## Tipo 111 — Viga–viga parafusada com dupla tala de alma (44 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (21):** `plateT`, `db`, `pitch`, `gauge`, `edgeV`, `edgeH`, `a`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`, `copeC`
- **geometria (3):** `rows`, `lines`, `weldFw`
- **escolha (1):** `supEnd`
- **neutro (13):** `thread`, `supLb`, `slip`, `slipClass`, `fillers`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 112 — Viga–viga soldada com dupla tala de alma (28 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (18):** `plateT`, `plateH`, `plateL`, `weldWeb`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`, `copeC`
- **geometria (1):** `weldFw`
- **escolha (2):** `weldEnd`, `supEnd`
- **neutro (1):** `supLb`

## Tipo 113 — Viga–pilar parafusada com dupla tala (mesa do pilar) (43 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (20):** `plateT`, `db`, `pitch`, `gauge`, `edgeV`, `edgeH`, `a`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (3):** `rows`, `lines`, `weldFw`
- **escolha (1):** `supEnd`
- **neutro (13):** `thread`, `supLb`, `slip`, `slipClass`, `fillers`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 114 — Viga–pilar parafusada com dupla tala (alma do pilar) (43 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (20):** `plateT`, `db`, `pitch`, `gauge`, `edgeV`, `edgeH`, `a`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (3):** `rows`, `lines`, `weldFw`
- **escolha (1):** `supEnd`
- **neutro (13):** `thread`, `supLb`, `slip`, `slipClass`, `fillers`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 115 — Viga–pilar soldada com dupla tala (mesa do pilar) (27 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (17):** `plateT`, `plateH`, `plateL`, `weldWeb`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (1):** `weldFw`
- **escolha (2):** `weldEnd`, `supEnd`
- **neutro (1):** `supLb`

## Tipo 116 — Viga–pilar soldada com dupla tala (alma do pilar) (27 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (17):** `plateT`, `plateH`, `plateL`, `weldWeb`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (1):** `weldFw`
- **escolha (2):** `weldEnd`, `supEnd`
- **neutro (1):** `supLb`

## Tipo 107 — Viga–pilar com chapa de extremidade flexível (mesa do pilar) (39 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (20):** `plateT`, `plateH`, `db`, `pitch`, `gauge`, `edgeV`, `edgeH`, `weldWeb`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (2):** `rows`, `weldFw`
- **escolha (1):** `supEnd`
- **neutro (10):** `thread`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 108 — Viga–pilar com chapa de extremidade flexível (alma do pilar) (39 chaves)

- **aço (6):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (20):** `plateT`, `plateH`, `db`, `pitch`, `gauge`, `edgeV`, `edgeH`, `weldWeb`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (2):** `rows`, `weldFw`
- **escolha (1):** `supEnd`
- **neutro (10):** `thread`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 161 — Ligação mista com pilar de apoio: chapa de extremidade de altura total (95 chaves)

- **aço (10):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`, `cmFy`, `cmFu`, `cmFys`, `cmStudFu`
- **dimensão (49):** `plateT`, `plateH`, `db`, `pitch`, `gauge`, `edgeV`, `edgeH`, `weldWeb`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`, `cmD`, `cmBf`, `cmTf`, `cmTw`, `cmR`, `cmA`, `cmWeld`, `cmTc`, `cmHf`, `cmRibW`, `cmSpan`, `cmLSpan`, `cmRSpan`, `cmLSp`, `cmRSp`, `cmPhi`, `cmSbar`, `cmY`, `cmTrans`, `cmStudD`, `cmStudEmh`, `cmSstud`, `cmKr`, `cmHa`, `cmBc`, `cmA1`, `cmStiffA`, `cmFw`, `cmSpos`
- **geometria (11):** `rows`, `weldFw`, `cmIa`, `cmFck`, `cmBars`, `cmEpsSu`, `cmStudRows`, `cmStudRib`, `cmN`, `cmBeta`, `cmMpos`
- **escolha (7):** `supEnd`, `cmWelded`, `cmKind`, `cmStiff`, `cmCjp`, `cmLoad`, `cmShored`
- **neutro (18):** `thread`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 162 — Ligação mista com pilar de apoio: cantoneiras na alma e na mesa inferior (104 chaves)

- **aço (12):** `angleFy`, `angleFu`, `webFy`, `webFu`, `supFy`, `supFu`, `cmFy`, `cmFu`, `cmFys`, `cmStudFu`, `cmAFy`, `cmAFu`
- **dimensão (52):** `db`, `pitch`, `edgeV`, `gaugeWeb`, `gaugeSupport`, `webEnd`, `supEdge`, `angleT`, `webT`, `beamDepth`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`, `cmD`, `cmBf`, `cmTf`, `cmTw`, `cmR`, `cmA`, `cmWeld`, `cmTc`, `cmHf`, `cmRibW`, `cmSpan`, `cmLSpan`, `cmRSpan`, `cmLSp`, `cmRSp`, `cmPhi`, `cmSbar`, `cmY`, `cmTrans`, `cmStudD`, `cmStudEmh`, `cmSstud`, `cmKr`, `cmHa`, `cmBc`, `cmA1`, `cmStiffA`, `cmDb`, `cmS`, `cmGauge`, `cmEnd`, `cmLegH`, `cmLegV`, `cmT`, `cmLever`, `cmSpos`
- **geometria (12):** `rows`, `cmIa`, `cmFck`, `cmBars`, `cmEpsSu`, `cmStudRows`, `cmStudRib`, `cmN`, `cmRowsL`, `cmVBolts`, `cmBeta`, `cmMpos`
- **escolha (7):** `supType`, `supEnd`, `cmWelded`, `cmKind`, `cmStiff`, `cmLoad`, `cmShored`
- **neutro (21):** `slip`, `slipClass`, `fillers`, `skew`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 163 — Ligação mista com viga de apoio: cantoneiras na alma e na mesa inferior (102 chaves)

- **aço (12):** `angleFy`, `angleFu`, `webFy`, `webFu`, `supFy`, `supFu`, `cmFy`, `cmFu`, `cmFys`, `cmStudFu`, `cmAFy`, `cmAFu`
- **dimensão (51):** `db`, `pitch`, `edgeV`, `gaugeWeb`, `gaugeSupport`, `webEnd`, `supEdge`, `angleT`, `webT`, `beamDepth`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`, `cmD`, `cmBf`, `cmTf`, `cmTw`, `cmR`, `cmA`, `cmWeld`, `cmTc`, `cmHf`, `cmRibW`, `cmSpan`, `cmLSpan`, `cmRSpan`, `cmLSp`, `cmRSp`, `cmPhi`, `cmSbar`, `cmY`, `cmTrans`, `cmStudD`, `cmStudEmh`, `cmSstud`, `cmKr`, `cmHa`, `cmBc`, `cmA1`, `cmDb`, `cmS`, `cmGauge`, `cmEnd`, `cmLegH`, `cmLegV`, `cmT`, `cmLever`, `cmSpos`
- **geometria (12):** `rows`, `cmIa`, `cmFck`, `cmBars`, `cmEpsSu`, `cmStudRows`, `cmStudRib`, `cmN`, `cmRowsL`, `cmVBolts`, `cmBeta`, `cmMpos`
- **escolha (6):** `supType`, `supEnd`, `cmWelded`, `cmKind`, `cmLoad`, `cmShored`
- **neutro (21):** `slip`, `slipClass`, `fillers`, `skew`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 164 — Ligação mista com pilar de apoio: chapa simples na alma e cantoneira na mesa inferior (111 chaves)

- **aço (12):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`, `cmFy`, `cmFu`, `cmFys`, `cmStudFu`, `cmAFy`, `cmAFu`
- **dimensão (56):** `plateT`, `db`, `pitch`, `gauge`, `edgeV`, `edgeH`, `a`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`, `cmD`, `cmBf`, `cmTf`, `cmTw`, `cmR`, `cmA`, `cmWeld`, `cmTc`, `cmHf`, `cmRibW`, `cmSpan`, `cmLSpan`, `cmRSpan`, `cmLSp`, `cmRSp`, `cmPhi`, `cmSbar`, `cmY`, `cmTrans`, `cmStudD`, `cmStudEmh`, `cmSstud`, `cmKr`, `cmHa`, `cmBc`, `cmA1`, `cmStiffA`, `cmDb`, `cmS`, `cmGauge`, `cmEnd`, `cmLegH`, `cmLegV`, `cmT`, `cmLever`, `cmSpos`
- **geometria (14):** `rows`, `lines`, `weldFw`, `cmIa`, `cmFck`, `cmBars`, `cmEpsSu`, `cmStudRows`, `cmStudRib`, `cmN`, `cmRowsL`, `cmVBolts`, `cmBeta`, `cmMpos`
- **escolha (8):** `supEnd`, `cmWelded`, `cmKind`, `cmStiff`, `cmSlot`, `cmPre`, `cmLoad`, `cmShored`
- **neutro (21):** `thread`, `supLb`, `slip`, `slipClass`, `fillers`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 165 — Ligação mista com viga de apoio: chapa simples na alma e cantoneira na mesa inferior (110 chaves)

- **aço (12):** `plateFy`, `plateFu`, `webFy`, `webFu`, `supFy`, `supFu`, `cmFy`, `cmFu`, `cmFys`, `cmStudFu`, `cmAFy`, `cmAFu`
- **dimensão (56):** `plateT`, `db`, `pitch`, `gauge`, `edgeV`, `edgeH`, `a`, `weldSup`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`, `copeC`, `cmD`, `cmBf`, `cmTf`, `cmTw`, `cmR`, `cmA`, `cmWeld`, `cmTc`, `cmHf`, `cmRibW`, `cmSpan`, `cmLSpan`, `cmRSpan`, `cmLSp`, `cmRSp`, `cmPhi`, `cmSbar`, `cmY`, `cmTrans`, `cmStudD`, `cmStudEmh`, `cmSstud`, `cmKr`, `cmHa`, `cmBc`, `cmA1`, `cmDb`, `cmS`, `cmGauge`, `cmEnd`, `cmLegH`, `cmLegV`, `cmT`, `cmLever`, `cmSpos`
- **geometria (14):** `rows`, `lines`, `weldFw`, `cmIa`, `cmFck`, `cmBars`, `cmEpsSu`, `cmStudRows`, `cmStudRib`, `cmN`, `cmRowsL`, `cmVBolts`, `cmBeta`, `cmMpos`
- **escolha (7):** `supEnd`, `cmWelded`, `cmKind`, `cmSlot`, `cmPre`, `cmLoad`, `cmShored`
- **neutro (21):** `thread`, `supLb`, `slip`, `slipClass`, `fillers`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 166 — Ligação mista com pilar de apoio: cantoneira apenas na mesa inferior (66 chaves)

- **aço (6):** `cmFy`, `cmFu`, `cmFys`, `cmStudFu`, `cmAFy`, `cmAFu`
- **dimensão (36):** `cmD`, `cmBf`, `cmTf`, `cmTw`, `cmR`, `cmA`, `cmWeld`, `cmTc`, `cmHf`, `cmRibW`, `cmSpan`, `cmLSpan`, `cmRSpan`, `cmLSp`, `cmRSp`, `cmPhi`, `cmSbar`, `cmY`, `cmTrans`, `cmStudD`, `cmStudEmh`, `cmSstud`, `cmKr`, `cmHa`, `cmBc`, `cmA1`, `cmStiffA`, `cmDb`, `cmS`, `cmGauge`, `cmEnd`, `cmLegH`, `cmLegV`, `cmT`, `cmLever`, `cmSpos`
- **geometria (11):** `cmIa`, `cmFck`, `cmBars`, `cmEpsSu`, `cmStudRows`, `cmStudRib`, `cmN`, `cmRowsL`, `cmVBolts`, `cmBeta`, `cmMpos`
- **escolha (5):** `cmWelded`, `cmKind`, `cmStiff`, `cmLoad`, `cmShored`
- **neutro (8):** `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 167 — Ligação mista com viga de apoio: cantoneira apenas na mesa inferior (64 chaves)

- **aço (6):** `cmFy`, `cmFu`, `cmFys`, `cmStudFu`, `cmAFy`, `cmAFu`
- **dimensão (35):** `cmD`, `cmBf`, `cmTf`, `cmTw`, `cmR`, `cmA`, `cmWeld`, `cmTc`, `cmHf`, `cmRibW`, `cmSpan`, `cmLSpan`, `cmRSpan`, `cmLSp`, `cmRSp`, `cmPhi`, `cmSbar`, `cmY`, `cmTrans`, `cmStudD`, `cmStudEmh`, `cmSstud`, `cmKr`, `cmHa`, `cmBc`, `cmA1`, `cmDb`, `cmS`, `cmGauge`, `cmEnd`, `cmLegH`, `cmLegV`, `cmT`, `cmLever`, `cmSpos`
- **geometria (11):** `cmIa`, `cmFck`, `cmBars`, `cmEpsSu`, `cmStudRows`, `cmStudRib`, `cmN`, `cmRowsL`, `cmVBolts`, `cmBeta`, `cmMpos`
- **escolha (4):** `cmWelded`, `cmKind`, `cmLoad`, `cmShored`
- **neutro (8):** `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 191 — Chapa ligada por pino – corte duplo (entre duas chapas) (21 chaves)

- **aço (4):** `plateFy`, `plateFu`, `pinFy`, `pinFu`
- **dimensão (7):** `plateT`, `plateB`, `plateA`, `pinD`, `holeD`, `otherT`, `gap`
- **escolha (2):** `rot`, `machined`
- **neutro (8):** `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 192 — Chapa ligada por pino – corte simples (21 chaves)

- **aço (4):** `plateFy`, `plateFu`, `pinFy`, `pinFu`
- **dimensão (7):** `plateT`, `plateB`, `plateA`, `pinD`, `holeD`, `otherT`, `gap`
- **escolha (2):** `rot`, `machined`
- **neutro (8):** `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 148 — Viga–pilar com talas fora do nó (44 chaves)

- **aço (4):** `beamFy`, `beamFu`, `plateFy`, `plateFu`
- **dimensão (23):** `db`, `beamD`, `bfl`, `tfl`, `tw`, `beamArea`, `gap`, `fPitch`, `fGauge`, `fEnd`, `fEdge`, `opW`, `opT`, `ipT`, `ipW`, `wPitch`, `wGauge`, `wEdgeH`, `wEdgeV`, `wpT`, `outDist`, `supWeldLegF`, `supWeldLegW`
- **geometria (5):** `fRows`, `fLines`, `wRows`, `wCols`, `weldFw`
- **escolha (1):** `supWeldKind`
- **neutro (11):** `slip`, `slipClass`, `fillers`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 152 — Viga–viga flexível com cantoneiras (38 chaves)

- **aço (6):** `angleFy`, `angleFu`, `webFy`, `webFu`, `supFy`, `supFu`
- **dimensão (16):** `db`, `pitch`, `edgeV`, `gaugeWeb`, `gaugeSupport`, `webEnd`, `supEdge`, `angleT`, `webT`, `beamDepth`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (1):** `rows`
- **escolha (2):** `supType`, `supEnd`
- **neutro (13):** `slip`, `slipClass`, `fillers`, `skew`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 172 — Base de pilar rígida com chapa de enrijecimento (24 chaves)

- **aço (5):** `colFy`, `colFu`, `anchorFub`, `plateFy`, `plateFu`
- **dimensão (13):** `colD`, `colBf`, `colTw`, `colTf`, `anchorD`, `plateT`, `blockN`, `blockB`, `weldLeg`, `ribT`, `ribH`, `ribL`, `ribW`
- **geometria (6):** `anchors`, `fck`, `gammaC`, `mu`, `weldFw`, `ribs`

## Tipo 173 — Base de pilar engastada (24 chaves)

- **aço (5):** `colFy`, `colFu`, `anchorFub`, `plateFy`, `plateFu`
- **dimensão (13):** `colD`, `colBf`, `colTw`, `colTf`, `anchorD`, `plateT`, `blockN`, `blockB`, `weldLeg`, `ribT`, `ribH`, `ribL`, `ribW`
- **geometria (6):** `anchors`, `fck`, `gammaC`, `mu`, `weldFw`, `ribs`

## Tipo 143 — Viga–pilar rígida com perfis T (e tala de alma) (51 chaves)

- **aço (6):** `plateFy`, `plateFu`, `plateFy`, `plateFu`, `webFy`, `webFu`
- **dimensão (25):** `stF`, `stT`, `stW`, `stPitch`, `stGauge`, `stB`, `stA`, `stBeamP`, `stBeamE`, `stBeamG`, `plateT`, `pitch`, `gauge`, `edgeV`, `edgeH`, `a`, `weldSup`, `db`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `doubler`
- **geometria (8):** `stCols`, `stRows`, `stBeam`, `rows`, `lines`, `weldFw`, `colN`, `colV`
- **escolha (1):** `panelStiff`
- **neutro (11):** `thread`, `bothSides`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 144 — Viga–pilar soldada (mesas e alma) (18 chaves)

- **aço (2):** `webFy`, `webFu`
- **dimensão (9):** `flWeld`, `webWeldLeg`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `doubler`
- **geometria (3):** `weldFw`, `colN`, `colV`
- **escolha (2):** `flFillet`, `panelStiff`
- **neutro (2):** `bothSides`, `supLb`

## Tipo 145 — Viga–pilar rígida com simples tala de alma (38 chaves)

- **aço (4):** `plateFy`, `plateFu`, `webFy`, `webFu`
- **dimensão (16):** `flWeld`, `plateT`, `pitch`, `gauge`, `edgeV`, `edgeH`, `a`, `weldSup`, `db`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `doubler`
- **geometria (5):** `rows`, `lines`, `weldFw`, `colN`, `colV`
- **escolha (2):** `flFillet`, `panelStiff`
- **neutro (11):** `thread`, `bothSides`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 146 — Viga–pilar rígida com dupla tala de alma (38 chaves)

- **aço (4):** `plateFy`, `plateFu`, `webFy`, `webFu`
- **dimensão (16):** `flWeld`, `plateT`, `pitch`, `gauge`, `edgeV`, `edgeH`, `a`, `weldSup`, `db`, `beamD`, `beamBf`, `beamTf`, `webT`, `beamR`, `gap`, `doubler`
- **geometria (5):** `rows`, `lines`, `weldFw`, `colN`, `colV`
- **escolha (2):** `flFillet`, `panelStiff`
- **neutro (11):** `thread`, `bothSides`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 132 — Emenda de perfis à tração (chapas com cobrejuntas duplas) (27 chaves)

- **aço (4):** `barFy`, `barFu`, `covFy`, `covFu`
- **dimensão (11):** `area`, `bw`, `t`, `covT`, `covW`, `db`, `pitch`, `gauge`, `endD`, `edgeD`, `gap`
- **geometria (3):** `covN`, `rows`, `lines`
- **neutro (9):** `thread`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 137 — Emenda entre chapas (cobrejunta simples) (27 chaves)

- **aço (4):** `barFy`, `barFu`, `covFy`, `covFu`
- **dimensão (11):** `area`, `bw`, `t`, `covT`, `covW`, `db`, `pitch`, `gauge`, `endD`, `edgeD`, `gap`
- **geometria (3):** `covN`, `rows`, `lines`
- **neutro (9):** `thread`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 133 — Emenda entre cantoneiras (28 chaves)

- **aço (4):** `barFy`, `barFu`, `covFy`, `covFu`
- **dimensão (12):** `area`, `bw`, `t`, `ec`, `covT`, `covW`, `db`, `pitch`, `gauge`, `endD`, `edgeD`, `gap`
- **geometria (3):** `covN`, `rows`, `lines`
- **neutro (9):** `thread`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 134 — Emenda entre tubos (chapas de extremidade parafusadas) (22 chaves)

- **aço (4):** `tubeFy`, `tubeFu`, `plateFy`, `plateFu`
- **dimensão (7):** `tubeD`, `tubeT`, `plateD`, `plateT`, `db`, `bc`, `weldLeg`
- **geometria (2):** `nb`, `weldFw`
- **neutro (9):** `thread`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 135 — Emenda de vigas I com chapa de topo (38 chaves)

- **aço (4):** `plateFy`, `plateFu`, `beamFy`, `beamFu`
- **dimensão (13):** `db`, `pitch`, `gauge`, `firstRow`, `edgeV`, `plateW`, `plateT`, `beamD`, `bfl`, `tfl`, `tw`, `weldF`, `weldW`
- **geometria (3):** `tRows`, `sRows`, `weldFw`
- **neutro (18):** `bothSides`, `skew`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 147 — Viga–pilar flangeada fora do nó (43 chaves)

- **aço (4):** `plateFy`, `plateFu`, `beamFy`, `beamFu`
- **dimensão (16):** `outDist`, `supWeldLegF`, `supWeldLegW`, `db`, `pitch`, `gauge`, `firstRow`, `edgeV`, `plateW`, `plateT`, `beamD`, `bfl`, `tfl`, `tw`, `weldF`, `weldW`
- **geometria (4):** `weldFw`, `tRows`, `sRows`, `weldFw`
- **escolha (1):** `supWeldKind`
- **neutro (18):** `bothSides`, `skew`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 121 — Nó de treliça soldado: peças soldadas direto no banzo (50 chaves)

- **aço (8):** `b1fy`, `b1fu`, `b2fy`, `b2fu`, `b3fy`, `b3fu`, `supFy`, `supFu`
- **dimensão (27):** `b1area`, `b1b`, `b1t`, `b1ec`, `b1w`, `b1lh`, `b1lt`, `b2area`, `b2b`, `b2t`, `b2ec`, `b2w`, `b2lh`, `b2lt`, `b3area`, `b3b`, `b3t`, `b3ec`, `b3w`, `b3lh`, `b3lt`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (7):** `b1ang`, `b1n`, `b2ang`, `b2n`, `b3ang`, `b3n`, `weldFw`
- **escolha (7):** `b1on`, `b1right`, `b2on`, `b2right`, `b3on`, `b3right`, `supEnd`
- **neutro (1):** `supLb`

## Tipo 122 — Nó de treliça soldado: gousset com solda de topo no banzo (58 chaves)

- **aço (10):** `b1fy`, `b1fu`, `b2fy`, `b2fu`, `b3fy`, `b3fu`, `gFy`, `gFu`, `supFy`, `supFu`
- **dimensão (33):** `b1area`, `b1b`, `b1t`, `b1ec`, `b1w`, `b1lh`, `b1lt`, `b2area`, `b2b`, `b2t`, `b2ec`, `b2w`, `b2lh`, `b2lt`, `b3area`, `b3b`, `b3t`, `b3ec`, `b3w`, `b3lh`, `b3lt`, `gT`, `gW`, `gH`, `freeL`, `ex`, `ey`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (7):** `b1ang`, `b1n`, `b2ang`, `b2n`, `b3ang`, `b3n`, `weldFw`
- **escolha (7):** `b1on`, `b1right`, `b2on`, `b2right`, `b3on`, `b3right`, `supEnd`
- **neutro (1):** `supLb`

## Tipo 123 — Nó de treliça soldado: gousset com filetes no banzo (60 chaves)

- **aço (10):** `b1fy`, `b1fu`, `b2fy`, `b2fu`, `b3fy`, `b3fu`, `gFy`, `gFu`, `supFy`, `supFu`
- **dimensão (34):** `b1area`, `b1b`, `b1t`, `b1ec`, `b1w`, `b1lh`, `b1lt`, `b2area`, `b2b`, `b2t`, `b2ec`, `b2w`, `b2lh`, `b2lt`, `b3area`, `b3b`, `b3t`, `b3ec`, `b3w`, `b3lh`, `b3lt`, `gT`, `gW`, `gH`, `freeL`, `cWeld`, `ex`, `ey`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (7):** `b1ang`, `b1n`, `b2ang`, `b2n`, `b3ang`, `b3n`, `weldFw`
- **escolha (8):** `b1on`, `b1right`, `b2on`, `b2right`, `b3on`, `b3right`, `cFour`, `supEnd`
- **neutro (1):** `supLb`

## Tipo 124 — Nó de treliça parafusado: gousset com solda de topo no banzo (77 chaves)

- **aço (10):** `b1fy`, `b1fu`, `b2fy`, `b2fu`, `b3fy`, `b3fu`, `gFy`, `gFu`, `supFy`, `supFu`
- **dimensão (37):** `b1area`, `b1b`, `b1t`, `b1ec`, `b1pitch`, `b1gauge`, `b1end`, `b1edge`, `b2area`, `b2b`, `b2t`, `b2ec`, `b2pitch`, `b2gauge`, `b2end`, `b2edge`, `b3area`, `b3b`, `b3t`, `b3ec`, `b3pitch`, `b3gauge`, `b3end`, `b3edge`, `db`, `gT`, `gW`, `gH`, `freeL`, `ex`, `ey`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (13):** `b1ang`, `b1n`, `b1rows`, `b1lines`, `b2ang`, `b2n`, `b2rows`, `b2lines`, `b3ang`, `b3n`, `b3rows`, `b3lines`, `weldFw`
- **escolha (7):** `b1on`, `b1right`, `b2on`, `b2right`, `b3on`, `b3right`, `supEnd`
- **neutro (10):** `thread`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 125 — Nó de treliça parafusado: gousset parafusado ao banzo (80 chaves)

- **aço (10):** `b1fy`, `b1fu`, `b2fy`, `b2fu`, `b3fy`, `b3fu`, `gFy`, `gFu`, `supFy`, `supFu`
- **dimensão (39):** `b1area`, `b1b`, `b1t`, `b1ec`, `b1pitch`, `b1gauge`, `b1end`, `b1edge`, `b2area`, `b2b`, `b2t`, `b2ec`, `b2pitch`, `b2gauge`, `b2end`, `b2edge`, `b3area`, `b3b`, `b3t`, `b3ec`, `b3pitch`, `b3gauge`, `b3end`, `b3edge`, `db`, `gT`, `gW`, `gH`, `freeL`, `db`, `cPitch`, `ex`, `ey`, `supT`, `supD`, `supBf`, `supTf`, `supTw`, `supR`
- **geometria (14):** `b1ang`, `b1n`, `b1rows`, `b1lines`, `b2ang`, `b2n`, `b2rows`, `b2lines`, `b3ang`, `b3n`, `b3rows`, `b3lines`, `cBolts`, `weldFw`
- **escolha (7):** `b1on`, `b1right`, `b2on`, `b2right`, `b3on`, `b3right`, `supEnd`
- **neutro (10):** `thread`, `supLb`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 181 — Reticulado tubular: diagonal–diagonal (18 chaves)

- **aço (4):** `fy0`, `fu0`, `fy1`, `fy2`
- **dimensão (8):** `d0`, `t0`, `d1`, `t1`, `d2`, `t2`, `gap`, `ecc`
- **geometria (3):** `th1`, `th2`, `overlap`
- **escolha (3):** `kindT`, `braceKind`, `hidden`

## Tipo 182 — Reticulado tubular: diagonal–diagonal com afastamento (gap) (18 chaves)

- **aço (4):** `fy0`, `fu0`, `fy1`, `fy2`
- **dimensão (8):** `d0`, `t0`, `d1`, `t1`, `d2`, `t2`, `gap`, `ecc`
- **geometria (3):** `th1`, `th2`, `overlap`
- **escolha (3):** `kindT`, `braceKind`, `hidden`

## Tipo 183 — Reticulado tubular: diagonal–diagonal com sobreposição (overlap) (18 chaves)

- **aço (4):** `fy0`, `fu0`, `fy1`, `fy2`
- **dimensão (8):** `d0`, `t0`, `d1`, `t1`, `d2`, `t2`, `gap`, `ecc`
- **geometria (3):** `th1`, `th2`, `overlap`
- **escolha (3):** `kindT`, `braceKind`, `hidden`

## Tipo 184 — Reticulado tubular: diagonal–montante–diagonal (18 chaves)

- **aço (4):** `fy0`, `fu0`, `fy1`, `fy2`
- **dimensão (8):** `d0`, `t0`, `d1`, `t1`, `d2`, `t2`, `gap`, `ecc`
- **geometria (3):** `th1`, `th2`, `overlap`
- **escolha (3):** `kindT`, `braceKind`, `hidden`

## Tipo 185 — Reticulado tubular: diagonal–diagonal (tipo knee) (18 chaves)

- **aço (4):** `fy0`, `fu0`, `fy1`, `fy2`
- **dimensão (8):** `d0`, `t0`, `d1`, `t1`, `d2`, `t2`, `gap`, `ecc`
- **geometria (3):** `th1`, `th2`, `overlap`
- **escolha (3):** `kindT`, `braceKind`, `hidden`

## Tipo 186 — Reticulado tubular: diagonal–banzo (18 chaves)

- **aço (4):** `fy0`, `fu0`, `fy1`, `fy2`
- **dimensão (8):** `d0`, `t0`, `d1`, `t1`, `d2`, `t2`, `gap`, `ecc`
- **geometria (3):** `th1`, `th2`, `overlap`
- **escolha (3):** `kindT`, `braceKind`, `hidden`

## Tipo 131 — Emenda entre perfis U (39 chaves)

- **aço (4):** `beamFy`, `beamFu`, `plateFy`, `plateFu`
- **dimensão (20):** `db`, `beamD`, `bfl`, `tfl`, `tw`, `beamArea`, `gap`, `fPitch`, `fGauge`, `fEnd`, `fEdge`, `opW`, `opT`, `ipT`, `ipW`, `wPitch`, `wGauge`, `wEdgeH`, `wEdgeV`, `wpT`
- **geometria (4):** `fRows`, `fLines`, `wRows`, `wCols`
- **neutro (11):** `slip`, `slipClass`, `fillers`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Tipo 136 — Emenda de pilares (39 chaves)

- **aço (4):** `beamFy`, `beamFu`, `plateFy`, `plateFu`
- **dimensão (20):** `db`, `beamD`, `bfl`, `tfl`, `tw`, `beamArea`, `gap`, `fPitch`, `fGauge`, `fEnd`, `fEdge`, `opW`, `opT`, `ipT`, `ipW`, `wPitch`, `wGauge`, `wEdgeH`, `wEdgeV`, `wpT`
- **geometria (4):** `fRows`, `fLines`, `wRows`, `wCols`
- **neutro (11):** `slip`, `slipClass`, `fillers`, `fatOn`, `fatCycles`, `fatRange`, `fatBolts`, `fatPitch`, `fatPreload`, `fatStress`, `fatCase`

## Totais (soma sobre as 58 tipologias)

- aço: 344
- dimensão: 1202
- geometria: 275
- escolha: 149
- neutro: 477

## O que você precisa decidir

1. A classificação de cada chave (principalmente **escolha** e **geometria**: contagem de parafusos/fileiras, ângulos).
2. Se `supConfirmed`/`supLb`/`thread` (hoje neutros) devem ser obrigatórios.
3. Para as chaves obrigatórias ausentes em `.dat` antigos, a mensagem "Dados ausentes" é a única consequência; **nenhum arquivo é alterado** (o `.dat` é preservado).
4. P11 (padrões que ficaram: `legT` 6,35, `t` 2,0, `bf≥150`, `tw` 6, barras do nó de treliça) acompanha esta lista: cada um é uma chave obrigatória (dimensão) ou um valor inicial de formulário (aceitável).
