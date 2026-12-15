# CBFEM — plano e estado (Adendo 14-B)

Uma linha por item. Atualizado no mesmo commit de cada item. A data é a do commit. **Prova:** `FV` = fase vermelha registrada; `mut` = mutação; `ctest` = bateria completa; "não verificado" = sem prova localizada ao montar esta tabela.

Estados: feito, em andamento, a fazer, bloqueado.

## Já entregue (Adendos 8 a 10-B)

| Item | Estado | Commit (data) | Prova | Decisão provisória | Pendência do dono |
|---|---|---|---|---|---|
| 8: mola, fim da curva M–φ, η por tipologia | feito | `b0fca8b`, `3bf5052` (11/12) | não verificado | mola 1e-5; η da Tab. 5.2 | — |
| 8: casos de referência, medida (b), modelos | feito | `49b5e45` (11/12) | não verificado | medida (b); critério 5/10 % | — |
| 8: interface em janela própria (esqueleto) | feito | `5b784f5` (11/12) | não verificado | — | — |
| 8-B | não verificado | — | não verificado | — | — |
| 9: My fora do centro registrado | feito | `d2128b7`, `1feaa44` (11/12) | não verificado | — | — |
| 10 1.2/1.3b: selo e domínio | feito | `45deeff` (12/12) | FV depois do código; mut parcial (ver dívida) | caixa envolvente; folga 1e-9 | — |
| 10 1.3a: ponte e referência | feito | `e121097`, `0ffdea3` (11/12) | documento | — | — |
| 10 1.4: limites de tempo e passos | feito | `4dc1121` (12/12) | ctest; FV a fazer (11-B3) | — | — |
| 10 2.2: `cbfem_app` | feito em parte | `072a88e`, `1ea023f` (12/12) | FV; ctest | abre visualizador externo | — |
| 10 2.3: JSON v3 | feito | `87146b2` (12/12) | ctest | — | — |
| 10 2.1/2.4: base de pilar e memorial | feito em parte | `ea00643` (12/12) | FV; ctest | Ec/h informado | critério da base |
| 10-B: botão | feito | `6ec4e2c`, `6122a40` (12/12) | FV; ON/OFF; ctest | desabilitado na Demo | distribuição do app |

## Adendo 11 e 11-C

| Item | Estado | Commit (data) | Prova | Decisão provisória | Pendência do dono |
|---|---|---|---|---|---|
| A1 contorno livre (estudo) | feito | `747c677` (12/12) | documento | M1 ortogonal | — |
| A2 base: dois ramos e NBR 6.7 | feito | `747c677` (12/12) | script de aritmética | ramo sem alavanca | — |
| A3 PDF/DOC (proposta) | feito | `747c677` (12/12) | documento | Qt e `DocxWriter` | — |
| A4 plano da ponte | feito | `747c677` (12/12) | documento | `custom` sem gerador fiel | aceitar `custom` |
| 11-C Passo 0 (limpeza, linha de base) | feito | df0a6886 | `git diff` de `Femdll/src` vazio; `ctest` ON 71/71, OFF 72/72 (9 pulados), golden 2/2; `DIVIDA_MUTACAO.md` | — | — |
| B1 (mutação antiga) | substituído pelo 11-C | — | — | — | — |
| B2 base: sensibilidade | feito | 5054e5b1 | sensibilidade em CASOS_REFERENCIA 1.7; REPROVADO mantido | k13 como rigidez de referência | — |
| B3 limites: fase vermelha | feito | f5b4ef08 | FV em 12/12 (2 falhas sem os limites; feita depois do código) | — | — |
| B4 CSV com BOM e opção | feito | 6fc7ddd1 | FV (sem BOM, TestCbfemApp.cpp:195); UI 2/2 | — | — |
| B5 memorial: arquivo de referência | feito | e501f0f1 | FV (6 arquivos ausentes); 10 de 10 alterações no memorial derrubam | — | — |
| C1 base de pilar H com momento e compressão | **feito** (medido; base INDICATIVA) | 88fd1d0 e este commit | CASOS_REFERENCIA.md, 1.12 | contato de topo na compressão |
| C2 app: mapa de cor, DXF, modelo, relatório | **feito** | 324c48d, d173652, 66f3d15, 610954cf | FV por item; TestCbfemApp 22/22 | — | o app precisa de `cbfem_generate`, `cbfem_memorial` e das DLLs do VTK ao lado |
| C3 contorno livre M1 (ortogonal) | **feito** | 585247c2 | 16 falhas -> 0 | — | sem caso de referencia; M2/M3 em estudo |
| D1 a D4 ponte | **feito** | a7e028c, 4522433, botão, 64765ca (13/12) | TestCbfemExport; TestCbfemApp; build dev 4/4 | nó selecionado vai direto, críticas | clicar no botão dentro do programa |
| Interface conforme o mockup | **feito em parte** | 64765ca (13/12) | FV (2 falhas no app, 2 na exportação) | operações de fabricação desligadas; mapa com fundo escuro | cubo de vista, editor de contorno, ponto lido, janela de progresso |
| Integração na espessura (Simpson 5) | **feito** | a7b3eca (13/12) | CASOS_REFERENCIA 1.13 | Simpson 5 como padrão | T-stub tf10 REPROVADO (+14 %) |
| D5 devolver rigidez | bloqueado | — | — | — | **autorização** |

