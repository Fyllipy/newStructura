#pragma once

// C3 (Proposta C) — GERENCIADOR DE LIGACOES, somente leitura. Widget independente do conteiner (hoje um painel flutuante nao modal; a C4 reavalia o conteiner):
// nao conhece janela nem dock, so recebe callbacks. Lista todas as ligacoes do modelo com os estados do servico C0, filtros por estado e por tipologia,
// "ir para" no modelo e no dialogo, "Verificar todas" (medido) e a acao em lote "Usar as dimensoes do modelo". Nenhuma edicao de ligacao.

#include "app/ProjectDataTypes.h"
#include "app/services/ConnectionDuplicateService.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"
#include "ConnectionManagerModel.h"

#include <QHash>
#include <QVector>
#include <QWidget>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>

class QComboBox;
class QLineEdit;
class QListWidget;
class QLabel;
class QPushButton;
class QTableWidget;
class QThread;

namespace Structura::UI {

class ConnectionManagerPanel final : public QWidget
{
    Q_OBJECT

public:
    using NodeConnection = Structura::App::ProjectData::NodeConnection;
    using InputsFn = std::function<Structura::App::Services::StateInputs(const NodeConnection &, const QVector<NodeConnection> &)>;

    struct Callbacks {
        std::function<QVector<NodeConnection>()> connections;   ///< ligacoes do modelo
        std::function<std::optional<Structura::App::Services::ConnectionService::Forces>(const NodeConnection &, const QVector<NodeConnection> &)> forces;
        std::function<InputsFn()> stateInputsFactory;           ///< uma fabrica por operacao (o modelo e montado uma vez)
        Structura::App::Services::ConnectionService::MemberLookup modelMember;
        std::function<void(const NodeConnection &)> focus;      ///< ir para a ligacao no modelo
        std::function<void(const NodeConnection &)> openDialog; ///< abrir o dialogo de ligacoes na ligacao
        std::function<int()> applyModelDimensions;              ///< lote: usa as dimensoes e o aco do modelo; devolve quantas ligacoes mudou
        std::function<void(const Structura::App::Services::ConnectionState &)> stateChanged;
        std::function<void(const NodeConnection &)> selectInModel;   ///< seleciona a viga no modelo SEM enquadrar (selecao sincronizada)
        std::function<void(const NodeConnection &)> goToMissingField;   ///< abre a ficha em edicao e leva o foco ao primeiro dado que falta
        std::function<void(const NodeConnection &, bool edit)> openSheet;   ///< abre a ficha (leitura ou edicao)
        std::function<int()> selectedNodeId;                         ///< id externo do no selecionado no modelo (0 = nenhum)
        std::function<bool(int connectionId)> removeConnection;   ///< exclui (o MainWindow guarda a ligacao para desfazer com o MESMO id)
        std::function<bool()> canRestore;                         ///< ha exclusao a desfazer?
        std::function<bool()> restoreLastRemoved;                 ///< desfaz a ultima exclusao (mesmo id)
        std::function<bool(int connectionId, int newType)> replaceConnection;   ///< troca a tipologia mantendo o id, o no, a viga e o apoio
        std::function<int()> pickType;                            ///< escolha da nova tipologia (0 = cancelado... nao: devolve o tipo; -1 = cancelado)
        std::function<bool(const QString &)> confirm;             ///< confirmacao (excluir/substituir)
        std::function<void()> copyConnections;                    ///< fluxo "Copiar ligacoes" existente
        std::function<int()> createConnection;                    ///< fluxo de criacao existente (escolhe tipologia e seleciona no modelo); devolve o id da nova ligacao (0 = cancelado)
        std::function<bool(int done, int total)> progress;        ///< progresso do lote; false = o usuario cancelou
        std::function<QList<int>(const QList<int> &ids)> applyModelDimensionsTo;   ///< usar as dimensoes do modelo nas selecionadas (uma entrada no desfazer); devolve as que mudaram
        std::function<Structura::App::Services::ConnectionDuplicateService::Audit()> auditDuplicates;   ///< auditoria de ligacoes iguais (somente leitura)
        std::function<QList<int>(const Structura::App::Services::ConnectionDuplicateService::Audit &)> cleanDuplicates;   ///< aplica a limpeza (um passo de Desfazer)
        std::function<int(const QList<int> &ids)> removeConnections;               ///< exclui varias (um grupo para Desfazer exclusao)
        std::function<QString(const NodeConnection &, const Structura::App::Services::ConnectionState &)> memorial;   ///< memorial de uma ligacao
        std::function<QList<int>(const QList<int> &ids)> fillDefaultsTo;   ///< IM-11: preencher o padrao a revisar nas selecionadas (uma entrada no desfazer); devolve as que mudaram
        std::function<void(const QList<int> &visibleIds, bool filtering)> filterChanged;   ///< o 3D destaca as ligacoes filtradas
        std::function<void(bool visible)> marksVisibleChanged;   ///< mostrar/ocultar as marcas no 3D
        std::function<void()> calculator;   ///< Calculadora avulsa (continua como janela propria)
        std::function<void()> finished;                         ///< apos uma operacao em lote (atualiza o 3D)
        std::function<QVector<ConnectionManagerModel::Pair>()> pairs;   ///< A1: pares viga/no/apoio do modelo (os sem ligacao viram linhas "proposta")
        std::function<QString(int nodeId)> levelOf;                      ///< A1: porticos/nivel do no (agrupamento)
        std::function<QString()> saveCsvPath;                            ///< A1: caminho para "Exportar quadro" (vazio = cancelado); sem isso, nao ha dialogo
        std::function<bool(int nodeId)> openNodeScreen;                  ///< U1 (02_no): abre "No N — analise do requisito" ao criar/editar a partir de um no sem ligacao
        std::function<void(const QString &)> statusMessage;              ///< A2: mensagem explicita na barra de status (nunca silencio)
        std::function<void()> returnToDraft;                             ///< A1: volta diretamente ao rascunho ativo na ficha
    };

