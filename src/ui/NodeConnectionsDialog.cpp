#include "app/services/ConnectionCatalog.h"
#include "NodeConnectionsDialog.h"

#include "ConnectionPreview.h"
#include "TableReadability.h"

#include "app/services/DesignService.h"
#include "app/services/MaterialLibrary.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QGuiApplication>
#include <QScreen>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QWheelEvent>
#include <QHBoxLayout>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QTimer>
#include <QIcon>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {

/// P2: a roda do mouse so altera o campo que TEM FOCO; sem foco o evento e ignorado e o formulario rola.
class WheelSpinBox final : public QDoubleSpinBox
{
public:
    using QDoubleSpinBox::QDoubleSpinBox;

protected:
    void wheelEvent(QWheelEvent *event) override
    {
        if (!hasFocus()) {
            event->ignore();
            return;
        }
        QDoubleSpinBox::wheelEvent(event);
    }
};

class WheelComboBox final : public QComboBox
{
public:
    using QComboBox::QComboBox;

protected:
    void wheelEvent(QWheelEvent *event) override
    {
        if (!hasFocus()) {
            event->ignore();
            return;
        }
        QComboBox::wheelEvent(event);
    }
};

} // namespace

namespace Structura::UI {

using Structura::App::ProjectData::NodeConnection;
using Structura::App::Services::ConnectionService;
namespace D = Structura::Design::Connections;

NodeConnectionsDialog::NodeConnectionsDialog(const QVector<NodeConnection> &connections, Callbacks callbacks, QWidget *parent)
    : QDialog(parent)
    , m_connections(connections)
    , m_callbacks(std::move(callbacks))
{
    setWindowTitle(tr("Ligações do modelo"));
    {
        // cabe na area util da tela (1366x768 e 1600x900 incluidos): nunca maior que 95 % x 92 % dela
        const QScreen *screen = QGuiApplication::primaryScreen();
        const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1366, 768);
        resize(std::min(1180, static_cast<int>(avail.width() * 0.95)), std::min(860, static_cast<int>(avail.height() * 0.92)));
    }
    auto *root = new QVBoxLayout(this);
    auto *intro = new QLabel(tr("Ligações associadas aos nós do modelo: viga–apoio (chapa de cisalhamento, cantoneira dupla), chapa de nó de treliça/contraventamento, emenda de viga, "
                                "base de pilar e ligação tubular (NBR 8800:2024, itens 6.2, 6.3, 6.5 e 6.7; CIDECT DG1; NBR 6118 no bloco). Os esforços vêm das combinações últimas na extremidade "
                                "da barra; rode a análise antes. Distribuição elástica de parafusos e soldas, sem efeito alavanca; o apoio (alma/mesa do pilar ou do banzo) deve ser verificado à parte, "
                                "exceto na ligação tubular, em que o banzo é verificado."));
    intro->setWordWrap(true);
    root->addWidget(intro);

    auto *split = new QSplitter(Qt::Horizontal);
    root->addWidget(split, 1);

    // ---- lista ------------------------------------------------------------------------------------------------
    auto *left = new QWidget;
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    m_list = new QTableWidget(0, 7);
    m_list->setHorizontalHeaderLabels({tr("Nó"), tr("Viga"), tr("Tipo"), tr("η"), tr("Resistência"), tr("Requerido"), tr("Causa")});
    makeTableReadable(m_list, {2, 4, 5, 6}, {4, 5});   // P4: texto longo quebra linha; nada e cortado
    m_list->verticalHeader()->hide();
    m_list->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    leftLayout->addWidget(m_list, 1);
    auto *add = new QPushButton(tr("Nova ligação…"));
    add->setStyleSheet(QStringLiteral("QPushButton { background: #0d7fb9; color: white; font-weight: 600; padding: 5px 12px; border-radius: 4px; } QPushButton:disabled { background: #d5dbe2; color: #7b8794; border: 1px dashed #9aa5b1; }"));
    auto *remove = new QPushButton(tr("Excluir"));
    auto *all = new QPushButton(tr("Verificar todas"));
    auto *calc = new QPushButton(tr("Calculadora avulsa…"));
    for (auto *button : {add, remove, all, calc}) {
        leftLayout->addWidget(button);
    }
    left->setMinimumWidth(420);
    split->addWidget(left);

    // ---- detalhe ----------------------------------------------------------------------------------------------
    auto *right = new QWidget;
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    m_header = new QLabel(tr("Selecione ou crie uma ligação."));
    m_header->setWordWrap(true);
    m_header->setStyleSheet(QStringLiteral("font-weight:700; font-size:11pt;"));
    rightLayout->addWidget(m_header);
    m_divergence = new QLabel;
    m_divergence->setWordWrap(true);
    m_divergence->setTextFormat(Qt::RichText);
    m_divergence->setStyleSheet(QStringLiteral("QLabel { background:#fff4e5; border:1px solid #e0a040; border-radius:4px; padding:5px; color:#7a4b00; }"));
    m_divergence->hide();
    rightLayout->addWidget(m_divergence);
    m_modelActions = new QWidget;
    auto *modelActionsLayout = new QVBoxLayout(m_modelActions);   // empilhados: a largura minima do painel nao soma os dois botoes
    modelActionsLayout->setContentsMargins(0, 0, 0, 0);
    m_useModel = new QPushButton(tr("Usar as dimensões do modelo"));
    m_useModel->setToolTip(tr("Grava nesta ligação as dimensões da viga e do apoio vindas das seções atuais do modelo. O domínio dos campos e a validação da geometria continuam valendo."));
    m_useModelAll = new QPushButton(tr("Usar as dimensões do modelo (todas)"));
    modelActionsLayout->addWidget(m_useModel);
    modelActionsLayout->addWidget(m_useModelAll);
    m_modelActions->hide();
    rightLayout->addWidget(m_modelActions);
    connect(m_useModel, &QPushButton::clicked, this, [this]() { useModelDimensions(false); });
    connect(m_useModelAll, &QPushButton::clicked, this, [this]() { useModelDimensions(true); });
    m_forcesLabel = new QLabel;
    m_forcesLabel->setWordWrap(true);
    m_forcesLabel->setStyleSheet(QStringLiteral("color:#5a6472;"));
    rightLayout->addWidget(m_forcesLabel);
    m_stateStrip = new QLabel;
    m_stateStrip->setWordWrap(true);
    m_stateStrip->setTextFormat(Qt::PlainText);
    m_stateStrip->setStyleSheet(QStringLiteral("QLabel { background:#eef3f8; border:1px solid #c9d3de; border-radius:4px; padding:4px 6px; font-weight:600; }"));
    rightLayout->addWidget(m_stateStrip);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    m_formHost = new QWidget;
    m_form = new QFormLayout(m_formHost);
    m_form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    m_form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    scroll->setWidget(m_formHost);
    scroll->setMinimumHeight(220);
    scroll->setMinimumWidth(400);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_preview = new ConnectionPreview;
    auto *middle = new QHBoxLayout;
    middle->addWidget(m_preview, 1);
    middle->addWidget(scroll, 1);
    rightLayout->addLayout(middle, 1);

