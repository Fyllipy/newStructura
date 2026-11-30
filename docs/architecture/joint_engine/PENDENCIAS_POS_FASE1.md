# Pendências após a Fase 1 (módulo de ligações, proposta C)

Registro do que ficou aberto ao fim da Fase 1. Nenhum item abaixo foi implementado. Cada um traz
a descrição, o local (arquivo e linha de referência, as linhas mudam com as edições), o efeito e a decisão
que depende do responsável pelo produto.

Legenda do efeito: **contra a segurança** (pode aprovar o que não deveria), **conservador** (pode reprovar
ou bloquear o que seria aceitável), **informativo** (sem efeito no veredito).

Ordem de execução combinada: regra 2, depois a proposta 2L/T revisada (depois da C2). A Fase 2 só começa
depois da conferência das telas.

---

## P1. Regra 2: chaves obrigatórias por tipologia

- **Descrição:** hoje a chave ausente num `.dat` assume o padrão do código. Aprovado só para dimensão,
  aço e geometria: ausência bloqueia (NÃO VERIFICÁVEL). "Neutra" só se a ausência reproduz o cálculo antigo e não
  reduz a segurança. A lista por tipologia (obrigatória ou neutra) deve ser entregue antes de implementar.
- **Onde:** `ConnectionService::contextViolations` (src/app/services/ConnectionService.cpp); leitura dos valores em
  `ConnectionCatalog*.cpp` (`val(c, "chave", padrão)`); inventário em `StructuraDatAudit` (src/tools/DatConnectionAudit.cpp, bloco "CHAVES AUSENTES").
- **Inventário (31 .dat, 10 com ligações):** só `ref_perfis_W.dat` tem chaves ausentes (tipo 147: 18/43; tipo 0: 13/39), todas
  opcionais (`bothSides`, `skew`, `fat*`, `slip*`, `fillers`, `supLb`). Nenhuma chave de dimensão ou aço ausente.
- **Efeito se não feito:** **contra a segurança** (um arquivo com dimensão ausente é calculado com valor presumido).
- **Decisão sua:** aprovar a lista de chaves obrigatórias por tipologia.

## P2. Banzo 2L (cantoneira dupla) e T no nó de treliça (121–125)

- **Descrição:** o banzo entra no cálculo só por `chordThickness` e pelo aço (placa plana). Proposta revisada: T só
  T-alma (T-mesa NÃO VERIFICÁVEL); 2L com espaçamento ≠ tg NÃO VERIFICÁVEL; escopo só da interface, com o veredito e o memorial
  mostrando "banzo no nó não verificado (seção líquida e esforço do banzo)"; exemplos de referência (2L: 1,2·lf·t·fu/γa2,
  rasgamento e seção líquida das abas; T: metal-base corrigido, 164 kN) mais um exemplo de livro ou manual com página.
- **Onde:** src/design/TrussNodeConnection.cpp (70–230); src/app/services/ConnectionCatalogTruss.cpp (`toInput`, `trussNodeDefault`; sólidos
  presumem 120/100/8/6 nas linhas ~288 e ~372); família em `sectionClass` (ConnectionService.cpp ~1470); `doubleAngle` em ConnectionService.cpp ~962.
- **Efeito se não feito:** banzo T/2L é recusado pelo F6 (NÃO VERIFICÁVEL), então **conservador**.
- **Decisão sua:** aprovar a proposta revisada, depois da C2; item de chapas de enchimento (P6).

## P3. Torção em viga U nas ligações de alma

- **Descrição:** a carga não passa pelo centro de cisalhamento; a torção na viga e na ligação não é verificada. Hoje a ligação fica
  NÃO VERIFICÁVEL com o texto "e0 ≈ X mm da linha média da alma", sem afirmar quem resiste à torção. Não existe regra normativa adotada.
- **Onde:** ConnectionService.cpp (`profileViolations`, causa do U em ligação de alma).
- **Efeito:** **conservador** (bloqueia).
- **Decisão sua:** definir se haverá regra; se sim, qual.

