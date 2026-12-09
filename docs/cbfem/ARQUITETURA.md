# CBFEM — arquitetura escalável (M0, com as [decisões do dono](DECISOES_DO_DONO.md) do G0)

Critério de aceite desta arquitetura: um modelo montado à mão passa pelo mesmo núcleo e abre no mesmo visualizador que um modelo gerado por template, e **nenhum nome de tipologia** aparece no núcleo, no mesher ou no visualizador.

## 1. Camadas

```
Structura (app Qt)
  ├─ templates: tipologia do catálogo -> JointModel          (único lugar que conhece tipologia)
  ├─ NumericAnalysisService: grava entrada, lança o host, cache por hash, lê resultado
  └─ visualizador (M2b): lê result.json + VTU
        │  processo separado
cbfem_host (executável mínimo)
  ├─ lê e valida o JSON, aplica limite de memória, relata progresso
  └─ carrega a mefs.dll pelo gate (_z8m2p)
        │  slots novos
mefs.dll
  └─ cbfem_core (biblioteca estática em Femdll/, sobre fem_core)
       JointModel -> IMesher -> FeModel -> solver não linear -> pós-processamento
```

`cbfem_core` pode usar `fem_core` (tipos, `shellFrame`, rigidez geométrica); o elemento elastoplástico é arquivo novo. `fem_core`, `fem_api` e a API atual não mudam de comportamento.

## 2. Modelo genérico (`JointModel`)

Entidades com `id` estável, unidades declaradas (N, mm, MPa na entrada), sistema global destrógiro com origem no nó.

| Entidade | Campos |
|---|---|
| `Material` | fy, fu, E, ν (e para parafuso/solda: classe, fub/fyb, fw) |
| `Plate` | plano (origem e eixos), contorno poligonal, furos, recortes, espessura, material |
| `Member` | perfil como conjunto de chapas (referências a `Plate`), eixo, extremidade carregada ou apoiada |
| `BoltGroup` | classe, diâmetro, furo (padrão, alongado...), protensão ou aperto normal, posições, chapas atravessadas na ordem |
| `Weld` | trecho (polilinha sobre duas chapas), garganta, tipo (filete simples/duplo, penetração total) |
| `Contact` | par de chapas, origem `auto` ou `manual`, folga inicial |
| `Support` | alvo (extremidade de barra, borda, face), graus de liberdade |
| `Load` | extremidade de barra, seis esforços, ponto de aplicação |
| `LoadCase` | cargas, apoios ativos, γ, escalonamento |
| `Criterion` | medida de deformação, limite, marca PROVISÓRIO, γ, modo `produto` (NBR) ou `comparacao` |

Dado obrigatório ausente invalida a entrada com ⊘ (FALTA INFORMAR / DADO INVÁLIDO / LIMITE DO MÉTODO) e o caminho do campo. Não há valor padrão silencioso: todo padrão aplicado volta em `assumptions` na saída.

**Teste obrigatório (M2):** chapa + dois parafusos + uma solda montados pela API genérica, sem template, resolvidos e com equilíbrio conferido.

## 3. Malha

```cpp
struct IMesher {
    virtual MeshResult mesh(const JointModel &, const MeshSettings &) const = 0;
};
```
`MeshResult`: nós, quadriláteros, mapa elemento → entidade (é o que o visualizador usa para ligar e desligar componentes), nós de bordo de furo, conjuntos de nós por solda e por contato, avisos de qualidade.

- Primeira implementação: chapas retangulares com furos; blocos mapeados, O-grid ao redor do furo, refino em furos e soldas; linhas comuns impostas nas regiões de contato (exigência do contato nó-nó).
- Geometria que ela não cobre: ⊘ LIMITE DO MÉTODO, nunca malha aproximada.
- O gerador geral da segunda etapa implementa a mesma interface.

## 4. Contato, parafuso e solda

- **Contato:** detecção geométrica de pares de superfícies paralelas e próximas (distância = soma das semiespessuras dentro de tolerância), com marcação manual como alternativa e como correção. Penalidade; conjunto ativo dentro das iterações de Newton.
- **Parafuso:** haste como mola não linear (só tração, `E·As/Lb`), cisalhamento bilinear acoplado, protensão como força inicial; ligação à chapa pelos nós do bordo do furo (compressão só do lado que toca) e da região da arruela.
- **Solda:** elemento de interface elastoplástico com garganta e orientação, entre os nós das duas chapas.

## 5. Solução

Newton–Raphson incremental próprio (ideia do `nonlinear_engine`, sem alterá-lo): controle de carga ou de deslocamento, redução de passo, três critérios de convergência, **cada passo convergido gravado**. A capacidade é o último passo que satisfaz o critério; se a análise parar antes por não convergência, o resultado é `⊘` com o motivo, não "resistência".

## 6. Contrato Structura ↔ `cbfem_host`

### 6.1 Execução
- `cbfem_host --job <pasta>`; a pasta contém `input.json` e recebe `result.json`, `fields/*.vtu` e `fields.pvd`.
- Credenciais (token de licença e chave) **só por pipe anônimo** no `stdin`.
- Progresso: uma linha JSON por evento no `stdout` (`{"phase":"solve","step":12,"loadFactor":0.64}`).
- Cancelamento: encerrar o processo. O app cria um Job Object com `KILL_ON_JOB_CLOSE` e `ProcessMemoryLimit` configurável.
- Escrita atômica: `result.json` é gravado por último (arquivo temporário e renomeação). Sem ele não há resultado.
- Códigos de saída distintos: 0 concluído (inclui ⊘), 2 entrada inválida, 3 licença, 4 memória, 5 erro interno.
- Cache: `SHA-256(entrada canônica + versão do motor + parâmetros de malha)`; entrada que muda deixa o resultado exibido como **desatualizado**.

