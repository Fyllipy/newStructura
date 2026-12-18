# CBFEM — decisões do dono (resposta ao portão G0)

Prevalecem sobre as recomendações dos demais documentos desta pasta.

| Decisão | Resultado | Condição ou registro |
|---|---|---|
| D1 casca | aprovada | Q4 atual adaptado, 5 camadas |
| D2 malha | aprovada | paramétrica própria atrás de `IMesher` |
| D3 contato | aprovada | nó-nó por penalidade; atrito no M2 |
| D4 solda | aprovada | elemento de interface elastoplástico |
| D5 solver | aprovada | `SimplicialLDLT`; decidir com números no G1c |
| D6 critério | aprovada, **PROVISÓRIO** | 5 %; gravar as duas medidas, (a) decide. A EN 1993-1-5 **não está em `normas/`**: a citação feita pelo livro CBFEM vale como fonte provisória |
| D7 γ | aprovada | γa1 e γa2 da NBR; rupturas não capturadas verificadas analiticamente |
| D8 parafusos | aprovada | diagrama do livro, declarado na saída |
| D9 licença do módulo | adiada | não bloqueia o M1; decidir antes do G2 |
| D10 Demo | aprovada (a) | `mefs.dll` da Demo sem `cbfem_core` |
| D11 proteção em desenvolvimento | aprovada com condição | provar que o build de release continua protegendo |
| D12 empacotamento | aprovada | processo separado `cbfem_host` |
| D13 primeira família | aprovada com condição | T-stub em tração (livro 5.1), ver abaixo |
| D14 campos | aprovada | VTU |
| D15 persistência | adiada | para tipologias do catálogo, só parâmetros do template e hash; **nada no `.dat` nesta fase** |

## Condição da D13: estudo de sensibilidade

As premissas não impressas no livro 5.1 (altura da alma, diâmetro do furo, arruela, γ, metal da solda) só contam para o critério do G2 se cada uma for variada e o efeito mostrado. Se alguma mudar o resultado em **mais de 5 %**, o caso fica **INDICATIVO**.

## Grupo 3 da interface não é exclusivo

Como a D7 deixa verificações analíticas da NBR no produto, a tipologia **continua no grupo 2** e a análise numérica é um bloco **complementar** na ficha. O grupo 3 fica reservado a ligações que só existam numericamente (segunda etapa). A 143 não sai do grupo 2.

## Textos aprovados

- Título do grupo 2: "Verificação analítica (NBR e normas de referência)".
- Nas bases, o texto diz também que a resistência com tração nos chumbadores continua não liberada.

## Portões do M1

- **G1a:** casca elastoplástica, benchmarks elásticos, patch tests, retorno de tensão contra subincrementos, tangente contra diferenças finitas, estudo de custo.
- **G1b:** motor não linear, contato nó-nó, parafuso (tração, cisalhamento, interação, protensão).
- **G1c:** solda e T-stub elementar nos três modos; relatório do M1 com benchmarks, tempo, memória e a D5 com números.

~~Cada portão para e espera o dono.~~ Substituído em 08/12/2026 pela regra de ritmo abaixo.

## Regra de ritmo (08/12/2026, vale para as rodadas seguintes)

- Toda rodada combina correção e avanço; nunca uma rodada só de correção.
- Os portões são pontos de **relatório**, sem parada, até fechar o M1 ou encontrar uma parada obrigatória.
- Decisão pendente do dono não bloqueia: adota-se a recomendação de forma **provisória**, marcada no código, nos testes e no relatório, e fácil de reverter.
- Pendência sempre com dono, estimativa ou prazo.

**Paradas obrigatórias:** gerar release, `.enc`, manifesto ou instalador; ler seeds ou `release.key` de produção; persistência no `.dat`; biblioteca fora da lista de licenças; alterar comportamento ou API existentes de `Femdll`, `Structuradll` ou `mefs.dll`; ligar flag de liberação; ação irreversível; benchmark com risco contra a segurança acima de 20 %; conflito com trabalho de outro agente ou comando que possa alterar arquivos que não sejam do módulo.

## G1a aprovado (08/12/2026)

