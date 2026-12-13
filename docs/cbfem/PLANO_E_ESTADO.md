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
| 11-C Passo 0 (limpeza, linha de base) | feito | (este commit) | `git diff` de `Femdll/src` vazio; `ctest` ON 71/71, OFF 72/72 (9 pulados), golden 2/2; `DIVIDA_MUTACAO.md` | — | — |
| B1 (mutação antiga) | substituído pelo 11-C | — | — | — | — |
| B2 base: sensibilidade | feito | (este commit) | sensibilidade em CASOS_REFERENCIA 1.7; REPROVADO mantido | k13 como rigidez de referência | — |
| B3 limites: fase vermelha | feito | (este commit) | FV em 12/12 (2 falhas sem os limites; feita depois do código) | — | — |
| B4 CSV com BOM e opção | feito | (este commit) | FV (sem BOM, TestCbfemApp.cpp:195); UI 2/2 | — | — |
| B5 memorial: arquivo de referência | feito | (este commit) | FV (6 arquivos ausentes); 10 de 10 alterações no memorial derrubam | — | — |
| C1 base de pilar H com momento e compressão | **feito** (medido; base INDICATIVA) | 88fd1d0 e este commit | CASOS_REFERENCIA.md, 1.12 | contato de topo na compressão |
| C2 app: mapa de cor, DXF, modelo, relatório | **feito** | 324c48d, d173652, 66f3d15, (este commit) | FV por item; TestCbfemApp 22/22 | — | o app precisa de `cbfem_generate`, `cbfem_memorial` e das DLLs do VTK ao lado |
| C3 contorno livre M1 (ortogonal) | **feito** | (este commit) | 16 falhas -> 0 | — | sem caso de referencia; M2/M3 em estudo |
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
| R1 apoio da base | feito | (este commit) | FV (queda, 5 + 10 falhas); T1/T2 REPROVADO (+55 %/+60 %), INDICATIVO | o código já tem apoio só em compressão; falta derivar da geometria |
| R2 solda à malha | **parado no limite** (opção desligada) | (este commit) | FV (5 falhas) | tf 20: rigidez 7,8e-4 > 5e-4; My em u = 30 não converge |
| R3 rigidez do chumbador | feito | (este commit) | FV (3 falhas); base +56,7 % e pilar H +50 %, seguem REPROVADOS | — |
| R4 Kv do parafuso | feito | (este commit) | FV (4 falhas); emenda 119,54 (informado) e 117,63 (k11) | — |
| R5 tensão normal na solda | feito | (este commit) | FV (3 falhas); Femdll 10/10; selo inalterado | só modo comparação |
| R6 penalidade do contato | feito | (este commit) | medição (REVISAO_MODELAGEM, R6) | padrão 1 mantido; 0,1 muda a base em −15 % |
| R7 limite de 5 % e aços | feito | (este commit) | documento | configurável, padrão 5 % |
| R8 introdução da carga | feito | (este commit) | medição (REVISAO_MODELAGEM, R8) | converge a partir de 2 alturas |
| R9 classificação NBR | feito | (este commit) | FV da tela; regra já testada em rigidez-curva; UI 2/2 | parece já atendido; conferir |
| R10 alavanca pela NBR | feito | (este commit) | manual e medição em CASOS_REFERENCIA 1.8; 2 ATENÇÃO, 2 REPROVADO (para menos) | — |

## Adendo 14 (depois do R2; antes de C3 e D)

| Item | Estado | Commit | Prova |
|---|---|---|---|
| S1 restrições multiponto, RBE3 | feito: (a), (b), (d), (e); (c) medido e parado | (este commit) | FV (9 e 12 falhas) |
| S2 flambagem linear | **feito** | (este commit) | FV (12 e 6 falhas); 45/45 ligações, ctest 9/9 | protensão e rigidez geométrica dos conectores fora |
| S3 testes de validação faltantes | **feito** | e302164, 7970847 | patch e flexão pura já existiam; RBE3, travamento L/t 10 a 1000 e LBA novos | |
| S4 triângulo (só estudo) | feito | (este commit) | documento, referências a conferir |
| S5 perfis de malha | **medido e proposto** (PERFIS_DE_MALHA.md) | (este commit) | medição |
| Arco de comprimento (registrar que não) | feito | (este commit) | documento |
| 14-B este rastreador | feito | (este commit) | — |

## Adendo 15 (depois do R6/R8; antes do resto do S1 e da C1)

Decisão do dono (13/12/2026): **o IDEA deixa de ser referência**. A comparação é sempre com o livro e os cálculos manuais; o selo e o memorial não ganham coluna do IDEA. As opções já implementadas continuam opcionais.

| Item | Estado | Commit | Prova |
|---|---|---|---|
| Regra nova e correção (prioridade NBR) registradas | feito | (este commit) | documento |
| Coluna "norma de referência" nos quadros de casos | feito | 6897d52 | documento |
| Proveniência dos parâmetros | feito, com o efeito medido; coluna do IDEA cancelada | — | — |
| P1 medida de deformação (pico, sem suavização) | opção já existe; medida na base tp30 (PROVENIENCIA_PARAMETROS.md) | 49b5e45 | — |
| P2 chumbador: área bruta, Lb, resistência (padrão NBR; IDEA como opção) | feito como opção; efeito medido | 27cb032 | ver commit |
| P3 apoio de Winkler (opção) | feito como opção; efeito medido | 27cb032 | ver commit |
| P4 decomposição do caso 1.5 (seção 1.10) | feito (diagnóstico e varredura) | 6897d52 | — |
| P5 limite plástico em duas direções (só cálculo) | feito (1.11) | (este commit) | cálculo manual |

## Adendo 16

**Encerrado por decisão do dono (13/12/2026).** G1 (IOM do tf20) ficou pronto e abriu no IDEA 24.0; G2 a G4 não continuam. Os números lidos ficam em `RESULTADOS_IDEA.md` só como registro.

## Pendências conhecidas

| Pendência | Estado | Onde |
|---|---|---|
| Dívida de mutação (selo primeiro) | aberta | `DIVIDA_MUTACAO.md` |
| My fora do centro não converge | aberta (R2) | `CASOS_REFERENCIA.md`, 4 |
| Base de pilar REPROVADA (+59,6 %) | aberta (B2, R1) | `CASOS_REFERENCIA.md`, 1.5 e 1.6 |
| Contorno livre | aberta (C3) | `CONTORNO_LIVRE.md` |
| PDF/DOC | aberta (C2-d) | `PDF_DOC.md` |
| D5 | bloqueada | dono |
| Structura sem token do módulo (app só leitura) | aberta (Fase E) | `PONTE_STRUCTURA.md` |