## Adendo 12

| Item | Estado | Observação |
|---|---|---|
| E0 a E5 token do módulo | a fazer na **rodada seguinte** (ordem do dono) | só local, nada publicado |

## Adendo 13 (depois do B, antes da C1)

| Item | Estado | Commit | Prova | Observação |
|---|---|---|---|---|
| R1 apoio da base | feito | 88fd1d0c | FV (queda, 5 + 10 falhas); T1/T2 REPROVADO (+55 %/+60 %), INDICATIVO | o código já tem apoio só em compressão; falta derivar da geometria |
| R2 solda à malha | **parado no limite** (opção desligada) | e302164c | FV (5 falhas) | tf 20: rigidez 7,8e-4 > 5e-4; My em u = 30 não converge |
| R3 rigidez do chumbador | feito | 8f492068 | FV (3 falhas); base +56,7 % e pilar H +50 %, seguem REPROVADOS | — |
| R4 Kv do parafuso | feito | bb0e1767 | FV (4 falhas); emenda 119,54 (informado) e 117,63 (k11) | — |
| R5 tensão normal na solda | feito | 86801a03 | FV (3 falhas); Femdll 10/10; selo inalterado | só modo comparação |
| R6 penalidade do contato | feito | 6644a889 | medição (REVISAO_MODELAGEM, R6) | padrão 1 mantido; 0,1 muda a base em −15 % |
| R7 limite de 5 % e aços | feito | 6644a889 | documento | configurável, padrão 5 % |
| R8 introdução da carga | feito | 6644a889 | medição (REVISAO_MODELAGEM, R8) | converge a partir de 2 alturas |
| R9 classificação NBR | feito | 19aae862 | FV da tela; regra já testada em rigidez-curva; UI 2/2 | parece já atendido; conferir |
| R10 alavanca pela NBR | feito | 388166f3 | manual e medição em CASOS_REFERENCIA 1.8; 2 ATENÇÃO, 2 REPROVADO (para menos) | — |

## Adendo 14 (depois do R2; antes de C3 e D)

| Item | Estado | Commit | Prova |
|---|---|---|---|
| S1 restrições multiponto, RBE3 | feito: (a), (b), (d), (e); (c) medido e parado | 583bf4da | FV (9 e 12 falhas) |
| S2 flambagem linear | **feito** | 970c8054 | FV (12 e 6 falhas); 45/45 ligações, ctest 9/9 | protensão e rigidez geométrica dos conectores fora |
| S3 testes de validação faltantes | **feito** | e302164, 7970847 | patch e flexão pura já existiam; RBE3, travamento L/t 10 a 1000 e LBA novos | |
| S4 triângulo (só estudo) | feito | 127db523 | documento, referências a conferir |
| S5 perfis de malha | **medido e proposto** (PERFIS_DE_MALHA.md) | c3f50016 | medição |
| Arco de comprimento (registrar que não) | feito | 127db523 | documento |
| 14-B este rastreador | feito | df0a6886 | — |