    explicit ConnectionManagerPanel(Callbacks callbacks, QWidget *parent = nullptr);
    ~ConnectionManagerPanel() override;

    /// Altura do topo do splitter para um conteudo de `content` px: dentro de [minFraction, maxFraction] da altura `total`.
    [[nodiscard]] static int topHeightFor(int total, int content, double minFraction, double maxFraction);
    /// Altura que o gerenciador pede: cabecalhos, controles e as linhas da tabela (ate 24 linhas).
    [[nodiscard]] int preferredHeight() const;
    [[nodiscard]] bool isEmptyList() const { return tableRowCount() == 0; }

    /// Relê as ligacoes; os estados ja calculados continuam, marcados "desatualizada" se as entradas mudaram.
    void reload();
    /// Projeto aberto/fechado/novo: descarta TODOS os estados e recarrega as ligacoes do projeto atual (nada do anterior sobrevive).
    void reset();
    /// Calcula o estado de TODAS as ligacoes (sincrono). Devolve o tempo em ms.
    /// `withRequirement` (padrao): calcula tambem requerido e resposta mecanica de todas (so o que mudou: estados com a mesma impressao digital sao mantidos). Falso = so resistencia (rapido).
    qint64 verifyAll(bool withRequirement = true);
    void verifyAllRequirementInBackground();
    [[nodiscard]] bool isBackgroundRequirementRunning() const { return m_bgRunning; }
    [[nodiscard]] qint64 lastVerifyMs() const { return m_lastMs; }

    // filtros (tambem acionaveis pela interface)
    void setStateFilter(const QString &key);   ///< "all" | "passes" | "fails" | "unverifiable" | "notrun" | "stale" | "requirement"
    void setTypeFilter(int type);              ///< -1 = todas
    /// A1: exibe ou oculta a faixa "Rascunho não aplicado na L-xxx — Voltar ao rascunho" quando a ficha estiver oculta com rascunho ativo.
    void setActiveDraftConnectionId(int connectionId);
    [[nodiscard]] int activeDraftConnectionId() const { return m_activeDraftId; }
    // A1: busca, filtros salvos (com contagens), agrupamento, quadro e painel de resumo
    void setSearch(const QString &text);
    void setGrouping(const QString &key);      ///< "method" (padrao) | "none" | "node" | "type" | "level"
    [[nodiscard]] QVector<ConnectionManagerModel::SavedFilter> savedFilters() const { return m_model.savedFilters(); }
    [[nodiscard]] QString exportTableCsv() const { return m_model.exportCsv(); }
    bool exportTable(const QString &path);     ///< grava o quadro visivel em CSV (UTF-8 com BOM); false se nao conseguiu
    [[nodiscard]] int tableRowCount() const;   ///< linhas da tabela: ligacoes + propostas + cabecalhos de grupo
    [[nodiscard]] bool isGroupRow(int row) const;
    [[nodiscard]] bool isProposalRow(int row) const;
    [[nodiscard]] QString summaryTitle() const;   ///< painel de resumo: titulo da linha selecionada
    [[nodiscard]] QString summaryState() const;
    [[nodiscard]] QString summaryCause() const;
    [[nodiscard]] QPushButton *goToFieldButton() const { return m_sumGoToField; }
    void goToMissingFieldOfSelected();   ///< acao "Ir para o campo" da linha selecionada (so quando falta um dado)
    [[nodiscard]] QString summaryStateBlock() const;   ///< Resistencia / Resposta mecanica / Classificacao / Ao requerido
    [[nodiscard]] bool summaryCanOpenSheet() const;
    [[nodiscard]] int neighbourOf(int connectionId, int direction) const { return m_model.neighbourOf(connectionId, direction); }   ///< ordem da tabela (propostas fora)

