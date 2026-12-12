# CBFEM — memorial em PDF e DOCX (Adendo 11, A3)

**Estado:** proposta fechada, nada implementado, nada instalado.

## Proposta

| Saída | Como | Biblioteca | Licença e ligação | Tamanho |
|---|---|---|---|---|
| PDF | `QTextDocument` recebe o `memorial.html` e imprime em `QPdfWriter` (A4) | Qt Gui, já carregado pelo `cbfem_app` | LGPL v3, DLL (dinâmica); nenhuma DLL nova além das que o app já distribui (`Qt6Core`, `Qt6Gui`, `Qt6Widgets`) | pequeno (uma função de exportação e a imagem do gráfico) |
| DOCX | montar um `Structura::Report::ReportDocument` a partir de `input.json` e `result.json` e chamar `writeDocx` | `src/report/DocxWriter` do próprio Structura: OOXML e ZIP escritos à mão | código do projeto; sem dependência | médio (montar o `ReportDocument`) |

`Qt PrintSupport` não é necessário: ele só serve para imprimir em impressora física. O `.doc` binário antigo não entra; o Word abre `.docx`.

## O que o Qt não faz e como contornar

- `QTextDocument` entende um subconjunto de HTML e CSS e **não desenha SVG em linha**. O gráfico momento-rotação do `memorial.html` tem de entrar como imagem: o app desenha o `CbfemMomentRotationWidget` em um `QImage` e o registra como recurso do documento. Sem isso o gráfico some do PDF em silêncio; o teste tem de exigir a imagem.
- Quebra de página em tabela longa é automática e sem repetição de cabeçalho.
- O PDF sai com as fontes do sistema; nos testes fora da tela é preciso `QT_QPA_FONTDIR`.

## Reaproveitar o DocxWriter

`cbfem_app` passa a compilar `src/report/DocxWriter.cpp`, `MathParser.cpp` e o que `ReportModel` pedir, **sem editar nenhum deles**, referenciados pelo `CMakeLists.txt` de `src/ui/cbfem`. O `DocxWriter.cpp` inclui `app/ProductInfo.h`, gerado por `cmake/ProductInfo.cmake`; se gerar esse cabeçalho no build do módulo sozinho arrastar mais do que o nome do produto, a alternativa é um escritor mínimo próprio (parágrafos e tabelas), trabalho a mais. Não verificado por compilação nesta fase.

## Testes previstos (C2-d)

1. PDF: arquivo começa com `%PDF`, tem mais de uma página quando as tabelas pedem, e o documento de origem contém o recurso do gráfico.
2. DOCX: o ZIP contém `word/document.xml`, e esse XML contém o selo, a tipologia e um valor de cada tabela.
3. Campo ausente sai como ⊘ nos dois formatos.

## Alternativas descartadas

| Candidata | Licença | Motivo |
|---|---|---|
| libharu | zlib | fora da lista permitida e obriga a diagramar à mão |
| DuckX | MIT | dependência nova para algo que o projeto já tem |
| PoDoFo | LGPL/MPL | dependência nova, só para PDF |

## Decisão provisória
PDF pelo Qt e DOCX pelo `DocxWriter`. Se revertida, só a camada de exportação do app muda; o memorial Markdown/HTML do motor não muda.
