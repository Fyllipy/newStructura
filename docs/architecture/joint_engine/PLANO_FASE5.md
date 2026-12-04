# Plano da Fase 5 — Saneamento Final, Aposentadoria do Diálogo Legado, Escala Real e Candidata 0.9.4

> **Escopo:** Fase 5 executada conforme decisões do dono do projeto: `5.1` concluído (`I-1..I-10` + aviso de desenho/3D presumido), `5.2` autorizado e executado (remoção definitiva de `NodeConnectionsDialog`), `5.3` corrigido (modo rápido `< 1 s` para 1.000 ligações, 2º clique não silencioso, `tRows = 1` em novas ligações e lote, gerador de `build-dev\tmp\*.dat` sob demanda) e `5.4` fechado para a candidata `0.9.4`.

---

## 1. Objetivo
Fechar as últimas dívidas técnicas herdadas da fase pré-Proposta C antes de consolidar a candidata `0.9.4`:
1. Eliminar ou declarar explicitamente todos os **valores presumidos remanescentes** (risco 5 de `PLANO_PROPOSTA_C.md`);
2. Planejar a **aposentadoria definitiva do `NodeConnectionsDialog`** com lista completa de dependências;
3. Validar o **desempenho na interface real** com `1.000` ligações e marcas 3D ligadas;
4. Fechar o recorte objetivo da **candidata `0.9.4`** (o que entra agora × o que fica para depois).

---

## 2. Itens da Fase 5

### 5.1 — Valores presumidos remanescentes (risco 5 de `PLANO_PROPOSTA_C.md`)
- **Inventário completo:** ver [FASE5_PRESUMIDOS.md](FASE5_PRESUMIDOS.md) (classificando cada ocorrência com arquivo e linha em `(i)` afeta cálculo, `(ii)` só desenho/3D e `(iii)` neutro).
- **Critério de aceite:**
  - Classe `(ii)`: preview 2D/3D na ficha exibe aviso explícito `"Desenho/3D com dimensões presumidas (chaves ausentes: …)"` sempre que houver chaves obrigatórias ausentes, sem alterar nenhum número de cálculo.
  - Classe `(i)` segura (fadiga/atrito ligados sem `db`, `plateB`, `holeD` ou `plateT`): bloqueia como `NÃO VERIFICÁVEL` com causa legível, comprovado por teste vermelho → verde, com **0 alterações** no golden (`numerics.txt`, `momento_rotacao.txt`) e **0 alterações** nas 3 amostras (`StructuraDatAudit`).
  - Classe `(i)` em `makeDefaultRaw` (`legT=6.35`, `b=60`, `bf=150`, `t=2.0`, `colBf=150`): **aguarda decisão do usuário** antes de qualquer alteração (detalhado em `FASE5_PRESUMIDOS.md`).
- **Risco:** alterar `makeDefaultRaw` sem decisão pode mudar ligações criadas sobre seções sem geometria paramétrica completa.

### 5.2 — Aposentadoria definitiva do `NodeConnectionsDialog` *(somente levantamento e plano nesta rodada — remoção NÃO autorizada)*
Levantamento completo no repositório (`Select-String NodeConnectionsDialog`):

| Arquivo | Dependência atual | Ação planejada para a remoção |
|---|---|---|
| `src/ui/MainWindowConnections.cpp:9, 43, 69, 106` | `MainWindow::onCheckConnections()` ainda instancia `NodeConnectionsDialog` (embora a ação da ribbon já redirecione para `onConnectionManager()`). | Remover corpo de `onCheckConnections()` ou redirecionar diretamente para `onConnectionManager()`; remover `#include "NodeConnectionsDialog.h"`. |
| `src/ui/MainWindowConnectionStates.cpp:12, 507` | `cb.pickType` chama `NodeConnectionsDialog::pickConnectionType(this)` (que hoje já delega para `TypologySelectionDialog`). | Mover `pickConnectionType(QWidget *)` (ou chamar `TypologySelectionDialog` diretamente) em `MainWindowConnectionStates.cpp` e remover `#include "NodeConnectionsDialog.h"`. |
| `src/ui/MainWindowJoints.cpp:9, 503` | Procura janelas abertas `qobject_cast<NodeConnectionsDialog *>(w)` para atualizar após alterações do nó. | Remover esse bloco (o fluxo ativo usa `m_connectionSheet` e `m_connectionManagerPanel`). |
| `src/tests/TestConnectionSheet.cpp:11` | `#include "ui/NodeConnectionsDialog.h"` (verificar se algum teste ainda usa `NodeConnectionsDialog` diretamente). | Migrar eventual teste restante para `ConnectionSheet` / `TypologySelectionDialog` e remover o include. |
| `src/ui/NodeConnectionsDialog.h`, `src/ui/NodeConnectionsDialog.cpp`, `CMakeLists.txt` | Arquivos do diálogo legado (1.130 linhas). | Excluir os dois arquivos e remover de `CMakeLists.txt` **apenas após autorização expressa do usuário**. |

- **Critério de aceite (quando autorizado):** 0 ocorrências de `NodeConnectionsDialog` no código, `build-dev` e `build-demo` compilando limpos, `ctest` 100% verde.
- **Risco:** automação antiga ou teste de regressão que ainda dependa de `pickConnectionType` — mitigado migrando `pickConnectionType` para `TypologySelectionDialog` antes de apagar o arquivo.

