# Lista de equivalência da C4 — final da Fase 2

Legenda: ✔ feito e testado · ◐ parcial · ⏸ fica nas janelas atuais por decisão sua. **Nenhum item está "só na janela antiga", exceto os dois ⏸.**

Janelas: **(A)** diálogo "Ligações do modelo" (`NodeConnectionsDialog`; **retirado da interface** nesta rodada, código mantido sem acesso), **(B)** "Comportamento do nó", **(C)** gráfico M–θ, **(D)** "Copiar ligações", **(E)** calculadora avulsa. Novas: **(F)** ficha, **(G)** gerenciador.

| # | Função | Onde fica agora | Estado | Teste / observação |
|---|---|---|---|---|
| 1–2 | Formulário de todas as famílias (legadas 0–7 e catálogo: viga–viga, base de pilar, nó de treliça, tubular…) | F (edição) | ✔ | `everyFamilyOpensEditsAndVerifies`; **paridade** com A em 58 famílias (`parityBetweenSheetAndOldDialogForEveryFamily`): memorial, estado, lista de peças e proposta idênticos. |
| 3 | Criar nova ligação | G: "Nova ligação…" → seletor de tipologia com miniatura (o do A), seleção no modelo, extremidade e apoio (fluxo atual) → ficha em edição; "uma ligação por (nó, viga)" com "Substituir?" | ✔ | `deleteReplaceCopyAndCreateActions`, `oneConnectionPerNodeAndBeam`. O diálogo de seleção no modelo não é testado automaticamente. |
| 4 | Editar a partir do nó | G | ✔ | `editFromNodeOpensTheExistingConnectionInEditMode`. |
| 5 | Barra de apoio | F | ✔ | `chooseSupportOn` compartilhado. |
| 6 | Calculadora avulsa | ⏸ janela própria; botão "Calculadora avulsa…" no gerenciador (antes só no A) | ⏸ | |
| 7 | Propor mais leve | F | ✔ | Igualdade com A na paridade (58 famílias). |
| 8 | Copiar ligações | G: "Copiar ligações…" abre D; "Copiar memorial das selecionadas" | ◐ | D continua como janela própria (não é o diálogo A). |
| 9 | Memorial | F e G (lote) | ✔ | Texto único; resistência e requerido separados. |
| 10 | Excluir / desfazer exclusão | G (uma ou em lote) | ✔ | Mesmo id; entra no desfazer do programa. |
| 11 | Substituir tipologia | G | ✔ | Id herdado. |
| 12 | Ir para a viga / seleção sincronizada | F, G, marcas no 3D | ✔ | |
| 13 | Declarar sistema e contraventamento | ⏸ B | ⏸ | |
| 14 | Gráfico M–θ, classificação e requerido | F (gráfico compartilhado `MechanicalCurveWidget`, abas Resposta mecânica e Classificação) | ✔ | `d2_mechanicalChartIsInTheSheet`. B continua com a janela do nó. |
| 15–16 | Usar as dimensões do modelo | F (por ligação), G (todas e selecionadas) | ✔ | |
| 17 | Avisos ao abrir | MainWindow | ✔ | |
| 18 | Campos do modelo travados, domínio sinalizado | F | ✔ | |
| 19–20 | Aço pré-definido, rosca, "Usar 1 fileira" | F | ✔ | `d2_presetSteelThreadAndOneRowAreInTheSheet`. |
| 21 | Desenho esquemático | F | ✔ | |
| 22 | V, N, M | F e memorial | ✔ | |
| 23 | Verificar todas | G | ✔ | 1.000 em 0,24 s. |
| 24–25 | Estados, causa, desatualizada, mudança do modelo | F e G | ✔ | |
| 26 | Marcas no 3D com símbolo, dica, clique e duplo clique; lote | G + 3D | ✔ (contrato) | `TestConnectionMarks`; **a projeção no VTK não foi verificada visualmente**. |

## Conclusão

Os critérios de aposentadoria foram atendidos (paridade 58/58, lista sem "só na janela antiga" além de calculadora e "Declarar sistema", ctest verde). O diálogo antigo foi **retirado do ribbon e dos menus**; o código permanece, sem acesso pela interface, num único commit reversível.
