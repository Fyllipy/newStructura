# CBFEM: estudo de desempenho antes da L4 (14/12/2026)

Nenhum parametro do produto foi mudado. Caso medido: chapa 240 x 120 sem janela, S355, grupo de teste
`contorno-tracao` (`CBFEM_DIAG=1 CBFEM_CASO=3`; `CBFEM_MALHA` troca o tamanho de elemento so nesse teste).
Uma execucao por malha, maquina sem outra carga minha, Release.

## Perfil medido

| | malha 10 mm | malha 5 mm (padrao) |
| --- | --- | --- |
| elementos / graus de liberdade | 288 / 1 950 | 1 152 / 7 350 |
| nao zeros da matriz | 92 389 | 371 497 |
| passos / cortes | 491 / 2 | 1 569 / 3 |
| iteracoes / montagens | 2 793 / 3 779 | 8 951 / 12 095 |
| montagem | 46,3 s | 563,7 s (38 %) |
| solucao linear | 37,6 s | 904,8 s (61 %) |
| total | 86 s | 1 480 s |
| tempo de CPU | 84 s | 1 469 s |
| pico de memoria | 18 MB | 61 MB |
| resultado | 398,86 kN | 397,80 kN |

A rodada anterior da mesma chapa a 5 mm deu 1 546 s.

## O que o perfil mostra

1. **Um nucleo so.** Tempo de CPU igual ao tempo de relogio; a maquina tem 12 threads.
2. **A solucao linear domina.** Cada tangente e fatorada com `SimplicialLDLT` criado de novo
   (`analysis.cpp`, `solve`), o que refaz a ordenacao e a analise simbolica a cada iteracao.
3. **A montagem e um laco serial** sobre os elementos (`analysis.cpp`, `assemble`). O tempo medido junta a
   avaliacao dos elementos e a insercao dos termos; a divisao entre os dois nao foi medida.
4. **Muitos passos.** 1 569 passos e 5,7 iteracoes por passo em media.
5. **Malha.** De 5 para 10 mm o tempo cai 17 vezes e a resistencia muda +0,27 % neste caso (tracao com
   escoamento da secao). Um caso so: nao vale para furos, solda, contato nem flambagem.

## Caminhos, na ordem que proponho (nenhum aplicado)

| # | medida | muda resultado? | ganho |
| --- | --- | --- | --- |
| A | reaproveitar a analise simbolica (`analyzePattern` uma vez, `factorize` por iteracao) | nao | nao medido; parte dos 61 % |
| B | avaliar os elementos em paralelo, somando na mesma ordem | nao (se a ordem for mantida) | teto de ~1,5 vez no total (38 % paralelizaveis, menos a insercao) |
| C | rodar casos de carga independentes em paralelo | nao | ate o numero de casos, limitado por memoria e nucleos |
| D | Newton modificado (manter a fatoracao por algumas iteracoes) | so dentro da tolerancia; muda o caminho | nao medido |
| E | malha por regiao (fina em furo e cordao, grossa no resto) | sim | alto no tempo; exige estudo de convergencia por tipologia |

- A e B exigem verificar que o resultado fica identico (comparacao bit a bit dos casos de referencia) e, em B,
  que `evaluate` de cada elemento nao toca estado compartilhado. Isso ainda nao foi verificado.
- E e parametro de modelagem: so entra com justificativa propria em `PERFIS_DE_MALHA.md`, nunca para ajustar
  um numero.
- Solver linear paralelo de terceiros: nenhuma biblioteca foi avaliada; qualquer uma depende da lista de
  licencas permitidas.

## Limite de tempo para L4/L5

Com 1 480 s num no de uma chapa, os limites propostos (120 s e 600 s) nao sao atendidos a 5 mm. A decisao do
limite continua com o dono. Sugestao: fazer A e B, medir de novo e so entao discutir E.

## Depois de A e B (14/12/2026)

A: a analise simbolica e reaproveitada enquanto o padrao de nao zeros nao muda (LDLT e LU). B: os elementos sao
avaliados em paralelo (`std::execution::par`, so MSVC) e somados em serie, na ordem dos elementos.

**Verificacao.** Os casos de referencia (T-stub, chapa de extremidade, emenda, base de pilar e solda obliqua)
impressos em hexadecimal antes e depois: **809 linhas, 0 diferentes** (grupo `bits`). O grupo `paralelo` compara
serial e paralelo nos dois solvers. **Estado compartilhado:** cada `evaluate` (casca, contato, parafuso, solda,
elo rigido, mola) le `u` e os proprios parametros e escreve so nos proprios membros; nao ha estado estatico
nem `mutable` no caminho (conferido por leitura).

| chapa 240 x 120 | 10 mm antes | 10 mm depois | 5 mm antes | 5 mm depois |
| --- | --- | --- | --- | --- |
| montagem | 46,3 s | 12,6 s | 563,7 s | 137,3 s |
| solucao linear | 37,6 s | 26,9 s | 904,8 s | 737,9 s |
| total | 86 s | **42 s** | 1 480 s | **887 s** |
| CPU | 84 s | 108 s | 1 469 s | 1 638 s |
| resultado | 398,86 kN | 398,86 kN | 397,80 kN | 397,80 kN |

A solucao linear, que e de um so nucleo, passa a ser 83 % do tempo a 5 mm. Os casos de referencia juntos cairam
de 262 para 152 s.

**Limite de tempo.** Passou a ser configuracao do app (`cbfem.ini`, `calculation/timeLimitSeconds`), com o padrao
que ja era usado, 1 800 s. A chapa a 5 mm (887 s) cabe nele e nao cabe em 600 s. **O padrao novo e decisao do
dono**; minha sugestao e manter 1 800 s ate medir o no com tala.
