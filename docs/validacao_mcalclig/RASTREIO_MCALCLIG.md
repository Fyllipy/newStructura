# Rastreio: itens apoiados no material do mCalcLIG

Cada linha: tópico | tipologia | o que foi usado | cláusula que confirmou | versão da norma | Structura | commit. Norma conferida no texto em `normas/`; em divergência vale o texto de 2024.

| Tópico | Tipologia | Usado | Cláusula | Versão | Structura | Commit |
|---|---|---|---|---|---|---|
| fyd do chumbador | 4, 172, 173 | fyd = fy / γs, γs = 1,15 | NBR 6118:2023, Tab. 12.1 | 2023 (confirma) | src/design/BasePlate.cpp (anchorageByBond) | ver log |
| fct,m e fctd | 4, 172, 173 | fct,m = 0,3 fck^(2/3); fctk,inf = 0,7 fct,m; fctd = fctk,inf/γc | 8.2.5; Tab. 12.1 | 2023 (confirma) | src/design/BasePlate.cpp:192-199 | ver log |
| η1 (superfície) | 4, 172, 173 | 1,0 lisa; 2,25 nervurada (entalhada não oferecida) | Tab. 8.2 / 9.3.2.1 | 2023 (confirma) | src/design/BasePlate.cpp:192-199 | ver log |
| η2, η3 (aderência, diâmetro) | 4, 172, 173 | η2 = 1,0 boa / 0,7 má; η3 = 1,0 (φ < 32 mm) ou (132 − φ)/100 | 9.3.2.1 | 2023 (confirma) | src/design/BasePlate.cpp:192-199 | ver log |
| fbd | 4, 172, 173 | fbd = η1 η2 η3 fctd | 9.3.2.1 | 2023 (confirma) | src/design/BasePlate.cpp:192-199 | ver log |
| lb | 4, 172, 173 | lb = φ fyd / (4 fbd) | 9.4.2.4 | 2023 (confirma) | src/design/BasePlate.cpp:192-199 | ver log |
| lb mínimo e gancho | 4, 172, 173 | lb ≥ 25 φ e lb,nec = α lb ≥ lb,min = max(0,3 lb; 10 φ; 100 mm); α = 0,7 com gancho | 9.4.2.4 / 9.4.2.5 | 2023 | src/design/BasePlate.cpp:192-199 | ver log |

## Itens comparados com o material do mCalcLIG sem adoção (rodada de validação por formulações)

| Tópico | Tipologia | Material | Cláusula que confirmou | Versão | Resultado |
|---|---|---|---|---|---|
| Cisalhamento do parafuso 0,40/0,50 | todas com parafuso | mCalcLIG | NBR 8800:2024, 6.3.3.2 (0,45 / 0,56) | 2024 | diverge; vale 2024; Structura já usa 0,45/0,56 |
| σc,Rd = 0,70 fck/1,96 √(A2/A1) | 4, 172 | mCalcLIG | NBR 8800:2024, 6.6.5 a) (0,85 fck/γc, teto 1,7 fck/γc) | 2024 | diverge; vale 2024; Structura já usa |
| tp,min elástico (16/3, setores) | 4, 172, 173 | mCalcLIG | NBR 8800:2024, 6.7.2.2 (casos C1 a T3) | 2024 | método diferente; vale 2024; sem alteração |
| Cisalhamento da nervura com 1,5 | 172 | mCalcLIG | NBR 8800:2024, 5.4.3 | 2024 | diverge; vale 2024; sem alteração |
| db,min e Ft,Rd = 0,75 Ab fub/1,35 | 4, 172, 173, 7, 147, 135 | mCalcLIG | NBR 8800:2024, 6.7.2.2 e 6.3.3.1 | 2024 | confere |

Resumo geral: 12 itens do material (7 da ancoragem + 5 desta rodada); 8 confirmados no texto sem diferença (os 7 da ancoragem, com 2 divergências de material já decididas, e db,min/Ft,Rd); 4 divergentes desta rodada, todos decididos pelo texto de 2024, sem alteração do produto.

Divergências com o material do mCalcLIG (decisão: vale NBR 6118:2023):
- o mCalcLIG não traz o limite de 25 φ nem 9.4.2.5; foram adotados do texto da norma;
- a nota de gancho (2 φ / 100 mm) do mCalcLIG não foi usada.

Resumo: 7 itens; 7 confirmados em 2023/2024; 2 divergências de material (decididas pela norma).

## Rodada G/H (06/12/2026)

Nenhum ponto novo foi apoiado no material do mCalcLIG. As fontes da rodada (Oliveira, CBFEM book, Gerdau, Leissmann, Gonçalves, Maggi, UFJF) são publicações de terceiros; as cláusulas da EN 1993-1-8:2005 usadas (6.2.5, 6.2.6.9, 6.2.8.3 e Tabela 6.7, 6.3.4) foram conferidas no texto em `normas/`. A NBR 8800:2024, 6.7.1.3 e 6.7.2, foi conferida para o arrancamento (ver `REFERENCIAS_PUBLICADAS.md`, G7 (d)). Nenhum caso foi validado contra o mCalcLIG executado.

## Rodada L/M (06/12/2026)

Nenhum ponto novo foi apoiado no material do mCalcLIG. Fontes da rodada: Manual Gerdau PBE (L3), CBFEM book (L4), teses Tristão, Bessa, Yılmaz, artigos de Duarte, Yan, Ajwad, Garifullin, Nardino e dissertação Silva (M). O `RELATORIO.md` continua dizendo "nenhum caso validado contra o mCalcLIG executado".

## Rodada R
Nenhum caso novo foi validado contra o mCalcLIG executado. Itens baseados no material do mCalcLIG: inalterados. Novas evidências são de fontes publicadas (CBFEM book 5.1, 7.1, 8.2, 10.3; CIDECT DG1) registradas em REFERENCIAS_PUBLICADAS.md.