## Adendo 15 (depois do R6/R8; antes do resto do S1 e da C1)

Decisão do dono (13/12/2026): **o IDEA deixa de ser referência**. A comparação é sempre com o livro e os cálculos manuais; o selo e o memorial não ganham coluna do IDEA. As opções já implementadas continuam opcionais.

| Item | Estado | Commit | Prova |
|---|---|---|---|
| Regra nova e correção (prioridade NBR) registradas | feito | 4ed998fd | documento |
| Coluna "norma de referência" nos quadros de casos | feito | 6897d52 | documento |
| Proveniência dos parâmetros | feito, com o efeito medido; coluna do IDEA cancelada | — | — |
| P1 medida de deformação (pico, sem suavização) | opção já existe; medida na base tp30 (PROVENIENCIA_PARAMETROS.md) | 49b5e45 | — |
| P2 chumbador: área bruta, Lb, resistência (padrão NBR; IDEA como opção) | feito como opção; efeito medido | 27cb032 | ver commit |
| P3 apoio de Winkler (opção) | feito como opção; efeito medido | 27cb032 | ver commit |
| P4 decomposição do caso 1.5 (seção 1.10) | feito (diagnóstico e varredura) | 6897d52 | — |
| P5 limite plástico em duas direções (só cálculo) | feito (1.11) | 6c7c9b75 | cálculo manual |

## Adendo 16

**Encerrado por decisão do dono (13/12/2026).** G1 (IOM do tf20) ficou pronto e abriu no IDEA 24.0; G2 a G4 não continuam. Os números lidos ficam em `RESULTADOS_IDEA.md` só como registro.

## Adendo 17 (13/12/2026)

| Item | Estado | Observação |
|---|---|---|
| 1a, 1d: desfazer, local da rigidez, blocos do `.dat` | feito (levantamento) | `FASE_D_PLANO.md` |
| 1b: rigidez exibida com o selo, sem gravar | feito | fase vermelha (rótulo ausente), depois 31/31 |
| 1c, 2a, 2c: rigidez, amostras do livro, critério proposto | feito | `CASOS_REFERENCIA.md`, 1.14 a 1.16; selos não reclassificados |
| 2b: variação do parafuso no tf30 | feito | 1.14 |
| 2b: tf10 e tf20 sem o furo | feito (medição) | `CASOS_REFERENCIA.md`, 1.19 |
| 3: base de pilar, colunas por norma e γ | feito | 1.17 |
| 4a: validação M1 por cálculo manual | feito | 1.20: ATENÇÃO, REPROVADO (lado seguro) e VALIDADO |
| 4b: o que falta para M2 e M3 | feito | `CONTORNO_LIVRE.md` |
| 5: hashes, revogação da regra do IDEA, build dev | feito | `DECISOES_DO_DONO.md` |
| 5: mutação (dívida do selo, RBE3, LBA, Simpson) | **a fazer** | exige build |
| 6: plano da ligação inteira | feito | `PLANO_LIGACAO_INTEIRA.md` |
| Correção do dono: o nó inteiro, todas as barras juntas | feito na tela; **cálculo a fazer** | a vista monta todas as ligações; com duas ou mais, gerar fica bloqueado |
| Arquivos `.ideacon` | **recusado** | formato cifrado de terceiro; nada lido nem copiado |
| Ligação inteira L1: pressão de contato NBR 6.3.3.3 | feito | fase vermelha 107 kN contra 21 kN; depois +0,38 % e +0,10 % |
| Ligação inteira L2: interação NBR 6.3.3.4 no modo produto | feito | 0,00 % contra o manual a 45° |
| Fase E: host exigir token por padrão | proposta registrada | `FASE_D_PLANO.md`; nada ligado |

## Commits depois da última linha registrada

