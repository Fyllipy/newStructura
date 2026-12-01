# Plano da Fase 4 — C6: Histórico e Versões da Ligação

> **Escopo atual:** revisão aprovada do plano (E1–E9) e implementação do **núcleo** (modelo em memória, regras de criação/restauração/diff/compatibilidade, persistência `[CONNECTION_HISTORY]` no `.dat` e preservação na Edição Demonstrativa). A **interface** da Fase 4 (aba `Histórico` e bloco `Comparação entre versões` na aba `Classificação`) fica para a rodada seguinte.

---

## 1. Objetivo
Permitir que cada ligação (objeto de engenharia `NodeConnection`, com ID único e permanente `L-xxx`) mantenha um **histórico de versões imutáveis**, possibilitando:
- auditar **quando**, **por qual ação** e **com qual observação** a geometria, o aço ou a tipologia mudou;
- **comparar duas versões lado a lado** (parâmetros alterados, aproveitamento máximo, veredito de resistência, veredito do requerido e curvas M–θ sobrepostas);
- **restaurar uma versão anterior** criando uma nova versão no topo do histórico (`v(N+1)`), sem nunca apagar o passado.

> **Decisão em aberto para o usuário (E2 — "Quem mudou"):**
> O registro de autor **não** será implementado nesta etapa. Duas opções ficam reservadas à decisão do dono do projeto antes da interface da Fase 4:
> 1. **Autor opcional e desligável**: capturar o nome do usuário do Windows apenas se uma preferência explícita estiver ligada (desligada por padrão, para não vazar nome de máquina/usuário em arquivos compartilhados); ou
> 2. **Remover "quem" do objetivo de C6**: registrar apenas *quando* (`timestampEpoch`), *origem* (`origin`) e *observação* (`note`).

Os espaços da interface já estão reservados desde a Fase 3:
- aba **`Histórico`** na `ConnectionSheet` (desabilitada até a etapa de UI da Fase 4);
- bloco **`Comparação entre versões`** na aba `Classificação` da `ConnectionSheet` (`06_classificacao.html`, desabilitado até a etapa de UI da Fase 4).

---

## 2. Formato de persistência aprovado (E1)

Decisão aprovada pelo dono do projeto: **Opção (A) — seção `[CONNECTION_HISTORY]` inline no `.dat`**:
- **Sem limite automático de retenção:** nenhuma versão é apagada automaticamente por padrão. Qualquer política de retenção/compactação só poderá existir no futuro como opção explícita acionada pelo usuário.
- **Mesmo serializador de `[CONNECTIONS]`:** cada linha de `[CONNECTION_HISTORY]` serializa o `snapshot` da ligação usando exatamente a **mesma função de serialização/desserialização de `[CONNECTIONS]`**, precedida pelos metadados da versão (percent-encoded quando texto livre, igual ao restante do `.dat`), evitando formato próprio sujeito a falhas de escape:
  ```
  [CONNECTION_HISTORY]
  # V <connId> <ver> <epoch> <pinned(0/1)> <origin_pct> <note_pct> <resVerdict_pct> <reqVerdict_pct> <etaMax> <sjPos> <sjNeg> <mjPos> <mjNeg> <modelFp_pct> | <linha_exata_de_CONNECTIONS>
  ```
- **Arquivos sem histórico (E9):** projetos salvos na `0.9.3` ou `0.9.4` sem a seção `[CONNECTION_HISTORY]` abrem normalmente com uma **`v1` implícita** em memória (somente leitura, representando o estado atual da ligação), **sem gravar `[CONNECTION_HISTORY]`** até que ocorra a primeira edição real.
- **Edição Demonstrativa:** `[CONNECTION_HISTORY]` entra em `isDesignOnly(section)` (como `[CONNECTIONS]`), sendo preservada intacta em `extras.preserved` sem ser interpretada.