    // leitura (para testes e para o painel)
    [[nodiscard]] int visibleRowCount() const;
    [[nodiscard]] QString cellText(int row, int column) const;
    [[nodiscard]] int totalCount() const { return m_connections.size(); }
    [[nodiscard]] std::optional<Structura::App::Services::ConnectionState> stateOf(int connectionId) const;
    [[nodiscard]] QString summaryText() const;
    void selectRow(int row);
    void goToSelected();
    /// Selecao do MODELO -> gerenciador: seleciona a primeira linha visivel cuja viga esta entre `memberIds` ou cujo no e `nodeId`; nao devolve a selecao ao modelo.
    void syncFromModel(const QList<int> &memberIds, int nodeId);
    [[nodiscard]] int selectedConnectionId() const;
    [[nodiscard]] int connectionNodeOf(int connectionId) const;
    void openSheetForSelected(bool edit);
    /// "Editar a partir do no": abre em EDICAO a ligacao existente do no selecionado no modelo (mesmo id; nada e recriado). false se o no nao tem ligacao.
    bool editFromSelectedNode();
    bool analyzeSelectedNode();   ///< Bloco 1 item 3: abre a tela "No N — analise do requisito" (02_no.html) para o no selecionado

    /// Relatorio de uma acao em lote: quantas mudaram de estado e quais.
    struct BatchReport {
        int total {0};
        int processed {0};
        int changed {0};
        bool cancelled {false};
        QStringList lines;   ///< "Ligacao N: A -> B (palavra)"
        qint64 ms {0};
    };
    void selectAllVisible();
    bool selectConnectionId(int connectionId);   ///< seleciona a linha da ligacao (clique na marca do 3D); false se estiver fora do filtro
    [[nodiscard]] QList<int> selectedIds() const;
    BatchReport computeFullForSelected();   ///< requerido e resposta mecanica das selecionadas, com progresso e cancelamento
    BatchReport reverifyStale();            ///< resistencia das desatualizadas e das nao calculadas
    BatchReport verifySelected();           ///< resistencia das selecionadas
    int useModelDimensionsOnSelected();     ///< -1 = recusado; senao quantas mudaram
    int fillDefaultsOnSelected();           ///< IM-11: -1 = recusado; senao quantas ligacoes receberam valores padrao a revisar
    /// "Limpar ligacoes duplicadas…": auditoria, previa por grupo, confirmacao explicita e limpeza em um passo. Devolve quantas removeu (-1 = recusado, 0 = nada a limpar).
    int cleanDuplicates();
    [[nodiscard]] QString lastDuplicatePreview() const { return m_lastDuplicatePreview; }
    int removeSelectedMany();               ///< -1 = recusado; senao quantas excluiu
    QString copyMemorialOfSelected();       ///< junta o memorial das selecionadas e copia
    [[nodiscard]] BatchReport lastBatchReport() const { return m_lastReport; }
    [[nodiscard]] QList<int> visibleIds() const;   ///< ids exibidos (filtro): o 3D destaca estes
    bool removeSelected();      ///< Excluir (confirma; diz que Desfazer devolve a ligacao com o mesmo numero)
    bool restoreRemoved();
    [[nodiscard]] bool undoRemoveEnabled() const;
    void updateUndoRemoveButton();
    bool replaceSelected();     ///< Substituir tipologia (confirma dizendo o que se descarta e o que se mantem; o id e herdado)
    void copyRequested();
    void createRequested();
    void openSelected();
    int applyModelDimensionsToAll();

private:
    void rebuildTable();
    void completeSelectedState();
    InputsFn m_inputsFn;   ///< entradas do estado da operacao em curso (modelo montado uma vez)
    void updateSummaryPanel();
    [[nodiscard]] int connectionIndexAt(int row) const;   ///< indice em m_connections da linha da tabela (-1 = cabecalho de grupo ou proposta)
    void feedModel();
    [[nodiscard]] const NodeConnection *selectedConnection() const;