    auto *actions = new QGridLayout;   // 3 colunas: a fileira unica de 6 botoes alargava o dialogo alem das telas de 1366 px
    auto *propose = m_propose = new QPushButton(tr("Propor mais leve que atende"));
    propose->setStyleSheet(QStringLiteral("QPushButton { background: #0d7fb9; color: white; font-weight: 600; padding: 5px 12px; border-radius: 4px; } QPushButton:disabled { background: #d5dbe2; color: #7b8794; border: 1px dashed #9aa5b1; }"));
    auto *refresh = new QPushButton(tr("Atualizar esforços"));
    auto *focus = new QPushButton(tr("Ir para a viga"));
    auto *copy = new QPushButton(tr("Copiar memorial"));
    auto *support = new QPushButton(tr("Barra de apoio…"));
    support->setToolTip(tr("Escolhe em qual das barras que chegam ao nó a ligação se apoia; a barra fica destacada no modelo."));
    m_oneRow = new QPushButton(tr("Usar 1 fileira"));
    m_oneRow->setVisible(false);
    {
        int index = 0;
        for (auto *button : {propose, refresh, focus, support, copy, m_oneRow}) {
            actions->addWidget(button, index / 3, index % 3);
            ++index;
        }
    }
    rightLayout->addLayout(actions);
    m_proposeNote = new QLabel;
    m_proposeNote->setWordWrap(true);
    m_proposeNote->setStyleSheet(QStringLiteral("color:#7a4b00;"));
    m_proposeNote->hide();
    rightLayout->addWidget(m_proposeNote);
    m_rowsNotice = new QLabel;
    m_rowsNotice->setWordWrap(true);
    m_rowsNotice->setVisible(false);
    m_rowsNotice->setStyleSheet(QStringLiteral("color:#7a4b00; background:#fff6e0; border-left:4px solid #e0a100; padding:6px 8px;"));
    rightLayout->addWidget(m_rowsNotice);
    connect(m_oneRow, &QPushButton::clicked, this, [this]() { useOneRow(); });

    m_table = new QTableWidget(0, 5);
    m_table->setHorizontalHeaderLabels({tr("Verificação"), tr("Item NBR"), tr("Solicitação"), tr("Resistência"), tr("Razão")});
    m_table->horizontalHeaderItem(2)->setToolTip(tr("Solicitação de cálculo ou valor adotado"));
    m_table->horizontalHeaderItem(3)->setToolTip(tr("Resistência de cálculo ou limite"));
    makeTableReadable(m_table, {0, 1, 4}, {}, 110);   // P4: nome e item da norma quebram linha; valores e razao mostram o texto inteiro
    m_table->verticalHeader()->hide();
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setMinimumHeight(190);
    rightLayout->addWidget(m_table, 1);
    m_verdict = new QLabel;
    m_verdict->setWordWrap(true);
    rightLayout->addWidget(m_verdict);
    m_cause = new QLabel;
    m_cause->setWordWrap(true);
    m_cause->setTextFormat(Qt::RichText);
    m_cause->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_cause->setStyleSheet(QStringLiteral("QLabel { color:#5a3d00; background:#fff8e6; border-left:4px solid #e0a100; padding:4px 8px; }"));
    m_cause->hide();
    rightLayout->addWidget(m_cause);
    m_parts = new QLabel;
    m_parts->setWordWrap(true);
    m_parts->setStyleSheet(QStringLiteral("color:#5a6472;"));
    rightLayout->addWidget(m_parts);
    // item 7: o painel direito rola quando a janela e menor que o seu conteudo (nada se sobrepoe: o formulario nunca invade a linha de botoes)
    auto *rightScroll = new QScrollArea;
    rightScroll->setWidgetResizable(true);
    rightScroll->setFrameShape(QFrame::NoFrame);
    rightScroll->setWidget(right);
    split->addWidget(rightScroll);
    split->setStretchFactor(1, 1);

    auto *close = new QPushButton(tr("Aplicar e fechar"));
    auto *cancel = new QPushButton(tr("Cancelar"));
    auto *bottom = new QHBoxLayout;
    bottom->addStretch(1);
    bottom->addWidget(close);
    bottom->addWidget(cancel);
    root->addLayout(bottom);

    connect(add, &QPushButton::clicked, this, [this]() { chooseType(); });
    connect(remove, &QPushButton::clicked, this, [this]() { removeCurrent(); });
    connect(all, &QPushButton::clicked, this, [this]() { verifyAll(); });
    connect(calc, &QPushButton::clicked, this, [this]() {
        if (m_callbacks.calculator) {
            m_callbacks.calculator();
        }
    });
    connect(propose, &QPushButton::clicked, this, [this]() { proposeCurrent(); });
    connect(refresh, &QPushButton::clicked, this, [this]() { refreshForces(); });
    connect(focus, &QPushButton::clicked, this, [this]() {
        if (m_current >= 0 && m_callbacks.focus) {
            m_callbacks.focus(m_connections.at(m_current));
        }
    });
    connect(support, &QPushButton::clicked, this, [this]() {
        if (m_current < 0 || !m_callbacks.chooseSupport) {
            return;
        }
        auto &c = m_connections[m_current];
        const bool usesSupport = c.type == NodeConnection::kShearTab || c.type == NodeConnection::kDoubleAngle || c.type == NodeConnection::kGusset || c.type == NodeConnection::kEndPlate
            || (Structura::App::Services::ConnectionCatalog::find(c.type) && Structura::App::Services::ConnectionCatalog::find(c.type)->usesSupport)
            || (Structura::App::Services::ConnectionCatalog::baseType(c.type) == NodeConnection::kShearTab);
        if (!usesSupport) {
            QMessageBox::information(this, tr("Barra de apoio"), tr("Esta tipologia de ligação não tem barra de apoio."));
            return;
        }
        NodeConnection edited = c;
        if (m_callbacks.chooseSupport(edited)) {
            edited.verified = false;
            c = edited;
            selectRow(m_current);
        }
    });
    connect(copy, &QPushButton::clicked, this, [this]() { QApplication::clipboard()->setText(memorialText()); });
    connect(m_list, &QTableWidget::itemSelectionChanged, this, [this]() {
        const auto rows = m_list->selectionModel()->selectedRows();
        selectRow(rows.isEmpty() ? -1 : rows.first().row());
    });
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);

    computeAllStates();   // C2-3: a lista mostra o estado de todas as ligacoes ao abrir, sem precisar seleciona-las
    rebuildList();
    if (!m_connections.isEmpty()) {
        m_list->selectRow(0);
    }
}

void NodeConnectionsDialog::rebuildList()
{
    const int keep = m_current;
    m_list->blockSignals(true);
    m_list->setRowCount(m_connections.size());
    for (int i = 0; i < m_connections.size(); ++i) {
        updateListRow(i);
    }
    refitTableRows(m_list);
    m_list->blockSignals(false);
    if (keep >= 0 && keep < m_connections.size()) {
        m_list->blockSignals(true);
        m_list->selectRow(keep);
        m_list->blockSignals(false);
    }
}

