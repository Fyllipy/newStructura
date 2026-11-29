# Lista de equivalência da C4 — o que a ficha e o gerenciador já substituem

**Nenhuma janela antiga foi retirada. A ficha convive com o diálogo antigo; nada será retirado sem a sua aprovação.** Legenda: ✔ feito e testado · ◐ parcial · ✖ ainda não existe na ficha/gerenciador (continua só na janela antiga) · ⏸ fica nas janelas atuais por decisão sua.

Janelas atuais: **(A)** diálogo "Ligações do modelo", **(B)** "Comportamento do nó", **(C)** "Análise de Ligação"/gráfico M–θ, **(D)** "Copiar ligações", **(E)** calculadora avulsa. Novas: **(F)** ficha, **(G)** gerenciador. Atualizada na rodada 3.

| # | Função atual | Janela hoje | Onde fica | Estado | Teste / observação |
|---|---|---|---|---|---|
| 1 | Formulário das famílias legadas 0–7 | A | F (edição, formulário gerado de `fields(tipo)`) | ◐ | `everyFamilyOpensEditsAndVerifies`: cada família abre, mostra todos os campos, edita e aplica com o mesmo id. **Não replica** os recursos próprios do diálogo (itens 19–20). |
| 2 | Formulário das ~58 famílias do catálogo (**viga–viga**, **base de pilar**, **nó de treliça**, **tubular**, emendas, mistas) | A | F | ◐ | Mesmo teste, em todo o catálogo (inclui as quatro famílias pedidas). Teste **genérico**: não confere a resistência numérica de cada família na ficha (a ficha chama o mesmo `ConnectionService`). |
| 3 | Criar nova ligação | A (e B → A) | G: "Nova ligação…" abre o diálogo de ligações | ◐ | A criação continua **no diálogo antigo**; a ficha só edita existentes. |
| 4 | Editar a partir do nó | — (só criava e perguntava "Substituir?") | G: "Editar a partir do nó" → F em edição, mesmo id | ✔ | `editFromNodeOpensTheExistingConnectionInEditMode`. |
| 5 | Escolha da barra de apoio ("Barra de apoio…", realce no modelo) | A | F (edição, desfazível) | ✔ | Trecho extraído de `onCheckConnections` para `MainWindow::chooseSupportOn` (A e F usam o mesmo). Teste: `supportChoiceAndModelDimensionsPerConnection` (callback); a janela de escolha em si não é testada automaticamente. |
| 6 | Calculadora avulsa | A, E | ⏸ fica nas janelas atuais | ⏸ | Decisão sua. |
| 7 | "Propor mais leve que atende" | A | F (edição) | ✔ | `proposalEqualsTheOldDialogProposal`: mesma proposta (valores e parafuso) que o diálogo antigo, para chapa de cisalhamento; bloqueada = desabilitada. |
| 8 | Copiar ligações para outros nós | D (ribbon) | G: "Copiar ligações…" abre o fluxo existente | ◐ | Mesmo fluxo (D); grupos reprovada / não verificável / sem esforços continuam os de D. |
| 9 | Memorial (copiar) | A | F: aba Verificações + "Copiar memorial" | ✔ | Texto único (`ConnectionService::memorialText`), com resistência e requerido separados e V, N, M. |
| 10 | Excluir ligação | A | G: "Excluir…" + "Desfazer exclusão" | ✔ | `deleteReplaceCopyAndCreateActions`: confirma; desfazer devolve o **mesmo id** e a posição. |
| 11 | Substituir (trocar tipologia) | A, B | G: "Substituir tipologia…" | ✔ | Confirma dizendo o que se descarta e o que se mantém; **id herdado**. |
| 12 | Ir para a viga / selecionar no modelo | A | F e G + seleção sincronizada | ✔ | `selectionIsSynchronizedBothWays`. |
| 13 | Declarar sistema estrutural e contraventamento | B | ⏸ fica nas janelas atuais | ⏸ | Decisão sua. |
| 14 | Gráfico M–θ, classificação e comparação com o requerido (dois sentidos) | B, C | F: abas Resposta mecânica e Classificação (**só texto**) | ◐ | **O gráfico da resposta mecânica não está na ficha** (o widget do gráfico é interno ao diálogo B e ainda não foi extraído). B e C continuam necessárias. |
| 15 | "Usar as dimensões do modelo" em lote | A | G | ✔ | Aplica dimensões e fy/fu. |
| 16 | "Usar as dimensões do modelo" por ligação | A | F (edição, desfazível) | ✔ | `supportChoiceAndModelDimensionsPerConnection`. |
| 17 | Avisos de divergência/aço ao abrir o projeto | MainWindow | inalterado | ✔ | |
| 18 | Campos do modelo travados "— do modelo", fora do domínio sinalizado | A | F | ✔ | A origem do aço ("padrão do projeto"/"aço da barra") **não** aparece na ficha. |
| 19 | Aço pré-definido da chapa, plano de corte pela rosca | A | F | ✖ | Classe do parafuso ✔; lista de aços e "plano passa pela rosca" não. |
| 20 | "Usar 1 fileira" e aviso do limite de 6.3.5.4 | A | F | ✖ | |
| 21 | Desenho esquemático | A | F: Visão geral | ✔ | Mesmo `ConnectionPreview`; perfil incompatível mostra o aviso no lugar. |
| 22 | Cabeçalho de esforços V, N, M | A | F (Visão geral) e memorial | ✔ | `readModeHasTheFiveTabsAndTheSharedInformation`, `memorialSeparatesResistanceAndRequirement`. |
| 23 | Verificar todas | A | G | ✔ | |
| 24 | Estados, causa, "desatualizada", requerido separado | A | F e G | ✔ | |
| 25 | Regra para mudança do modelo durante a edição | — (novo) | F | ✔ | Aviso do programa (sem polling); bloqueia Aplicar; "Recarregar" ou "Continuar com o rascunho sobre o modelo atual" (reavalia e exige conferir o novo estado). |

## Conclusão

Ainda **não** é possível aposentar nenhuma janela: faltam o gráfico M–θ na ficha (14), os recursos próprios do formulário do diálogo (19, 20), a criação dentro da ficha/gerenciador (3, hoje delega ao diálogo) e a conferência numérica por família na ficha (1–2, hoje genérica). Itens 6 e 13 ficam nas janelas atuais por decisão sua. Aguardo sua aprovação do que priorizar.