## P4. Domínio de `rows` e o clamp que força 2 fileiras

- **Descrição:** os catálogos limitam `rows` a [2; 8] com `std::clamp`; um valor 1 vira 2 sem aviso na geração da variante. Um `.dat` com
  `rows = 1` (inc6_t143) fica fora do domínio [2; 12] e NÃO VERIFICÁVEL. O domínio de `rows` ficou para a Fase 2.
- **Onde:** src/app/services/ConnectionCatalogFlexEndPlate.cpp:109, ConnectionCatalogMoment.cpp:190, ConnectionCatalogWebShear.cpp:147;
  `domainViolations` em ConnectionService.cpp.
- **Efeito:** **contra a segurança** no clamp (a ligação gerada tem mais fileiras do que a solicitada); **conservador** no domínio.
- **Decisão sua:** domínio de `rows` por tipologia e o que fazer com o clamp.

## P5. I laminado nas ligações que dependem das mesas

- **Descrição:** a família "I Laminado" (`SectionClass::IRolled`) é aceita em parte das tipologias; as ligações que dependem da geometria das
  mesas (mesa inclinada, espessura variável) não tratam a particularidade.
- **Onde:** ConnectionService.cpp:1476 (`sectionClass`), `profileViolations`.
- **Efeito:** a confirmar tipologia a tipologia; **possivelmente contra a segurança** nas ligações de mesa.
- **Decisão sua:** quais tipologias aceitam I laminado e com que correção da espessura.

## P6. Chapas de enchimento (2L com espaçamento diferente de tg)

- **Descrição:** a NBR 8800:2024 trata chapas de enchimento em 6.5.7 (6.5.7.1 soldadas; 6.5.7.2 parafusadas com furos padrão). A regra
  não foi implementada nem aplicada; na 2L, espaçamento ≠ tg fica NÃO VERIFICÁVEL nesta etapa.
- **Onde:** item de 2L em P2; norma: `normas/NBR 8800 2024`, 6.5.7.
- **Efeito:** **conservador**.
- **Decisão sua:** apresentar 6.5.7 e decidir se entra com a 2L.

## P7. Modo Direct: o banzo não é verificado como peça

- **Descrição:** na barra soldada direto ao banzo (`ChordMode::Direct`) só a aba da barra é verificada no metal-base; o banzo não entra.
- **Onde:** src/design/TrussNodeConnection.cpp:70–78 (`filletCapacity(... b.legThickness ...)`).
- **Efeito:** **contra a segurança** (limitado: metal-base do banzo não verificado).
- **Decisão sua:** incluir o banzo como peça (espessura e aço) neste modo.

## P8. Filete barra–chapa sem `fu` e sem ruptura (6.5.5)

- **Descrição:** `filletCapacity` usa só `fy` (`0,6·t·fy/γa1`). A ruptura `0,6·Anv·fu/γa2` de 6.5.5 não entra no filete do nó de treliça, que
  é a regra usada nas demais ligações (checkFilletWeld: min entre escoamento e ruptura).
- **Onde:** src/design/TrussNodeConnection.cpp:26–33 (`filletCapacity`) e linhas 73, 85–86.
- **Efeito:** **contra a segurança** quando fu/γa2 < fy/γa1 (aços de baixa razão fu/fy). Para A36 e MR250 o escoamento governa.
- **Decisão sua:** passar a usar o mínimo entre escoamento e ruptura (muda a referência do nó de treliça).

## P9. Flexão local da mesa no banzo e na placa

- **Descrição:** o F7 verifica o metal-base do banzo e da placa por tração da peça (6.5.3). A flexão local da mesa do banzo/da placa
  (carga normal à face, fora do plano) segue sem verificação.