void NodeConnectionsDialog::updateListRow(int row)
{
    using namespace Structura::App::Services;
    if (row < 0 || row >= m_connections.size() || row >= m_list->rowCount()) {
        return;
    }
    const auto &c = m_connections[row];
    const auto found = m_states.constFind(c.id);
    ConnectionState state;
    if (found != m_states.constEnd()) {
        state = found.value();
    } else {
        // sem estado calculado: resultado guardado na ligacao (so resistencia), sem presumir nada
        state.connectionId = c.id;
        const auto stored = ConnectionService::resistanceState(c);
        state.resistance = stored == ConnectionService::ResistanceState::Passes ? ResistanceStatus::Passes : stored == ConnectionService::ResistanceState::Fails ? ResistanceStatus::Fails
                         : stored == ConnectionService::ResistanceState::Unverifiable ? ResistanceStatus::Unverifiable : ResistanceStatus::NotRun;
        state.eta = c.eta;
        state.freshness = Freshness::Current;
    }
    // o aproveitamento so e numero quando a verificacao foi concluida: nunca "1000000000" nem "NAO atende" para o que nao e verificavel
    const bool numeric = state.resistance == ResistanceStatus::Passes || state.resistance == ResistanceStatus::Fails;
    const QString eta = numeric ? (state.eta >= Structura::Design::Connections::kFailedRatioCap ? tr("sem resistência") : QString::number(state.eta, 'f', 2)) : QStringLiteral("-");
    QString resistance = ConnectionStateService::resistanceText(state);
    if (state.freshness == Freshness::Stale && !state.fingerprint.isEmpty()) {
        resistance += QStringLiteral("\n") + ConnectionStateService::freshnessText(Freshness::Stale);
    }
    const QString cause = !state.category.isEmpty() ? ConnectionStateService::unverifiableLabel(state) : (state.resistance == ResistanceStatus::Fails ? state.cause : QString());
    const QStringList cells {QString::number(c.nodeId), QStringLiteral("%1 (%2)").arg(c.memberId).arg(c.atEnd ? tr("fim") : tr("início")), ConnectionService::typeName(c.type), eta, resistance,
                             ConnectionStateService::requirementText(state), cause};
    for (int col = 0; col < cells.size(); ++col) {
        auto *item = new QTableWidgetItem(cells[col]);
        if (col == 4 || col == 5) {
            // as cores seguem a tabela visual unica (mesmas do 3D e da legenda)
            using VS = ConnectionStateService::VisualState;
            VS axis = VS::NotCalculated;
            if (col == 4) {
                axis = state.resistance == ResistanceStatus::Passes ? VS::Meets : state.resistance == ResistanceStatus::Fails ? VS::Fails : state.resistance == ResistanceStatus::Unverifiable ? VS::Unverifiable : VS::NotCalculated;
            } else {
                axis = state.requirement == RequirementStatus::Meets || state.requirement == RequirementStatus::NotApplicable ? VS::Meets
                     : state.requirement == RequirementStatus::DoesNotMeet ? VS::Fails : state.requirement == RequirementStatus::Indeterminate ? VS::Attention : VS::NotCalculated;
            }
            item->setForeground(QColor(ConnectionStateService::visualColorHex(axis)).darker(axis == VS::Attention ? 140 : 110));
        }
        const QString tip = !state.cause.isEmpty() ? state.cause : state.mechanicalNote;
        if (!tip.isEmpty()) {
            item->setToolTip(tip);
        }
        m_list->setItem(row, col, item);
    }
}

void NodeConnectionsDialog::selectRow(int row)
{
    m_current = row;
    if (m_rowsNotice) {
        m_rowsNotice->setProperty("userAction", QString());   // a mensagem da acao "Usar 1 fileira" vale so para a ligacao em que foi feita
    }
    m_forces.reset();
    if (row < 0 || row >= m_connections.size()) {
        m_current = -1;
        m_header->setText(tr("Selecione ou crie uma ligação."));
        m_divergence->hide();
        m_forcesLabel->clear();
        m_table->setRowCount(0);
        m_verdict->clear();
        m_parts->clear();
        m_preview->clear();
        if (m_propose) {
            m_propose->setEnabled(false);
        }
        buildForm();
        updateRowsGuidance();
        return;
    }
    const auto &c = m_connections.at(row);
    m_header->setText(tr("%1 — nó %2, viga %3 (%4)").arg(ConnectionService::typeName(c.type)).arg(c.nodeId).arg(c.memberId).arg(c.atEnd ? tr("extremidade final") : tr("extremidade inicial")));
    m_preview->setConnection(c, c.verified ? c.eta : 0.0);
    updateDivergenceNotice(c);
    buildForm();
    refreshForces();
}

void NodeConnectionsDialog::updateDivergenceNotice(const NodeConnection &c)
{
    const auto divergences = ConnectionService::modelDivergences(c, m_callbacks.modelMember);
    bool anyDivergent = !divergences.isEmpty();
    for (const auto &other : m_connections) {
        anyDivergent = anyDivergent || !ConnectionService::modelDivergences(other, m_callbacks.modelMember).isEmpty();
    }
    m_modelActions->setVisible(anyDivergent);
    m_useModel->setEnabled(!divergences.isEmpty());
    if (divergences.isEmpty()) {
        m_divergence->hide();
        return;
    }
    QStringList lines;
    for (const auto &d : divergences) {
        lines << d.message().toHtmlEscaped();
    }
    m_divergence->setText(tr("<b>Dimensões gravadas nesta ligação diferem da seção atual do modelo: a ligação está NÃO VERIFICÁVEL.</b> Nada foi alterado; use \"Usar as dimensões do modelo\" para aplicar as da seção.<br>%1")
                              .arg(lines.join(QStringLiteral("<br>"))));
    m_divergence->show();
}

void NodeConnectionsDialog::useModelDimensions(bool all)
{
    int changedConnections = 0;
    for (int i = 0; i < m_connections.size(); ++i) {
        if (!all && i != m_current) {
            continue;
        }
        if (ConnectionService::applyModelDimensions(m_connections[i], m_callbacks.modelMember) > 0) {
            ++changedConnections;
        }
    }
    if (changedConnections == 0) {
        return;
    }
    const int keep = m_current;
    computeAllStates();
    rebuildList();
    selectRow(keep);   // reconstroi o formulario com as dimensoes do modelo (travadas) e reverifica
    if (all) {
        QMessageBox::information(this, tr("Ligações"), tr("%1 ligação(ões) passaram a usar as dimensões das seções do modelo. Cada uma continua sujeita ao domínio dos campos e à validação da geometria.").arg(changedConnections));
    }
}

