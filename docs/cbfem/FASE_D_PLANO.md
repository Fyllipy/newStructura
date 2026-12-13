# CBFEM — plano da Fase D, ponte com o Structura (Adendo 11, A4)

**Estado:** plano. Nenhum código editado. Base: `PONTE_STRUCTURA.md`. Fase E (token) vem depois.

## Onde estão os dados (só leitura, já conferido)

| Dado | Acesso |
|---|---|
| Ligações do nó | `m_extras.connections` (`NodeConnection`: `type`, `grade`, `values`, `memberId`, `atEnd`) |
| Barras que chegam ao nó | `JointTopologyAdapter::memberIdsAtNode(build.model, nodeId)`; o modelo vem de `AnalysisService::buildModel` |
| Seção e perfil | `connectionSectionInfo(sectionId)` |
| **Esforços por combinação** (pendência do documento da ponte: resolvida) | `m_resultViews` (`MainWindow.h`), preenchido por `rebuildResultViews()` (`MainWindowAnalysisIo.cpp`): para cada visão com `isCombination`, `result.memberResults[i].localForces[12]` (0 a 5 na ponta I, 6 a 11 na J), eixos locais da barra |

Como `createRibbon()` é função de `MainWindow`, uma lambda criada em `MainWindowRibbon.cpp` lê esses membros privados. **D1 a D3 não precisam tocar `MainWindow.h`, `MainWindowJoints.cpp` nem assinatura existente.**

## Dois limites encontrados

1. **O host recusa campo desconhecido** (`joint_json.cpp`, função das chaves permitidas). Os dados de origem (barras, esforços, valores da ligação) vão num bloco opcional `source` no `.cbfem.json` v3, que o `cbfem_app` lê e **retira antes de mandar ao host**. `Femdll` não muda.
2. **Os geradores atuais não representam a maioria das ligações do Structura.** `buildEndPlate` é uma linha de parafusos como T-stub; `buildSplice` é sobreposição simples; `buildBasePlate` é uma alma só. Montar esses modelos a partir de uma ligação real seria inventar geometria. Por isso o padrão é `custom` com a lista "falta informar", sem chapas e sem cálculo; o gerador só é usado quando todos os seus parâmetros saem de `values`, sem escolha.

| `NodeConnection::type` | Situação prevista |
|---|---|
| `kDoubleAngle` | candidata a `doubleangle`; conferir chave a chave |
| `kGusset` | `gusset` é soldado; a ligação do Structura é parafusada: `custom` |
| `kEndPlate`, `kSplice` | `custom` (várias linhas; emenda de mesa e alma) |
| `kBasePlate` | `custom` até o pilar H da C1 |
| `kShearTab`, `kTubular`, `kColdFormed` | `custom` (sem gerador) |

## Etapas

| Etapa | Arquivos novos (`src/ui/cbfem/`) | Arquivos existentes | Funções | Teste vermelho primeiro |
|---|---|---|---|---|
| D1 ligação | `export/CbfemExport.{h,cpp}` (puro: recebe `NodeConnection`, barras, seções, aços e esforços; devolve JSON) e `export/TestCbfemExport.cpp` | `src/ui/cbfem/CMakeLists.txt` (meu) | `exportConnection(...)` | campo a campo sobre um projeto sintético; dado ausente sai como falta, nunca zero |
| D2 nó | o mesmo serviço | nenhum | `exportNode(..., combinações)` | todas, escolhidas e críticas |
| D3 botão | `export/CbfemExportDialog.{h,cpp}` (o que exportar); `CbfemLauncher.{h,cpp}` passa a aceitar uma função que devolve o arquivo | `src/ui/MainWindowRibbon.cpp` (a lambda, sob `#if`); `CMakeLists.txt` da raiz (fontes novas sob a opção) | `createLauncherAction(..., provider)`; `CreateProcessW` sem shell | processo filho falso recebe o caminho; opção desligada: ação não existe |
| D4 importar | `app/CbfemImport.{h,cpp}` | `app/CbfemMainWindow.cpp` | "Origem: nó N do projeto" | ida e volta preserva ids e esforços |
| D5 devolver | **não implementar sem autorização** | previstos: `NodeBehaviorDialog.{h,cpp}`, `MainWindowRibbon.cpp` | — | — |

"Críticas" = para cada barra e cada um dos 6 esforços da ponta no nó, a combinação de maior e de menor valor; repetidas saem uma vez.

## Regras de unidade e sinal (testadas em D1)

- Esforços convertidos das unidades do projeto para N e N·mm pelo mesmo fator que a tela do nó usa (`SectionPropertiesService::unitFactors`); o teste usa um projeto em unidades diferentes de kN e m.
- Os esforços vão nos eixos locais da barra, com a ponta (I ou J) e os eixos declarados. A rotação para os eixos da chapa é do modelo, não da exportação.
- Análise desatualizada ou ausente: exporta sem casos de carga e diz o motivo.

## D5 no papel

