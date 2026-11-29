# Lista de equivalência da C4 — o que a ficha e o gerenciador já substituem

**Nenhuma janela antiga foi retirada e nenhuma será retirada sem a sua aprovação.** Legenda: ✔ feito e testado · ◐ parcial · ✖ ainda não existe na ficha/gerenciador (continua só na janela antiga).

Janelas atuais: **(A)** diálogo "Ligações do modelo" (`NodeConnectionsDialog`), **(B)** "Comportamento do nó" (`NodeBehaviorDialog`), **(C)** "Análise de Ligação"/gráfico M–θ (`JointAnalysisDialog`), **(D)** "Copiar ligações" (`ConnectionCopyPanel`), **(E)** calculadora avulsa (`ConnectionDialog`).
Novas: **(F)** ficha (`ConnectionSheet`), **(G)** gerenciador (`ConnectionManagerPanel`).

| # | Função atual | Janela hoje | Onde fica na nova interface | Estado | Teste / observação |
|---|---|---|---|---|---|
| 1 | Formulário das famílias legadas 0–7 | A | F (Geometria, edição): formulário gerado de `ConnectionService::fields(tipo)` | ◐ | Testado: chapa de extremidade e chapa de cisalhamento. **Não conferido família a família.** |
| 2 | Formulário das ~58 famílias do catálogo (inclui **viga–viga**, **base de pilar**, **nó de treliça/gousset**, **tubular**, emendas, mistas) | A | F (mesmo formulário genérico) | ✖ | Não testado nessas famílias; o diálogo antigo tem tratamentos próprios (ex.: banzo/diagonais da tubular, barras do nó de treliça, geometria do pilar à mão com confirmação). Precisa de teste por família antes de qualquer retirada. |
| 3 | Criar nova ligação ("Nova ligação…", escolha de tipologia, viga e extremidade) | A (e B → A) | — | ✖ | A ficha só abre ligações existentes. |
| 4 | **Editar a partir do nó** (editar a existente sem recriar) | hoje só cria e pergunta "Substituir?" | G: "Editar a partir do nó" → F em edição, **mesmo id** | ✔ | `editFromNodeOpensTheExistingConnectionInEditMode`, `editWithDraftApplyRevertAndUndo` (id mantido). O fluxo antigo (criar/substituir) em B/A continua existindo. |
| 5 | **Escolha da barra de apoio** ("Barra de apoio…", realce no modelo) | A | F: botão presente | ✖ | O botão está na ficha, mas **não está ligado no programa** (a escolha é um trecho local de `onCheckConnections`). Falta extrair e ligar. |
| 6 | Calculadora avulsa | A, E | — | ✖ | Nenhum comando na ficha/gerenciador. |
| 7 | "Propor mais leve que atende" | A | F (edição) | ◐ | Habilita/desabilita igual (bloqueada = desabilitada, `TestConnectionSheet::proposeLighterIsDisabledWhenBlocked`). **Igualdade numérica com a proposta do diálogo antigo não foi testada.** |
| 8 | Copiar ligações para outros nós | D (ribbon) | — | ✖ | Ribbon "Copiar ligações" continua. Grupos reprovada / não verificável / sem esforços não replicados. |
| 9 | Memorial (copiar) | A | F: aba Verificações + "Copiar memorial" | ✔ | Texto único (`ConnectionService::memorialText`): `c4_memorialCopyIsTheSharedServiceText`, `readModeHasTheFiveTabsAndTheSharedInformation`. |
| 10 | Excluir ligação | A | — | ✖ | Sem ação nem "desfazer devolve o mesmo id". |
| 11 | Substituir (trocar tipologia) | A, B | — | ✖ | Só existe no fluxo antigo. |
| 12 | Ir para a viga / selecionar no modelo | A | F e G ("Ir para no modelo") + seleção sincronizada | ✔ | `selectionIsSynchronizedBothWays`, `goToAndOpen…`. |
| 13 | Declarar sistema estrutural e contraventamento | B | — | ✖ | Continua só em B. |
| 14 | Gráfico M–θ, classificação e comparação com o requerido (duas direções) | B, C | F: abas Resposta mecânica e Classificação (**só texto**) | ◐ | Sem o gráfico e sem a tabela por sentido. B e C continuam necessárias. |
| 15 | "Usar as dimensões do modelo" em lote | A | G: botão em lote | ✔ | `batchModelDimensionsIsTheOnlyAction` (chamada); aplica dimensões e fy/fu. |
| 16 | "Usar as dimensões do modelo" por ligação | A | F | ✖ | Na ficha o campo divergente é só sinalizado. |
| 17 | Avisos de divergência/aço ao abrir o projeto | MainWindow | — (não muda) | ✔ | Inalterado. |
| 18 | Campos do modelo travados "— do modelo", fora do domínio sinalizado | A | F (edição) | ✔ | `modelFieldsAreLockedAndLiveValidationFlagsTheDomain`. A origem do aço ("padrão do projeto"/"aço da barra") **não** aparece na ficha. |
| 19 | Aço pré-definido da chapa (lista de aços), classe do parafuso, plano de corte pela rosca | A | F: classe do parafuso ✔; aço pré-definido ✖; rosca ✖ | ◐ | |
| 20 | "Usar 1 fileira" e aviso do limite de 6.3.5.4 | A | — | ✖ | |
| 21 | Desenho esquemático da ligação | A | — | ✖ | A ficha não tem o desenho. |
| 22 | Cabeçalho de esforços V, N, M | A | F: no memorial (V e N) | ◐ | M não está no memorial. |
| 23 | Verificar todas | A | G | ✔ | `verifyAllIsResistanceOnlyAndSelectionCompletesTheState`. |
| 24 | Estados, causa, "desatualizada", requerido separado | A | F (visão geral) e G | ✔ | `TestConnectionState`, `TestConnectionSheet`. |
| 25 | Regra para mudança do modelo durante a edição | — (novo) | F | ✔ | Bloqueia Aplicar; recarregar / continuar sobre a versão antiga; nada é gravado em silêncio (`modelChangeDuringEditBlocksApplyAndNeverWritesSilently`, `anotherConnectionOfTheSameNodeCountsAsAModelChange`). |

## Conclusão

**Nenhuma janela pode ser aposentada agora.** Pendências para qualquer aposentadoria: itens 2, 3, 5, 6, 8, 10, 11, 13, 14 (gráfico), 16, 20 e 21 (todos ✖), e completar os ◐ (1, 7, 14, 19, 22). Aguardo sua aprovação do que priorizar.
