# Especificação da interface do módulo CBFEM (Adendo 7, item 2.5)

Fonte: protótipo "Structura CBFEM — protótipos de interface" (6 telas: Início, Modelo, Verificação, Rigidez, Relatório e a janela de Progresso; dados ilustrativos). Este documento não altera o protótipo nem a identidade visual: azul `#0d7fb9` / `#0a6a9b`, fundo `#f2f5fa`, bordas `#cbd4e2`, cores de aproveitamento de `DesignColors.h` (0,7 / 0,9 / 1,0).

Nada aqui está implementado em `src/ui/`. O contrato (a) é o que o `cbfem_host` já entrega ou ainda não entrega.

## (a) Mapa tela → `result.json` e o que falta

Legenda: **tem** = já no resultado v2; **falta** = campo novo a definir (propostos abaixo); ⊘ = depende de decisão do dono.

### Início
| Elemento da tela | Origem | Estado |
|---|---|---|
| Lista de ligações do projeto (tipologia, estado) | modelo do Structura (não é do host) | fora do contrato do host |
| Nó do modelo global (barras, seções, combinações) | Structura | fora do host; entra como `model` na entrada |
| Modelos parametrizados (chapa de extremidade, emenda, base, gusset, cantoneira dupla, T-stub) | `templates::build*` | **tem** só T-stub e as famílias já feitas; gusset e cantoneira dupla **faltam** |
| Análises recentes: tipos calculados, aproveitamento, estado (atende/desatualizada/rascunho), data | índice local da sessão | **falta** `inputHash` ↔ resultado (o hash existe: `identity`), a data e o estado "desatualizada" saem da comparação de hash |

### Modelo
| Elemento | Origem | Estado |
|---|---|---|
| Barras, seções, aços; esforços por combinação; equilíbrio do nó | entrada (`plates`, `loadCases`) e `equilibriumError` por caso | **tem** (resíduo por caso) |
| Chapas, cortes, furos, enrijecedores, parafusos, soldas, contato, chumbadores | entrada v1/v2 | **tem**; "operações de fabricação" **falta** (hoje só `FabricationModel` na camada de detalhamento) |
| Validação: avisos/erros com caminho do campo | `issues` da validação | **tem** o caminho e a mensagem; **falta** a severidade (aviso × erro) como campo, hoje só há recusa |
| Parâmetros (d_viga, t_chapa, gola) | `templates` | **falta** a lista de parâmetros expostos pelo modelo parametrizado |
| Editor de contorno 2D | `Plate` com contorno | **tem** (chapas recortadas A2.5) |
| "Atualizar do Structura / Devolver ao Structura" | integração | fora do host; **devolver** depende de D9 e do formato de retorno ⊘ |

### Calcular / Progresso
| Elemento | Estado |
|---|---|
| Caso, passo k de n, % | **falta** progresso por NDJSON (host já roda em processo separado e aceita cancelar); definir `progress{case,step,steps,iteration,residual}` |
| Tempo, memória, iterações, contato (pontos ativos), parafusos em escoamento | memória e limite **têm** (`memoryMB`); o restante **falta** no fluxo de progresso |
| Cancelar | **tem** (grupo `cancelar` do host) |
| Tipos de cálculo (tensão-deformação, rigidez, flambagem) | tensão-deformação e rigidez **têm** (rigidez sai por caso com momento); flambagem **falta** no host (existe só no módulo de cascas do Structura) |