### Compatibilidade com a v0.9.3 (E8)
Verificado diretamente no código da tag `v0.9.3` (`src/app/services/DatModelIoService.cpp`):
- A `v0.9.3` **preserva integralmente** seções desconhecidas ao abrir e salvar via `Section::Preserved` (`startPreserved(trimmed, false)` → `wholeSection = true`, `derived = false`), reemitindo o bloco completo ao salvar o `.dat`.
- **Risco residual documentado:** se um arquivo contendo `[CONNECTION_HISTORY]` for aberto na `v0.9.3`, tiver uma ligação editada na `v0.9.3` e for salvo, o bloco `[CONNECTION_HISTORY]` sobrevive intacto, porém a edição feita na `v0.9.3` não criará uma nova versão na seção.
- **Mitigação:** ao reabrir na `0.9.4+`, nenhuma versão antiga é apagada; se o snapshot da última versão diferir do estado atual da ligação, o histórico anterior continua legível e a próxima edição grava normalmente `v(N+1)`. (A `v0.9.3` não é alterada.)

---

## 3. Modelo de dados em memória (E3–E7)

```cpp
struct ConnectionEraSummary {
    QString resistanceVerdict;    // ex.: "✔ atende", "✖ reprova", "⊘ não verificável", "○ não calculado"
    QString requirementVerdict;   // ex.: "✔ atende ao requerido", "✖ não atende ao requerido", "⁇ indeterminado", "○ não calculado"
    double etaMax {0.0};          // maior aproveitamento registrado na época (NaN/0 se não calculado)
    double sjIniPos {0.0};        // Sj,ini sentido positivo (kN·m/rad; 0 se indisponível)
    double sjIniNeg {0.0};        // Sj,ini sentido negativo (kN·m/rad; 0 se indisponível)
    double mjRdPos {0.0};         // Mj,Rd sentido positivo (kN·m; 0 se indisponível)
    double mjRdNeg {0.0};         // Mj,Rd sentido negativo (kN·m; 0 se indisponível)
    QString modelFingerprint;     // impressão digital do modelo/análise naquele momento
};

struct ConnectionVersion {
    int versionNumber {1};        // sequencial por ligação (1, 2, 3...), nunca reutilizado
    qint64 timestampEpoch {0};    // UTC epoch em segundos
    QString origin;               // "Criação" | "Edição" | "Substituir tipologia" | "Dimensões do modelo" | "Proposta mais leve" | "Restauração de vN" | "Réplica de L-xxx"
    QString note;                 // observação opcional do engenheiro
    bool pinned {false};          // marco fixado (opcional)
    NodeConnection snapshot;      // cópia imutável dos dados da ligação (mesmo id)
    ConnectionEraSummary era;     // resumo informativo da época com campos separados (E3)
};

struct ConnectionHistory {
    int connectionId {0};
    int nextVersionNumber {1};    // garante monotonicidade mesmo após operações futuras
    QVector<ConnectionVersion> versions;
};
```

O vetor `QVector<ConnectionHistory> connectionHistories` vive dentro de **`ProjectExtras`**.

### Regras de engenharia (E3–E7, E9)
1. **Resumo da época com campos separados (E3):** `ConnectionEraSummary` guarda separadamente veredito de resistência, veredito do requerido, `η_max`, `Sj,ini` (+/−), `Mj,Rd` (+/−) e `modelFingerprint`. Nunca há um único "veredito geral" fundindo resistência e comportamento requerido.
2. **Nunca gravar resultado como verdade definitiva:** o `era` é apenas registro histórico do momento em que a versão foi criada; ao comparar duas versões, ambas são recalculadas sobre o **modelo atual**.
3. **Diff de parâmetros com lista única compartilhada (E4):** `ConnectionStateService::isDerivedOrVisualKey(key)` centraliza as chaves derivadas do modelo e visuais (`modifiedAt`, `nmCount`, `nm*`, `ne*`) usada tanto no `fingerprint` quanto no `diffParameters` do histórico — assim nenhuma alteração visual ou de contagem de barras do nó polui o diff nem invalida o estado.
4. **Versão incompatível com o modelo atual (E5):** ao comparar uma versão antiga cujo `memberId`, `nodeId` ou perfil não existem ou são incompatíveis com o modelo atual, o resultado da comparação é `⊘ "não verificável — versão incompatível com o modelo atual"`, nunca erro ou exceção.
5. **Desfazer / Refazer global (`StateGuard`, E6):** como `connectionHistories` pertence a `ProjectExtras`, toda operação protegida por `StateGuard` (incluindo `Aplicar` na ficha, `Substituir`, `Usar dimensões do modelo`, `Excluir`, `Replicar`) captura e restaura o histórico atomicamente: `Ctrl+Z` após `Aplicar` remove a versão criada pelo `Aplicar`, e `Ctrl+Y` a recria com o mesmo número e conteúdo.
6. **Rascunho não gera versão:** editar campos na aba Geometria, usar `Desfazer` local do rascunho ou `Reverter` **não** cria versão. Uma versão só nasce ao efetivar no projeto:
   - criação da ligação (`v1`, origem `"Criação"`);
   - `Aplicar` na ficha (origem `"Edição"`);
   - `Substituir tipologia` (origem `"Substituir tipologia"`);
   - `Usar as dimensões do modelo` individual (origem `"Dimensões do modelo"`) ou **em lote** (1 nova versão para cada ligação efetivamente alterada, E7);
   - `Propor mais leve que atende` ao aplicar (origem `"Proposta mais leve"`);
   - `Replicar` (cada nova ligação nasce em `v1` com origem `"Réplica de L-xxx"`, E7);
   - `Restaurar versão vK` (cria `v(N+1)` com origem `"Restauração de vK"`, sem apagar `v1..vN`).
