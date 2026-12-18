# Auditoria do núcleo CBFEM: correções, validação e o que ficou aberto

Origem: auditoria externa do núcleo (`Femdll/src/cbfem/`), com seis correções propostas e uma segunda frente (malhador livre, soldas genéricas e montador de nó). Nada foi aceito sem validação: cada item tem referência manual escrita antes de rodar (NBR 8800:2024 primeiro; EN 1993-1-8 só onde a NBR não cobre), caso independente dos testes da auditoria e medida. Os números estão em `CASOS_REFERENCIA.md`, seção 1.24; as decisões do dono, em `DECISOES_DO_DONO.md`.

## 1. Os seis itens

| # | Item | Norma ou livro | Resultado da validação |
|---|---|---|---|
| 1 | Solda, modo comparação: garganta a 45° | EN 1993-1-8, 4.5.3.2 (p. 43) | 0°/45°/90°/normal em ≤ 0,05 %. Sem a rotação, a normal dá +20 % (o teste falha como deve). Modo produto igual bit a bit. |
| 2 | Esmagamento do furo, modo comparação | EN 1993-1-8, Tab. 3.4 (p. 27), nota 3 | Borda +0,09 %, fila +0,04 %, oblíquo −0,05 %, distância de borda pequena +0,13 %. |
| 3 | Punção Bp,Rd e deslizamento Fs,Rd | EN 3.9 e Tab. 3.4; produto: NBR 6.3.4 (p. 86) | Punção 0,00 %; deslizamento +0,42 % e +0,41 %. No produto o furo padrão é de serviço (6.3.4.4) e não limita a resistência. n = 1 e γM3 no produto sem teste independente. |
| 4 | Pressão no concreto e Winkler | produto: NBR 6.6.5 (p. 99); comparação: EN 6.2.5; Winkler: livro CBFEM (Wald et al.), 3.9.3, p. 37 | Winkler 0,00 %; placa rígida 0,00 %; placa fina do lado seguro (−5,4 % com Winkler). O Winkler é função isolada, a análise ainda não o usa. |
| 5 | Tensão equivalente da solda; rigidez k11 + k12 | EN 1993-1-8, Tab. 6.11 (p. 96); EN 4.5.3.2 | k11 + k12 +0,00 % e +0,03 %; σeq no limite em 368,89 MPa em quatro direções (≤ 0,03 %); razão 1,00. |
| 6 | Modo EPS (parar no fator 1,0) e texto das premissas | EN 1993-1-1, 6.2.9.1 (interação força–momento) | Aproveitamento 0,60 contra 0,599; torção 1,00; excentricidade e normal + flexão 0,775 contra 0,775. O modo padrão (busca de capacidade) não mudou nenhum resultado. |

## 2. Segunda frente (validada junto)

- **Malhador livre** para contornos poligonais, côncavos, com recortes e arcos: áreas exatas (triângulo, pentágono, quarto de disco, chevron, U, meio disco de 40 segmentos), sem nó pendente nem aresta compartilhada por mais de dois elementos; verificação final obrigatória que recusa como LIMITE DO MÉTODO. Um defeito encontrado na validação (meio disco com 9 % de área mal calculada sem aviso, e depois a triangulação sem trocas de aresta) foi corrigido e remedido.
- **Soldas de penetração total e filete duplo**: penetração total na NBR 8800:2024, Tabela 9 (p. 77–78); na EN, 4.7.1. Filete duplo igual a 2 × simples.
- **Montador de nó** (perfis I/H, tubulares, U, chapas; recorte, chanfro, enrijecedor, tala, chapa de topo, emenda, chapa de ligação): rigidez da viga em balanço de +0,66 % (soldada) e +3,33 % (laminada, contato); geometria conferida contra posições manuais.
- **Regressões encontradas e corrigidas** na validação: solda distribuída (fator −22 % a −37 %), quatro recusas do método que haviam sumido, cortes de qualidade do malhador que rejeitavam malhas válidas.

## 3. O que mudou nos resultados

Modo produto: nenhuma mudança no conjunto de referência (98 linhas). Modo comparação: mudanças explicadas na tabela antes × depois da seção 1.24.1 (a solda normal caiu 29 % porque o valor antigo superestimava √2 vezes; o esmagamento passou a governar nas ligações com furo próximo da borda).

## 4. Contrato JSON

Campos novos, todos opcionais: `frictionCoeff`, `slipFactor`, `numerics.stopAtUnitLoad`, `numerics.boltBearingStiffness`, `bearingStrength` (contato), `maxEquivalentStress` e `stressRatio` (resultado da solda), tipo de solda (`WeldType`), `attachedEdge`, `attachedSegment`, contorno livre (`outline`, recortes poligonais). Entradas v3 antigas e a exportação da ponte continuam válidas; o host recusa campo desconhecido, como antes.

## 5. O que ficou aberto

1. Mutação: sobreviventes e arquivos não executados estão em `DIVIDA_MUTACAO.md`.
2. Resolvido em 18/12/2026: o dono aprovou a tabela da seção 1.23 e os selos de parafuso voltaram a valer.
3. Deslizamento no produto (n e γM3) sem teste independente; Winkler ainda fora da análise; trapézio íngreme do malhador a −6,84 % contra uma teoria 1D só aproximada.
4. Não implementados: verificações de ancoragem em concreto, vários modos de flambagem, atrito físico no contato, detalhamento normativo automático, incêndio, sísmica, pinos, e os controles de interface gráfica (EPS, tensão equivalente, punção).