- Classes: `NodeBehaviorDialog` ganharia a origem "resultado do CBFEM" ao lado das respostas mecânicas; a escrita iria para `MemberConnectionSpec::springK` (rigidez rotacional na ponta da viga).
- Efeito: muda a matriz de rigidez do pórtico, portanto **todos** os esforços e deslocamentos; os resultados guardados ficam inválidos e exigem nova análise.
- Desfazer: a escrita passa pela mesma pilha de desfazer das edições de ligação da barra (a confirmar no código antes de pedir autorização); guardar o valor anterior e o selo.
- Só com selo mostrado junto do valor, confirmação explícita e nada gravado pelo CBFEM.

## D5: o que o código confirma (Adendo 17, 1a)

**Gravação NÃO autorizada.** Nada foi implementado que escreva no projeto.

- **Onde a rigidez seria guardada:** `MemberConnectionSpec::springK` da barra (`ProjectDataTypes.h`), um valor por grau de liberdade local nas pontas I e J (< 0 rígido, 0 rótula, > 0 mola em kN·m/rad). Já é gravado no bloco `[MEMBER_CONNECTIONS]` do `.dat` (`DatModelIoService.cpp`): **o formato não muda**.
- **Quem já escreve ali:** a idealização da janela do nó (`MainWindowJoints.cpp`, `applyIdealization`), dentro de um `StateGuard`.
- **Desfazer: cobre.** `StateGuard` guarda o estado anterior (`captureState` inclui `m_extras`), compara a impressão digital (que inclui `springK`) e empilha um comando que restaura o estado inteiro. Conferido por leitura; não exercitado em teste nesta rodada.
- **Pontos a decidir antes de gravar:** o `.dat` guarda só o número (não o selo nem a origem “CBFEM”); o grau de liberdade local e a ponta vêm da barra; uma mola já existente seria substituída (avisar).

## Persistência das ligações do CBFEM (Adendo 17, 1d): levantamento, sem código

- **Blocos desconhecidos:** o leitor preserva a seção inteira e a regrava intacta (`startPreserved` em `DatModelIoService.cpp`; teste `TestDatPreservation`). Uma versão antiga não perde o bloco novo.
- **Versão:** não há campo de versão do arquivo. O bloco novo precisa levar a sua (primeira linha, `VERSION 1`).
- **Onde entraria:** `[CBFEM_CONNECTIONS]`, depois de `[CONNECTION_HISTORY]`: id da ligação, a definição (o `.cbfem.json` codificado numa linha) e o resumo do resultado, com o carimbo de entrada (`inputHash`, já existe no `result.json`) e a versão do solver (`engine.core`).
- **Desfazer:** o dado entraria em `ProjectExtras`, que o `captureState` já cobre; entraria na impressão digital do estado **sem** entrar na rápida (não invalida a análise global).
- **Golden:** bloco só escrito quando há ligação CBFEM; projetos sem ela saem byte a byte iguais. Os golden numéricos não mudam (a análise global não lê o bloco). Risco: nó ou barra apagados numa versão antiga deixam referência órfã no bloco preservado; o carimbo de entrada deve acusar.

## Preparação para a Fase E

A D3 cria o processo com `CreateProcessW` para que a E3 acrescente um `stdin` por handle herdado sem refazer o lançamento. O `cbfem_app` já aceita `--token-stdin`.

## Decisões provisórias

| Decisão | Se revertida |
|---|---|
| Bloco `source` retirado pelo app, sem mudar o host | passa a ser campo do `Femdll`, com mutação |
| `custom` quando o gerador não representa a ligação | exige geradores novos antes da D4 |
| Arquivo de troca em pasta temporária do usuário, um por lançamento | passa a ser escolhido num diálogo de salvar |

## Fase E — proposta: o `cbfem_host` exige o token por padrão

**Estado:** proposta registrada (pedido do dono, 13/12/2026). Nenhum código alterado e nada ligado em produção.

**Hoje:** o host só confere o token se receber `--require-entitlement`. Quem tiver o executável calcula sem token; a proteção depende de quem o chama.

**Proposta:**

| Item | Mudança |
|---|---|
| Padrão | o host lê o token do stdin e recusa o cálculo sem direito válido, sem precisar de opção |
| `--require-entitlement` | continua aceita, sem efeito, para não quebrar quem já a passa |
| Calcular sem token | `--no-entitlement`, **compilada só no build de desenvolvimento** (opção do CMake desligada por padrão); no binário de produção ela não existe e é recusada como argumento desconhecido |
| `HostRunner` | no `LicenseGate::development()` (já restrito a `STRUCTURA_DEV_BUILD`) passa `--no-entitlement`; nos demais casos envia o token |
| Testes | `cbfem_host_tests` compila o host com a opção; um teste novo compila sem ela e confere a recusa; muda o caso "sem `--require-entitlement`: comportamento anterior" |
| Scripts de medição | os que chamam o host direto passam a usar o host de desenvolvimento |

**Ordem:** junto com a emissão do token do módulo (Fase E). Antes disso, ligar o padrão deixaria o produto sem como calcular.
