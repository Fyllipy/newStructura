# CBFEM — revisão de modelagem (Adendo 13)

Cada item: pergunta, fonte pública, o que o código faz, sensibilidade, decisão, o que muda se revertida. Só números e premissas.

## Tabela de fontes

| Assunto | Fonte adotada | Observação |
|---|---|---|
| Parafuso e solda (resistência) | ABNT NBR 8800:2024, 6.2 e 6.3 | |
| Classificação da ligação | NBR 8800:2024, 6.1.2 | |
| Efeito alavanca | NBR 8800:2024, 6.3.5, Fig. 15 | |
| Base de pilar no escopo | NBR 8800:2024, 6.7 | |
| Base de pilar fora do escopo | EN 1993-1-8, 6.2.4 a 6.2.6 | justificado por NBR 6.1.1.3 |
| Rigidez por componentes | EN 1993-1-8, Tab. 6.11 | a NBR remete (6.1.2.1) |
| Limite de 5 % de deformação plástica | EN 1993-1-5, Anexo C, e livro CBFEM | **a NBR não trata** |

## R1 — Apoio da base

**Pergunta:** qual a rigidez do apoio de concreto sob a placa?
**Fonte:** EN 1993-1-8, Tab. 6.11, k13 = Ec √(beff leff) / (1,275 E), com c = 1,25 tp (Nota 1).
**Código:** `templates/connection_templates.cpp`, `buildBasePlate`. Antes: apoio só em compressão com rigidez Ec/h e `h` obrigatório na entrada. Agora: `h` ausente = 1,275 √(beff leff), beff = min(tw + 2,5 tp, largura da placa); `h` informado prevalece; `rigidSupport` liga o plano rígido (penalidade do aço). Em tração o contato não transmite força.
**Sensibilidade:** `CASOS_REFERENCIA.md`, 1.7. Rigidez × 0,5 a plano rígido: 258,41 a 264,68 kN (2 %).
**Decisão (PROVISÓRIA):** k13 como padrão.
**Se revertida:** volta a exigir `h`; os casos com `h` informado não mudam.
**Defeito corrigido no caminho:** `buildBasePlate` caía (violação de acesso) se a lista de problemas do chamador já tivesse itens.
**Caso dentro da NBR 6.7:** feito (`CASOS_REFERENCIA.md`, 1.9): gerador `buildColumnBase` e campo `otherPlates` na carga (uma resultante sobre a seção de várias chapas; opcional no JSON; o teste do JSON foi escrito junto com o código, sem fase vermelha própria). T1 +49,7 % e T2 +50,6 % (depois do R3): **REPROVADO pelo lado inseguro**.
**Falta:** estudo de malha e dos coeficientes do chumbador A36 para esse caso; C3 e T3 (compressão com momento) entram na C1.

## S1(a) — Restrições lineares condensadas (Adendo 14)

**Fonte:** Cook et al., *Concepts and Applications of Finite Element Analysis* (transformação u = T q; K̃ = Tᵀ K T).
**Código:** `analysis.h` (`LinearConstraint`) e `analysis.cpp` (`Driver::forEachIndependent`). Sem cadeias; um dof é dependente em no máximo uma restrição; dependente não aceita valor imposto; força de vínculo em `AnalysisResult::constraintForce`; `internal` devolvido já condensado.
**Provas:** solução analítica com molas (erro < 1e-9); controle de deslocamento; contra elos rígidos por penalidade 1e8, diferença de 3,3e-5 no nó mestre. A protensão usa o mesmo caminho de montagem, mas não tem caso próprio com restrição.
**Falta:** (b) RBE3, (c) solda por restrição (R2), (d) malhas não coincidentes, (e) introdução da carga.

## R3 — Alongamento e rigidez do chumbador em tração