| Tema | Decisão |
|---|---|
| Camadas (D1) | medir ponto médio composto e Simpson composto; adotar provisoriamente a melhor, com 5 camadas como meta |
| Balanço | referência com a seção livre para contrair; o engastado fica como diferença teórica conhecida |
| Placa com furo | 2,8 % contra 3 % aceito, sem calibrar; a seção líquida é referência aproximada |
| Iteração local | corrigir em paralelo ao motor, limite de cerca de 5 dias; senão, alternativa provisória menos arriscada |
| Malha fina do furo | label `lento`, fora do `ctest` padrão, rodada em todo relatório de portão |

## Local de trabalho (adendo 3, 08/12/2026)

O módulo é desenvolvido na pasta principal e na branch do trabalho principal (`fase3-pendencias`); a `cbfem-modulo` e o worktree próprio deixam de ser usados. Convivência: sem `checkout`, `switch`, `stash`, `reset`, `rebase`, `clean` ou `add -A`; só `git add` de arquivos nomeados; `pull --ff-only` antes de cada etapa e de cada push, nunca `force`; um build ou teste por vez; pasta de build própria (`build-cbfem/`); código do módulo só em `Femdll/src/cbfem/`, nos testes do módulo e em `docs/cbfem/`; arquivo compartilhado só com aviso no relatório.

## Chave dos solvers (08/12/2026)

Registro por decisão do dono:

- a chave antiga é considerada **exposta a quem tem acesso ao repositório**;
- a **rotação será no próximo release**;
- os **instaladores antigos continuam decifráveis**;
- **apagar do histórico não resolve**.

Nesta fase a separação foi preparada só em código: nada de release, `.enc`, manifestos, instaladores, publicação ou servidor. Procedimento e pendências em `docs/seguranca/CHAVE_DOS_SOLVERS.md`.

## Testes no build protegido (08/12/2026)

Os testes que precisam do solver ficam marcados como não executados no `OFF` (nunca como aprovados); o `ON` com a suíte completa é o portão de todo commit.

## G1b e G1c aprovados (09/12/2026)

A parada por resultado acima de 20 % contra a segurança foi correta e está **resolvida** pelas decisões abaixo.

| Tema | Decisão |
|---|---|
| Regra de malha | **PROVISÓRIA:** elementos de até 4 mm na mesa deste T-stub, viés de cerca de 7 % declarado em toda saída |
| Medida de deformação | estudo comparando pico por elemento, média não local e média no elemento; sem calibrar comprimento, limite ou γ; **o critério final é do dono** |
| Integração na espessura | comparar Lobatto 5, Simpson 5 e Lobatto 9; adotar provisoriamente a opção sem viés contra a segurança maior que 5 % |
| Caso 5.1 do livro | continua **INDICATIVO** |
| Iteração local | busca em linha; o elemento não deve depender do motor para evitar falhas |
| Worktree antigo | **não remover**; comparar, listar e copiar para pasta de backup; o dono remove depois |
| M2 | `JointModel`, `IMesher`, template do T-stub, VTU e `cbfem_host`, sem ligação à `mefs.dll` ou à interface e sem flag de liberação |

## Pendência do dono: conferir o binário de release

A prova de que o `Structura.exe` de release não mudou com a correção do app de desenvolvimento foi feita **no fonte**, não no binário. **No primeiro build de release depois deste merge (M6/M7), o dono confere que o `Structura.exe` de release não mudou de comportamento.** Nenhum release foi gerado.

## Rodada de 09/12/2026
1. Integração na espessura: Lobatto 5 provisório; Lobatto 9 e Simpson 5 por parâmetro; escolha final sai da comparação com o IDEA. Excesso de 6,4 % na flexão parcial registrado como risco conhecido.
2. Medida de deformação: não decidida; protocolo pré-registrado em `PROTOCOLO_IDEA.md` (commit 719b1f3).
3. Malha de 4 mm e viés: provisórios (C1 mostra viés maior).
4. Caso 5.1 do livro: indicativo.
5. Worktree antigo: o dono remove.
6. IDEA: usar só a pasta da 26.1; nada do IDEA no repositório; EN ou AISC para comparação.

