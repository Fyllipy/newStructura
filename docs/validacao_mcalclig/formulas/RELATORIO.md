# Relatório de validação contra o mCalcLIG

Regra: a norma decide; o mCalcLIG é referência, não verdade. Tolerância: até 5 % em resistência e razão = "confere"; acima = "investigar". Linhas sem dado do mCalcLIG são "não validado" e nunca contam como validadas.

- Verificações comparadas: 120 em 48 caso(s); confere: 23; investigar: 97; não validadas: 1936.

## Resumo por verificação

| Verificação | Equivalência | Casos | Confere | Investigar: inseguro | Investigar: conservador | Maior dif. % |
|---|---|---|---|---|---|---|
| Ancoragem dos chumbadores por aderência | DIRETA | 18 | 2 | 16 | 0 | 70.0 |
| Chumbador: diametro minimo (db,min) | DIRETA | 9 | 9 | 0 | 0 | 0.0 |
| Cisalhamento do parafuso | DIRETA | 3 | 0 | 3 | 0 | 12.5 |
| Cisalhamento do parafuso (alma) | DIRETA | 12 | 0 | 12 | 0 | 12.5 |
| Cisalhamento do parafuso (mesa) | DIRETA | 12 | 0 | 12 | 0 | 12.5 |
| Cisalhamento do parafuso - lado da alma (corte duplo) | DIRETA | 6 | 0 | 6 | 0 | 12.5 |
| Cisalhamento do parafuso - lado do apoio (por cantoneira) | DIRETA | 6 | 0 | 6 | 0 | 12.5 |
| Cisalhamento do parafuso - parafusos da zona comprimida | DIRETA | 9 | 0 | 9 | 0 | 12.5 |
| Nervura: cisalhamento | DIRETA | 3 | 0 | 3 | 0 | 50.0 |
| Nervura: flexao no engaste com a mesa do pilar (momento elastico, W fy/ga1) | DIRETA | 3 | 0 | 3 | 0 | 25.7 |
| Parafusos tracionados | DIRETA | 9 | 9 | 0 | 0 | 0.0 |
| Placa de base: espessura minima (tp,min) | DIRETA | 18 | 3 | 9 | 6 | 49.5 |
| Pressao de contato do concreto (sigma_c,Sd <= sigma_c,Rd) | DIRETA | 9 | 0 | 9 | 0 | 70.0 |
| Solda nervura - placa de base (dois filetes) | APROXIMADA | 3 | 0 | 3 | 0 | 30.8 |

O detalhe de cada caso e verificação (solicitante, resistência e razão dos dois lados, diferença, direção e hipóteses) está em RESULTADOS.csv.

## Divergências a investigar

Para cada linha "investigar": ler a cláusula da norma (NBR 8800:2024 e demais, em `normas/`), decidir qual lado está certo e registrar aqui a cláusula e a decisão proposta. Nenhum cálculo do produto é alterado sem apresentar esta análise ao responsável.