7. **Excluir e desfazer exclusão:** preserva o `ConnectionHistory` da ligação excluída junto com a pilha de desfazer; ao desfazer a exclusão, a ligação volta com o mesmo ID e o mesmo histórico.

---

## 4. Interface na Ficha da Ligação (próxima rodada)

### 4.1. Aba `Histórico`
- Tabela de versões da ligação (mais recente no topo):
  - Colunas: `Versão` (`v3 (atual)`), `Data/hora`, `Origem`, `Tipologia`, `Resistência (época)`, `Requerido (época)`, `Observação`.
- Ações: `Comparar com a atual`, `Comparar duas versões selecionadas`, `Editar observação`, `Fixar marco`, `Restaurar como nova versão…` (com confirmação).

### 4.2. Bloco `Comparação entre versões` (aba `Classificação`, `06_classificacao.html`)
- Seletores `Versão A` × `Versão B`.
- Quadro comparativo recalculado sobre o modelo atual (ou `⊘ "não verificável — versão incompatível com o modelo atual"` quando incompatível):
  - **Parâmetros alterados** (`chave | vA | vB | Δ`, ignorando chaves derivadas/visuais);
  - **Resistência** (`η_max`, verificação governante, veredito);
  - **Resposta mecânica e requerido** (`Sj,ini` +/−, `Mj,Rd` +/−, classe, atendimento ao requerido);
  - **Gráfico M–θ sobreposto** reutilizando `MechanicalCurveWidget::setOverlaySeries`.

---

## 5. Plano de testes (núcleo nesta rodada + UI na próxima)
1. **Persistência e compatibilidade:** round-trip sem perda de `[CONNECTION_HISTORY]` usando o mesmo serializador de `[CONNECTIONS]`; arquivos sem histórico abrem idênticos a hoje com `v1` implícita sem gravar nada; preservação intacta na Edição Demonstrativa (`m_designSections == false`).
2. **Ciclo de versões:** rascunho não cria versão; cada origem (`Criação`, `Edição`, `Substituir tipologia`, `Dimensões do modelo`, `Proposta mais leve`, `Réplica de L-xxx`) cria versão corretamente; `Restaurar` cria `v(N+1)` sem apagar o passado; `Excluir` + `Desfazer` preserva o histórico; `Ctrl+Z` / `Ctrl+Y` (`ProjectExtras` snapshot) desfaz e refaz a versão criada por `Aplicar`; lote cria 1 versão por ligação afetada.
3. **Diff e incompatibilidade:** diff ignora `nmCount`, `nm*`, `ne*`, `modifiedAt` pela lista única compartilhada com `fingerprint`; versão antiga incompatível com o modelo atual (barra removida, nó alterado ou perfil incompatível) produz `⊘ "não verificável — versão incompatível com o modelo atual"`.
4. **Mutação:** corromper gravação, leitura, diff e restauração, comprovando que os testes falham em cada mutação.