void NodeConnectionsDialog::buildForm()
{
    m_building = true;
    m_fields.clear();
    while (m_form->rowCount() > 0) {
        m_form->removeRow(0);
    }
    m_grade = nullptr;
    m_thread = nullptr;
    m_steelPreset = nullptr;
    m_choices.clear();
    if (m_current >= 0) {
        {
            // confirmacao antiga (sem assinatura): adota as dimensoes atuais como as confirmadas, para que edicoes posteriores a invalidem
            auto &stored = m_connections[m_current];
            if (stored.values.value(QStringLiteral("supConfirmed")) >= 0.5 && !stored.values.contains(QStringLiteral("supConfirmedSig"))) {
                stored.values[QStringLiteral("supConfirmedSig")] = ConnectionService::columnSignature(stored);
            }
        }
        const auto &c = m_connections.at(m_current);
        auto addSection = [this](const QString &title) {
            auto *label = new QLabel(title);
            label->setStyleSheet(QStringLiteral("font-weight:700; color:#0d5f8a; padding-top:8px; border-bottom:1px solid #c9d3de;"));
            m_form->addRow(label);
        };
        if (ConnectionService::usesBolts(c.type)) {
            m_grade = new WheelComboBox;
            for (const auto &g : D::boltGrades()) {
                m_grade->addItem(QString::fromStdString(g.name));
            }
            const int idx = m_grade->findText(c.grade);
            m_grade->setCurrentIndex(idx >= 0 ? idx : 2);
            m_form->addRow(tr("Parafuso"), m_grade);
            m_thread = new QCheckBox(tr("Plano de corte passa pela rosca"));
            m_thread->setChecked(c.values.value(QStringLiteral("thread"), 1.0) != 0.0);
            m_form->addRow(m_thread);
        }
        const auto keys = ConnectionService::steelKeys(c.type);
        if (!keys.first.isEmpty()) {
            m_steelPreset = new WheelComboBox;
            m_steelPreset->addItem(tr("(escolher para preencher fy/fu da chapa/cantoneira)"), QString());
            for (const auto &s : Structura::App::Services::MaterialLibrary::steelGrades()) {
                m_steelPreset->addItem(QStringLiteral("%1  (fy %2 / fu %3 MPa)").arg(s.name).arg(s.fy).arg(s.fu), s.name);
            }
            m_form->addRow(tr("Aço da chapa / cantoneira"), m_steelPreset);
        }
        QString lastGroup;
        for (const auto &def : ConnectionService::fields(c.type)) {
            if (def.group != lastGroup) {
                lastGroup = def.group;
                if (!lastGroup.isEmpty()) {
                    addSection(lastGroup);
                }
            }
            if (!def.options.isEmpty()) {
                auto *choice = new WheelComboBox;
                choice->addItems(def.options);
                choice->setCurrentIndex(std::clamp(static_cast<int>(c.values.value(def.key, 0.0) + 0.5), 0, static_cast<int>(def.options.size()) - 1));
                m_form->addRow(def.label, choice);
                m_choices.insert(def.key, choice);
                connect(choice, &QComboBox::currentIndexChanged, this, [this]() { readForm(); verifyCurrent(); });
                continue;
            }
            auto *box = new WheelSpinBox;
            // O valor GRAVADO nunca e recortado nem arredondado pelo formulario (F1): se esta fora de [min, max] o campo o exibe como esta, e o dominio
            // violado bloqueia a verificacao (ConnectionService::domainViolations) em vez de substituir o dado por um minimo.
            const double stored = c.values.value(def.key, def.min);
            box->setRange(std::min(def.min, stored), std::max(def.max, stored));
            int decimals = def.decimals;
            while (decimals < 4 && std::abs(stored * std::pow(10.0, decimals) - std::round(stored * std::pow(10.0, decimals))) > 1e-6) {
                ++decimals;
            }
            box->setDecimals(decimals);
            box->setSuffix(def.suffix);
            box->setValue(stored);
            QString tip = def.tip;
            if (stored < def.min - 1e-9 || stored > def.max + 1e-9) {
                const ConnectionService::DomainViolation violation {def.key, def.label, def.suffix, stored, def.min, def.max};
                box->setStyleSheet(QStringLiteral("QDoubleSpinBox { border: 2px solid #c0392b; }"));
                tip = violation.message() + (tip.isEmpty() ? QString() : QStringLiteral("\n\n") + tip);
            }
            // Dimensao que vem da secao de uma barra do MODELO: igual ao modelo = TRAVADA e identificada ("do modelo"); diferente = editavel, mas sinalizada com o valor do modelo.
            QString label = def.label;
            const bool outOfDomain = stored < def.min - 1e-9 || stored > def.max + 1e-9;
            if (const auto fromModel = ConnectionService::modelDimension(c, def.key, m_callbacks.modelMember)) {
                const bool same = std::abs(stored - fromModel->model) <= std::max(0.05, 0.005 * std::abs(fromModel->model));
                const QString where = tr("barra %1 (%2)").arg(fromModel->memberId).arg(fromModel->support ? tr("apoio") : tr("viga"));
                const QString modelText = QString::number(fromModel->model, 'f', std::abs(fromModel->model - std::round(fromModel->model)) < 1e-9 ? 0 : 1).replace(QLatin1Char('.'), QLatin1Char(',')) + QLatin1Char(' ') + fromModel->unit;
                if (same) {
                    box->setEnabled(false);
                    label += fromModel->origin.isEmpty() ? tr(" — do modelo") : tr(" — do modelo (%1)").arg(fromModel->origin);
                    tip = tr("Valor da seção da %1 no modelo: travado. Para alterá-lo, altere a seção da barra.").arg(where) + (tip.isEmpty() ? QString() : QStringLiteral("\n\n") + tip);
                } else {
                    label += tr(" — modelo: %1").arg(modelText);
                    tip = tr("Difere da seção da %1 no modelo (%2). O valor gravado foi mantido; nada foi corrigido.").arg(where, modelText) + (tip.isEmpty() ? QString() : QStringLiteral("\n\n") + tip);
                }
            }
            if (!tip.isEmpty()) {
                box->setToolTip(tip);
            }
            if (outOfDomain) {
                // C2-2: o campo fora do dominio e visivel sem dica: rotulo em vermelho com o simbolo e a faixa aceita
                auto *flagged = new QLabel(QStringLiteral("⚠ %1 — %2").arg(label, tr("fora do domínio [%1; %2]").arg(def.min).arg(def.max)));
                flagged->setWordWrap(true);
                flagged->setStyleSheet(QStringLiteral("QLabel { color:#c0392b; font-weight:600; }"));
                flagged->setBuddy(box);
                box->setMinimumWidth(110);
                m_form->addRow(flagged, box);
            } else {
                box->setMinimumWidth(110);
                m_form->addRow(label, box);
            }
            m_fields.insert(def.key, box);
            connect(box, &QDoubleSpinBox::valueChanged, this, [this]() { readForm(); verifyCurrent(); });
        }
        if (m_grade) {
            connect(m_grade, &QComboBox::currentIndexChanged, this, [this]() { readForm(); verifyCurrent(); });
            connect(m_thread, &QCheckBox::toggled, this, [this]() { readForm(); verifyCurrent(); });
        }
        if (m_steelPreset) {
            connect(m_steelPreset, &QComboBox::currentIndexChanged, this, [this]() {
                const QString name = m_steelPreset->currentData().toString();
                const auto steel = Structura::App::Services::MaterialLibrary::findSteel(name);
                if (!steel || m_current < 0) {
                    return;
                }
                const auto pair = ConnectionService::steelKeys(m_connections.at(m_current).type);
                m_building = true;
                if (auto *fy = m_fields.value(pair.first)) {
                    fy->setValue(steel->fy);
                }
                if (auto *fu = m_fields.value(pair.second)) {
                    fu->setValue(steel->fu);
                }
                m_building = false;
                readForm();
                verifyCurrent();
            });
        }
    }
    // C2-2: rotulos longos quebram linha em vez de alargar o formulario alem da largura util (o conteudo nunca fica cortado)
    for (auto *field : m_formHost->findChildren<QAbstractSpinBox *>()) {
        field->setFocusPolicy(Qt::StrongFocus);
    }
    for (auto *combo : m_formHost->findChildren<QComboBox *>()) {
        combo->setFocusPolicy(Qt::StrongFocus);
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(14);
        combo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }
    for (auto *label : m_formHost->findChildren<QLabel *>()) {
        label->setWordWrap(true);
        label->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);   // nunca Ignored: o rotulo encolhia a 0 px e so os valores apareciam (P1)
        label->setMinimumWidth(std::max(110, label->fontMetrics().averageCharWidth() * 12));
    }
    m_building = false;
}