**Fonte:** EN 1993-1-8, Tab. 6.11: k10 = 1,6 As/Lb e k16 = 1,6 As/Lb (com alavanca) ou 2,0 As/Lb (sem), por fila de dois; Lb do parafuso = aperto + meia cabeça + meia porca; do chumbador = 8 d + argamassa + placa + arruela + meia porca. A alavanca no CBFEM é calculada pelo contato, então a rigidez física por haste é E As / Lb.
**Código (defeito):** `joint_analysis.cpp` usava 2 E As / Lb para todo parafuso de uma só chapa. Está certo no T-stub (meio modelo de duas mesas simétricas: cada mesa vê meio alongamento), **errado na base**, em que o chumbador alonga inteiro: ficava duas vezes mais rígido.
**Correção:** `BoltGroup::anchor` (opcional no JSON); `buildBasePlate` e `buildColumnBase` o ligam. T-stub, chapa de extremidade e emenda não mudam.

E As / Lb com As da rosca e Lb = 8 d + 30 mm (exemplo; E = 210 000):

| Haste | As (mm²) | Lb (mm) | E As / Lb (kN/mm) |
|---|---|---|---|
| M16 | 157 | 158 | 208,7 |
| M20 | 245 | 190 | 270,8 |
| M24 | 353 | 222 | 333,9 |
| M27 | 459 | 246 | 391,8 |
| M30 | 561 | 270 | 436,3 |

**Efeito:** base tp = 30: 258,98 → 254,18 kN (+59,6 % → +56,7 %, segue REPROVADA; registro do selo atualizado). T-stub tf = 10: inalterado. Sensibilidade da base à malha passou de 1,5 % para 5,6 % (3 mm: 241,71; 4 mm: 255,20).
**Se revertida:** volta o chumbador com o dobro da rigidez.

## R4 — Rigidez do parafuso ao cisalhamento

**Fonte:** EN 1993-1-8, Tab. 6.11, k11 = 16 nb d² fub / (E d_M16), fila de dois parafusos: por parafuso K = 8 d² fub / 16 mm (M16 8.8: 102,4 kN/mm).
**Código:** `joint_analysis.cpp`: `shearStiffness` ausente passa a usar esse valor (antes: FALTA INFORMAR); informado prevalece. A parcela de esmagamento (k12) não entra.
**Sensibilidade (emenda 2 × M16 8.8, manual 120,58 kN):** informado 200 kN/mm: 119,54 kN (inalterado); padrão k11: 117,63 kN (−2,4 %).
**Se revertida:** o campo volta a ser obrigatório.

## R5 — Tensão normal na garganta (modo comparação)

**Fonte:** EN 1993-1-8, 4.5.3.2(6): além da resultante, σ⊥ ≤ 0,9 fu / γM2, fu da parte mais fraca ligada.
**Código:** `weld.cpp`: segunda superfície |σ| ≤ 0,9 fu / γM2, com projeção exata (só o limite, só a resultante, ou o canto); `joint_analysis.cpp` a liga no modo comparação. Modo produto (NBR, Tabela 9) não muda.
**Provas:** no elemento: tração e compressão puras param em 259,2 MPa (fu 360, γ 1,25); cisalhamento puro inalterado; canto atende as duas.
**Sensibilidade:** os oito casos de referência do selo não mudaram (nenhum é governado pela tensão normal da solda).
**Se revertida:** só a resultante, como antes.

## R7 — Limite de 5 % para aços de maior resistência

**Fonte:** EN 1993-1-5, Anexo C, C.8(1) (nota), citado pelo livro CBFEM (a norma não está em `normas/`); livro CBFEM, 3.1: a resistência varia menos de 4 % com o limite entre 2 % e 8 % (ensaio numérico de ligação viga-pilar). A NBR 8800 não trata.
**Código:** `criterion.strainLimit` é entrada; os modelos usam 5 %.
**Decisão (PROVISÓRIA):** as fontes disponíveis não dão recomendação própria para aços de maior resistência. Fica configurável, padrão 5 %. Domínio verificado: fy de 235 e 355 MPa (casos de referência); outros valores de fy caem fora do domínio e a tela mostra INDICATIVO.
**Se revertida:** não se aplica (nenhum código mudou).

## R6 — Penalidade do contato

