# CBFEM — ponte de dados com o Structura (Adendo 10-B)

**Estado:** PROJETO, sem código. Só leitura do código do Structura. A implementação depende de autorização do dono e de combinar com o agente principal (Frente Y), porque mexe em código dele.

O CBFEM é o aplicativo à parte `cbfem_app`. O Structura ganha um botão (só abre o aplicativo, Adendo 10-B). Este documento descreve como "Importar ligação do projeto", "Importar nó do modelo" e "Devolver ao Structura" entregariam e receberiam dados.

## (a) O que o Structura precisa exportar

Por ligação ou nó, para o `.cbfem.json` v3:

| Dado | Uso no CBFEM |
|---|---|
| Ids: projeto, nó, barras, ligação (`origin`) | rastro de volta ao Structura; nunca cálculo |
| Barras do nó: seção (A, Iz, Iy, J, dimensões do perfil: bf, tf, d, tw), aço (fy, fu, E) | geração das chapas do pilar e da viga pelo template |
| Eixos locais e posição das extremidades (I/J) | orientação das chapas |
| Esforços de cada combinação na extremidade da barra no nó (N, Vy, Vz, T, My, Mz) | casos de carga (`loadCases`) |
| Tipologia e valores da ligação (`type`, parafuso/classe, geometria, soldas) | `typology` e parâmetros do gerador |
| Materiais de chapa, parafuso e solda (fy, fu, classe, fw, γ) | `materials` |
| Parâmetros normativos adotados (NBR 8800:2024; γ) | critério e premissas declaradas |

## (b) Formato

O `.cbfem.json` v3 do Adendo 10 (2.3): entrada v2 do host mais `typology` (tstub, endplate, splice, gusset, doubleangle, baseplate, custom) e `origin` (`project` | `node` | `new`, com os ids do Structura). Nada vai para o `.dat`.

## (c) Onde o Structura já tem os dados (só leitura)

| Dado | Onde |
|---|---|
| Ligação do nó: tipo, parafuso, valores, barra, extremidade (I/J) | `NodeConnection`, `src/app/ProjectDataTypes.h:705` (tipos `kShearTab`…`kEndPlate`, linhas 706 a 713; mapa `values` na linha 721; lista em `ProjectExtras::connections`, linha 860) |
| Molas de extremidade e rótulas da barra (rigidez do vínculo, 12 gdl) | `MemberConnectionSpec`, `src/app/ProjectDataTypes.h:151` (`springK`, linha 155) |
| Seção (A, Iz, Iy, J, áreas de cisalhamento, empenamento) | `SolverBridge::SectionData`, `src/app/SolverBridge.h:39` |
| Combinações de carga | `LoadCombination`, `src/app/ProjectDataTypes.h:312` |
| Tela do nó e montagem do contexto (E do aço da viga, resposta mecânica por sentido) | `src/ui/MainWindowJoints.cpp:346` a `379`; diálogo `NodeBehaviorDialog`, `src/ui/NodeBehaviorDialog.h:27` |
| Ligações definidas no nó e sua resposta mecânica | `DefinedConnection`, `src/app/services/TypologyCapabilityService.h:39`; `ConnectionMechanicalResult`, `src/app/services/ConnectionMechanicalResponseService.h:52` |
| Comportamento requerido e comparação com o real | `RequiredBehaviorAssessment`, `src/design/jointengine/RequiredBehavior.h:130`; `ConnectionRequirementComparison`, `src/design/jointengine/RealVsRequired.h:46` |
| Topologia do nó (ids das barras no nó) | `JointTopologyAdapter::memberIdsAtNode` (usado em `MainWindowJoints.cpp:348`) |

**A confirmar com o agente principal (não localizado na leitura):** onde ficam os esforços de extremidade por combinação (resultado do solver) e a função que os entrega por barra e nó. O `PostProcessorDataTypes.h` e o `IntegrityService.h` citam resultados por combinação, mas a função exata de acesso não foi identificada.

## (d) Arquivos compartilhados que precisariam ser tocados (importar)

1. `src/ui/MainWindowJoints.cpp` (e o cabeçalho `src/ui/MainWindow.h`): ações "Importar ligação do projeto" e "Importar nó do modelo" no menu do nó, que montam o `.cbfem.json` e chamam o `cbfem_app` com `--model`.
2. Um serviço novo (arquivo novo, p. ex. `src/app/services/CbfemExportService.{h,cpp}`) que lê os dados do item (c). Sem alterar os existentes.
3. `CMakeLists.txt` da raiz (já tocado pela opção `STRUCTURA_CBFEM_UI`) e o do `src/app` para o serviço novo.

## (e) Caminho de volta: "Devolver ao Structura"

O CBFEM devolveria a **rigidez do nó** (Sj,ini, Mj,Rd, classificação) por um arquivo de resultado (`result.json`, bloco `rigidity`). O Structura a levaria ao `NodeBehaviorDialog` / `MemberConnectionSpec::springK` (rigidez rotacional do vínculo da extremidade da viga). Arquivos tocados: `src/ui/MainWindowJoints.cpp`, `src/ui/NodeBehaviorDialog.{h,cpp}` (nova entrada "resultado do CBFEM" ao lado das respostas mecânicas atuais) e o serviço novo do item (d). Regra: o valor devolvido é INDICATIVO enquanto o selo do CBFEM for indicativo, e o Structura mostra o selo junto do valor. Nada é escrito no `.dat` pelo CBFEM; quem grava é o Structura, depois de confirmação do usuário.

## (f) Estimativa (ordem de grandeza)

| Parte | Esforço |
|---|---|
| Serviço de exportação (barras, seções, aços, tipologia) | 3 a 4 dias |
| Esforços por combinação (depende de achar o acesso, item c) | 1 a 2 dias |
| Botões de importação e abertura do `cbfem_app` com `--model` | 1 dia |
| "Devolver ao Structura" (leitura do `result.json`, confirmação, `springK`) | 2 a 3 dias |
| Testes (exportação de ligações reais, ida e volta) | 2 dias |
| **Total** | **9 a 12 dias**, com a Frente Y combinada antes |

## Licença

O token de direito do módulo (D9) é entregue pelo Structura ao `cbfem_app` por canal protegido (handle herdado ou stdin), nunca por linha de comando ou arquivo, e o `cbfem_app` o repassa ao `cbfem_host` por stdin (`--require-entitlement`). O token não é gravado em disco, log ou relatório.
