# Roteiro de conferência — Fase 2, rodada 3 (G1, G2, itens 3–10 e equivalência)

Executável: `build-dev\Release\Structura.exe`. Arquivos: `docs/architecture/joint_engine/visual/`. Conferir em 100/150/200 % de escala e em 1366×768 e 1600×900.

| Item | Cenário | Arquivo | O que deve aparecer |
|---|---|---|---|
| G1 | Abrir `ref_perfis_W.dat` → gerenciador (Verificar todas) → abrir uma ficha → abrir `inc6_t143_projeto.dat` (e depois Arquivo › Novo) | os dois | O gerenciador mostra **só as ligações do projeto atual** (sem estados do anterior); a ficha aberta do outro projeto **fecha**; projeto novo = lista vazia. |
| G2 | Ficha da ligação 1 do `ref_perfis_W.dat` → aba Verificações; "Copiar memorial" do diálogo; Relatório do projeto (ligações) | `ref_perfis_W.dat` | Linhas separadas **RESISTÊNCIA** e **COMPORTAMENTO REQUERIDO**; **SITUAÇÃO GERAL: NÃO APROVADA — …** enquanto o requerido não atende/indeterminado/não calculado; nunca "RESULTADO DA LIGAÇÃO: APROVADA". Relatório: "Resistência da ligação: …" + nota de que o requerido não é avaliado ali. V, N e M no memorial. |
| 3 | Lista do diálogo e gerenciador, sem rolar | qualquer | **Resistência** e **Requerido** são as primeiras colunas, visíveis sem rolagem lateral. |
| 4 | Rodapé do gerenciador | `ref_perfis_W.dat` | "Resistência: ✔ n …. Requerido: ✔ … ✖ … ○ …. Ligações aprovadas (resistência e requerido): k" — só conta como aprovada quem atende aos dois. |
| 5 | Legenda do 3D, listas e gerenciador | qualquer | Seis estados, um símbolo/cor/palavra cada: ✔ verde atende · ▲ âmbar atende à resistência, requerido não atende/indeterminado · ✖ vermelho reprova · ⊘ roxo não verificável · ○ cinza não calculado · ⟳ azul desatualizada. |
| 6a/b | Ficha → Editar | `ref_perfis_W.dat` | Nomes de campo de duas linhas inteiros; **Aplicar desabilitado** até haver alteração (volta a desabilitar ao desfazer a alteração). |
| 6c | Lista de peças da "Viga–pilar flangeada fora do nó" | `ref_perfis_W.dat`, ligação 1 | **Ainda mostra "1 × Chapa"** — correção pronta mas **aguardando sua autorização** (muda 4 linhas do golden; ver R2-1). A descrição "2 chapas de extremidade" está certa. |
| 7 | Diálogo no `inc6_t143_projeto.dat` | `inc6_t143_projeto.dat` | O painel direito rola; o formulário não invade os botões; coluna Razão legível. |
| 8 | Ficha em edição: trocar a seção do pilar → "Continuar com o rascunho sobre o modelo atual" | `ref_perfis_W.dat` | O rascunho é **reavaliado** com o modelo novo; faixa mostra o novo estado; **Aplicar só libera** após "Conferi o novo estado". |
| 9 | Ficha em edição, sem mexer no modelo | qualquer | Nenhuma verificação periódica; ao editar/desfazer/analisar o modelo, a faixa "o modelo mudou" aparece em ~0,3 s. |
| 10 | Memorial e ficha | `ref_perfis_W.dat` | "V = … kN, N = … kN, M = … kN·m". |
| Equiv. | Gerenciador: Nova ligação… / Excluir… / Desfazer exclusão / Substituir tipologia… / Copiar ligações… | qualquer | Excluir pede confirmação; desfazer devolve o **mesmo número**; substituir diz o que descarta/mantém e herda o número. |
| Equiv. | Ficha em edição: Barra de apoio…, Usar as dimensões do modelo, Propor mais leve, desenho na Visão geral | `ref_perfis_W.dat` | Cada ação entra no Desfazer; desenho igual ao do diálogo. |

## Limitações

- **Gráfico M–θ não está na ficha** (só texto); criação de ligação continua no diálogo antigo; "Usar 1 fileira", aço pré-definido e rosca só no diálogo antigo. Ver `LISTA_EQUIVALENCIA_C4.md`.
- Escala 150/200 % emulada nos testes pelo tamanho da fonte; **não conferida com a escala real do Windows**. Nada foi aberto/inspecionado visualmente por mim.
- 3D: cor por estado visual; sem rótulo por ligação (só a legenda).
