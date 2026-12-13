# CBFEM — importação do IOM no IDEA StatiCa (retorno do dono)

O IDEA é executado só à mão pelo dono (Adendo 16). Arquivo: `tools/validacao_idea/saida/tstub_tf20.xml`, gerado por `python tools/validacao_idea/iom_gerar.py`.

**Como importar:** IDEA StatiCa Checkbot → novo projeto → **Import IOM** → escolher o arquivo → abrir a ligação (botão direito → Open).

**O que conferir ao abrir:** 2 barras chatas 100 × 20 opostas; 2 mesas 300 × 100 × 20 encostadas; 2 parafusos M24 8.8 a 165 mm um do outro; 4 soldas de filete, garganta 10 mm; tração de 100 kN em cada barra. Se a barra vier girada (20 × 100 no lugar de 100 × 20), ou se algo faltar, anotar.

**Pontos não conferidos contra exemplo público:** o conjunto de parafuso (`BoltAssembly`), a seção retangular como barra e a orientação dela, o corte das barras junto das mesas (não gerado).

| Data | Versão do IDEA | Resultado (abre / erro) | Mensagem exata ou observação | Correção |
|---|---|---|---|---|
| 12/12/2026 | não informada | erro | "referencia de objeto não definida para uma instância de objeto" (`tstub_tf20.xml`, commit `893d358`) | listas vazias da ligação e do modelo, `Plates`/`Cuts` da barra, dados do parafuso no `BoltGrid`, `ConnectedPartIds`, campos vistos nos exemplos públicos; versões em degraus `d1` a `d4` |
| 12/12/2026 | 24.0 | erro | o exemplo público `OneConnectionImport.xml` (formato `OpenModelContainer`, o da API) também falhou | tentar o par `tstub_tf20_checkbot.xml` + `.xmlR` (raízes `OpenModel` e `OpenModelResult`, forma do `SaveToXmlFile`); causa não confirmada |
| 12/12/2026 | 24.0 | erro | mesma mensagem com os pares `.xml` + `.xmlR` | pelo registro do Checkbot: o nosso falha na leitura do modelo, ao montar a ligação; o exemplo público passa dessa etapa e falha depois, ao gravar a ligação no projeto. Próximo passo: comparar com um IOM exportado pelo próprio IDEA 24.0 |
| 12/12/2026 | 24.0 | aguarda teste | o dono exportou um IOM da própria 24.0 (fora do repositório, não versionado) | gerador reescrito com a mesma ordem e o mesmo conjunto de elementos; valores continuam os nossos; `ConnectionSetup` não é escrito (vale o padrão da instalação) |
| 12/12/2026 | 24.0 | erro | formato novo; o export do próprio IDEA também falha | pelo registro: o erro de leitura do modelo sumiu; resta a falha ao gravar a ligação no projeto, igual nos três arquivos (nosso, exemplo público, export do IDEA). Avisos sobre o nosso modelo: chapas e soldas atravessam as barras (falta o corte das barras). Próximo: projeto novo; abrir o `.ideaCon` gerado no Connection |
| 12/12/2026 | 24.0 | **abre** | o dono informou que deu certo (`tstub_tf20`) | G1 concluído; falta conferir orientação, peças e esforço, e cortar as barras na face das mesas |
| 12/12/2026 | 24.0 | abre, sem avisos | captura de tela do dono | almas giradas 90° (100 mm ficou na linha dos parafusos) e só uma solda por alma; corrigido: `Width` = b, `Height` = tw, e um filete duplo por alma. Aguarda conferência |
| 12/12/2026 | 24.0 | **confere** | captura de tela do dono (`tstub_tf20`) | orientação das almas, mesas, parafusos, duas soldas e 100 kN de tração conferidos; gerados `tstub_tf10` e `tstub_tf30` |
| 12/12/2026 | 24.0 | erro no cálculo | "Foram encontradas soldas duplicadas: CUT1, S1" | a solda passa para o corte da barra (`IsWeld`, garganta, filete duplo); sem `WeldData` separado. Aguarda teste |

## Se o erro continuar: ordem de importação

Todos em `tools/validacao_idea/saida/`. Parar no primeiro que der erro e informar qual foi.

| Ordem | Arquivo | O que tem | Se falhar aqui, o problema está em |
|---|---|---|---|
| 0 | exemplo público `OneConnectionImport.xml` (fora do repositório) | ligação real do repositório do IDEA | o procedimento ou a versão instalada, não o nosso arquivo |
| 1 | `d1_barras_ipe.xml` | 2 barras IPE180, sem peças | o esqueleto do modelo |
| 2 | `d2_barras_chatas.xml` | 2 barras chatas | a seção chata (`Rect`) |
| 3 | `d3_chapas.xml` | + 2 mesas | a chapa |
| 4 | `d4_soldas.xml` | + 4 soldas | a solda |
| 5 | `tstub_tf20.xml` | + parafusos (completo) | o grupo de parafusos |