void NodeConnectionsDialog::readForm()
{
    if (m_building || m_current < 0) {
        return;
    }
    auto &c = m_connections[m_current];
    if (m_grade) {
        c.grade = m_grade->currentText();
        c.values[QStringLiteral("thread")] = m_thread->isChecked() ? 1.0 : 0.0;
    }
    for (auto it = m_fields.constBegin(); it != m_fields.constEnd(); ++it) {
        c.values[it.key()] = it.value()->value();
    }
    for (auto it = m_choices.constBegin(); it != m_choices.constEnd(); ++it) {
        c.values[it.key()] = it.value()->currentIndex();
    }
    if (auto *confirm = m_choices.value(QStringLiteral("supConfirmed"))) {
        // a confirmacao da geometria manual do pilar vale so para as dimensoes confirmadas: alterou uma dimensao, volta a "nao confirmada"
        const double signature = ConnectionService::columnSignature(c);
        const QString sigKey = QStringLiteral("supConfirmedSig");
        if (c.values.value(QStringLiteral("supConfirmed")) < 0.5) {
            c.values.remove(sigKey);
        } else if (!c.values.contains(sigKey)) {
            c.values[sigKey] = signature;
        } else if (std::abs(c.values.value(sigKey) - signature) > 1.0e-6) {
            c.values[QStringLiteral("supConfirmed")] = 0.0;
            c.values.remove(sigKey);
            const QSignalBlocker blocker(confirm);
            confirm->setCurrentIndex(0);
        }
    }
}

void NodeConnectionsDialog::refreshForces()
{
    m_forces.reset();
    if (m_current >= 0 && m_callbacks.forces) {
        m_forces = m_callbacks.forces(m_connections.at(m_current), m_connections);
    }
    if (m_forces) {
        const int type = Structura::App::Services::ConnectionCatalog::baseType(m_connections.at(m_current).type);
        QString text;
        if (type == NodeConnection::kGusset) {
            text = tr("Esforços de cálculo na diagonal: tração máxima = %1 kN; compressão máxima = %2 kN.").arg(m_forces->tension / 1000.0, 0, 'f', 1).arg(m_forces->compression / 1000.0, 0, 'f', 1);
        } else if (type == NodeConnection::kSplice || type == NodeConnection::kBasePlate) {
            text = tr("Esforços na extremidade (envoltória; a verificação usa a combinação mais desfavorável, %1 combinações): V = %2 kN, N = %3 kN (%4), M = %5 kN·m.")
                       .arg(m_forces->cases.size()).arg(m_forces->shear / 1000.0, 0, 'f', 1).arg(std::abs(m_forces->axial) / 1000.0, 0, 'f', 1)
                       .arg(m_forces->axial > 0 ? tr("tração") : tr("compressão")).arg(m_forces->moment / 1e6, 0, 'f', 1);
        } else if (type == NodeConnection::kTubular) {
            text = tr("Esforços do banzo (N0, M0) e das diagonais (N1, N2) lidos de %1 combinação(ões); a verificação usa a mais desfavorável.").arg(m_forces->cases.size());
        } else {
            text = tr("Esforços de cálculo na extremidade: V = %1 kN (resultante), N = %2 kN (%3), M = %4 kN·m.")
                       .arg(m_forces->shear / 1000.0, 0, 'f', 1).arg(std::abs(m_forces->axial) / 1000.0, 0, 'f', 1)
                       .arg(m_forces->axial > 0 ? tr("tração") : (m_forces->axial < 0 ? tr("compressão") : tr("nulo"))).arg(m_forces->moment / 1e6, 0, 'f', 1);
        }
        m_forcesLabel->setText(text);
    } else {
        m_forcesLabel->setText(tr("Sem esforços: rode a análise e o dimensionamento (a ligação será verificada com V = 0)."));
    }
    verifyCurrent();
}

void NodeConnectionsDialog::verifyCurrent()
{
    if (m_building || m_current < 0) {
        return;
    }
    auto &c = m_connections[m_current];
    updateDivergenceNotice(c);   // o aviso acompanha cada edicao (antes so atualizava ao trocar de ligacao)
    ConnectionService::Forces forces;
    if (m_forces) {
        forces = *m_forces;
    }
    m_evaluation = ConnectionService::evaluate(c, forces, m_callbacks.modelMember);
    c.eta = m_evaluation.maxRatio;
    c.governing = m_evaluation.governing;
    c.verified = m_forces.has_value();
    computeState(m_current, m_forces, true);   // estado C0 antes do veredito: lista, faixa, veredito e 3D leem o mesmo servico
    showEvaluation(m_evaluation);
    refreshFreshness();
    m_list->blockSignals(true);
    updateListRow(m_current);
    refitTableRows(m_list);
    m_list->blockSignals(false);
    updateStateStrip();
}

NodeConnectionsDialog::StateInputs NodeConnectionsDialog::inputsFor(const NodeConnection &c) const
{
    StateInputs in = m_callbacks.stateInputs ? m_callbacks.stateInputs(c, m_connections) : StateInputs {};
    if (!in.context.lookup) {
        in.context.lookup = m_callbacks.modelMember;
    }
    if (!m_callbacks.stateInputs) {
        for (const auto &other : m_connections) {
            if (other.nodeId == c.nodeId && other.id != c.id) {
                in.context.sameNode.append(other);
            }
        }
    }
    return in;
}

Structura::App::Services::ConnectionState NodeConnectionsDialog::computeState(int index, const std::optional<ConnectionService::Forces> &forces, bool withMechanical)
{
    StateInputs in = inputsFor(m_connections.at(index));
    in.forces = forces;
    in.withMechanical = withMechanical;
    const auto state = Structura::App::Services::ConnectionStateService::compute(m_connections.at(index), in);
    m_states.insert(m_connections.at(index).id, state);
    if (m_callbacks.stateChanged) {
        m_callbacks.stateChanged(state);
    }
    return state;
}

void NodeConnectionsDialog::computeAllStates()
{
    for (int i = 0; i < m_connections.size(); ++i) {
        const auto forces = m_callbacks.forces ? m_callbacks.forces(m_connections.at(i), m_connections) : std::nullopt;
        computeState(i, forces, false);   // proposta A: so resistencia; resposta mecanica e requerido da ligacao selecionada sao calculados ao seleciona-la
    }
}

void NodeConnectionsDialog::refreshFreshness()
{
    // a edicao de uma ligacao pode invalidar as demais (mesmo no, barra de apoio compartilhada): "desatualizada" ate nova verificacao
    for (int i = 0; i < m_connections.size(); ++i) {
        if (i == m_current) {
            continue;
        }
        const auto &c = m_connections.at(i);
        auto it = m_states.find(c.id);
        if (it == m_states.end()) {
            continue;
        }
        const auto fresh = Structura::App::Services::ConnectionStateService::freshness(it.value(), c, inputsFor(c).context);
        if (fresh != it.value().freshness) {
            it.value().freshness = fresh;
            m_list->blockSignals(true);
            updateListRow(i);
            m_list->resizeRowToContents(i);
            m_list->blockSignals(false);
        }
    }
}