## Adendo 6 (09/12/2026): decisões adotadas provisoriamente
1. D9: mantido como está; pergunta ao dono (módulo liberado por padrão em toda licença Comercial; `modules` e botão dispensáveis?) em `D9_LICENCA_DO_MODULO.md`, seção 7. Nada alterado.
2. IDEA: automação por REST (o IOM público não tem esquema XML); só roda com `AUTORIZADO_1.txt` (tf10) ou `AUTORIZADO_LOTE.txt` em `D:\Validacao_IDEA`. Se reverter: nada no produto muda; só ferramentas de teste.
3. Contato chapa-chapa (A2.3): folga = distância entre superfícies médias − (tA + tB)/2 + folga inicial; penalidade E·A/t com a área média dos dois nós. Se o dono preferir outra definição de folga, muda só `joint_analysis.cpp` (um bloco).
4. Recortes (A2.5): só retângulos alinhados aos eixos da chapa; bloco de furo, linha de solda e chapa soldada com recorte são LIMITE DO MÉTODO.
5. Visualizador (A4): ferramenta de desenvolvimento fora do aplicativo (`-DSTRUCTURA_CBFEM_VIEWER`, padrão OFF). Integração com a interface fica para decisão do dono, porque `src/ui/` é compartilhado e tem alterações recentes de outro agente.
6. **ASSUNTO FECHADO (Adendo 8, 1.5).** Mrd/Mp = 1,0575: **não** é efeito do Lobatto 5 (corrigido no Adendo 7: igual nas três regras, flexão no plano); vem do encruamento E/1000 e do limite de 5 %. Escolher Lobatto 9 ou Simpson 5 não muda a razão; o teste (1,0 a 1,084) continua valendo.

## Adendo 8 (10/12/2026): decisões PROVISÓRIAS

1. **Medida de deformação do critério de 5 % (2.2): (b), média não local com R = t/2** (`kDefaultStrainMeasure`, `joint_model.h`). Viés contra o cálculo manual nos seis casos com chapa (`CASOS_REFERENCIA.md`, seção 3): (a) média −0,70 %, maior 7,01 %; (b) média +2,08 %, maior 5,08 %; (c) média +1,95 %, maior 5,51 %. Se revertida: troca de uma constante e das bases que usam o padrão do template; o T-stub volta à medida (a) (+1,5 % / −5,2 % / +3,0 %) e o tf20 em malha 3 mm passa de VALIDADO a ATENÇÃO. Arquivos de entrada que declaram a medida não mudam de significado.
2. **Coeficiente η por tipologia (2.5):** EN 1993-1-8, Tabela 5.2, como padrão sobrescritível pelo chamador. Cantoneira de mesa fora de viga-pilar: célula ilegível na cópia da norma, sem valor (FALTA INFORMAR). Se revertido: sem `eta` informado a rigidez global deixa de ser calculada.
3. **Status "validado contra cálculo manual":** só nas quatro tipologias de `CASOS_REFERENCIA.md`, seção 5. O resultado do host ainda marca `indicative` sempre verdadeiro (ligação com a tipologia NÃO FEITA).
4. **Mola de rotação em todas as soldas (1.3): fator 1e-5 de E t² L** (`kWeldHingeSpringFactor`, `joint_analysis.cpp`; antes 1e-4, só nas oblíquas). Escolha pelo critério do revisor: o teste `solda-paralela` (Fz, Fx, Mz, My convergem; Fy e Mx = mecanismo declarado, sem falha numérica) tem de passar com a mola; menor fator que cumpre. Medido: 1e-6 = 5 falhas (Mx sem convergência em vez de mecanismo declarado); 1e-5 = 0 falhas; 1e-4 = 0 falhas. Parâmetro `numerics.weldRotationSpring = false` volta ao comportamento antigo (sem mola nas paralelas). **My fora do centro (u = 15 e 30) segue achado aberto, não medido com 1e-5** (fora do conjunto afirmado).

   Bases, 1e-5 (sem mola → com mola; variação relativa do fator de carga / da rigidez inicial): T-stub tf10 0,45149004 → 0,45148986 (3,9e-7 / 2,2e-5); tf20 1,68660128 → 1,68660120 (4,6e-8 / 3,1e-6); tf30 3,14108042 → 3,14107995 (1,5e-7 / 9,9e-7); hastes 0/60, 15/30 e 5/20: variação ≤ 2e-15. Maior variação: 2,22e-5 (< 1e-4). Com 1e-4 a rigidez inicial do tf10 variava 2,2e-4. Soldas a 0°, 2°, 30°, 45° e 90°: fator no limite 2,5867 em todas. As bases de teste não precisaram de atualização. Se revertida: fator de volta a 1e-4 (rigidez inicial do tf10 +2,2e-4) ou parâmetro desligado.