    Callbacks m_cb;
    QVector<NodeConnection> m_connections;
    QHash<int, Structura::App::Services::ConnectionState> m_states;
    QVector<int> m_visible;   ///< indices em m_connections das ligacoes exibidas (ordem da tabela)
    QVector<int> m_rowConn;   ///< por linha da tabela: indice em m_connections, -1 cabecalho de grupo, -2 proposta
    QVector<ConnectionManagerModel::Row> m_rowProposal;   ///< a linha de proposta de cada linha -2 (na ordem)
    QVector<int> m_rowProposalIndex;                      ///< por linha da tabela: indice em m_rowProposal (-1 = nao e proposta)
    ConnectionManagerModel m_model;
    QString m_search;
    QString m_grouping {QStringLiteral("method")};
    QListWidget *m_filterList {nullptr};
    QLineEdit *m_searchEdit {nullptr};
    QComboBox *m_groupCombo {nullptr};
    QLabel *m_sumImage {nullptr};
    QLabel *m_sumTitle {nullptr};
    QLabel *m_sumState {nullptr};
    QLabel *m_sumCause {nullptr};
    QLabel *m_sumBlock {nullptr};
    QLabel *m_sumDelivers {nullptr};
    QPushButton *m_sumOpen {nullptr};
    QPushButton *m_sumShow {nullptr};
    QString m_lastDuplicatePreview;   ///< ultima previa da limpeza de duplicadas (testes)
    QPushButton *m_sumGoToField {nullptr};   ///< "Ir para o campo": so quando a verificacao esta NAO VERIFICAVEL por dado que falta
    QPushButton *m_exportTable {nullptr};
    QPushButton *m_more {nullptr};
    bool m_openAvailable {false};
    QString m_stateFilter {QStringLiteral("all")};
    int m_typeFilter {-1};
    qint64 m_lastMs {0};
    bool m_bgRunning {false};
    std::shared_ptr<std::atomic<bool>> m_bgCancel;
    QThread *m_bgThread {nullptr};
    QVector<ConnectionManagerModel::Pair> m_cachedPairs;
    bool m_pairsDirty {true};
    QString m_statusNote;
    QTableWidget *m_table {nullptr};
    QComboBox *m_stateCombo {nullptr};
    QComboBox *m_typeCombo {nullptr};
    class ConnectionPreview *m_sumDrawing {nullptr};   ///< IM-15: desenho no resumo
    QLabel *m_summary {nullptr};
    QLabel *m_emptyNotice {nullptr};
    QPushButton *m_verifyAll {nullptr};
    QPushButton *m_calcAllReq {nullptr};
    QPushButton *m_goTo {nullptr};
    QPushButton *m_open {nullptr};
    QPushButton *m_useModel {nullptr};
    QPushButton *m_batch {nullptr};
    QPushButton *m_calculator {nullptr};
    QPushButton *m_sheet {nullptr};
    QPushButton *m_edit {nullptr};
    QPushButton *m_editFromNode {nullptr};
    QPushButton *m_remove {nullptr};
    QPushButton *m_undoRemove {nullptr};
    QPushButton *m_replace {nullptr};
    QPushButton *m_copy {nullptr};
    QPushButton *m_create {nullptr};
    QPushButton *m_analyzeNode {nullptr};
    QWidget *m_draftBanner {nullptr};
    QLabel *m_draftLabel {nullptr};
    QPushButton *m_returnToDraft {nullptr};
    int m_activeDraftId {0};
    bool m_syncing {false};
    BatchReport m_lastReport;
    BatchReport runBatch(const QList<int> &ids, bool full);
    [[nodiscard]] QString stateSummary(int id) const;   ///< evita o laco modelo <-> painel
};

} // namespace Structura::UI