### Verificação
| Elemento | Campo | Estado |
|---|---|---|
| Resultados gerais (chapas ε_pl/limite, parafusos, soldas, contato, flambagem) | `cases[].utilization`, `governing.component`, `bolts[]`, `welds[]` | **tem** chapas/parafusos/soldas; **contato** (% de uso) e **flambagem** **faltam** |
| Governa, resultado, status INDICATIVO | `governing`, `utilization`, `indicative` | **tem** (INDICATIVO sempre) |
| Comparação com a verificação analítica | `tools/validacao_idea` e o módulo analítico (mCalcLIG) | fora do host; compor na UI com a verificação analítica do Structura |
| Mapa de cor (σ eq, ε pl, deslocamento, contato), malha, deformada, forças nos parafusos | `fields` (VTU) | **tem** σ eq e ε pl; **deslocamento** e **contato** como campo **faltam** conferir no VTU |
| Caso e fator de carga (slider) | `curve[]` (fator, deslocamento) por caso | **tem** a curva; o **campo em fator intermediário** **falta** (o VTU hoje sai no limite) |
| Ponto lido (clique) | consulta ao VTU na UI | a UI lê do VTU |
| Tabelas por chapa/parafuso/solda (t, aço, σ máx., ε pl, limite, aproveitamento) | `plates[]` no resultado | **σ eq máx. por chapa** e **ε pl por chapa** **faltam** como campos (hoje só o máximo global e o componente governante) |
| Exportar VTU, imagem | arquivo VTU | **tem** VTU; imagem é da UI |
| Vista 2D com tensão de uma chapa | VTU filtrado por região | **falta** o identificador de região (chapa) em cada célula do VTU |

### Rigidez
| Elemento | Campo | Estado |
|---|---|---|
| Curva M–φ | `cases[].rigidity.points[{moment,rotation}]` | **tem** (Adendo 7, 2.3) |
| M_j,Rd, S_j,ini, φ_Cd | `rigidity.mjRd/sjIni/phiCd` | **tem** |
| M_Ed, φ em M_Ed, rigidez secante em M_Ed | `rigidity.med/phiEd/secantEd`, `medReached` | **tem** |
| 2/3 M_j,Rd e regra de uso | `rigidity.aboveTwoThirds`, `secantTwoThirds` | **tem** |
| Classificação (rígida/semirrígida/articulada), limites S_j,R e S_j,P, nota | `rigidity.classification` (entrada `classification`) | **tem**; sempre `indicative: true` |
| Esforço analisado (My, Mz, N) | um caso por esforço | **tem** para momento (a rotação é medida em torno do eixo do momento do caso); para **N** (rigidez axial) **falta** definir (hoje o caso sem momento não tem curva) |
| Vão da viga e E I/L | entrada `classification.beamStiffness` | **tem** (E Iv/Lv em N·mm/rad; a UI calcula a partir do vão e da seção) |
| Fim da curva e φ_Cd | critério de capacidade do caso | **tem** (decisão do dono, Adendo 8): a curva termina no MESMO critério que define M_j,Rd (hoje 5 % de deformação plástica, provisório) ou na ruptura de parafuso/solda, o que vier primeiro. **Não** se usa 15 % (o texto do protótipo "fim: ε_pl 15 %" deve ser trocado por "fim: critério de capacidade"). Opcional, não feito: segunda série "pós-limite, não usar no projeto" |
| Exportar CSV / DXF | UI a partir de `points` | UI |
| Aplicar rigidez ao nó (integração) | `classification.globalStiffness` | **tem** o valor; a escrita no Structura depende de D9 ⊘ |

### Relatório
| Elemento | Estado |
|---|---|
| Conteúdo selecionável, memorial, lista de materiais | UI + `FabricationModel` (lista de materiais **tem** na camada de detalhamento) |
| Rastreabilidade: entradas, malha, integração, medida de deformação, motor, status | `variant{...}`, `identity`, `assumptions[]` **têm**; **falta** a versão do motor como campo (`engineVersion`) |
| PDF/DOC, DXF das chapas, IFC | UI e detalhamento; IFC **falta** |

Campos propostos (versão 2 do resultado, apenas acréscimos): `engineVersion`, `cases[].plates[{id,t,steel,sigmaEqMax,epsPl,limit,utilization}]`, `cases[].contact{activePoints,utilization}`, `progress` (NDJSON), severidade em `issues`, região por célula no VTU.

## (b) Onde cada tela vive

Recomendação: **uma janela própria do módulo (`CbfemWindow`), aberta a partir de uma tela ou aba do Structura**, com as seis telas como abas internas (Início, Modelo, Verificação, Rigidez, Relatório), e o Progresso como diálogo não modal.

