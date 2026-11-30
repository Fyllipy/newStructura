# Roteiro de conferência — Fase 2, rodada final

Executável: `build-dev\Release\Structura.exe`. Arquivos: `docs/architecture/joint_engine/visual/` (`ref_perfis_W.dat`, `inc6_t143_projeto.dat`, `inc6_t147_projeto.dat`) e o modelo de demonstração. Conferir em 100/150/200 % e em 1366×768 e 1600×900.

| Item | Cenário | O que deve aparecer |
|---|---|---|
| A1 | Ficha/diálogo do `inc6_t143`: tabela de verificações | Sem rolagem lateral; coluna **Razão** inteira; "NÃO VERIFICÁVEL — …" quebra linha. (Dica nos cabeçalhos "Solicitação" e "Resistência".) |
| A2 | `inc6_t143`: quadro de causas | Todas as causas (até 6) visíveis; nenhuma cortada. |
| A3 | Requerido indeterminado | Símbolo **⁇** laranja na coluna Requerido, no selo 3D e na legenda; ▲ âmbar só para "atende à resistência, requerido não atende". |
| A4 | Ficha em edição com alteração → abrir outro projeto, Novo, fechar e sair | Pergunta "Descartar o rascunho…?" (padrão Não); sem alteração, não pergunta. |
| A5 | Gerenciador sem exclusão | "Desfazer exclusão" **desabilitado**; habilita após excluir. |
| A6 | Memorial | "RESISTÊNCIA (NBR 8800:2024): ATENDE"; "APROVADA" só em "SITUAÇÃO GERAL". |
| D1 | `ref_perfis_W`, ligação 1 (junta flangeada 147) → lista de peças | **2 × Chapa de extremidade**, 2 filetes e os parafusos da descrição. Golden: só 4 linhas mudaram (quantidades). |
| D2 | Ficha em edição | Gráfico M–θ (aba Resposta mecânica); "Usar 1 fileira" (chapa de extremidade com 2 fileiras); lista de aços da chapa; "plano de corte pela rosca". |
| D3 | Gerenciador → **Nova ligação…** | Seletor de tipologia com miniatura; seleção da barra no modelo; extremidade e apoio; **ficha da nova ligação em edição**. Se já existe ligação no par (nó, viga): "Substituir?". |
| Paridade | — | Teste automático: 58 famílias, ficha = diálogo antigo (memorial, estado, peças, proposta). |
| C5 selos | Ligações visíveis no 3D | Selo 22 px com o símbolo (✔ ▲ ✖ ⊘ ○ ⟳ ⁇) na cor do estado; dica (ligação, resistência, requerido, causa); clique → seleciona no gerenciador; duplo clique → ficha; checkbox "Marcas no 3D"; o filtro do gerenciador mostra só as filtradas (as outras ficam cinza claro no 3D e sem selo). |
| C5 lote | Gerenciador → **Ações em lote ▾** (com várias linhas selecionadas) | Reverificar desatualizadas, verificar selecionadas, calcular requerido e resposta mecânica (barra de progresso com **Cancelar**), usar dimensões do modelo, excluir (confirma; **Desfazer exclusão** devolve o grupo), copiar memorial. Relatório: quantas mudaram de estado e quais. Ctrl+Z desfaz o lote. |
| Retirada | Ribbon Cálculo › Ligações e mistas | **Ligações** abre o gerenciador; não há mais o diálogo antigo; "Calculadora avulsa…" está no gerenciador; "Comportamento do nó › Definir ligação" cria e abre a ficha. |

## Limitações

- Nada foi verificado visualmente por mim: os selos no 3D (projeção VTK), a barra de progresso e as caixas de confirmação só foram exercitados pelo contrato/testes. Escalas 150 %/200 % emuladas.
- C1 (`NEXT_ID`) não foi feita; ver `PENDENCIAS_POS_FASE1.md` (F2-1 a F2-7).
