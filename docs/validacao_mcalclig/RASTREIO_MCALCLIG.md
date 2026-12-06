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

Divergências com o material do mCalcLIG (decisão: vale NBR 6118:2023):
- o mCalcLIG não traz o limite de 25 φ nem 9.4.2.5; foram adotados do texto da norma;
- a nota de gancho (2 φ / 100 mm) do mCalcLIG não foi usada.

Resumo: 7 itens; 7 confirmados em 2023/2024; 2 divergências de material (decididas pela norma).