void NodeConnectionsDialog::updateStateStrip()
{
    using namespace Structura::App::Services;
    if (m_current < 0 || m_current >= m_connections.size()) {
        m_stateStrip->clear();
        return;
    }
    const auto it = m_states.constFind(m_connections.at(m_current).id);
    if (it == m_states.constEnd()) {
        m_stateStrip->clear();
        return;
    }
    const ConnectionState &s = it.value();
    QString text = tr("Resistência: %1   |   Requerido: %2   |   Resposta mecânica: %3").arg(ConnectionStateService::resistanceText(s), ConnectionStateService::requirementText(s), ConnectionStateService::mechanicalText(s));
    if (s.freshness == Freshness::Stale) {
        text += QStringLiteral("   |   ") + ConnectionStateService::freshnessText(Freshness::Stale);
    }
    m_stateStrip->setText(text);
    m_stateStrip->setToolTip(s.requirementSummary);
}

void NodeConnectionsDialog::showEvaluation(const ConnectionService::Evaluation &e)
{
    if (m_current >= 0 && m_current < m_connections.size()) {
        m_preview->setConnection(m_connections.at(m_current), e.maxRatio);
    }
    // perfil incompativel com a tipologia: nao desenha a viga como I; o aviso toma o lugar do desenho
    QString notice;
    for (const auto &c : e.checks) {
        if (c.name == "Perfil incompatível com a tipologia") {
            notice = tr("Desenho indisponível: o perfil da barra não é compatível com esta tipologia, então a viga não é desenhada como perfil I.\n\n%1").arg(QString::fromStdString(c.reason));
            break;
        }
    }
    m_preview->setNotice(notice);
    // "Propor mais leve que atende": desabilitado enquanto houver verificacao NAO VERIFICAVEL (a causa precisa ser resolvida antes)
    if (m_propose) {
        const bool blocked = proposalBlocked();
        m_propose->setEnabled(!blocked);
        m_proposeNote->setText(blocked ? tr("Proposta indisponível: a ligação está NÃO VERIFICÁVEL (%1). Resolva a causa antes de propor uma ligação mais leve.").arg(ConnectionService::unverifiableCategory(e)) : QString());
        m_proposeNote->setVisible(blocked);
        m_propose->setToolTip(blocked ? tr("Indisponível: a ligação está NÃO VERIFICÁVEL (%1). Resolva a causa (veja o resumo do veredito e a tabela) antes de propor uma ligação mais leve.").arg(ConnectionService::unverifiableCategory(e))
                                      : tr("Procura a combinação mais leve de parafusos, chapa e solda que atende aos esforços."));
    }
    m_table->setRowCount(static_cast<int>(e.checks.size()));
    for (std::size_t i = 0; i < e.checks.size(); ++i) {
        const auto &c = e.checks[i];
        const QString unit = QString::fromStdString(c.unit);
        const bool evaluated = c.status == Structura::Design::Connections::CheckStatus::Evaluated;
        const bool complementary = c.status == Structura::Design::Connections::CheckStatus::Complementary && c.resistance > 0.0;
        // VE3: nas regras de LIMITE SUPERIOR (guardadas como minimumRule(limite, adotado)) o valor adotado vai na coluna "valor" e o limite na coluna "limite"
        const double shownValue = c.upperLimit ? c.resistance : c.demand;
        const double shownLimit = c.upperLimit ? c.demand : c.resistance;
        const QString demandText = evaluated || complementary ? QStringLiteral("%1 %2").arg(shownValue, 0, 'f', 2).arg(unit) : QStringLiteral("-");
        const QString resistanceText = evaluated || complementary ? QStringLiteral("%1 %2").arg(shownLimit, 0, 'f', 2).arg(unit) : QStringLiteral("-");
        // verificacoes nao calculadas mostram o ESTADO (NAO VERIFICAVEL / NAO APLICAVEL / INFORMACAO / METODO COMPLEMENTAR) no lugar da razao
        // razao >= 1e8 numa verificacao calculada = resistencia nula com demanda: sem numero (nunca "1000000000.000")
        const QString ratioText = evaluated ? (c.ratio() >= Structura::Design::Connections::kFailedRatioCap ? tr("sem resistência") : QString::number(c.ratio(), 'f', 3))
                                  : complementary ? QStringLiteral("%1 (η informativo %2)").arg(QString::fromStdString(c.statusLabel())).arg(c.demand / c.resistance, 0, 'f', 2)
                                                  : QString::fromStdString(c.statusLabel());
        const bool isComplementary = c.status == Structura::Design::Connections::CheckStatus::Complementary;
        const bool isWarning = c.origin == Structura::Design::Connections::CheckOrigin::DivergenceWarning;
        // identidade visual do metodo complementar: glifo "◇" + cor indigo (diferente do cinza de INFORMACAO / NAO APLICAVEL); a advertencia mostra so a mensagem informativa
        const QString shownRatio = isComplementary ? QStringLiteral("◇ ") + ratioText : ratioText;
        const QString shownName = isWarning && !c.reason.empty() ? QString::fromStdString(c.reason) : QString::fromStdString(c.name);
        const QStringList cells {shownName, QString::fromStdString(c.clause), demandText, resistanceText, shownRatio};
        for (int col = 0; col < cells.size(); ++col) {
            auto *item = new QTableWidgetItem(cells[col]);
            if (col == 4) {
                const QColor color = c.status == Structura::Design::Connections::CheckStatus::NotApplicable || c.status == Structura::Design::Connections::CheckStatus::Information || c.status == Structura::Design::Connections::CheckStatus::Complementary
                                         ? QColor(QStringLiteral("#6b7785"))
                                         : (c.ok() ? QColor(QStringLiteral("#1e8449")) : QColor(QStringLiteral("#c0392b")));
                item->setForeground(isComplementary ? QColor(QStringLiteral("#5b4bb7")) : color);
                if (!c.reason.empty()) {
                    item->setToolTip(QString::fromStdString(c.reason));
                }
                QFont font;
                font.setBold(true);
                font.setItalic(isComplementary);
                item->setFont(font);
            }
            if (col == 0) {
                QStringList tip;
                for (const auto &l : c.lines) {
                    tip << QString::fromStdString(l);
                }
                item->setToolTip(tip.join(QLatin1Char('\n')));
            }
            m_table->setItem(static_cast<int>(i), col, item);
        }
    }
    if (e.incomplete()) {
        // sem aprovacao integral: dados insuficientes ou nenhuma verificacao executada
        m_verdict->setStyleSheet(QStringLiteral("color:#b9770e; font-weight:600;"));
        const QStringList problems = e.problems();
        m_verdict->setText(tr("NÃO VERIFICÁVEL — %1. A ligação NÃO está aprovada (%2 ocorrência(s): passe o mouse aqui ou veja a tabela de verificações).").arg(Structura::App::Services::ConnectionService::unverifiableCategory(e)).arg(problems.size()));
        m_verdict->setToolTip(problems.join(QLatin1Char('\n')));
    } else {
        const bool ok = e.approved();
        m_verdict->setToolTip(QString());
        m_verdict->setStyleSheet(ok ? QStringLiteral("color:#1e8449; font-weight:600;") : QStringLiteral("color:#c0392b; font-weight:600;"));
        const auto summary = e.summary();
        if (ok) {
            // CO1 (P3): a linha refere-se a RESISTENCIA; so e verde (aprovacao) com o requerido atendido. Nao atendido, indeterminado ou nao calculado nunca parece aprovacao.
            using Structura::App::Services::RequirementStatus;
            RequirementStatus requirement = RequirementStatus::NotAssessed;
            if (m_current >= 0 && m_current < m_connections.size()) {
                const auto found = m_states.constFind(m_connections.at(m_current).id);
                if (found != m_states.constEnd()) {
                    requirement = found->requirement;
                }
            }
            const QString base = tr("Resistência: atende (razão máxima %1 — %2).").arg(e.maxRatio, 0, 'f', 3).arg(e.governing);
            const bool bothOk = requirement == RequirementStatus::Meets || requirement == RequirementStatus::NotApplicable;
            QString suffix;
            if (requirement == RequirementStatus::Meets) {
                suffix = tr(" Comportamento requerido: atende.");
            } else if (requirement == RequirementStatus::NotApplicable) {
                suffix = tr(" Comportamento requerido: não se aplica.");
            } else if (requirement == RequirementStatus::DoesNotMeet) {
                suffix = tr(" A ligação NÃO está aprovada: não atende ao comportamento requerido.");
            } else if (requirement == RequirementStatus::Indeterminate) {
                suffix = tr(" A ligação ainda não está aprovada: o comportamento requerido é indeterminado.");
            } else {
                suffix = tr(" A ligação ainda não está aprovada: requerido não calculado.");
            }
            m_verdict->setStyleSheet(bothOk ? QStringLiteral("color:#1e8449; font-weight:600;") : QStringLiteral("color:#b9770e; font-weight:600;"));
            m_verdict->setText(base + suffix);
        } else {
            // REPROVADA tem precedencia (como em summarize): aqui so chega com status Failed; razao >= teto = resistencia nula com demanda ("sem resistencia")
            QString text = e.maxRatio >= Structura::Design::Connections::kFailedRatioCap ? tr("NÃO atende (sem resistência — %1).").arg(e.governing)
                                                                                         : tr("NÃO atende (razão máxima %1 — %2).").arg(e.maxRatio, 0, 'f', 3).arg(e.governing);
            if (summary.unverifiable > 0) {
                text += tr(" Além disso, %1 verificação(ões) NÃO VERIFICÁVEL(is) (geometria inválida ou dado ausente): passe o mouse ou veja a tabela.").arg(summary.unverifiable);
                m_verdict->setToolTip(e.problems().join(QLatin1Char('\n')));
            }
            m_verdict->setText(text);
        }
    }
    QStringList parts;
    double mass = 0.0;
    for (const auto &p : e.parts) {
        parts << QStringLiteral("%1 × %2").arg(p.quantity).arg(QString::fromStdString(p.description));
        mass += p.totalMass();
    }
    updateRowsGuidance();
    m_parts->setText(tr("Peças: %1. Massa aproximada: %2 kg.").arg(parts.join(QStringLiteral("; ")), QString::number(mass, 'f', 1)));
    // causas SEM depender de dica: cada verificacao reprovada ou nao verificavel com a sua razao (a tabela corta textos longos)
    QStringList causes;
    int more = 0;
    for (const auto &check : e.checks) {
        const bool unverifiable = check.status == Structura::Design::Connections::CheckStatus::Unverifiable;
        const bool failed = check.status == Structura::Design::Connections::CheckStatus::Evaluated && !check.ok();
        if (!unverifiable && !failed) {
            continue;
        }
        if (causes.size() >= 6) {
            ++more;
            continue;
        }
        causes << (unverifiable ? QStringLiteral("⊘ <b>%1</b>: %2").arg(QString::fromStdString(check.name).toHtmlEscaped(), QString::fromStdString(check.reason).toHtmlEscaped())
                                : QStringLiteral("✖ <b>%1</b>: %2").arg(QString::fromStdString(check.name).toHtmlEscaped(), tr("aproveitamento %1").arg(QString::number(std::min(check.ratio(), Structura::Design::Connections::kFailedRatioCap), 'f', 2))));
    }
    refitTableRows(m_table);
    if (more > 0) {
        causes << tr("(+%1 outras na tabela)").arg(more);
    }
    m_cause->setText(causes.join(QStringLiteral("<br>")));
    m_cause->setVisible(!causes.isEmpty());
    fitCauseHeight();
}

