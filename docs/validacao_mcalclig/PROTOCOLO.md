# Protocolo de validação contra o mCalcLIG

Regra de ouro: **a norma decide; o mCalcLIG é referência, não verdade.** Uma diferença não prova erro de nenhum dos dois lados: ela abre uma investigação pelo texto da norma.

## 1. Arquivos

| Arquivo | Para que serve |
|---|---|
| `CASOS_A_RODAR.csv` | Um caso por linha, com todos os dados de entrada em kN, mm e MPa. Não altere as colunas de entrada. |
| `VERIFICACOES_A_PREENCHER.csv` | Uma linha por verificação de cada caso, com o número do Structura. **Você preenche as colunas `mcalclig_*`.** |
| `RELATORIO.md`, `RESULTADOS.csv` | Gerados pelo comparador a partir do CSV preenchido. Não editar à mão. |

Cada tipologia tem 3 casos por tipo de solicitação: folgado (razão ≈ 0,5), próximo do limite (≈ 0,95) e reprovado (≈ 1,2). Todos foram gerados pelo Structura com entradas válidas (nenhum cai em "não verificável" por falta de dado, exceto o limite de método declarado da ancoragem por arrancamento nas bases).

## 2. Como rodar um caso no mCalcLIG

1. Abra o módulo do mCalcLIG correspondente à tipologia e anote o nome dele na coluna `modulo_mcalclig` de `CASOS_A_RODAR.csv`.
2. Digite os dados da linha do caso: perfil (d, bf, tw, tf, fy, fu), parafusos (grau, diâmetro, quantidade, espaçamentos), solda (perna, fw), chapa (espessura, fy, fu), esforços (V, N com tração positiva, M) e, nas bases, fck e chumbadores. A coluna `entradas_chave=valor` lista o restante, em mm e MPa.
3. Use os **mesmos coeficientes de ponderação** do caso (γc = 1,4 e os da NBR 8800:2024). Se o mCalcLIG usar outros, anote em `observacao`; a diferença pode vir daí.
4. Converta unidades antes de anotar: kN, mm, MPa e kN·m.

## 3. O que anotar, por verificação

Em `VERIFICACOES_A_PREENCHER.csv`, para cada linha em que o mCalcLIG calcula algo equivalente:

- `mcalclig_solicitante`: esforço solicitante de cálculo da verificação, com a mesma unidade da coluna `unidade`;
- `mcalclig_resistencia`: resistência de cálculo, mesma unidade;
- `mcalclig_razao`: razão (aproveitamento) que o mCalcLIG mostrar, se mostrar;
- `mcalclig_modulo_e_observacao`: tela/módulo e qualquer diferença de critério.

Se o mCalcLIG não calcula aquela verificação, **deixe em branco**. Linha em branco é "não validado" e nunca conta como validada.

## 4. Critério de conferência

| Diferença (resistência e razão) | Classificação |
|---|---|
| até 5 % | confere |
| acima de 5 % | investigar |
| sem dado | não validado |

A direção da diferença é registrada: **inseguro** = o Structura aceita mais do que o mCalcLIG; **conservador** = o Structura aceita menos.

## 5. Como tratar uma divergência acima de 5 %

1. Localize a cláusula no **texto da norma** (pasta `normas/`) e confira qual lado a segue. Registre a versão (2024, 2008 ou 1986).
2. Se divergirem, o texto da NBR 8800:2024 decide.
3. Registre cláusula e decisão proposta. **Não altere o produto nem o golden por causa de uma divergência sem apresentar a análise ao responsável.**

## 6. Gerar de novo e comparar

Os comandos abaixo usam o executável de teste (fora do produto), que reutiliza o próprio cálculo do Structura:

- gerar: `STRUCTURA_MCALCLIG_GENERATE=<pasta> TestMcalcligValidation.exe generateFilesWhenAsked`
- comparar: `STRUCTURA_MCALCLIG_COMPARE=<pasta> TestMcalcligValidation.exe compareFilesWhenAsked`

O comparador relê os dois CSV, recalcula o Structura e escreve `RELATORIO.md` e `RESULTADOS.csv`. Sem resultados do mCalcLIG o relatório diz: "Nenhum caso validado contra o mCalcLIG".

Os arquivos contêm só números e a identificação do caso; não há capturas de tela.

## 7. Pré-validação pelas formulações transcritas

`calc_mcalclig.py` aplica as fórmulas dos dois documentos em `docs/MCALCLIG_*.md` (não executa o programa) e grava o resultado em `formulas/`. É uma conferência das **formulações**, não do mCalcLIG real, e cobre só as verificações cujo documento define todas as variáveis. Análise em `ANALISE_DIVERGENCIAS.md`. Para rodar: `python -I calc_mcalclig.py <pasta_dos_csv> <pasta_de_saida>` e depois `STRUCTURA_MCALCLIG_COMPARE=<pasta_de_saida> TestMcalcligValidation.exe compareFilesWhenAsked`.

## Colunas de fonte publicada (G6)

`CASOS_A_RODAR.csv` ganhou três colunas no fim: `fonte_publicada`, `pagina` e `valor_publicado`. Elas ficam **vazias** nos casos gerados pelo Structura e preenchidas nos casos extraídos de publicações (hoje: os 6 casos da base de Oliveira 2015, prefixo `P-OLIV`). O objetivo é a comparação em três pontos: **publicado × mCalcLIG × Structura**. Rode os mesmos dados no mCalcLIG executado e preencha as colunas `mcalclig_*` em `VERIFICACOES_A_PREENCHER.csv`.

Atenção: a comparação com o valor publicado **não conta como validação contra o mCalcLIG**; o `RELATORIO.md` continua dizendo que nenhum caso foi validado contra o mCalcLIG executado. Os casos publicados são de uma base com tração (N = 0, momento puro): o mCalcLIG segue a NBR 8800 e não dá Mj,Rd nem Sj,ini pela EN; use-os para comparar as verificações que ele tem (espessura da placa, chumbadores, solda) e registre as diferenças.
