# Fase 10 — método dos componentes: o que falta, em que ordem e como validar

Data: 04/12/2026. Estado: **plano**. Nenhum componente novo foi implementado nem liberado.

## Regra de liberação

Sj,ini, curva M–θ, classificação e comparação com o requerido só são liberados para uma tipologia depois de o modelo ser **validado contra referência independente** (exemplo resolvido publicado ou MEF da Fase 6). Sem modelo validado, o requerido continua ⁇. Não há calibração para passar em teste. Cada componente cita cláusula/tabela da EN **conferida no texto da norma**.

## Bloqueios atuais

1. **O texto da EN 1993-1-8 não está no repositório** (`docs/references/` tem só artigos de T-stub e relatórios ASCE). Todas as cláusulas abaixo estão marcadas *(a confirmar)*: vêm de fontes secundárias ou de memória e **não podem ir para o código** assim.
2. **Não há exemplo resolvido utilizável** para a primeira onda (ver "Referências examinadas").

## Situação de partida

| Situação | Tipologias |
|---|---|
| Modelo completo (Sj,ini, Mj,Rd, curva, classe) | 7, 135, 144, 145, 146, 147 |
| Só Mj,Rd | 143 |
| Só base elástica própria / sem modelo de rigidez da ligação | todas as demais |

Existem no código (`src/design/JointComponents.cpp`): k1 (alma do pilar em cisalhamento), k2 (alma em compressão), k3 (alma em tração), k4 (mesa do pilar em flexão), k5 (chapa de extremidade em flexão), k10 (parafusos tracionados).

Faltam: k6 (cantoneira de mesa em flexão), k11 (parafusos em cisalhamento), k12 (pressão de contato), k13 (concreto/graute em compressão), k15 (placa de base em flexão na tração), k16 (chumbadores em tração). Numeração e Tabelas 6.1, 6.3 (6.9–6.11 conforme a edição) *(a confirmar)*; base: 6.3.4 e 6.2.8 *(a confirmar)*; mista: Anexo O da NBR 8800 e EN 1994.

## Por família (matriz `AUDITORIA_MATRIZ_TIPOLOGIAS.csv`)

| Família (tipos) | Falta | Reaproveita | Referência independente exigida | Tolerância proposta (Sj,ini) | Depende de decisão |
|---|---|---|---|---|---|
| Perfis T (143) | k6 ou modelo do T da mesa *(a confirmar qual a norma aplica a um T)*, k11, k12, tala de alma | k1–k4, k10, T-stub validado | exemplo resolvido de ligação viga–pilar com perfis T **com Sj,ini**, ou MEF | 5% contra exemplo analítico; 20% contra MEF | texto da EN |
| Emendas de viga/pilar com talas (3, 131, 136, 148) | k11, k12, deformação das talas; regra de montagem sem linha de tração tradicional | — | exemplo resolvido de emenda **com rigidez rotacional**, ou MEF | idem | texto da EN; se a emenda de pilar considera contato |
| Bases (4, 172, 173) — só rigidez | k13, k15, k16; montagem com braço e excentricidade (6.3.4 *a confirmar*) | k15 usa o T-stub | exemplo de base engastada com Sj,ini **internamente consistente** | 5% | texto da EN; Q1 (ancoragem continua ⊘ até a Fase 8) |
| Emendas à tração (132–134, 137) | k11, k12 (rigidez axial) | — | exemplo resolvido | 5% | se interessa rigidez axial (hoje não há requisito que a use) |
| Cisalhamento e talas simples/duplas (0, 1, 101–116, 152) | k11, k12; ou "rotulada por declaração" | — | — | — | **Q2 aberta**; não implementar antes |
| Mistas (161–167) | Anexo O: armadura, conectores | k1–k5 | exemplo resolvido de ligação mista | 10% | escopo de venda (Q5) |
| Tubulares (5, 181–186), reticulados (121–125), gusset (2), pino (191, 192), frio (6) | modelo próprio por família | — | — | — | fora da primeira onda; Q7 |

## Ordem (esforço × frequência)

A frequência de uso é **estimativa de engenharia**, não medida.

| Ordem | Item | Frequência | Esforço | Por quê |
|---|---|---|---|---|
| 1 | Bases 4/172/173 (k13, k15, k16) | alta (toda estrutura tem base) | médio | k15 reaproveita o T-stub; há literatura de exemplos |
| 2 | 143 | baixa | médio | já tem Mj,Rd; falta só rigidez |
| 3 | Emendas 3/131/136/148 | média | alto | sem montagem padronizada para emenda com talas; k11/k12 novos |
| 4 | Flexíveis | alta | baixo se for declaração; alto se for modelo | depende de Q2 |
| 5 | Mistas, tubulares, treliça, gusset, pino | baixa a média | alto | modelos próprios |

A ordem pedida para a primeira onda (143, emendas, bases) está mantida como pedido; a tabela acima recomenda começar pelas bases quando o texto da norma estiver disponível.

## Referências examinadas

**JRC / F. Wald, "Eurocodes: background & applications — design of steel buildings"** (público: <https://orbi.uliege.be/bitstream/2268/194798/1/Eurocodes%20Background%26applications%20design%20of%20steel%20buildings.pdf>).

- 2.3.7, base engastada (HE 200 B, placa 30 mm, 4 chumbadores M22, C25/30, N = 500 kN). Publica kb = 2,8; kp = 16,0; kt = 2,4; kc = 15,5; z = 252,5 mm; e = 220,4 mm; a = 58,6 mm; **Sj,ini = 37 902 kNm/rad**.
  - Refazendo as contas com os dados do próprio exemplo: kb = 2,76; kp = 16,00; kt = 2,35; kc = 15,53; mas **Sj,ini = 21 575 kNm/rad** (publicado 1,76 vez maior). **O exemplo é internamente inconsistente no resultado final e não serve de referência para Sj,ini.** Os coeficientes isolados conferem e podem servir de teste de k13/k15/k16 depois de as fórmulas serem confirmadas na norma.
- 3.3, ligação viga–pilar com chapa de extremidade de três fileiras: lista k1–k5 e k10 e a montagem (zeq, keq). Útil como verificação adicional dos modelos que **já existem** (tipo 7), não para componentes novos.
- Não encontrei no documento exemplo com perfis T (143) nem emenda com talas com rigidez.

## Resultado da primeira onda

| Tipo | Resultado |
|---|---|
| 143 | **não validado** — sem exemplo de referência e sem o texto da norma; continua só Mj,Rd, requerido ⁇ |
| 3, 131, 136, 148 | **não validado** — idem; continua ⁇ |
| 4, 172, 173 | **não validado** — o único exemplo encontrado é inconsistente no Sj,ini; continua ⁇; ancoragem não verificada |

Golden de resistência: não alterado. Seletor de tipologias e CSV: contagem de "resposta mecânica completa" inalterada (6).

## O que preciso do usuário para destravar

1. O PDF da EN 1993-1-8 (edição que será citada), em `docs/references/`.
2. Pelo menos um exemplo resolvido por família (ou autorização para validar por MEF na Fase 6, com a tolerância acima — lembrando que o modelo MEF de chapa–pilar ainda não é confiável).
3. Confirmar as tolerâncias propostas.
4. Q2 (flexíveis).

## Fora desta onda (só registro)

Mistas (Anexo O), tubulares, gusset, treliça, pino, cisalhamento flexível (aguarda Q2) e capacidade de rotação.