## Adendo 15 (12/12/2026): regra nova do dono e correção (prioridade da NBR)

**Regra.** Os parâmetros de modelagem podem ser alinhados ao comportamento do IDEA StatiCa e comparados com ele, sem outro respaldo. Revoga, **só para parâmetros de modelagem**, a regra "nunca ajustados". Continua: nada do IDEA entra no repositório como arquivo, trecho de texto, nome de função ou caminho interno; entram o nosso código, os valores e o efeito medido. Não há licença: o IDEA não é executado. Proveniência em `PROVENIENCIA_PARAMETROS.md`.

**Correção (mesmo dia): onde a NBR 8800:2024 cobre, ela prevalece sobre a EN.**

1. Resistência do chumbador à tração: NBR 8800, 6.3.3.1 (p. 84), Ft,Rd = Abe fub / γa2, com Abe = 0,75 Ab (6.3.2.2, p. 83); nos casos da 6.7, Ft,Sd por equilíbrio. A EN 1992-4 só entra onde a NBR não cobre (caso 1.5, fora do domínio da 6.7). Os fatores alinhados ao IDEA ficam como **opção separada**, marcada na proveniência; o padrão é o da NBR.
2. Rigidez do chumbador e do apoio: a Tabela 6.11 da EN 1993-1-8 continua sendo a fonte. Decisão do dono, apoiada na remissão da NBR 8800, 6.1.2.1 (p. 69). O texto da 6.1.2.1 trata da rigidez Sᵢ de ligação viga-pilar; a extensão ao apoio e ao chumbador é do dono. **Leitura minha:** por isso a área bruta (P2a) e o apoio de Winkler (P3) entram como opção desligada, mesmo que aproximem do IDEA. A correção cita P1; o assunto (rigidez) é de P2 e P3.
3. Todo quadro de casos tem a coluna "norma de referência": NBR 8800 (item) ou EN (item) e o porquê; onde as duas cobrirem, as duas aparecem.

**Arco de comprimento (Adendo 14):** não implementar nesta rodada.

## Adendo 16 (12/12/2026)

1. O dono **tem** licença do IDEA StatiCa; ela **não cobre a API**. O IDEA é executado só à mão, pelo dono. Substitui "A1 cancelado por falta de licença" (Adendo 8).
2. Nenhuma execução de `IdeaStatiCa.ConnectionRestApi.exe`, de `/api/1/`, do IDEA ou de seus assemblies.
3. Entradas pelo IOM XML (formato público). No repositório: só as nossas entradas e tabelas numéricas entregues pelo dono; nunca projeto, relatório ou captura de tela do IDEA.
4. Autorizada a leitura das classes públicas do IOM (`idea-statica/ideastatica-public`, licença MIT) para acertar os nomes dos campos. Nada desse repositório foi copiado para o nosso.

## Arco de comprimento (Adendo 14): não implementar

O critério de parada (5 % de deformação plástica) ocorre antes do colapso, e o controle de deslocamento cobre os casos com amolecimento. Revisar só se o dono pedir o trecho pós-limite.

## Adendo 17 (13/12/2026)

1. **Revogada a regra de alinhar parâmetros de modelagem ao IDEA** (Adendo 15). Vale: parâmetros só mudam com justificativa normativa ou do livro. As opções já criadas continuam opcionais e desligadas.
2. **D5 (devolver a rigidez ao projeto): não autorizada a gravar.** Autorizada só a exibição da rigidez com o selo, sem gravar. A gravação depende de o dono ver a comparação da rigidez inicial com a Tab. 5.1.3 do livro.
3. Persistência das ligações no `.dat`: só levantamento; não implementar.
4. Os selos **não** são reclassificados pelo critério de aceite novo do T-stub até o dono aprovar.

**Build de desenvolvimento sem token (confirmação).** O `cbfem_app` só calcula sem token quando compilado com `STRUCTURA_DEV_BUILD` (os três trechos, em `LicenseGate.h`, `LicenseGate.cpp` e `main.cpp`, estão sob `#if`; a opção é OFF por padrão e o build de produção não a define). **Ressalva:** o `cbfem_host` em qualquer build só exige o token quando recebe `--require-entitlement`; quem o executar à mão, sem a opção, calcula. O módulo está fora do build de produção (`STRUCTURA_CBFEM_UI` OFF por padrão), mas isso precisa ser resolvido antes de distribuí-lo.