Motivos: o módulo roda em processo separado (`cbfem_host`), tem ciclo próprio (análise → resultado → devolver) e três vistas 3D simultâneas seriam pesadas dentro da janela principal; a janela própria permite fechar sem perder a análise e manter o Structura utilizável. A tela **Início** também aparece como atalho na aba Ligações da janela principal (botão "Abrir no CBFEM" por ligação).

Alternativa (aba dentro da janela principal): reaproveita a barra e o projeto abertos, mas mistura dois modelos de seleção e carrega o visualizador em todas as sessões. Não recomendada.

Decisão do dono (Adendo 8): **janela própria** (confirmada).

## (c) Widgets

Reaproveitados (existem em `src/ui/`):
- Faixa de comandos: `RibbonWidgets` (`RibbonPage`, `RibbonGroup`, `RibbonButton`) e `MainWindowRibbon` como modelo de montagem; `Theme` para cores e fontes; `DesignColors.h` (`designEtaColor`) para os aproveitamentos.
- Visualização: `ViewCubeWidget` (cubo de vista), `ColorLegendOverlay` (legenda em 10 faixas), viewer VTK do módulo (A4).
- Gráficos: `JointCharts` (`MomentRotationChart`, `ClassificationChart`) para a tela de Rigidez; `MechanicalCurveWidget` para curvas carga × deslocamento.

A criar (em `src/ui/cbfem/`, atrás de `STRUCTURA_CBFEM_UI`):
- `CbfemWindow` (abas + estado da análise), `CbfemStartPage`, `CbfemModelPage`, `CbfemVerificationPage`, `CbfemRigidityPage`, `CbfemReportPage`.
- `CbfemProgressDialog` (lê o NDJSON do host, botão cancelar).
- Árvore de modelo (barras, operações, validação), painel de propriedades por chapa, editor de contorno 2D.
- `HostClient` (inicia o `cbfem_host`, envia o JSON, lê progresso e resultado; sem lógica de cálculo).
- Tabelas de resultado por componente (modelo `QAbstractTableModel`).

## (d) Plano de testes de UI

1. **Modelos sem janela**: `HostClient` e modelos de tabela testados em `QTest` com o `cbfem_host` real (concluído, inválido, falta informar, cancelar, memória), sem tela.
2. **Mapa campo → célula**: teste que carrega um `result.json` de referência e confere cada valor exibido (aproveitamentos, M_j,Rd, S_j,ini, classificação) contra o JSON, e que campo ausente mostra "⊘ falta informar" e não zero.
3. **Estados**: um teste por estado de cada tela (vazio, calculando, atende, não atende, ⊘, desatualizada, erro do host).
4. **Instantâneos** (`QWidget::grab`) das 5 telas com dados fixos, comparados por tolerância de pixel, para a identidade visual (cores acima).
5. **Cancelamento e processo morto**: cancelar no meio, host encerrado de forma anormal, saída parcial.
6. **Acessibilidade e teclado**: ordem de tabulação, tamanho mínimo dos botões (44 px do protótipo).
7. **Manual guiado** (roteiro do dono): abrir ligação do projeto, calcular, ler ponto, exportar VTU, classificar, gerar relatório.

## Perguntas ao dono
2. (Respondida no Adendo 8) Fim da curva = critério de capacidade; sem 15 %.
3. (Respondida no Adendo 8) Gusset e cantoneira dupla entram no primeiro lote. Janela própria confirmada.

## Arquivo de modelo `.cbfem.json` (Adendo 10, 2.3)

O arquivo de modelo do `cbfem_app` é o JSON de entrada do `cbfem_host` (`input.json`), esquema `structura.cbfem.input`, **versão 3**, com extensão `.cbfem.json`. Nada vai para o `.dat` do Structura.