**Pergunta:** o resultado depende da rigidez de penalidade?
**Fonte:** o livro CBFEM, 3.3, recomenda o método da penalidade e diz que a rigidez é controlada por algoritmo do programa, **sem número**. A análise entregue pelo dono (Adendo 15) indica K = 0,1 E / t médio por unidade de área, isto é, 0,1 vez o nosso padrão.
**Código:** `joint_analysis.cpp:167` e `:186`: `penaltyFactor` × E × área / espessura; padrão 1.
**Sensibilidade** (diagnóstico `penalidade-comprimento`, relativo ao padrão):

| Modelo | ×0,1: resistência / rigidez inicial | ×10: resistência / rigidez inicial |
|---|---|---|
| T-stub tf10 | −1,43 % / −4,40 % | +0,30 % / +1,64 % |
| T-stub tf20 | −0,29 % / −1,21 % | +0,10 % / +0,24 % |
| Chapa de extremidade | −0,28 % / −1,51 % | +0,01 % / +0,36 % |
| Base (T-stub) tp30 | **−15,1 %** / 0,00 % | +1,23 % / 0,00 % |

**Decisão (PROVISÓRIA):** padrão mantido em 1. O contato representa superfícies que não se penetram, e ×10 muda no máximo 1,6 %; ×0,1 está fora desse patamar. A variação passa de 1e-3, por isso fica registrada. O valor 0,1 pode ser medido como alinhamento ao IDEA pelo campo já existente `penaltyFactor`.
**Se revertida:** os números da coluna ×0,1.

## R8 — Comprimento de barra na introdução da carga

**Pergunta:** quanto o comprimento da barra muda o momento resistente em momento puro?
**Fonte:** princípio de Saint-Venant; sem norma específica.
**Código:** borda carregada com ligação rígida (`joint_analysis.cpp`); não alterado.
**Sensibilidade** (chapa 100 × 10 em balanço, Mp = fy t h² / 4):

| Comprimento / altura | 0,5 | 1 | 2 | 4 | 8 |
|---|---|---|---|---|---|
| Mrd / Mp | 1,1311 | 1,0614 | 1,0575 | 1,0574 | 1,0574 |

**Decisão:** nenhum padrão alterado. A partir de 2 alturas o valor não muda (< 0,02 %). Com 1 altura, +0,4 %; com 0,5 altura, +7,0 %, para o lado inseguro. A troca dos elos rígidos é o item S1(e).
**Se revertida:** não se aplica (só medição).

## R9 — Classificação pela NBR

**Pergunta:** qual rigidez e quais limites no modo NBR?
**Fonte:** NBR 8800:2024, 6.1.2.1 e 6.1.2.2.
**Código:** `rigidity.cpp`, `classifyJoint` (já existia): Si = secante em 2/3 de Mj,Rd, sem η; rotulada ≤ 0,5 E Iv/Lv; rígida ≥ 25 E Iv/Lv só se Kv/Kp ≥ 0,1, senão semirrígida com a nota. η e o limite 8 existem só no modo comparação (EN). Teste em `rigidez-curva`.
**Mudança desta rodada:** a tela de Rigidez mostrava o código da classe em inglês e não mostrava as notas nem a rigidez global (`CbfemMainWindow.cpp`, `fillRigidity`).
**Sensibilidade:** não se aplica (regra normativa).

## R10 — Alavanca pela NBR (T-stub e chapa de extremidade)

**Pergunta:** o CBFEM em modo produto concorda com a NBR 6.3.5?
**Fonte:** NBR 8800:2024, 6.3.2.2, 6.3.3.1 e 6.3.5.4 (placa flexível).
**Como o manual foi obtido:** a norma dá a espessura mínima t para uma força por parafuso Ft0; inverteu-se por bisseção para achar o maior Ft0 com t exigido ≤ t (a = min(a; 1,25 b); Ft,Rd = 0,75 Ab fub / 1,35; γa1 = 1,10). Resistência da linha = 2 Ft0.
**Sensibilidade e resultado:** tabela em `CASOS_REFERENCIA.md`, 1.8.
**Quem governa:** a NBR. O CBFEM fica ABAIXO nos quatro casos (lado seguro). A NBR 6.3.5 usa fu da chapa na espessura mínima; o CBFEM escoa em fy com limite de 5 % de deformação.
**Decisão:** nenhum padrão do modo produto foi alterado.

