# CBFEM — proveniência dos parâmetros de modelagem (Adendo 15)

Decisão do dono (12/12/2026): parâmetros de modelagem podem ser alinhados ao comportamento do IDEA StatiCa. Onde a NBR 8800:2024
cobre, ela prevalece (correção ao adendo). Cada item entra como opção; o padrão só muda se aproximar do alvo sem reprovar caso algum.
A coluna **efeito** está vazia porque a medição em todos os casos ainda não rodou.

| Id | Parâmetro | Antes | Novo | Padrão hoje | Motivo | Como reverter | Efeito |
|---|---|---|---|---|---|---|---|
| P2-NBR | Tração do chumbador no modo produto | área informada (As = 353 mm² no M24) | Abe = 0,75 Ab, Abe fub/γa2 | **novo** | norma: NBR 8800, 6.3.2.2 e 6.3.3.1 | reverter o commit `27cb032` | M24 8.8: 209 → 201 kN por chumbador (γa2 = 1,35) |
| P2a | Área na rigidez do chumbador | As | área bruta (`anchorGrossArea`) | As | IDEA; a EN 1993-1-8, Tab. 6.11, usa As | não informar a opção | — |
| P2b | Tração pela EN 1992-4 | EN 1993-1-8, Tab. 3.4 | k fu As / γMs, γMs = max(1,4; 1,2 fu/fy), k = 0,85 (`anchorEn1992Yield`, `anchorCutThreadFactor`) | desligado | norma (EN 1992-4), só onde a NBR não cobre | não informar a opção | — |
| P2c | Comprimento do chumbador | informado | Lb = 8 d + meia porca + placa + arruela + graute, quando não informado | só sem valor informado | livro (8 d) | informar `anchorEffectiveLength` | — |
| P3 | Apoio da placa | Ec/h (k13 da Tab. 6.11) | Winkler kc = Ec / ((1,65 + ν) √Aef) · (1/(h/(0,5 d) + 0,3) + 1) | desligado | IDEA (α1 = 1,65 impresso no livro) | `winklerSupport = false` | — |

## Valores publicados e valores só de análise do programa

- **Publicados:** α1 = 1,65 e Lb = 8 d (livro); γMs e 0,85 (normas); 0,75 Ab (NBR).
- **Só da análise do programa** (risco de licença, informado ao dono): área bruta na rigidez do chumbador; fator 1e-6 do apoio na tração.
  O fator 1e-6 **não foi implementado**: o nosso apoio não transmite tração.

## Versão

Os arquivos de análise descrevem o IDEA 26.1; o dono roda o 24.0. O alinhamento pode não corresponder ao que ele mede.