### 6.2 Entrada (esquema versionado)
```json
{
  "schema": "structura.cbfem.input", "version": 1,
  "units": {"force": "N", "length": "mm", "stress": "MPa"},
  "materials": [], "plates": [], "members": [], "boltGroups": [], "welds": [],
  "contacts": {"detect": "auto", "manual": []},
  "supports": [], "loadCases": [],
  "criterion": {"strainMeasure": "equivalentPlasticMaxLayer", "limit": 0.05, "provisional": true,
                "gamma": {"a1": 1.10, "a2": 1.35}, "mode": "product"},
  "mesh": {"elementsPerPlateEdge": 8, "holeRadialDivisions": 3},
  "limits": {"memoryMB": 4096}
}
```
Os valores de `mesh` e `limits` são exemplos, não padrões decididos.

**Versões do esquema (Adendo 7, 1.1).** A entrada é versão **1** (sem variantes) ou **2**. A versão 2 só é gravada quando há variante: o padrão continua versão 1 e idêntico, bit a bit. Campos opcionais da versão 2 (recusados na versão 1, com o caminho do campo):
- `numerics.thicknessRule`: `lobatto5` (padrão), `lobatto9` ou `simpson5`;
- `criterion.strainMeasure`: `equivalentPlasticPointPeak` (a, padrão), `equivalentPlasticNonlocalMean` (b, média não local com raio t/2 da chapa mais fina, nunca entre chapas) ou `equivalentPlasticElementMean` (c, média por elemento); `criterion.strainLimit` já existia;
- `plates[].elementSize`: tamanho de malha só daquela chapa (vence `mesh.elementSize` e `mesh.secondaryElementSize`).

O `result.json` é sempre versão 2 e traz `variant: {thicknessRule, strainMeasure, strainLimit, elementSizes: [{plate, size}]}` com a variante efetivamente usada. O hash de identidade muda com qualquer variante.

### 6.3 Saída
```json
{
  "schema": "structura.cbfem.result", "version": 1,
  "engine": {"core": "0.1", "inputHash": "..."},
  "status": "ok | unverifiable | failed",
  "unverifiable": [{"kind": "missing|invalid|methodLimit", "path": "boltGroups[0].grade", "message": "..."}],
  "utilization": 0.0, "governing": {"component": "weld:3", "mode": "..."},
  "loadFactorAtLimit": 0.0,
  "curve": [{"loadFactor": 0.0, "displacement": 0.0, "rotation": null}],
  "initialStiffness": null,
  "bolts": [], "welds": [],
  "fields": {"index": "fields.pvd", "schemaVersion": 1},
  "assumptions": [], "warnings": []
}
```
`utilization` ausente quando `status` não é `ok`.

### 6.4 Campos (VTU)
`PointData`: deslocamento. `CellData`: von Mises (máximo entre camadas e por face), deformação plástica equivalente, principal de membrana, pressão de contato, utilização, `componentId`, `componentKind`. Parafusos e soldas como células de linha na mesma malha, com força e utilização. `FieldData`: nome e versão do esquema. Um arquivo por passo convergido.

### 6.5 Na ficha: bloco "Análise numérica"
Bloco **complementar** à verificação analítica: aparece na ficha de tipologia que tenha o bloco liberado (registro por família, todo desligado), sem tirá-la do seu grupo. Estados: não calculada; calculando (progresso e **Cancelar**); desatualizada; concluída (aproveitamento, componente e modo que governam, premissas, selo **critério provisório**); ⊘ (campo que falta, com "Ir para o campo"); falha (motivo). O visualizador (M2b) abre a partir deste bloco.

## 7. Persistência (projeto; adiada pela D15)

**Nesta fase nada vai para o `.dat`:** para tipologias do catálogo, o resultado em cache é identificado pelos parâmetros do template e pelo hash da entrada. O desenho abaixo fica registrado para a segunda etapa.

Seção nova no `.dat`, `[CBFEM_MODELS]`, com `SCHEMA=1` e um bloco por ligação: `id` da ligação, origem (`template` com parâmetros, ou `custom`) e o `JointModel` em JSON. Resultados não entram no projeto (vão para o cache local). Gravar o modelo desde o início permite que a segunda etapa salve ligações livres sem migração.

O leitor do projeto preserva seções desconhecidas (`DatModelIoService`, `startPreserved`); **antes de implementar**, testar que a versão publicada anterior abre e regrava um arquivo com a seção nova sem perdê-la.

## 8. Gate e versão

- `solver_security.h`: `Mefs_SlotCount` fica em 24; slots novos depois dele, com `Mefs_ExtendedSlotCount`. O gate aceita os dois tamanhos; os slots novos só são selados no estendido **e** com o direito do módulo verificado (decisão D9).
- API nova grossa, por entidade do `JointModel` (`cbfem_create`, `cbfem_add_plate`, ..., `cbfem_run` com callback de progresso, leitura de resultados, `cbfem_destroy`): malha e algoritmo ficam dentro da DLL.
- `fem_version` sobe.
- Regeneração pelo caminho existente (`build_solvers.bat` e `server/tools/encrypt_dll.py`); nenhum caminho paralelo.

## 9. Segunda etapa (prevista, não implementada)

O grupo 3 é reservado a ligações que só existam numericamente. Entrada futura "Nova ligação personalizada" no grupo 3: abre um editor que produz o mesmo `JointModel` (origem `custom`). Nada no núcleo, no host ou no visualizador distingue a origem. Hoje o grupo 3 está vazio e oculto, e a entrada não existe na interface.
