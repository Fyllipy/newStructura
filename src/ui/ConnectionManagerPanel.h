#pragma once

// C3 (Proposta C) — GERENCIADOR DE LIGACOES, somente leitura. Widget independente do conteiner (hoje um painel flutuante nao modal; a C4 reavalia o conteiner):
// nao conhece janela nem dock, so recebe callbacks. Lista todas as ligacoes do modelo com os estados do servico C0, filtros por estado e por tipologia,
// "ir para" no modelo e no dialogo, "Verificar todas" (medido) e a acao em lote "Usar as dimensoes do modelo". Nenhuma edicao de ligacao.

#include "app/ProjectDataTypes.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"

#include <QHash>
#include <QVector>
#include <QWidget>

#include <functional>
#include <optional>

class QComboBox;
class QLabel;
class QPushButton;
class QTableWidget;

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
        std::function<int(const QList<int> &ids)> removeConnections;               ///< exclui varias (um grupo para Desfazer exclusao)
        std::function<QString(const NodeConnection &, const Structura::App::Services::ConnectionState &)> memorial;   ///< memorial de uma ligacao
        std::function<void(const QList<int> &visibleIds, bool filtering)> filterChanged;   ///< o 3D destaca as ligacoes filtradas
        std::function<void(bool visible)> marksVisibleChanged;   ///< mostrar/ocultar as marcas no 3D
        std::function<void()> calculator;   ///< Calculadora avulsa (continua como janela propria)
        std::function<void()> finished;                         ///< apos uma operacao em lote (atualiza o 3D)
    };

    explicit ConnectionManagerPanel(Callbacks callbacks, QWidget *parent = nullptr);

    /// P6: posicao inicial do painel flutuante: ENCOSTADO na lateral direita da janela (nao no centro, onde cobre o que "Ir para" enquadra), abaixo da faixa de comandos.
    [[nodiscard]] static QRect defaultPlacement(const QRect &window, const QSize &size, const QRect &available);
    /// Ultima posicao gravada, se ainda cabe na area disponivel (monitor trocado/removido: volta ao padrao); vazio caso contrario.
    [[nodiscard]] static std::optional<QRect> restorePlacement(const QRect &saved, const QRect &available);

    /// Relê as ligacoes; os estados ja calculados continuam, marcados "desatualizada" se as entradas mudaram.
    void reload();
    /// Projeto aberto/fechado/novo: descarta TODOS os estados e recarrega as ligacoes do projeto atual (nada do anterior sobrevive).
    void reset();
    /// Calcula o estado de TODAS as ligacoes (sincrono). Devolve o tempo em ms.
    /// `withRequirement` (padrao): calcula tambem requerido e resposta mecanica de todas (so o que mudou: estados com a mesma impressao digital sao mantidos). Falso = so resistencia (rapido).
    qint64 verifyAll(bool withRequirement = true);
    [[nodiscard]] qint64 lastVerifyMs() const { return m_lastMs; }

    // filtros (tambem acionaveis pela interface)
    void setStateFilter(const QString &key);   ///< "all" | "passes" | "fails" | "unverifiable" | "notrun" | "stale" | "requirement"
    void setTypeFilter(int type);              ///< -1 = todas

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
    [[nodiscard]] bool passesFilters(const NodeConnection &c) const;
    [[nodiscard]] const NodeConnection *selectedConnection() const;

    Callbacks m_cb;
    QVector<NodeConnection> m_connections;
    QHash<int, Structura::App::Services::ConnectionState> m_states;
    QVector<int> m_visible;   ///< indices em m_connections das linhas exibidas
    QString m_stateFilter {QStringLiteral("all")};
    int m_typeFilter {-1};
    qint64 m_lastMs {0};
    QTableWidget *m_table {nullptr};
    QComboBox *m_stateCombo {nullptr};
    QComboBox *m_typeCombo {nullptr};
    QLabel *m_summary {nullptr};
    QPushButton *m_verifyAll {nullptr};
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
    bool m_syncing {false};
    BatchReport m_lastReport;
    BatchReport runBatch(const QList<int> &ids, bool full);
    [[nodiscard]] QString stateSummary(int id) const;   ///< evita o laco modelo <-> painel
};

} // namespace Structura::UI