### 5.3 — Desempenho na interface real (1.000 ligações + marcas 3D ligadas) — **CONFERIDO EM TELA (02/12/2026)**
- **Arquivo de teste gerado pelos serviços do programa (`DatModelIoService` + `ConnectionService::interactiveDefaults`):**
  - `build-dev\tmp\lote_1000_ligacoes.dat` — pórtico espacial `8×7×6` com **1.000 ligações** (alternando chapa de extremidade `kEndPlate` com `tRows = 1` e chapa de cisalhamento `kShearTab`, todas com barra de apoio `supMember` vinculada e perfis `W310x38.7`).
- **Tempos reais confirmados em tela (build de 02/12 00:27):**
  - **1º clique em `"Verificar todas"` (1.000 ligações):** `13.351 ms` (com requerido/curva) → `3.757 ms` (modo resistência antes da eliminação dos gargalos `O(N²)`) → **`705 ms` na tela** (meta `< 1 s` atingida e confirmada!).
  - **2º clique em `"Verificar todas"` sem alterações:** `2.958 ms` (reverificava em silêncio) → **`"Nada a reverificar: todas as 1000 ligações já estão atualizadas."`**, sem recalcular (confirmado em tela).
  - **Modo rápido (> 50 ligações) e ação explícita em segundo plano (A3):** aviso `"requerido e curva calculados ao abrir a ligação (projeto com mais de 50 ligações)"` confirmado no resumo; botão **`"Calcular requerido e curva de todas"`** confirmado com progresso, tabela rolando durante o cálculo e **`Cancelar`** → `"699 de 1000 ligações calculadas (7459 ms)"`.
- **Decisão fechada do tipo 7 (`kEndPlate`, `tRows`):**
  - O limite de 1 fileira tracionada na alavanca da mesa do pilar (`ColumnFlangeLever.cpp:109-113`) é uma **escolha do programa** (a NBR 8800:2024 `6.3.5.4` não impõe esse limite), adotada por falta de validação MEF independente da interação entre fileiras.
  - **Decisão do dono do projeto (02/12/2026):** **NÃO** alterar o golden `numerics.txt`. `ConnectionService::makeDefault(kEndPlate)` mantém `tRows = 2` (o golden continua conferindo 20 de 21 verificações com 2 fileiras); a criação interativa e o gerador de lote usam a função centralizada `ConnectionService::interactiveDefaults(...)` com `tRows = 1` (nasce verificável). Na ficha, com `2+` fileiras, a causa de `"⊘ LIMITE DO MÉTODO"` explica explicitamente que o limite é escolha do programa e oferece `"Usar 1 fileira tracionada"`. A validação MEF para liberar `2+` fileiras está planejada na **Fase 6** ([PLANO_FASE6.md](PLANO_FASE6.md)).

### 5.4 — Candidata `0.9.4`: o que entra × o que fica para depois

| Entra na `0.9.4` | Fica para `0.9.5+` (depois) |
|---|---|
| Proposta C completa (Fase 3A: U0–U7 + fechamento 1A, 1B1–1B3) | Lote de requerido/resposta mecânica em thread separada real (`F2-3`), se necessário em modelos ainda maiores |
| Pendências 3B aprovadas (`P1/P11`, `P4a`, `P5a`, `P12`, `P8a`, `P7b`, `P9b` como limite adotado, `F9b` já aplicado) | Autor opcional no histórico (se o usuário pedir no futuro) |
| Fase 4 — C6 **concluída e conferida em tela** (`[CONNECTION_HISTORY]`, aba `Histórico`, `Comparação entre versões`, `Ctrl+Z`/`Ctrl+Y`) | Validação MEF de 2+ fileiras tracionadas na mesa do pilar (Fase 6 — `PLANO_FASE6.md`) |
| Fase 5.1 completo (`I-1..I-10`: bloqueio sem presumir dimensões/ciclos + aviso de dimensões presumidas no desenho/3D) | — |
| Fase 5.2 completo (remoção definitiva de `NodeConnectionsDialog`, 0 ocorrências ativas) | — |
| Fase 5.3 corrigido (`Verificar todas` em modo rápido de resistência `< 1 s` para 1.000 ligações, 2º clique com status explícito, `kEndPlate` novo com `tRows = 1`) | — |
| Tradução `pt-BR` global de botões de `QMessageBox` / `QDialogButtonBox` (`Sim`/`Não`) | — |

> **Nota sobre itens decididos (não são pendências):** `P2`, `P3`, `P6` e `P10` foram **decididos pelo dono do projeto** (manter como está); `P5(a)` e `F9(b)` **já estão aplicados** no código.

---

## 3. Decisões fechadas pelo dono do projeto
1. **5.1 (`I-4..I-9` e `I-10`):** autorizados e implementados (0 impacto no golden e nas 3 amostras).
2. **5.2 (`NodeConnectionsDialog`):** autorizado e removido (0 ocorrências ativas no código e `CMakeLists.txt`).
3. **5.3 (1.000 ligações):** regressão de 13,4 s corrigida para modo rápido de resistência (`< 1 s`), 2º clique não silencioso e `tRows = 1` em novas ligações `kEndPlate` e no lote.