void NodeConnectionsDialog::fitCauseHeight()
{
    // QLabel com quebra de linha dentro de area de rolagem pode ficar com altura menor que a do texto: fixa a altura pela largura atual (A2)
    if (!m_cause || !m_cause->isVisible()) {
        return;
    }
    m_cause->setMinimumHeight(m_cause->heightForWidth(std::max(10, m_cause->width())));
    QTimer::singleShot(0, this, [this]() {
        if (m_cause && m_cause->isVisible()) {
            m_cause->setMinimumHeight(m_cause->heightForWidth(std::max(10, m_cause->width())));
        }
    });
}

void NodeConnectionsDialog::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    fitCauseHeight();
}

void NodeConnectionsDialog::updateRowsGuidance()
{
    // so a ligacao rigida por chapa de extremidade (o padrao do programa tem 2 fileiras): a emenda viga-viga nao tem pilar
    const bool endPlate = m_current >= 0 && m_current < m_connections.size() && m_connections.at(m_current).type == Structura::App::ProjectData::NodeConnection::kEndPlate;
    const double rows = endPlate ? m_connections.at(m_current).values.value(QStringLiteral("tRows"), 2.0) : 0.0;
    const bool manyRows = endPlate && rows >= 1.5;
    m_oneRow->setVisible(manyRows);
    m_oneRow->setToolTip(tr("Altera \"Fileiras tracionadas\" de %1 para 1: o desenho, as verificações e a resistência da ligação mudam. Você pode voltar a aumentar o número de fileiras no campo do formulário.").arg(static_cast<int>(rows + 0.5)));
    if (manyRows) {
        m_rowsNotice->setText(tr("Limite da verificação NBR da mesa do pilar: o efeito de alavanca na mesa do pilar (NBR 8800:2024, 6.3.5.4) só está liberado para 1 fileira tracionada. "
                                 "Com 2 ou mais fileiras, como nesta ligação (%1), essa verificação obrigatória fica NÃO VERIFICÁVEL e a ligação não pode ser aprovada. "
                                 "O método T-stub da EN 1993-1-8 é mostrado apenas como complemento informativo e não participa da aprovação global. "
                                 "Mantenha as fileiras (a ligação continuará NÃO VERIFICÁVEL) ou use \"Usar 1 fileira\" (a resistência da ligação diminui).").arg(static_cast<int>(rows + 0.5)));
        m_rowsNotice->setVisible(true);
    } else if (!m_rowsNotice->property("userAction").toString().isEmpty() && endPlate) {
        m_rowsNotice->setText(m_rowsNotice->property("userAction").toString());
        m_rowsNotice->setVisible(true);
    } else {
        m_rowsNotice->setVisible(false);
    }
}

void NodeConnectionsDialog::useOneRow()
{
    // acao EXPLICITA do usuario: nada e alterado sem este clique; o resultado e visivel (campo, desenho, verificacoes e aviso)
    if (m_current < 0 || m_current >= m_connections.size()) {
        return;
    }
    auto *field = m_fields.value(QStringLiteral("tRows"));
    if (!field) {
        return;
    }
    const int before = static_cast<int>(field->value() + 0.5);
    m_rowsNotice->setProperty("userAction", tr("Fileiras tracionadas alteradas de %1 para 1 por ação do usuário (\"Usar 1 fileira\"). A ligação foi reverificada; a resistência é menor que a da configuração anterior. Para voltar, aumente o número de fileiras no formulário.").arg(before));
    field->setValue(1.0);   // dispara readForm() + verifyCurrent(): dados, desenho e verificacoes atualizados juntos
    updateRowsGuidance();
}