5. **Parafuso no modo produto pela NBR 8800:2024** (13/12/2026): área de tração 0,75 Ab também no parafuso comum e fatores de cisalhamento da edição 2024 (0,45 e 0,56, sobre a área bruta).

## Adendo 19 (14/12/2026)

1. **Critério do T-stub aprovado:** VALIDADO entre o manual EN − 5 % e o manual corrigido (Mpl × 2/√3 nos modos 1 e 2) + 5 %. Aplicado aos selos; regra e dedução em `CASOS_REFERENCIA.md`, 1.16. **Leitura minha:** o mesmo modo de falha continua exigido, e ATENÇÃO vai até EN − 10 % / corrigido + 10 %.
2. **Contorno livre (1.20b) aprovado:** An fy/γa1 é referência do modelo, não fórmula da NBR; a ruptura por fu (NBR 8800:2024, 6.5) é verificada à parte.
3. **Rigidez INDICATIVA; D5 segue bloqueada.**
4. **Desempenho:** fazer só A (analyzePattern uma vez) e B (elementos em paralelo, somando na mesma ordem), com comparação bit a bit. Sem malha por região. O limite de tempo vira configuração do app; o padrão só depois da nova medição.
5. **`joint_analysis.cpp` condiciona o selo das soldas** até o mutante L435 morrer (morreu em 14/12/2026).

## Auditoria do núcleo (15/12/2026)

1. **Autorizadas as 6 correções da auditoria externa**, deixadas no working tree: solda no plano da garganta (comparação); esmagamento EN no modo comparação; punção e deslizamento; pressão no concreto e Winkler; tensão da solda e k11 com k12; modo EPS e texto das premissas. Cada item só entra em commit depois de validado contra referência manual própria, com fase vermelha, tabela antes × depois e mutação.
2. **Achados de engenharia reversa do IDEA podem ser usados como insumo de conhecimento** (que verificações existem, comportamento, valores observados). Continua proibido levar ao repositório nomes de classes e DLLs, trechos de código, estrutura interna, caminhos e arquivos do IDEA.


3. **L3 em diante validada junto (17/12/2026):** o dono decidiu NÃO retirar da árvore o malhador não estruturado, os tipos de solda `DoubleFillet`, `Butt` e `Tied` e o montador de nós (`NodeBuilder`), que o agente do dono implementou sobre a auditoria, e mandou validar tudo junto. A validação segue as mesmas regras: referência manual escrita antes de rodar, com geometrias e valores diferentes dos testes do agente; fase vermelha; mutação das linhas novas (política 11-C); resultado e veredito; o que reprovar fica fora do commit.
4. **Modo EPS:** o dono mandou corrigir a causa do momento espurio (carga por forca distribuida consistente na borda, so no EPS) em vez de retirar o item.

5. Tabela antes × depois do parafuso (seção 1.23 de `CASOS_REFERENCIA.md`) **aprovada em 18/12/2026**. Os selos de parafuso voltam a valer (`kBoltSealsApproved = true`); o registro de `splice-2xM16` passa a −0,3849 %.

6. **Nó inteiro (decisão de 18/12/2026).** O modelo de cálculo é uma barra de apoio (*bearing member*) e todas as barras que chegam nela, cada uma com suas operações (chapa de topo, tala, enrijecedor, solda). Todas entram no mesmo modelo 3D e no mesmo cálculo. Vale tanto para um nó de uma chegada quanto de várias. O que continua proibido é calcular uma ligação de um nó que tem outras, deixando as demais de fora. Os testes `wholeNode` e `typologyFromStructura`, escritos para um nó ainda não calculável, são atualizados para esta regra.

7. **Selo da solda em modo comparação (decisão de 18/12/2026).** Os resultados dos casos com solda bateram com os cálculos manuais (T-stub e motor, com o teto normal da solda corrigido), então o selo "indicativo" por "comparação da solda em revisão (14/12/2026)" foi removido; esses casos voltam ao veredito da tabela de referência.