| Commit | Data | Assunto |
|---|---|---|
| `c3f5001` | 13/12 05:02 | CBFEM: perfis de malha medidos (Adendo 14, S5) e medicao da base de pilar com momento (C1) |
| `2c2de2a` | 13/12 05:26 | CBFEM: base de pilar com momento e compressao contra o equilibrio (Adendo 11, C1) |
| `324c48d` | 13/12 05:28 | CBFEM app: DXF das chapas com contorno, recortes e furos (Adendo 11, C2-b) |
| `d173652` | 13/12 05:30 | CBFEM app: tela Relatorio com previa do memorial e PDF (Adendo 11, C2-d) |
| `66f3d15` | 13/12 05:35 | CBFEM: aba Modelo gera os templates e mostra a previa 2D (Adendo 11, C2-c) |
| `610954c` | 13/12 05:38 | CBFEM app: mapa de cor embutido no lugar do visualizador externo (Adendo 11, C2-a) |
| `585247c` | 13/12 05:45 | CBFEM: chapa de contorno ortogonal (Adendo 11, C3 M1) |
| `a7e028c` | 13/12 05:47 | CBFEM: exportacao da ligacao e do no do Structura (Adendo 11, D1 e D2) |
| `4522433` | 13/12 05:52 | CBFEM: lancador com arquivo, dialogo de exportacao e importacao da origem (Adendo 11, D3 parcial e D4) |
| `3a84ee4` | 13/12 14:15 | CBFEM: botao do Structura oferece exportar ligacao ou no (Adendo 11, D3) |
| `c817c8c` | 13/12 14:20 | CBFEM: localiza o fator limite sem erro de interpolacao em passo largo |
| `a7b3eca` | 13/12 15:43 | CBFEM: Simpson 5 como padrao de integracao na espessura e reclassificacao dos casos |
| `0339dcf` | 13/12 15:53 | CBFEM app: botoes de abrir modelo e abrir resultado na aba Inicio |
| `1014fa5` | 13/12 16:07 | CBFEM app: no build de desenvolvimento calcula sem o token (como o Structura dev dispensa o login) |
| `64765ca` | 13/12 16:29 | CBFEM: no selecionado vai direto para o modulo e a interface segue o mockup |
| `d67ba79` | 13/12 16:30 | CBFEM: coluna do modo produto medida com Simpson 5 (tabela 1.8) |
| `c09facd` | 13/12 16:54 | CBFEM: Adendo 15 medido; efeitos na proveniencia e no rastreador |
| `5c3a5c6` | 13/12 16:54 | CBFEM: rastreador atualizado (Fase D, mockup, integracao) |
| `c969b99` | 13/12 19:23 | CBFEM: o no traz a ligacao do projeto e as tipologias compativeis, desenhadas como no Structura |
| `7b38336` | 13/12 | CBFEM: documentos do Adendo 17 (amostras do livro, rigidez, critério proposto, base por norma, plano da ligação inteira) |
| `444e1bc` | 13/12 | CBFEM app: o nó inteiro na tela e rigidez exibida com o selo, sem gravar |
| `198fae9` | 13/12 | CBFEM Fase E: proposta de o host exigir o token por padrão (só registro) |
| `18ab286` | 13/12 | CBFEM: L1 e L2 (NBR 8800:2024, 6.3.3.3 e 6.3.3.4) e medições 2b e 4a |
| `b624b1e` | 13/12 | CBFEM: parafuso no modo produto pela NBR 8800:2024 (0,75 Ab; 0,45 ou 0,56) |
| `c32a7fe` | 14/12 | CBFEM: selo INDICATIVO enquanto a dívida do selo estava aberta |
| `30446ab` | 14/12 | CBFEM: propostas 1.14b (T-stub), 1.15b (rigidez EN) e 1.20b (contorno livre) |
| `cc4e42d` | 14/12 | CBFEM: testes para sobreviventes de mutação e medidas de desempenho |
| `dd23622` | 14/12 | CBFEM: assinatura fixada também com todas as opções ligadas |
| `5d085d6` | 14/12 | CBFEM: dívida de mutação do selo paga; o selo volta |
| `296d793` | 14/12 | CBFEM: dívida do selo registrada como paga |
| `9d7b020` | 14/12 | CBFEM: estudo de desempenho, mutação de joint_analysis e bateria |
| `f50a639` | 14/12 | CBFEM: testes do fator direcional da solda, borda condensada e alphaCr menor que 1 |
| `1381f5e` | 14/12 | CBFEM: critério de aceite do T-stub e referência do contorno livre |
| `7551822` | 14/12 | CBFEM: análise simbólica reaproveitada, elementos em paralelo; limite de tempo no app |

