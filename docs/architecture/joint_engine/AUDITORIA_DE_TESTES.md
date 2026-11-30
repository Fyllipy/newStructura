# Auditoria de testes (Fase 3, item 0)

## 0a — v0.9.2 (`620c519`) × hoje
Método: casos de teste (`private slots`) de cada `src/tests/*.cpp` em `620c519` e em `HEAD`, e a união dos casos presentes em **cada um dos 95 commits** entre os dois.
- v0.9.2 tinha **673** casos. **Nenhum foi removido** (nenhum arquivo de teste removido; nenhum nome sumiu).
- Casos que existiram em algum commit intermediário e não existem hoje: **2**, ambos **substituídos de propósito**:
  - `TestConnectionManager::verifyAllIsResistanceOnlyAndSelectionCompletesTheState` (proposta A) → `v1_verifyAllKeepsValidRequirementAndComputesTheRest` (1c: o lote calcula o requerido de todas).
  - `TestConnectionSheet::modelIsWatchedWhileEditing` (verificação a cada 3 s) → `modelChangeNoticeReplacesPolling` (item 9: aviso do programa).
- Cinco casos apagados **por engano** no commit `c4395e4` já foram restaurados em `e4caf6b`.

## 0b — mutação do `ConnectionManagerModel`
Cada mutação aplicada isoladamente em `ConnectionManagerModel.cpp`, com o resultado de `TestConnectionManagerModel` (10 casos):
| Mutação | Teste que falhou |
|---|---|
| busca desligada | `searchMatchesAnyColumnIgnoringCaseAndAccents` |
| filtro salvo "reprovam" contando as não verificáveis | `savedFiltersWithCounts` e `exportTableIsCsvWithHeaderAndTheVisibleRows` |
| agrupar por nível sempre no mesmo grupo | `groupingByNodeTypeAndLevel` |
| exportação CSV sem cabeçalho | `exportTableIsCsvWithHeaderAndTheVisibleRows` |
| agrupar por nó numa chave única | `groupingByNodeTypeAndLevel` |
Todas as cinco foram detectadas; o arquivo foi restaurado (sem diferença no Git).