- **Onde:** TrussNodeConnection.cpp (3 e 4 lados) e `checkBasePlate`, `checkEndPlate` (placa).
- **Efeito:** **contra a segurança** para banzos de mesa esbelta; para a placa de base já há `tp,min`.
- **Decisão sua:** qual regra normativa adotar (forças localizadas 5.7?) e se vale para o banzo.

## P10. Compressão normal pela 6.5.3 (conservador) em vez da 6.5.4

- **Descrição:** a componente normal à solda usa 6.5.3 (escoamento e ruptura) também quando é compressão. 6.5.4-a dá só o escoamento
  (Le/r ≤ 25).
- **Onde:** src/design/Connections.cpp (bloco de metal-base por peça), ~linha 497–520.
- **Efeito:** **conservador**.
- **Decisão sua:** distinguir o sinal da força e aplicar 6.5.4-a.

## P11. Padrões que ficaram (valor inicial × substituto de chave ausente)

Valor inicial de formulário (aceitável) é diferente de substituto de chave ausente (entra na regra 2).

| Padrão | Onde | Classificação provisória |
|---|---|---|
| `legT` = 6,35 (aba da barra do gousset) | ConnectionService.cpp:186 (`value(c, "legT", 6.35)`) e :964 | substituto de chave ausente (regra 2) |
| `t` = 2,0 (formado a frio) | ConnectionService.cpp:131 (`value(c, "t1", 2.0)`) | substituto de chave ausente (regra 2) |
| `bf >= 150` | ConnectionCatalog* (largura mínima de mesa) | a classificar |
| `val(c, "tw", 6.0)` | ConnectionCatalogVariants.cpp:36, :54; ConnectionCatalogEndPlateSplice.cpp:114 | substituto de chave ausente (regra 2) |
| barras do nó de treliça (`BraceInfo` fy 355 / fu 400; 114,3 e 60,3×4 do legado) | ConnectionService.h (`BraceInfo`) | valor inicial de formulário e legado; manter no golden |
| `overlap` = 50, `hidden`, `ecc` do `makeTubular` | ConnectionService.cpp (`makeTubular`) | valor inicial de formulário |

- **Efeito:** **contra a segurança** nos substitutos de chave ausente; **informativo** nos valores iniciais de formulário.
- **Decisão sua:** classificar cada um e incluir os substitutos na lista da regra 2.

## P12. Rótulo "modelo: X mm" não se atualiza durante a edição

- **Descrição:** no gerenciador de ligações, o rótulo ao lado do campo (`— modelo: X mm`) é calculado ao abrir o formulário e não acompanha a
  mudança de viga ou de barra enquanto se edita.
- **Onde:** src/ui/NodeConnectionsDialog.cpp:415.
- **Efeito:** **informativo** (o veredito vem de `ConnectionService`, que consulta o modelo atual).
- **Decisão sua:** prioridade.

## P13. Outros itens encontrados e já relatados em rodadas anteriores

- **"Usar as dimensões do modelo" em lote no gerenciador (C3):** hoje é por ligação. Efeito: **informativo**.
- **Formulário do tubular com chaves ausentes:** abrir e gravar escreve o que o formulário mostra. Efeito: **informativo**.
- **Critério físico dos autoatarraxantes (s ≤ d e e ≤ d/2):** escolha do programa, aprovada nesta rodada; mínimos da NBR 14762 continuam reprovação.
  Itens a citar no memorial: 14762 seção 10 (parafusos autoatarraxantes). Efeito: **conservador**.
- **Casos "tubular pelo modelo" (181–186):** com os esforços do golden vários dão razão 1e6 (Qf = 0). Pedido: um caso aprovado e um com razão entre
  0,5 e 1,5 por tipologia (autorizado regravar só essas linhas novas). Efeito: **informativo** (cobertura do golden).
- **Barra soldada direto (P7) e `fy` do gousset em outras ligações:** o gousset usa o aço próprio de cada peça só no filete barra–chapa (F8);
  outras ligações já usam o aço de cada peça via `WeldInput::pieces`.