**Testes em `b624b1e` e anteriores:** solver 10/10 (3 lentos pulados); Structura com o módulo ligado 75/75 com o golden; desligado 72/72 (9 pulados) em três rodadas, com uma falha isolada de `TestConnectionMarks` em paralelo, que não se repetiu em 10 execuções sozinho (instabilidade a investigar). Os testes do Structura foram rodados antes de `b624b1e`, que só muda o CBFEM.

**Testes em `296d793` (14/12):** solver 10/10 (3 lentos pulados); Structura com o módulo ligado 75/75 com o golden; desligado 72/72 (9 pulados). `TestConnectionMarks`: 5 execuções isoladas, 5 em paralelo e 240 sob carga (20 ondas de 12), nenhuma falha; a falha única anterior não foi reproduzida e a função que falhou não ficou registrada.

**L2b (14/12):** solver 10/10 (3 lentos pulados); Structura desligado 72/72 (9 pulados) e ligado com golden 75/75. A etapa **parou no equilíbrio de momentos do parafuso com cortante** (`CASOS_REFERENCIA.md`, 1.22); L3 a L6 não foram iniciadas.

**Correção do parafuso (14–15/12):** o deslizamento passa a ser medido num plano de corte comum (`CASOS_REFERENCIA.md`, 1.23); o equilíbrio de momentos da L2b fecha. L3 não iniciada.

**Selos "a revalidar":** todos os casos com parafuso (T-stubs, chapa de extremidade, emendas, base de pilar) até o dono aprovar a tabela da 1.23. Sem reclassificação.

## Pendências conhecidas

| Pendência | Estado | Onde |
|---|---|---|
| Dívida de mutação do selo (`reference.cpp`, `rigidity.cpp`) | paga em 14/12 (1 sobrevivente equivalente) | `DIVIDA_MUTACAO.md` |
| Dívida de mutação de `joint_analysis.cpp` | aberta: 25 mutantes, 20 sobreviventes, 15 reais (leitura, sem teste) | `DIVIDA_MUTACAO.md` |
| Aprovar a tabela antes × depois do parafuso e liberar os selos | aguarda o dono | `CASOS_REFERENCIA.md`, 1.23 |
| Solda no modo comparação (INDICATIVA): rotação para o plano da garganta | diagnosticada; aguarda o dono | `CASOS_REFERENCIA.md`, 1.3b |
| Desempenho antes da L4 | medido; nenhum parâmetro mudado; propostas A a E aguardam o dono | `DESEMPENHO.md` |
| Propostas T-stub, rigidez EN e contorno livre | aguardam o dono | `CASOS_REFERENCIA.md`, 1.14b, 1.15b, 1.20b |
| My fora do centro não converge | aberta (R2) | `CASOS_REFERENCIA.md`, 4 |
| Base de pilar (1.5): Simpson 5, −5,35 % com alavanca (EN, referência principal); governa a placa no CBFEM e a alma no manual. Pico no pé da solda 7,63 %, furo 0,04 % | aberta: contato de topo é decisão do dono | `CASOS_REFERENCIA.md`, 1.10, 1.13 e 1.17 |
| Contorno livre | aberta (C3) | `CONTORNO_LIVRE.md` |
| PDF/DOC | aberta (C2-d) | `PDF_DOC.md` |
| D5 | bloqueada | dono |
| Structura sem token do módulo (app só leitura) | aberta (Fase E) | `PONTE_STRUCTURA.md` |
