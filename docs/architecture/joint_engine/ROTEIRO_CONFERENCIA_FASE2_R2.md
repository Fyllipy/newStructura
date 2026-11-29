# Roteiro de conferência — Fase 2, rodada 2 (P1–P6, decisões e C4)

Executável: `build-dev\Release\Structura.exe`. Arquivos: `docs/architecture/joint_engine/visual/`. Conferir com a escala do Windows em 100 %, 150 % e 200 % e em 1366×768 e 1600×900.
Correção ao roteiro anterior: a cor das ligações **sem resultado é azul** (não cinza).

| Item | Cenário | Arquivo | O que deve aparecer |
|---|---|---|---|
| P1 | Abrir Ligações e olhar o formulário | `ref_perfis_W.dat`, `inc6_t143_projeto.dat` | Cada campo com o NOME ao lado do valor (ex.: "Espessura da chapa  8,0 mm"). |
| P2 | Rolar a página do formulário com a roda do mouse, sem clicar em campo | idem | Os valores e listas **não mudam**; só rola. Clicar num campo e girar a roda altera esse campo. |
| P3 | Linha final do veredito | `ref_perfis_W.dat` | "Resistência: atende (razão máxima 0,892 …). A ligação ainda não está aprovada: requerido não calculado." em **âmbar** (verde só se o requerido atende). |
| P4 | Lista do diálogo, tabela de verificações e gerenciador | `inc6_t143_projeto.dat` | Nenhum texto cortado em Requerido, Causa, Tipologia, η nem nos cabeçalhos; texto longo quebra linha. |
| P5 | "Propor mais leve que atende" | `inc6_t143_projeto.dat`, `inc6_t147_projeto.dat` | Botão **cinza tracejado** (desabilitado) e linha "Proposta indisponível: … NÃO VERIFICÁVEL (…)". |
| P6 | Abrir o gerenciador (Cálculo › Ligações e mistas); arrastar para outro lugar; fechar e reabrir | qualquer | Abre **encostado na lateral direita**; reabre na última posição. "Ir para no modelo" não fica coberto. |
| Dec. 1 | Gerenciador → Verificar todas | `ref_perfis_W.dat` | Resistência "✔ atende"; Requerido e Resposta mecânica "○ não calculado/a"; 3D **âmbar**. Selecionar a linha → Requerido e Resposta mecânica calculados. |
| Dec. 3 | Ligações visíveis no 3D | qualquer | Legenda no canto inferior esquerdo: cor + símbolo + palavra (verde ✔, âmbar ▲, vermelho ✖, azul ○/⟳). |
| C4 seleção | Clicar numa linha do gerenciador; clicar numa viga/nó no modelo | `ref_perfis_W.dat` | A viga fica selecionada (sem enquadrar); e vice-versa, a linha é selecionada. |
| C4 ficha (leitura) | Gerenciador → selecionar → **Ficha…** | `ref_perfis_W.dat` | 5 abas: Visão geral, Geometria, Resposta mecânica, Verificações (memorial), Classificação. |
| C4 edição | **Editar…** → mudar a espessura da chapa → Desfazer → Reverter → mudar de novo → **Aplicar** | `ref_perfis_W.dat` | Rascunho; campos "— do modelo" travados; Aplicar atualiza a ligação **com o mesmo número** e o gerenciador mostra "⟳ desatualizada" nas demais do nó até verificar. |
| C4 modelo mudou | Com a ficha em edição, trocar a seção do pilar | `ref_perfis_W.dat` | Faixa "O modelo mudou…"; **Aplicar bloqueado**; "Recarregar do modelo (descarta o rascunho)" e "Continuar sobre a versão antiga". (A ficha vigia o modelo a cada 3 s enquanto está em edição e de novo ao aplicar.) |
| C4 editar a partir do nó | Selecionar um nó com ligação → gerenciador → **Editar a partir do nó** | `ref_perfis_W.dat` | Abre a ficha em edição da ligação existente; nenhuma pergunta "Substituir?". |

## Limitações desta rodada

- **Nenhuma janela antiga foi retirada.** A lista de equivalência está em `LISTA_EQUIVALENCIA_C4.md`: vários itens ainda só existem nas janelas antigas (criar, barra de apoio, excluir, substituir, copiar, calculadora, gráfico M–θ, desenho).
- Na ficha, "Barra de apoio…" aparece mas **não está ligado** no programa.
- A vigilância do modelo remonta o contexto a cada 3 s durante a edição; em modelos grandes isso pode pesar (não medido).
- 150 %/200 % de escala foram emulados nos testes pelo tamanho da fonte; **não foram testados no Windows com a escala real**.