- **Casos da referência com ratio 1e6/1e9:** casos de referência (181–186) dão resistência nula quando Qf = 0.

## P14. Itens de qualidade de teste (para a Fase 2)

- Testes de seção líquida ≤ 0 nasceram verdes (o código já estava no commit C); a fase vermelha foi por mutação.
- A regressão D (`ref_perfis_W`, `inc6`) nasceu verde por construção.
- Os testes do F7 (`TestWeldBaseMetalShared`) foram reescritos depois da 1ª fase vermelha (versão `baseSides`); a fase vermelha da versão por peça
  é por falha de compilação (a API `pieces` não existia).

---

## C2: achados da conferência das telas (build a9f19bb), para a Fase 2

Registrados sem implementar. Os itens 1 a 4 da conferência foram corrigidos (commits `e9cd1a8`, `5892eaa`, `600cd47`, `bce6dd1`).

### C2-1. Causa truncada na tabela; dica do resumo sai da tela
- **Descrição:** a causa do NÃO VERIFICÁVEL aparece truncada na tabela de verificações e só é legível na dica do resumo do veredito; a dica sai da tela pela esquerda e fica cortada.
- **Onde:** `src/ui/NodeConnectionsDialog.cpp` (`showEvaluation`: tabela de verificações e `m_verdict->setToolTip`).
- **Efeito:** **informativo** (o veredito está correto; a causa fica difícil de ler).
- **Decisão sua:** formato da causa (coluna larga, linha extra, painel de causas).

### C2-2. Formulário cortado na largura padrão; sinalização do campo fora do domínio não vista
- **Descrição:** na largura padrão do diálogo o formulário fica cortado (valores truncados, rolagem horizontal). A sinalização do campo fora do domínio (borda vermelha e dica) não foi vista em `rows = 1` do `inc6_t143_projeto.dat`.
- **Onde:** `src/ui/NodeConnectionsDialog.cpp` (`buildForm`: `box->setStyleSheet("... border: 2px solid #c0392b ...")` e o layout do formulário).
- **Efeito:** **informativo**, mas esconde a causa em `inc6_t143`.
- **Decisão sua:** largura mínima do diálogo e verificação visual da sinalização.

### C2-3. Segunda ligação aparece "não verificada" ao abrir o arquivo
- **Descrição:** ao abrir `ref_perfis_W.dat`, a 2ª ligação aparece "não verificada" até ser selecionada (a lista só reverifica a selecionada).
- **Onde:** `src/ui/NodeConnectionsDialog.cpp` (`rebuildList`, estado vindo de `ConnectionService::resistanceState`, que usa o `eta` gravado: `verified = false` no `.dat` gerado).
- **Efeito:** **informativo**.
- **Decisão sua:** reverificar todas ao abrir (custo) ou manter o estado gravado.

### Item 5 da conferência (aço da viga e do apoio "do modelo"): resolvido

- Decisão (a) aplicada: `ref_perfis_W.dat` passou a declarar `DEFAULT_STEEL ASTM_A572_Gr.50` (commit `8dd5017`; o material `Aco_CYPE` tem fy/fu vazios, então a declaração vai em `[DESIGN_SETTINGS]`). Razões mantidas: 0,892 e 0,857.
- Regra implementada em `b59a8da`: fy/fu da viga e do apoio seguem a regra das dimensões; o aviso ao abrir e "Usar as dimensões do modelo" (por ligação e em lote) cobrem o aço.
- `StructuraDatAudit` em todos os `.dat` do repositório: nenhum arquivo com aço divergente do modelo.

### C2-4. Material com fy/fu vazios cai no aço padrão do projeto sem aviso

