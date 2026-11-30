#pragma once

#include "app/ProjectDataTypes.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"

#include <QDialog>
#include <QHash>
#include <QMap>

#include <functional>
#include <optional>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QTableWidget;
class QVBoxLayout;
class QFormLayout;

namespace Structura::UI {

/// Ligacoes viga-apoio do modelo: lista, edicao dos parametros, verificacao com os esforcos da analise e proposta automatica.
class NodeConnectionsDialog final : public QDialog
{
    Q_OBJECT

public:
    struct Callbacks {
        /// Cria uma ligacao (escolha de viga/extremidade/tipo pelo usuario); id == 0 = cancelado.
        std::function<Structura::App::ProjectData::NodeConnection(int type)> create;
        /// Esforcos de calculo (envoltoria das combinacoes ultimas) na extremidade da viga.
        /// Recebe tambem todas as ligacoes em edicao: as que chegam a mesma barra de apoio somam seus esforcos na verificacao do apoio.
        std::function<std::optional<Structura::App::Services::ConnectionService::Forces>(const Structura::App::ProjectData::NodeConnection &,
                                                                                        const QVector<Structura::App::ProjectData::NodeConnection> &)> forces;
        /// Pergunta a barra de apoio (barras que chegam ao no, com realce no modelo) e grava-a na ligacao; false = cancelado.
        std::function<bool(Structura::App::ProjectData::NodeConnection &)> chooseSupport;
        /// Seleciona a viga/no no modelo.
        std::function<void(const Structura::App::ProjectData::NodeConnection &)> focus;
        /// Abre a calculadora avulsa.
        std::function<void()> calculator;
        /// Secao ATUAL de uma barra no modelo (para sinalizar dimensoes gravadas que divergem dele). Opcional.
        Structura::App::Services::ConnectionService::MemberLookup modelMember;
        /// Entradas do estado da ligacao (C0): contexto (barras, andar, declaracoes, analise), E do aco e comparacao com o requerido. Opcional: sem ele o estado usa so o modelo.
        std::function<Structura::App::Services::StateInputs(const Structura::App::ProjectData::NodeConnection &, const QVector<Structura::App::ProjectData::NodeConnection> &)> stateInputs;
        /// Avisa a janela principal de cada estado calculado (lista, 3D e gerenciador leem o mesmo estado). Opcional.
        std::function<void(const Structura::App::Services::ConnectionState &)> stateChanged;
    };

    NodeConnectionsDialog(const QVector<Structura::App::ProjectData::NodeConnection> &connections, Callbacks callbacks, QWidget *parent = nullptr);

    [[nodiscard]] QVector<Structura::App::ProjectData::NodeConnection> connections() const { return m_connections; }
    /// Inicia a criacao de uma ligacao da tipologia dada (o mesmo caminho do botao "Nova ligacao" depois da escolha da tipologia).
    void startNewConnection(int type) { addConnection(type); }
    /// Escolha da tipologia com descricao e miniatura (a mesma do "Nova ligacao..."); -1 = cancelado. Usada tambem pelo gerenciador.
    static int pickConnectionType(QWidget *parent);
    /// Estado atual (C0) da ligacao de id dado; vazio se desconhecida.
    [[nodiscard]] std::optional<Structura::App::Services::ConnectionState> stateOf(int connectionId) const
    {
        const auto it = m_states.constFind(connectionId);
        return it == m_states.constEnd() ? std::nullopt : std::optional<Structura::App::Services::ConnectionState>(it.value());
    }

private:
    void rebuildList();
    void selectRow(int row);
    void buildForm();
    void updateDivergenceNotice(const Structura::App::ProjectData::NodeConnection &connection);
    /// Aplica as dimensoes das secoes do modelo (decisao 5): `all` = todas as ligacoes do dialogo; senao so a atual.
    void useModelDimensions(bool all);
    void readForm();
    void verifyCurrent();
    void verifyAll();
    void chooseType();
    void addConnection(int type);
    void removeCurrent();
    void proposeCurrent(bool announce = true);
    /// Ligacao NAO VERIFICAVEL (bloqueio de perfil, dominio, divergencia, dados): a proposta automatica nao enxerga o bloqueio e nao pode "melhorar" o que nao e verificavel.
    [[nodiscard]] bool proposalBlocked() const;
    void refreshForces();
    void fitCauseHeight();
    void resizeEvent(QResizeEvent *event) override;
    /// Estado C0 da ligacao `index` com os esforcos dados (nao altera a ligacao). Guarda em m_states e avisa `stateChanged`.
    Structura::App::Services::ConnectionState computeState(int index, const std::optional<Structura::App::Services::ConnectionService::Forces> &forces, bool withMechanical);
    void computeAllStates();
    /// Marca "desatualizada" as demais ligacoes cujas entradas mudaram depois do calculo (ex.: outra ligacao do mesmo no foi editada).
    void refreshFreshness();
    void updateListRow(int row);
    using StateInputs = Structura::App::Services::StateInputs;
    [[nodiscard]] StateInputs inputsFor(const Structura::App::ProjectData::NodeConnection &connection) const;
    void updateStateStrip();
    QPushButton *m_propose {nullptr};
    QLabel *m_proposeNote {nullptr};   ///< razao do botao desabilitado, escrita (nao so em dica)
    QHash<int, Structura::App::Services::ConnectionState> m_states;
    QLabel *m_stateStrip {nullptr};   ///< resistencia | requerido | resposta mecanica | atualizacao, sempre simbolo + palavra
    QLabel *m_cause {nullptr};        ///< causas legiveis das verificacoes nao verificaveis/reprovadas (sem depender de dica)
    void showEvaluation(const Structura::App::Services::ConnectionService::Evaluation &evaluation);
    /// Orientacao sobre o limite de 1 fileira da verificacao NBR da mesa do pilar (6.3.5.4) e acao explicita "Usar 1 fileira".
    void updateRowsGuidance();
    void useOneRow();
    [[nodiscard]] QString memorialText() const;

    QVector<Structura::App::ProjectData::NodeConnection> m_connections;
    Callbacks m_callbacks;
    int m_current {-1};
    bool m_building {false};
    std::optional<Structura::App::Services::ConnectionService::Forces> m_forces;
    Structura::App::Services::ConnectionService::Evaluation m_evaluation;

    class ConnectionPreview *m_preview {nullptr};
    QTableWidget *m_list {nullptr};
    QLabel *m_header {nullptr};
    QWidget *m_modelActions {nullptr};   ///< "Usar as dimensoes do modelo" (esta ligacao / todas); visivel so com divergencia
    QPushButton *m_useModel {nullptr};
    QPushButton *m_useModelAll {nullptr};
    QLabel *m_divergence {nullptr};   ///< aviso: dimensoes gravadas que divergem da secao do modelo (nada e corrigido em silencio)
    QLabel *m_forcesLabel {nullptr};
    QFormLayout *m_form {nullptr};
    QWidget *m_formHost {nullptr};
    QComboBox *m_grade {nullptr};
    QCheckBox *m_thread {nullptr};
    QMap<QString, QDoubleSpinBox *> m_fields;
    QMap<QString, QComboBox *> m_choices;
    QComboBox *m_steelPreset {nullptr};
    QTableWidget *m_table {nullptr};
    QLabel *m_verdict {nullptr};
    QLabel *m_rowsNotice {nullptr};
    QPushButton *m_oneRow {nullptr};
    QLabel *m_parts {nullptr};
};

} // namespace Structura::UI
