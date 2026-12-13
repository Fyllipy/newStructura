# CBFEM — coleta dos resultados do IDEA (Adendo 16, G3 e G4)

O IDEA é executado à mão pelo dono, com os **valores padrão**; o que for usado é anotado na planilha do caso.

## Passos

1. Importar o IOM do caso (`IDEA_IMPORT_LOG.md`).
2. Copiar `tools/validacao_idea/saida/coleta_<caso>.csv` para uma pasta **fora do repositório** e preencher a coluna `valor` (aceita vírgula decimal). Campo sem resposta fica vazio.
3. Entregar os números no chat (ou o caminho do CSV preenchido).
4. `python tools/validacao_idea/coleta.py tabela PASTA` imprime nosso, manual, IDEA, livro e as distâncias.

Obrigatórios: `versao_idea` e `carga_limite_kn` (ou `fator_de_carga` com `carga_aplicada_kn`). Se vierem os dois, têm de concordar dentro de 1 %.

## Onde ler cada configuração

Os nomes abaixo vêm da documentação pública do IDEA StatiCa e **não foram vistos na sua versão**. Se um caminho não bater, anote onde achou e eu corrijo.

| Campo | Onde |
|---|---|
| Versão | Help / About |
| Norma, γM0, γM2, γc | configuração de norma do projeto (Code setup), bloco de fatores parciais |
| Malha | Code setup, bloco de análise e malha: tamanho mínimo e máximo do elemento e número de elementos na maior alma ou mesa |
| Deformação plástica limite | Code setup, bloco de análise |
| Tipo de análise (EPS, DR, ST) | seletor de análise, antes de calcular |
| Carga limite ou fator | resultado da análise DR; ou, em EPS, a maior carga em que tudo passa |
| Componente e modo que governam | resumo dos resultados |
| Deformação plástica máxima, parafusos, chumbadores | tabelas de chapas, parafusos e chumbadores dos resultados |

## Ligação com o selo e o memorial

A segunda coluna do selo e do memorial (Adendo 15) ainda **não** está no código. Ela será ligada junto com as duas colunas do Adendo 15, lendo os mesmos números desta planilha.