## R2 — Solda ligada a vários nós (RBE3, Adendo 14 S1c)

**Pergunta:** ligar o lado da base da solda a vários nós, por interpolação, permite retirar a mola de rotação?
**Implementado como opção** `numerics.weldDistributed` (desligada): o ponto do cordão na face da base segue a média dos nós pelo trecho tributário (pesos pela integral das funções de forma), condensada sem penalidade.

| Caso (opção ligada, mola desligada) | Resistência, variação (limite 1e-4) | Rigidez inicial, variação (limite 5e-4) |
|---|---|---|
| T-stub tf 10 | 1,1e-6 | 3,3e-4 |
| T-stub tf 20 | 2,2e-5 | **7,8e-4 (passa do limite)** |
| T-stub tf 30 | 7,8e-7 | 4,9e-4 |
| My, haste em u = 15 | converge (fator 2,1555) | — |
| My, haste em u = 30 | **não converge** | — |

**Decisão:** pela regra do adendo, **parar e reportar**. A opção fica desligada e a mola continua sendo o padrão. A fonte do método é a descrição pública do CBFEM (elemento de solda ligado às chapas por restrições multiponto) e a interpolação RBE3 usual; referência bibliográfica a conferir.
**O que muda se revertida:** nada no padrão; só a opção deixa de existir.

## Contato entre chapas de malhas não coincidentes (Adendo 14 S1d)

Antes: sem nenhum par de nós coincidentes o caso era "LIMITE DO METODO". Agora cada nó da chapa **menor** é ligado ao ponto correspondente da maior por interpolação (RBE3, condensação exata), com a mesma regra de área de penalidade dos pares coincidentes (média das duas áreas tributárias).
**Verificação:** a chapa deslocada 0,001 mm dá rigidez 6,259e6 N/mm contra 6,25868e6 com nós coincidentes.
**Só entra quando não há nenhum par coincidente**, para não mudar os casos já validados. **Dívida:** com coincidência parcial, os nós sem par continuam ignorados (comportamento anterior).
**Parafuso entre chapas:** não tinha essa exigência (cabeça e porca se ligam à borda do furo de cada chapa); nada a mudar.

## Introdução de carga: borda condensada exatamente (Adendo 14 S1e / R8)

Opção `numerics.loadEdgeCondensed` (desligada): a borda carregada com momento ou resultante é presa ao nó mestre por restrição exata, com a mesma cinemática do elo rígido por penalidade.
**Medido no momento puro A2.1:** Mrd/Mp 1,057477 nos dois (variação 0,0000 %); rigidez inicial 8,81665e8 contra 8,81661e8.
**Conclusão:** a penalidade não é a causa dos 5,7 % acima de Mp; com as sondas já feitas (sem encruamento e limite 1 %: 1,0014), o excesso vem do encruamento e do limite de deformação. Padrão sem mudança.

## Flambagem linear (Adendo 14 S2)

(K + λ Kg) φ = 0, com Kg das tensões de membrana (elásticas) das cascas, gradientes de u, v e w; K com as restrições condensadas exatamente; iteração por subespaço em Eigen (sem ARPACK, MKL nem Spectra). `alphaCr` no `result.json` (por caso e do governante) e o 1º modo no VTU (`bucklingMode`). Abaixo de 15, só um aviso informativo; o resultado não muda.
**Validação:** placa apoiada comprimida (Timoshenko e Gere, k = 4), a/b = 1 e 2: 1,021 → 1,003 → 0,998 da teoria com 8, 16 e 32 elementos na largura. Ligação (chapa em balanço): 1,042 (controle de deslocamento) e 1,050 (carga no nó mestre) de Euler, entre a viga e a chapa larga.
**Aproximações:** a protensão fica fora (não cresce com o fator); parafusos, soldas e elos não têm rigidez geométrica; o contato vale o do estado de referência. **Custo:** 3 % num grupo de base de pilar.