void NodeConnectionsDialog::chooseType()
{
    struct Entry {
        int type;
        QString group;
    };
    const QVector<Entry> entries = {{NodeConnection::kShearTab, tr("Viga–apoio")},
                                    {NodeConnection::kDoubleAngle, tr("Viga–apoio")},
                                    {NodeConnection::kGusset, tr("Treliça e contraventamento")},
                                    {NodeConnection::kTubular, tr("Treliça tubular")},
                                    {NodeConnection::kEndPlate, tr("Viga–pilar (rígida)")},
                                    {NodeConnection::kSplice, tr("Continuidade de viga")},
                                    {NodeConnection::kBasePlate, tr("Fundação")},
                                    {NodeConnection::kColdFormed, tr("Perfis formados a frio")}};
    QVector<Entry> all = entries;
    for (const auto &catalogEntry : Structura::App::Services::ConnectionCatalog::entries()) {
        all.append({catalogEntry.id, catalogEntry.group});
    }
    QDialog picker(this);
    picker.setWindowTitle(tr("Nova ligação"));
    picker.resize(760, 700);
    auto *layout = new QVBoxLayout(&picker);
    layout->addWidget(new QLabel(tr("Escolha a tipologia. Em seguida, selecione no modelo a barra indicada (a extremidade será perguntada).")));
    auto *list = new QListWidget;
    list->setWordWrap(true);
    list->setSpacing(2);
    list->setIconSize(QSize(150, 100));
    for (const auto &entry : all) {
        auto *item = new QListWidgetItem(QIcon(ConnectionPreview::example(entry.type, QSize(150, 100))), QStringLiteral("%1  ·  %2\n%3").arg(ConnectionService::typeName(entry.type), entry.group, ConnectionService::typeSummary(entry.type)));
        item->setData(Qt::UserRole, entry.type);
        item->setSizeHint(QSize(0, 108));
        list->addItem(item);
    }
    list->setCurrentRow(0);
    layout->addWidget(list, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &picker, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &picker, &QDialog::reject);
    connect(list, &QListWidget::itemDoubleClicked, &picker, &QDialog::accept);
    if (picker.exec() != QDialog::Accepted || !list->currentItem()) {
        return;
    }
    addConnection(list->currentItem()->data(Qt::UserRole).toInt());
}

void NodeConnectionsDialog::addConnection(int type)
{
    if (!m_callbacks.create) {
        return;
    }
    // QDialog::hide() encerraria o exec() deste dialogo modal (e o programa ficaria sem janela): em vez disso
    // a janela fica transparente enquanto o usuario escolhe a barra e o no no modelo.
    setWindowOpacity(0.0);
    NodeConnection created = m_callbacks.create(type);
    setWindowOpacity(1.0);
    raise();
    activateWindow();
    if (created.id == 0) {
        return;
    }
    int nextId = 1;
    for (const auto &c : m_connections) {
        nextId = std::max(nextId, c.id + 1);
    }
    created.id = nextId;
    // uma ligacao por (no, viga)
    for (int i = 0; i < m_connections.size(); ++i) {
        if (m_connections[i].nodeId == created.nodeId && m_connections[i].memberId == created.memberId) {
            if (QMessageBox::question(this, tr("Ligações"), tr("Já existe uma ligação nesse nó para essa viga. Substituir?")) != QMessageBox::Yes) {
                return;
            }
            m_connections.removeAt(i);
            break;
        }
    }
    m_connections.append(created);
    // Se a nova ligacao ocupa a MESMA linha ja selecionada (ex.: substituir a unica ligacao), QTableWidget::selectRow nao emite
    // itemSelectionChanged e o formulario/cabecalho da tipologia anterior ficariam na tela e seus valores seriam gravados na nova (F2).
    // Por isso a selecao visual e feita sem sinais e selectRow() do dialogo e chamado de forma explicita, sempre.
    const int newRow = m_connections.size() - 1;
    m_current = -1;
    rebuildList();
    m_list->blockSignals(true);
    m_list->selectRow(newRow);
    m_list->blockSignals(false);
    selectRow(newRow);
    // proposta inicial com os esforcos da analise (se houver)
    proposeCurrent(false);
}

void NodeConnectionsDialog::removeCurrent()
{
    if (m_current < 0) {
        return;
    }
    m_connections.removeAt(m_current);
    m_current = -1;
    rebuildList();
    if (!m_connections.isEmpty()) {
        m_list->selectRow(0);
    } else {
        selectRow(-1);
    }
}

bool NodeConnectionsDialog::proposalBlocked() const
{
    return ConnectionService::gateBlocked(m_evaluation);
}

void NodeConnectionsDialog::proposeCurrent(bool announce)
{
    if (m_current < 0) {
        return;
    }
    if (proposalBlocked()) {
        return;   // NAO VERIFICAVEL: a proposta nao altera o que nao pode ser verificado
    }
    readForm();
    ConnectionService::Forces forces;
    if (m_forces) {
        forces = *m_forces;
    }
    auto &c = m_connections[m_current];
    if (!ConnectionService::hasProposal(c.type)) {
        if (announce) {
            QMessageBox::information(this, tr("Ligações"), tr("A ligação tubular não tem proposta automática: ajuste os perfis, o afastamento/sobreposição e a excentricidade do nó "
                                                              "até que todas as razões fiquem abaixo de 1,0."));
        }
        verifyCurrent();
        return;
    }
    if (forces.shear <= 0.0 && std::abs(forces.axial) <= 0.0 && forces.tension <= 0.0 && forces.compression <= 0.0 && forces.moment <= 0.0) {
        verifyCurrent();
        return;
    }
    if (!ConnectionService::propose(c, forces)) {
        if (announce) {
            QMessageBox::information(this, tr("Ligações"), tr("Nenhuma combinação de parafusos, chapa e solda do conjunto pesquisado atende estes esforços. "
                                                              "Ajuste a geometria manualmente ou use outro tipo de ligação."));
        }
        verifyCurrent();
        return;
    }
    buildForm();
    verifyCurrent();
}

void NodeConnectionsDialog::verifyAll()
{
    const int keep = m_current;
    for (int i = 0; i < m_connections.size(); ++i) {
        m_current = i;
        const auto forces = m_callbacks.forces ? m_callbacks.forces(m_connections.at(i), m_connections) : std::nullopt;
        auto &c = m_connections[i];
        const auto e = ConnectionService::evaluate(c, forces.value_or(ConnectionService::Forces {}), m_callbacks.modelMember);
        c.eta = e.maxRatio;
        c.governing = e.governing;
        c.verified = forces.has_value();
    }
    m_current = keep;
    computeAllStates();
    rebuildList();
    if (keep >= 0) {
        selectRow(keep);
    }
}

QString NodeConnectionsDialog::memorialText() const
{
    if (m_current < 0) {
        return QString();
    }
    const auto found = m_states.constFind(m_connections.at(m_current).id);
    const auto verdict = found == m_states.constEnd() ? ConnectionService::RequirementVerdict::NotCalculated : Structura::App::Services::ConnectionStateService::requirementVerdict(found.value());
    return ConnectionService::memorialText(m_connections.at(m_current), m_forces, m_evaluation, verdict);
}

} // namespace Structura::UI