- **Onde:** `connectionBeamInfo` (`src/ui/MainWindowConnections.cpp`) e `lookup` do `StructuraDatAudit`: o aço da barra vem de `extras.design` (`defaultSteel` ou `paramsFor(memberId).steel`), nunca do material da barra. Um material importado com fy/fu vazios (ex.: "Aco_CYPE") faz o modelo valer MR250 (250/400) sem nenhum aviso.
- **Efeito:** informativo/contra a segurança se o aço real for maior ou menor que o padrão; a ligação é comparada com um aço que o usuário nunca declarou.
- **Proposta (sem implementar):** (1) mostrar a origem do aço no rótulo e na dica ("— do modelo (padrão do projeto)" versus "— do modelo (barra)"); ou (2) tratar o aço do modelo como dado ausente ("Dados do modelo ausentes", NÃO VERIFICÁVEL) quando não houver `DEFAULT_STEEL` declarado nem aço por barra. A opção 2 é mais segura, mas torna NÃO VERIFICÁVEL todo arquivo antigo sem `[DESIGN_SETTINGS]`.
- **Decisão sua:** escolher 1, 2 ou ambas.

### C2-5. "DADOS INSUFICIENTES" continua na lista e no `statusText`

- O resumo do diálogo mostra a categoria real (item 1), mas a lista de ligações e o `statusText` ainda mostram o rótulo geral "DADOS INSUFICIENTES". Entra na C2 (Fase 2).

### F9. Origem do aço das ligações × aço das barras: resultado da conferência (Fase 2, item 0a)

- **Pergunta:** a ligação usa o aço padrão do projeto mesmo quando a barra tem material próprio com fy/fu (`[MATERIAL_PROPS]`)?
- **Como o dimensionamento das barras escolhe o aço:** `DesignService::verifyMember` (`src/app/services/DesignService.cpp:503`): `params.steel` da barra (`[MEMBER_DESIGN]`) ou, se vazio, `settings.defaultSteel`; o aço vem de `MaterialLibrary::findSteel(nome)`. O `fy/fu` do material da barra (`MaterialInfo::fy/fu`, coluna de `[MATERIAL_PROPS]`) **é lido do arquivo e guardado, mas ignorado** pelo dimensionamento (nem `StructuralChecks`, `MainWindowDesign`, composta ou integridade o usam) e pelas ligações. Decisão do usuário (rodada 1 da Fase 2): **não mudar**; fica registrado que o fy/fu do material é lido e ignorado.
- **Conclusão:** as ligações (`connectionBeamInfo`) usam a mesma fonte que o dimensionamento das barras. Não há defeito de inconsistência: nada foi mudado. Mudar só a ligação criaria dois aços para a mesma barra.
- **Efeito:** informativo. Um material com fy/fu preenchidos é ignorado por barras **e** ligações; o aço vem de `DEFAULT_STEEL` ou do aço da barra.
- **Decisão sua (fora desta rodada):** se o material deve passar a mandar nas barras e nas ligações juntas, é uma mudança do dimensionamento das barras (com efeito nos resultados) e precisa de decisão própria.

### Fase 2, rodada 1: pendências abertas

- **R1-1. "Verificar todas" com 1.000 ligações = 9,9 s** (50 = 0,5 s; 200 = 2,0 s). 96 % do tempo é a resposta mecânica (≈ 9,5 ms por ligação); a resistência custa 0,14 ms e a impressão digital 0,02 ms. Proposta (não implementada): (A) o lote calcula resistência + impressão digital (≈ 0,2 s para 1.000) e deixa resposta mecânica e requerido para a seleção/abertura da ligação, mostrando "○ não calculada" nessas colunas até lá; ou (B) segundo plano com cancelamento e barra de progresso. Recomendação: A, com B só se o requerido por ligação for exigido na lista inteira. A medição é do serviço com esforços sintéticos; no modelo real soma-se a montagem da análise (uma vez por operação) e a avaliação do requerido por nó.
- **R1-2. Seleção vice-versa** (modelo → linha do gerenciador) não implementada.
- **R1-3. Glifo 3D só por cor**; o símbolo textual está na lista e no gerenciador. Decidir se o 3D ganha rótulo/legenda.
- **R1-4. Testes da C2 escritos junto do código** (não vermelhos antes) em parte: a categoria "LIMITE DO MÉTODO", o estado C0 e o gerenciador nasceram com testes; a lista/VE3/VE4/formulário foram testados depois da implementação. Os testes cobrem o comportamento e passam; a regressão só é demonstrada para os casos já cobertos.
- **R1-5. Commits C2 e C3 juntos** (`acc8261`): o dialogo e o gerenciador compartilham `MainWindowConnectionStates.cpp`; separar quebraria a compilação de um dos dois.

