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
**Caso dentro da NBR 6.7:** feito (`CASOS_REFERENCIA.md`, 1.9): gerador `buildColumnBase` e campo `otherPlates` na carga (uma resultante sobre a seção de várias chapas; opcional no JSON; o teste do JSON foi escrito junto com o código, sem fase vermelha própria). T1 +55,5 % e T2 +60,4 %: **REPROVADO pelo lado inseguro**.
**Falta:** estudo de malha e dos coeficientes do chumbador A36 para esse caso; C3 e T3 (compressão com momento) entram na C1.

## S1(a) — Restrições lineares condensadas (Adendo 14)

**Fonte:** Cook et al., *Concepts and Applications of Finite Element Analysis* (transformação u = T q; K̃ = Tᵀ K T).
**Código:** `analysis.h` (`LinearConstraint`) e `analysis.cpp` (`Driver::forEachIndependent`). Sem cadeias; um dof é dependente em no máximo uma restrição; dependente não aceita valor imposto; força de vínculo em `AnalysisResult::constraintForce`; `internal` devolvido já condensado.
**Provas:** solução analítica com molas (erro < 1e-9); controle de deslocamento; contra elos rígidos por penalidade 1e8, diferença de 3,3e-5 no nó mestre. A protensão usa o mesmo caminho de montagem, mas não tem caso próprio com restrição.
**Falta:** (b) RBE3, (c) solda por restrição (R2), (d) malhas não coincidentes, (e) introdução da carga.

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