| Versão | Carrega | Quem grava |
|---|---|---|
| 1 | modelo básico (sem variantes) | o padrão do `toJson` quando nada de v2 ou v3 é usado: a saída continua igual, bit a bit |
| 2 | v1 + variantes (`numerics`, `classification`, medida de deformação, `elementSize` por chapa, parafuso entre chapas) | modelos com algum campo de variante |
| 3 | v2 + `typology`, `origin`, `generatorSignature` | todo modelo vindo de gerador (`templates::build*`) ou com origem do Structura |

Campos novos da v3 (todos opcionais; ausentes = `custom` e `new`):

```json
{
  "schema": "structura.cbfem.input", "version": 3,
  "typology": "tstub",
  "origin": { "kind": "node", "ids": ["no-12", "barra-7"] },
  "generatorSignature": "4f2a9c1e7b3d0a58",
  "...": "demais campos da v1/v2 sem mudança"
}
```

- `typology`: id do template (`tstub`, `endplate`, `splice`, `gusset`, `doubleangle`, `baseplate` quando existir) ou `custom`. `custom` é sempre INDICATIVO.
- `origin.kind`: `project` (ligação do projeto), `node` (nó do modelo global) ou `new` (criado no próprio aplicativo); `ids` são os ids do Structura, só como rastro: nunca entram no cálculo nem na impressão digital.
- `generatorSignature`: impressão digital (`modelFingerprint`, `Femdll/src/cbfem/reference.h`) do modelo no momento em que o gerador o entregou. Se o conteúdo mudar depois (editado à mão), a assinatura deixa de conferir e o selo cai para INDICATIVO. Não é proteção contra fraude: só distingue "gerado" de "editado". Os casos de carga e as premissas não entram na assinatura, mas a direção da carga e a presença de momento entram no domínio de validade.

**Regras de migração**
1. v1 → v2 → v3 são aditivas: uma v1 ou v2 válida continua válida e é lida sem `typology` (= `custom`, `origin` = `new`, sem assinatura): resultado sempre INDICATIVO.
2. Os campos da v3 numa entrada v1 ou v2 são **recusados** ("tipologia, origem e assinatura exigem a versao 3"); os de variante numa v1, idem (já era assim).
3. Versão acima de 3: recusada (código 2). Não há migração para baixo.
4. Ao salvar, o aplicativo grava a menor versão que carrega os campos usados (v3 se houver tipologia ou origem).
5. `limits.timeSeconds` e `limits.maxSteps` (opcionais) não são parte do modelo: pedem tempo limite e máximo de passos por caso ao host (Adendo 10, 1.4). Resultado v3: `failureCode` ∈ {`timeout`, `maxSteps`, `noConvergence`, `cancelled`, `failed`} quando `status` = `failed`.

**Resultado `structura.cbfem.result` versão 3:** inclui `reference` ({`caseId`, `verdict`, `inDomain`, `distanceToDomain`, `status`, `fromGenerator`, `differencePercent`, `reason`, `outside`, `text`}) e `indicative` = falso somente com `reference.status` = `validated`. Ver CASOS_REFERENCIA.md, 5.1.

## Memorial do lado do motor (Adendo 10, 2.4)
`cbfem_memorial <pasta>` lê `input.json` e `result.json` e grava `memorial.md` e `memorial.html` na mesma pasta (saída 0; 2 = arquivo ausente ou inválido). Não calcula e não exige direito de uso. Conteúdo: resumo e selo, entradas, malha e medida, tabelas por componente, momento-rotação (tabela; no HTML também o gráfico), lista de materiais das peças do modelo e premissas. Campo ausente sai como ⊘; todo texto dos arquivos é escapado. Massa: 7850 kg/m³, só das chapas; parafusos e soldas sem massa.

**PDF e DOC: não implementados.** Candidatas, só avaliadas pelo que se conhece das licenças (nada instalado; conferir o texto antes de adotar): HTML impresso em PDF pelo próprio Qt (`QTextDocument` + `QPdfWriter`, LGPL, já no projeto, sem SVG completo); libharu (zlib/libpng, só PDF, desenho manual); DuckX (MIT, DOCX simples). Caminho sugerido: Qt para PDF, sem dependência nova; para Word, avaliar o exportador `.docx` que o Structura já usa no memorial dele.