- **R1-1 resolvida** (proposta A, `abfe0ef`): "Verificar todas" com 1.000 ligações caiu de 10,2 s para 0,28 s; requerido e resposta mecânica ficam "○ não calculado" até a ligação ser selecionada/aberta.
- **R1-3 resolvida**: legenda do glifo 3D com cor, símbolo e palavra (decisão 3). Observação: a cor das ligações sem resultado é **azul** (`ConnectionSolids::color`), não cinza.

- **R2-1. Junta flangeada (147): "2 chapas de extremidade" (descrição) × "1 × Chapa" (lista de peças).** Confirmado: a descrição está certa (uma chapa em cada viga); a lista de peças vem da avaliação do caso viga–pilar (1 chapa e 1 solda). Correção pronta e testada (chapas, soldas e parafusos = descrição), mas **muda 4 linhas do golden** (`peca Chapa de extremidade 22.4 mm, 185 x 530 mm`: quantidade 1 → 2; `peca Filete de solda 8 mm (mesas) e 6 mm (alma)`: 1 → 2, nos dois casos de referência da 147; nenhum número de resistência muda). Revertida nesta rodada porque a regra manda parar se uma referência mudar. **Decisão sua:** autorizar a regravação dessas 4 linhas e reaplicar a correção (commit `5ed2fb5` contém o código; o commit seguinte o retira).

### Depois da Fase 2 (rodada final)

- **F2-1. C1 (ids estáveis, `NEXT_ID`) não foi feita.** Ids novos = maior + 1; ids de ligações excluídas e salvas podem ser reutilizados. "Desfazer exclusão" e "Substituir" mantêm o id. Decisão: implementar `NEXT_ID` (formato do `.dat`) como etapa própria.
- **F2-2. Marcas no 3D só verificadas pelo contrato** (projetor injetado). Falta conferência visual no programa: posição do selo (origem da ligação), sobreposição em nós com várias ligações, desempenho com 1.000 selos (cada selo é um widget).
- **F2-3. Requerido + resposta mecânica custam ≈ 11,7 ms por ligação** (1.000 ≈ 11,7 s): rodam em lote com progresso e cancelamento, mas na thread da interface (processEvents). Segundo plano real (thread) exige o serviço de requerido thread-safe.
- **F2-4. Teste por família é com a ligação padrão da família** (normalizada como o formulário). Ligações salvas com chaves ausentes (regra 2) continuam sujeitas à diferença conhecida: o diálogo antigo gravava o mínimo do campo ao "Propor"; a ficha não grava nada em silêncio.
- **F2-5. Código do diálogo antigo (`NodeConnectionsDialog`, `onCheckConnections`) mantido sem acesso.** Parte dele ainda é usada: `pickConnectionType` e `createConnectionFlow`. A remoção do restante depende de aprovação.
- **F2-6. Escalas 150 % e 200 % do Windows só emuladas** (tamanho da fonte); nunca conferidas no sistema com escala real. Nenhuma conferência visual foi feita por mim nesta rodada.
- **F2-7. Validação ponta a ponta (criar, editar, aplicar, excluir, desfazer, copiar, lote, memorial) foi por testes automatizados**, não por uso do programa com o modelo de demonstração e os `.dat` de referência. O `StructuraDatAudit` confirma as razões 0,892 / 0,857 e os bloqueios dos `inc6_*`.
