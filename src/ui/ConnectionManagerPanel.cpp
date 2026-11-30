#include "ConnectionManagerPanel.h"
#include "TableReadability.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QElapsedTimer>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace Structura::UI {

using namespace Structura::App::Services;

namespace {
enum Column { kNode, kBeam, kType, kEta, kResistance, kRequirement, kMechanical, kCause, kColumnCount };
}

ConnectionManagerPanel::ConnectionManagerPanel(Callbacks callbacks, QWidget *parent)
    : QWidget(parent)
    , m_cb(std::move(callbacks))
{
    setObjectName(QStringLiteral("connectionManagerPanel"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);

    auto *filters = new QHBoxLayout;
    m_stateCombo = new QComboBox;
    m_stateCombo->setToolTip(tr("Filtra pelo estado da ligação (símbolo + palavra, como na lista do diálogo)."));
    const std::pair<const char *, QString> states[] = {
        {"all", tr("Todos os estados")},         {"passes", tr("✔ atende")},      {"fails", tr("✖ reprova")},
        {"unverifiable", tr("⊘ não verificável")}, {"notrun", tr("○ não calculada")}, {"stale", tr("⟳ desatualizada")},
        {"requirement", tr("✖ não atende ao requerido")}, {"indeterminate", tr("⁇ requerido indeterminado")}};
    for (const auto &s : states) {
        m_stateCombo->addItem(s.second, QString::fromLatin1(s.first));
    }
    m_typeCombo = new QComboBox;
    m_typeCombo->setToolTip(tr("Filtra pela tipologia da ligação."));
    m_typeCombo->addItem(tr("Todas as tipologias"), -1);
    filters->addWidget(m_stateCombo, 1);
    filters->addWidget(m_typeCombo, 1);
    auto *marks = new QCheckBox(tr("Marcas no 3D"));
    marks->setChecked(true);
    marks->setToolTip(tr("Mostra um selo com o símbolo do estado em cada ligação, no modelo 3D. O filtro acima mostra só as ligações filtradas."));
    filters->addWidget(marks);
    connect(marks, &QCheckBox::toggled, this, [this](bool on) {
        if (m_cb.marksVisibleChanged) {
            m_cb.marksVisibleChanged(on);
        }
    });
    root->addLayout(filters);

    m_table = new QTableWidget(0, kColumnCount);
    m_table->setHorizontalHeaderLabels({tr("Nó"), tr("Viga"), tr("Tipologia"), tr("η"), tr("Resistência"), tr("Requerido"), tr("Resposta mecânica"), tr("Causa")});
    m_table->verticalHeader()->hide();
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);   // C5: acoes em lote sobre a selecao
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);   // somente leitura
    makeTableReadable(m_table, {kType, kResistance, kRequirement, kMechanical, kCause}, {kResistance, kRequirement});   // P4: texto longo quebra linha; nada e cortado
    root->addWidget(m_table, 1);

    m_summary = new QLabel;
    m_summary->setWordWrap(true);
    m_summary->setStyleSheet(QStringLiteral("color:#5a6472;"));
    root->addWidget(m_summary);

    auto *buttons = new QGridLayout;
    m_verifyAll = new QPushButton(tr("Verificar todas"));
    m_goTo = new QPushButton(tr("Ir para no modelo"));
    m_sheet = new QPushButton(tr("Ficha…"));
    m_edit = new QPushButton(tr("Editar…"));
    m_editFromNode = new QPushButton(tr("Editar a partir do nó"));
    m_editFromNode->setToolTip(tr("Edita a ligação existente do nó selecionado no modelo (mesmo número; nada é recriado)."));
    m_remove = new QPushButton(tr("Excluir…"));
    m_undoRemove = new QPushButton(tr("Desfazer exclusão"));
    m_replace = new QPushButton(tr("Substituir tipologia…"));
    m_copy = new QPushButton(tr("Copiar ligações…"));
    m_create = new QPushButton(tr("Nova ligação…"));
    m_batch = new QPushButton(tr("Ações em lote ▾"));
    m_batch->setToolTip(tr("Agem sobre a seleção (Ctrl/Shift) ou sobre as linhas do filtro (Selecionar todas). Nada é alterado sem confirmação e as alterações entram no desfazer."));
    {
        auto *menu = new QMenu(m_batch);
        auto report = [this](const BatchReport &r) {
            QMessageBox::information(this, tr("Relatório do lote"),
                                     tr("%1 de %2 ligação(ões) processada(s)%3; %4 mudaram de estado.\n\n%5").arg(r.processed).arg(r.total).arg(r.cancelled ? tr(" (CANCELADO)") : QString()).arg(r.changed).arg(r.lines.join(QStringLiteral("\n"))));
        };
        menu->addAction(tr("Selecionar todas as exibidas"), this, [this]() { selectAllVisible(); });
        menu->addAction(tr("Reverificar as desatualizadas / não calculadas"), this, [this, report]() { report(reverifyStale()); });
        menu->addAction(tr("Verificar as selecionadas (resistência)"), this, [this, report]() { report(verifySelected()); });
        menu->addAction(tr("Calcular requerido e resposta mecânica das selecionadas"), this, [this, report]() { report(computeFullForSelected()); });
        menu->addSeparator();
        menu->addAction(tr("Usar as dimensões do modelo nas selecionadas"), this, [this]() { useModelDimensionsOnSelected(); });
        menu->addAction(tr("Excluir as selecionadas…"), this, [this]() { removeSelectedMany(); });
        menu->addAction(tr("Copiar memorial das selecionadas"), this, [this]() { copyMemorialOfSelected(); });
        m_batch->setMenu(menu);
    }
    m_open = new QPushButton(tr("Abrir ligação…"));
    m_open->setVisible(static_cast<bool>(m_cb.openDialog));   // o dialogo antigo foi retirado da interface
    m_calculator = new QPushButton(tr("Calculadora avulsa…"));
    m_calculator->setToolTip(tr("Verifica uma ligação fora do modelo (janela própria)."));
    m_useModel = new QPushButton(tr("Usar as dimensões do modelo (todas)"));
    m_useModel->setToolTip(tr("Grava, em todas as ligações que divergem, as dimensões e o aço (fy/fu) das seções do modelo. As demais verificações continuam valendo."));
    {
        int index = 0;
        for (auto *b : {m_verifyAll, m_batch, m_goTo, m_sheet, m_edit, m_editFromNode, m_open, m_create, m_remove, m_undoRemove, m_replace, m_copy, m_calculator, m_useModel}) {
            buttons->addWidget(b, index / 3, index % 3);
            ++index;
        }
    }
    root->addLayout(buttons);

    connect(m_stateCombo, &QComboBox::currentIndexChanged, this, [this]() { setStateFilter(m_stateCombo->currentData().toString()); });
    connect(m_typeCombo, &QComboBox::currentIndexChanged, this, [this]() { setTypeFilter(m_typeCombo->currentData().toInt()); });
    connect(m_verifyAll, &QPushButton::clicked, this, [this]() { verifyAll(); });
    connect(m_goTo, &QPushButton::clicked, this, [this]() { goToSelected(); });
    connect(m_open, &QPushButton::clicked, this, [this]() { openSelected(); });
    connect(m_sheet, &QPushButton::clicked, this, [this]() { openSheetForSelected(false); });
    connect(m_calculator, &QPushButton::clicked, this, [this]() {
        if (m_cb.calculator) {
            m_cb.calculator();
        }
    });
    connect(m_remove, &QPushButton::clicked, this, [this]() { removeSelected(); });
    connect(m_undoRemove, &QPushButton::clicked, this, [this]() { restoreRemoved(); });
    connect(m_replace, &QPushButton::clicked, this, [this]() { replaceSelected(); });
    connect(m_copy, &QPushButton::clicked, this, [this]() { copyRequested(); });
    connect(m_create, &QPushButton::clicked, this, [this]() { createRequested(); });
    connect(m_edit, &QPushButton::clicked, this, [this]() { openSheetForSelected(true); });
    connect(m_editFromNode, &QPushButton::clicked, this, [this]() { editFromSelectedNode(); });
    connect(m_useModel, &QPushButton::clicked, this, [this]() {
        if (QMessageBox::question(this, tr("Ligações"), tr("Aplicar as dimensões e o aço das seções do modelo em todas as ligações que divergem?")) == QMessageBox::Yes) {
            applyModelDimensionsToAll();
        }
    });
    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this]() {
        completeSelectedState();
        const bool any = selectedConnection() != nullptr;
        m_goTo->setEnabled(any);
        m_open->setEnabled(any);
        m_sheet->setEnabled(any);
        m_edit->setEnabled(any);
        m_remove->setEnabled(any);
        m_replace->setEnabled(any);
        if (!m_syncing && any && m_cb.selectInModel) {   // painel -> modelo (sem enquadrar; "Ir para" enquadra)
            m_cb.selectInModel(*selectedConnection());
        }
    });
    m_goTo->setEnabled(false);
    m_open->setEnabled(false);
    m_sheet->setEnabled(false);
    m_edit->setEnabled(false);
    m_remove->setEnabled(false);
    m_replace->setEnabled(false);
    reload();
}

QRect ConnectionManagerPanel::defaultPlacement(const QRect &window, const QSize &size, const QRect &available)
{
    // encostado na lateral direita da janela (ou da tela, se a janela for maior), com folga para a faixa de comandos; sempre dentro da area disponivel
    const QRect bounds = window.intersected(available).isEmpty() ? available : window.intersected(available);
    const int w = std::min(size.width(), bounds.width());
    const int h = std::min(size.height(), bounds.height());
    const int top = bounds.top() + std::min(160, std::max(0, bounds.height() - h));   // abaixo do ribbon
    return QRect(bounds.right() - w + 1, std::min(top, bounds.bottom() - h + 1), w, h);
}

std::optional<QRect> ConnectionManagerPanel::restorePlacement(const QRect &saved, const QRect &available)
{
    if (saved.isEmpty()) {
        return std::nullopt;
    }
    const QRect inside = saved.intersected(available);
    // vale se pelo menos metade do painel ainda esta numa tela
    if (inside.isEmpty() || inside.width() * inside.height() * 2 < saved.width() * saved.height()) {
        return std::nullopt;
    }
    return saved;
}

void ConnectionManagerPanel::reset()
{
    m_states.clear();
    m_lastMs = 0;
    m_inputsFn = nullptr;
    m_table->clearSelection();
    reload();
}

void ConnectionManagerPanel::reload()
{
    m_connections = m_cb.connections ? m_cb.connections() : QVector<NodeConnection> {};
    m_inputsFn = nullptr;   // o modelo pode ter mudado: a proxima selecao monta de novo
    // tipologias presentes
    const QSet<int> before = [&] {
        QSet<int> s;
        for (int i = 1; i < m_typeCombo->count(); ++i) {
            s.insert(m_typeCombo->itemData(i).toInt());
        }
        return s;
    }();
    QSet<int> present;
    for (const auto &c : m_connections) {
        present.insert(c.type);
    }
    if (present != before) {
        const int keep = m_typeFilter;
        m_typeCombo->blockSignals(true);
        m_typeCombo->clear();
        m_typeCombo->addItem(tr("Todas as tipologias"), -1);
        QList<int> types = present.values();
        std::sort(types.begin(), types.end());
        for (const int type : types) {
            m_typeCombo->addItem(ConnectionService::typeName(type), type);
        }
        const int index = m_typeCombo->findData(keep);
        m_typeCombo->setCurrentIndex(index >= 0 ? index : 0);
        m_typeFilter = index >= 0 ? keep : -1;
        m_typeCombo->blockSignals(false);
    }
    // estados conhecidos: marcados "desatualizada" se as entradas mudaram desde o calculo
    if (!m_states.isEmpty() && m_cb.stateInputsFactory) {
        const auto inputs = m_cb.stateInputsFactory();
        for (const auto &c : m_connections) {
            auto it = m_states.find(c.id);
            if (it != m_states.end()) {
                it.value().freshness = ConnectionStateService::freshness(it.value(), c, inputs(c, m_connections).context);
            }
        }
    }
    rebuildTable();
}

qint64 ConnectionManagerPanel::verifyAll(bool withRequirement)
{
    QElapsedTimer timer;
    timer.start();
    m_connections = m_cb.connections ? m_cb.connections() : QVector<NodeConnection> {};
    const auto inputs = m_cb.stateInputsFactory ? m_cb.stateInputsFactory() : InputsFn {};
    m_inputsFn = inputs;
    const QHash<int, ConnectionState> previous = m_states;
    m_states.clear();
    int done = 0;
    const int total = m_connections.size();
    bool cancelled = false;
    for (const auto &c : m_connections) {
        if (m_cb.progress && !m_cb.progress(done, total)) {
            cancelled = true;
            // cancelado: o que falta mantem o estado anterior (se houver)
            for (const auto &rest : m_connections) {
                if (!m_states.contains(rest.id) && previous.contains(rest.id)) {
                    m_states.insert(rest.id, previous.value(rest.id));
                }
            }
            break;
        }
        // os esforcos primeiro: pedir esforcos pode rodar a analise e mudar a impressao digital da analise; o contexto do estado e montado DEPOIS (1a)
        const auto computedForces = m_cb.forces ? m_cb.forces(c, m_connections) : std::nullopt;
        StateInputs in = inputs ? inputs(c, m_connections) : StateInputs {};
        if (!in.context.lookup) {
            in.context.lookup = m_cb.modelMember;
        }
        in.forces = computedForces;
        // 1c: estado ja calculado com a MESMA impressao digital das entradas continua valido (requerido e resposta mecanica incluidos)
        const auto old = previous.constFind(c.id);
        if (old != previous.constEnd() && old->fingerprint == ConnectionStateService::fingerprint(c, in.context) && (!withRequirement || old->mechanical != MechanicalStatus::NotComputed)) {
            ConnectionState kept = old.value();
            kept.freshness = Freshness::Current;
            m_states.insert(c.id, kept);
        } else {
            in.withMechanical = withRequirement;
            const auto state = ConnectionStateService::compute(c, in);
            m_states.insert(c.id, state);
            if (m_cb.stateChanged) {
                m_cb.stateChanged(state);
            }
        }
        ++done;
    }
    if (m_cb.progress && !cancelled) {
        m_cb.progress(total, total);
    }
    m_lastMs = timer.elapsed();
    rebuildTable();
    if (m_cb.finished) {
        m_cb.finished();
    }
    return m_lastMs;
}

void ConnectionManagerPanel::setStateFilter(const QString &key)
{
    m_stateFilter = key;
    const int index = m_stateCombo->findData(key);
    if (index >= 0 && m_stateCombo->currentIndex() != index) {
        m_stateCombo->blockSignals(true);
        m_stateCombo->setCurrentIndex(index);
        m_stateCombo->blockSignals(false);
    }
    rebuildTable();
}

void ConnectionManagerPanel::setTypeFilter(int type)
{
    m_typeFilter = type;
    const int index = m_typeCombo->findData(type);
    if (index >= 0 && m_typeCombo->currentIndex() != index) {
        m_typeCombo->blockSignals(true);
        m_typeCombo->setCurrentIndex(index);
        m_typeCombo->blockSignals(false);
    }
    rebuildTable();
}

bool ConnectionManagerPanel::passesFilters(const NodeConnection &c) const
{
    if (m_typeFilter >= 0 && c.type != m_typeFilter) {
        return false;
    }
    if (m_stateFilter == QLatin1String("all")) {
        return true;
    }
    const auto it = m_states.constFind(c.id);
    const bool known = it != m_states.constEnd();
    if (m_stateFilter == QLatin1String("notrun")) {
        return !known || it->resistance == ResistanceStatus::NotRun;
    }
    if (!known) {
        return false;
    }
    const ConnectionState &s = it.value();
    if (m_stateFilter == QLatin1String("stale")) {
        return s.freshness == Freshness::Stale;
    }
    if (m_stateFilter == QLatin1String("passes")) {
        return s.resistance == ResistanceStatus::Passes && s.freshness == Freshness::Current;
    }
    if (m_stateFilter == QLatin1String("fails")) {
        return s.resistance == ResistanceStatus::Fails;
    }
    if (m_stateFilter == QLatin1String("unverifiable")) {
        return s.resistance == ResistanceStatus::Unverifiable || s.unverifiableCount > 0;
    }
    if (m_stateFilter == QLatin1String("requirement")) {
        return s.requirement == RequirementStatus::DoesNotMeet;
    }
    if (m_stateFilter == QLatin1String("indeterminate")) {
        return s.requirement == RequirementStatus::Indeterminate;
    }
    return true;
}

void ConnectionManagerPanel::rebuildTable()
{
    m_visible.clear();
    for (int i = 0; i < m_connections.size(); ++i) {
        if (passesFilters(m_connections.at(i))) {
            m_visible.append(i);
        }
    }
    m_table->setUpdatesEnabled(false);
    m_table->blockSignals(true);
    m_table->setRowCount(m_visible.size());
    for (int row = 0; row < m_visible.size(); ++row) {
        const auto &c = m_connections.at(m_visible.at(row));
        const auto it = m_states.constFind(c.id);
        ConnectionState s;
        s.connectionId = c.id;
        if (it != m_states.constEnd()) {
            s = it.value();
        }
        const bool numeric = s.resistance == ResistanceStatus::Passes || s.resistance == ResistanceStatus::Fails;
        QString resistance = ConnectionStateService::resistanceText(s);
        if (s.freshness == Freshness::Stale && !s.fingerprint.isEmpty()) {
            resistance += QStringLiteral(" · ") + ConnectionStateService::freshnessText(Freshness::Stale);
        }
        const QString cause = !s.category.isEmpty() ? ConnectionStateService::unverifiableLabel(s) + (s.cause.isEmpty() ? QString() : QStringLiteral(" — ") + s.cause)
                                                    : (s.resistance == ResistanceStatus::Fails ? s.cause : QString());
        const QStringList cells {QString::number(c.nodeId), QStringLiteral("%1 (%2)").arg(c.memberId).arg(c.atEnd ? tr("fim") : tr("início")), ConnectionService::typeName(c.type),
                                 numeric ? (s.eta >= Structura::Design::Connections::kFailedRatioCap ? tr("sem resistência") : QString::number(s.eta, 'f', 2)) : QStringLiteral("-"), resistance,
                                 ConnectionStateService::requirementText(s), ConnectionStateService::mechanicalText(s), cause};
        for (int col = 0; col < cells.size(); ++col) {
            auto *item = new QTableWidgetItem(cells.at(col));
            if (col == kCause && !cells.at(col).isEmpty()) {
                item->setToolTip(cells.at(col));
            }
            m_table->setItem(row, col, item);
        }
    }
    m_table->blockSignals(false);
    m_table->setUpdatesEnabled(true);
    refitTableRows(m_table);
    m_summary->setText(summaryText());
    updateUndoRemoveButton();
    if (m_cb.filterChanged) {
        m_cb.filterChanged(visibleIds(), m_stateFilter != QLatin1String("all") || m_typeFilter >= 0);
    }
}

QString ConnectionManagerPanel::summaryText() const
{
    // item 4: resistencia e requerido sao contados em separado; "aprovada" so com os dois eixos atendendo (e atualizada)
    int passes = 0, fails = 0, unverifiable = 0, notRun = 0, stale = 0;
    int reqMeets = 0, reqNot = 0, reqIndeterminate = 0, reqUnknown = 0, approved = 0;
    for (const auto &c : m_connections) {
        const auto it = m_states.constFind(c.id);
        if (it == m_states.constEnd()) {
            ++notRun;
            ++reqUnknown;
            continue;
        }
        switch (it->resistance) {
        case ResistanceStatus::Passes: ++passes; break;
        case ResistanceStatus::Fails: ++fails; break;
        case ResistanceStatus::Unverifiable: ++unverifiable; break;
        case ResistanceStatus::NotRun: ++notRun; break;
        }
        switch (it->requirement) {
        case RequirementStatus::Meets:
        case RequirementStatus::NotApplicable: ++reqMeets; break;
        case RequirementStatus::DoesNotMeet: ++reqNot; break;
        case RequirementStatus::Indeterminate: ++reqIndeterminate; break;
        case RequirementStatus::NotAssessed: ++reqUnknown; break;
        }
        if (it->freshness == Freshness::Stale) {
            ++stale;
        }
        if (it->fullyApproved()) {
            ++approved;
        }
    }
    QString text = tr("%1 de %2 ligações exibidas. Resistência: ✔ %3 · ✖ %4 · ⊘ %5 · ○ %6 · ⟳ %7. Requerido: ✔ %8 · ✖ %9 · ⁇ %10 · ○ %11. Ligações aprovadas (resistência e requerido): %12")
                       .arg(m_visible.size()).arg(m_connections.size()).arg(passes).arg(fails).arg(unverifiable).arg(notRun).arg(stale).arg(reqMeets).arg(reqNot).arg(reqIndeterminate).arg(reqUnknown).arg(approved);
    if (m_lastMs > 0) {
        text += tr(" — última verificação: %1 ms").arg(m_lastMs);
    }
    return text;
}

int ConnectionManagerPanel::visibleRowCount() const
{
    return m_visible.size();
}

QString ConnectionManagerPanel::cellText(int row, int column) const
{
    const auto *item = m_table->item(row, column);
    return item ? item->text() : QString();
}

std::optional<ConnectionState> ConnectionManagerPanel::stateOf(int connectionId) const
{
    const auto it = m_states.constFind(connectionId);
    return it == m_states.constEnd() ? std::nullopt : std::optional<ConnectionState>(it.value());
}

void ConnectionManagerPanel::selectRow(int row)
{
    m_table->selectRow(row);
}

const ConnectionManagerPanel::NodeConnection *ConnectionManagerPanel::selectedConnection() const
{
    const auto rows = m_table->selectionModel() ? m_table->selectionModel()->selectedRows() : QModelIndexList {};
    if (rows.isEmpty() || rows.first().row() < 0 || rows.first().row() >= m_visible.size()) {
        return nullptr;
    }
    return &m_connections.at(m_visible.at(rows.first().row()));
}

void ConnectionManagerPanel::completeSelectedState()
{
    // proposta A: a resposta mecanica e o requerido da ligacao selecionada sao calculados agora (o modelo e montado uma vez e reaproveitado)
    const auto *selected = selectedConnection();
    if (!selected || !m_cb.stateInputsFactory) {
        return;
    }
    const NodeConnection connection = *selected;
    const auto known = m_states.constFind(connection.id);
    if (known != m_states.constEnd() && known->mechanical != MechanicalStatus::NotComputed) {
        return;   // ja completo
    }
    if (!m_inputsFn) {
        m_inputsFn = m_cb.stateInputsFactory();
    }
    const auto computedForces = m_cb.forces ? m_cb.forces(connection, m_connections) : std::nullopt;   // esforcos antes do contexto (1a)
    StateInputs in = m_inputsFn(connection, m_connections);
    if (!in.context.lookup) {
        in.context.lookup = m_cb.modelMember;
    }
    in.forces = computedForces;
    in.withMechanical = true;
    const auto state = ConnectionStateService::compute(connection, in);
    m_states.insert(connection.id, state);
    if (m_cb.stateChanged) {
        m_cb.stateChanged(state);
    }
    const int row = m_table->currentRow();
    rebuildTable();
    if (row >= 0 && row < m_table->rowCount()) {
        m_table->blockSignals(true);
        m_table->selectRow(row);
        m_table->blockSignals(false);
    }
    if (m_cb.finished) {
        m_cb.finished();
    }
}

int ConnectionManagerPanel::selectedConnectionId() const
{
    const auto *c = selectedConnection();
    return c ? c->id : 0;
}

int ConnectionManagerPanel::connectionNodeOf(int connectionId) const
{
    for (const auto &c : m_connections) {
        if (c.id == connectionId) {
            return c.nodeId;
        }
    }
    return 0;
}

void ConnectionManagerPanel::syncFromModel(const QList<int> &memberIds, int nodeId)
{
    if (const auto *current = selectedConnection(); current && (memberIds.contains(current->memberId) || (nodeId > 0 && current->nodeId == nodeId))) {
        return;   // a linha selecionada ja corresponde a selecao do modelo
    }
    m_syncing = true;
    m_table->blockSignals(true);
    m_table->clearSelection();
    int found = -1;
    for (int row = 0; row < m_visible.size() && found < 0; ++row) {
        const auto &c = m_connections.at(m_visible.at(row));
        if (memberIds.contains(c.memberId) || (nodeId > 0 && c.nodeId == nodeId)) {
            found = row;
        }
    }
    if (found >= 0) {
        m_table->selectRow(found);
        m_table->scrollToItem(m_table->item(found, 0));
    }
    m_table->blockSignals(false);
    const bool any = selectedConnection() != nullptr;
    m_goTo->setEnabled(any);
    m_open->setEnabled(any);
    m_sheet->setEnabled(any);
    m_edit->setEnabled(any);
    m_syncing = false;
}

void ConnectionManagerPanel::openSheetForSelected(bool edit)
{
    if (const auto *c = selectedConnection(); c && m_cb.openSheet) {
        m_cb.openSheet(*c, edit);
    }
}

bool ConnectionManagerPanel::editFromSelectedNode()
{
    const int node = m_cb.selectedNodeId ? m_cb.selectedNodeId() : 0;
    if (node <= 0) {
        return false;
    }
    // prefere a linha ja selecionada se for deste no; senao a primeira ligacao do no
    const NodeConnection *target = nullptr;
    if (const auto *selected = selectedConnection(); selected && selected->nodeId == node) {
        target = selected;
    }
    if (!target) {
        for (const auto &c : m_connections) {
            if (c.nodeId == node) {
                target = &c;
                break;
            }
        }
    }
    if (!target || !m_cb.openSheet) {
        return false;
    }
    m_cb.openSheet(*target, true);
    return true;
}

bool ConnectionManagerPanel::removeSelected()
{
    const auto *c = selectedConnection();
    if (!c || !m_cb.removeConnection) {
        return false;
    }
    const int id = c->id;
    const QString text = tr("Excluir a ligação %1 (%2, nó %3, viga %4)? \"Desfazer exclusão\" devolve a ligação com o mesmo número.").arg(id).arg(ConnectionService::typeName(c->type)).arg(c->nodeId).arg(c->memberId);
    if (m_cb.confirm && !m_cb.confirm(text)) {
        return false;
    }
    if (!m_cb.removeConnection(id)) {
        return false;
    }
    m_states.remove(id);
    reload();
    if (m_cb.finished) {
        m_cb.finished();
    }
    return true;
}

bool ConnectionManagerPanel::restoreRemoved()
{
    if (!m_cb.restoreLastRemoved || !m_cb.restoreLastRemoved()) {
        return false;
    }
    reload();
    if (m_cb.finished) {
        m_cb.finished();
    }
    return true;
}

bool ConnectionManagerPanel::replaceSelected()
{
    const auto *c = selectedConnection();
    if (!c || !m_cb.replaceConnection || !m_cb.pickType) {
        return false;
    }
    const int id = c->id;
    const int type = m_cb.pickType();
    if (type < 0) {
        return false;
    }
    const QString text = tr("Substituir a tipologia da ligação %1 por \"%2\"? Serão descartados a geometria, os aços e as dimensões da tipologia atual (o resultado é recalculado); "
                            "serão mantidos o número da ligação, o nó, a viga, a extremidade e a barra de apoio.").arg(id).arg(ConnectionService::typeName(type));
    if (m_cb.confirm && !m_cb.confirm(text)) {
        return false;
    }
    if (!m_cb.replaceConnection(id, type)) {
        return false;
    }
    m_states.remove(id);
    reload();
    if (m_cb.finished) {
        m_cb.finished();
    }
    return true;
}

void ConnectionManagerPanel::copyRequested()
{
    if (m_cb.copyConnections) {
        m_cb.copyConnections();
    }
}

void ConnectionManagerPanel::createRequested()
{
    if (!m_cb.createConnection) {
        return;
    }
    const int id = m_cb.createConnection();
    if (id <= 0) {
        return;   // cancelado
    }
    reload();
    for (const auto &c : m_connections) {
        if (c.id == id) {
            if (m_cb.openSheet) {
                m_cb.openSheet(c, true);   // a ficha da nova ligacao abre em edicao
            }
            break;
        }
    }
}

bool ConnectionManagerPanel::undoRemoveEnabled() const
{
    return m_undoRemove && m_undoRemove->isEnabled();
}

void ConnectionManagerPanel::updateUndoRemoveButton()
{
    m_undoRemove->setEnabled(m_cb.canRestore && m_cb.canRestore());
}

bool ConnectionManagerPanel::selectConnectionId(int connectionId)
{
    for (int row = 0; row < m_visible.size(); ++row) {
        if (m_connections.at(m_visible.at(row)).id == connectionId) {
            m_table->selectRow(row);
            m_table->scrollToItem(m_table->item(row, 0));
            return true;
        }
    }
    return false;
}

void ConnectionManagerPanel::selectAllVisible()
{
    m_table->selectAll();
}

QList<int> ConnectionManagerPanel::selectedIds() const
{
    QList<int> ids;
    const auto rows = m_table->selectionModel() ? m_table->selectionModel()->selectedRows() : QModelIndexList {};
    for (const auto &index : rows) {
        if (index.row() >= 0 && index.row() < m_visible.size()) {
            ids.append(m_connections.at(m_visible.at(index.row())).id);
        }
    }
    return ids;
}

QList<int> ConnectionManagerPanel::visibleIds() const
{
    QList<int> ids;
    for (const int index : m_visible) {
        ids.append(m_connections.at(index).id);
    }
    return ids;
}

QString ConnectionManagerPanel::stateSummary(int id) const
{
    const auto it = m_states.constFind(id);
    if (it == m_states.constEnd()) {
        return QStringLiteral("○");
    }
    return ConnectionStateService::visualSymbol(ConnectionStateService::visualState(it.value()));
}

ConnectionManagerPanel::BatchReport ConnectionManagerPanel::runBatch(const QList<int> &ids, bool full)
{
    BatchReport report;
    report.total = ids.size();
    QElapsedTimer timer;
    timer.start();
    if (!m_inputsFn && m_cb.stateInputsFactory) {
        m_inputsFn = m_cb.stateInputsFactory();   // o modelo e montado uma vez para o lote
    }
    QHash<int, QString> before;
    for (const int id : ids) {
        before.insert(id, stateSummary(id));
    }
    int done = 0;
    for (const int id : ids) {
        if (m_cb.progress && !m_cb.progress(done, report.total)) {
            report.cancelled = true;   // o lote para aqui: o que ja foi calculado fica (cada estado e completo por ligacao)
            break;
        }
        const NodeConnection *connection = nullptr;
        for (const auto &c : m_connections) {
            if (c.id == id) {
                connection = &c;
                break;
            }
        }
        if (!connection) {
            continue;
        }
        // os esforcos primeiro: pedir esforcos pode rodar a analise e mudar a impressao digital da analise; o contexto do estado e montado DEPOIS (1a)
        const auto computedForces = m_cb.forces ? m_cb.forces(*connection, m_connections) : std::nullopt;
        StateInputs in = m_inputsFn ? m_inputsFn(*connection, m_connections) : StateInputs {};
        if (!in.context.lookup) {
            in.context.lookup = m_cb.modelMember;
        }
        in.forces = computedForces;
        in.withMechanical = full;
        const auto state = ConnectionStateService::compute(*connection, in);
        m_states.insert(id, state);
        if (m_cb.stateChanged) {
            m_cb.stateChanged(state);
        }
        ++done;
        ++report.processed;
    }
    if (m_cb.progress && !report.cancelled) {
        m_cb.progress(report.total, report.total);
    }
    for (const int id : ids) {
        const QString after = stateSummary(id);
        if (after != before.value(id)) {
            ++report.changed;
            const auto it = m_states.constFind(id);
            report.lines << tr("Ligação %1: %2 → %3 (%4)").arg(id).arg(before.value(id), after, it == m_states.constEnd() ? QString() : ConnectionStateService::visualWord(ConnectionStateService::visualState(it.value())));
        }
    }
    report.ms = timer.elapsed();
    m_lastReport = report;
    const QList<int> keep = selectedIds();
    rebuildTable();
    m_table->blockSignals(true);
    for (int row = 0; row < m_visible.size(); ++row) {
        if (keep.contains(m_connections.at(m_visible.at(row)).id)) {
            m_table->selectRow(row);   // ExtendedSelection acumula
        }
    }
    m_table->blockSignals(false);
    m_summary->setText(summaryText() + QStringLiteral("  |  ") + tr("Lote: %1 de %2 processada(s), %3 mudaram de estado%4 (%5 ms)").arg(report.processed).arg(report.total).arg(report.changed).arg(report.cancelled ? tr(", CANCELADO") : QString()).arg(report.ms));
    if (m_cb.finished) {
        m_cb.finished();
    }
    return report;
}

ConnectionManagerPanel::BatchReport ConnectionManagerPanel::computeFullForSelected()
{
    return runBatch(selectedIds(), true);
}

ConnectionManagerPanel::BatchReport ConnectionManagerPanel::verifySelected()
{
    return runBatch(selectedIds(), false);
}

ConnectionManagerPanel::BatchReport ConnectionManagerPanel::reverifyStale()
{
    QList<int> ids;
    for (const auto &c : m_connections) {
        const auto it = m_states.constFind(c.id);
        if (it == m_states.constEnd() || it->freshness == Freshness::Stale || it->resistance == ResistanceStatus::NotRun) {
            ids.append(c.id);
        }
    }
    return runBatch(ids, false);
}

int ConnectionManagerPanel::useModelDimensionsOnSelected()
{
    const QList<int> ids = selectedIds();
    if (ids.isEmpty() || !m_cb.applyModelDimensionsTo) {
        return 0;
    }
    if (m_cb.confirm && !m_cb.confirm(tr("Aplicar as dimensões e o aço das seções do modelo nas %1 ligação(ões) selecionada(s) que divergem? A alteração entra no desfazer.").arg(ids.size()))) {
        return -1;
    }
    const QList<int> changed = m_cb.applyModelDimensionsTo(ids);
    for (const int id : changed) {
        m_states.remove(id);   // as ligacoes mudaram: estados antigos descartados ate verificar
    }
    reload();
    if (m_cb.finished) {
        m_cb.finished();
    }
    return changed.size();
}

int ConnectionManagerPanel::removeSelectedMany()
{
    const QList<int> ids = selectedIds();
    if (ids.isEmpty() || !m_cb.removeConnections) {
        return 0;
    }
    if (m_cb.confirm && !m_cb.confirm(tr("Excluir %1 ligação(ões) selecionada(s)? \"Desfazer exclusão\" devolve o grupo com os mesmos números.").arg(ids.size()))) {
        return -1;
    }
    const int removed = m_cb.removeConnections(ids);
    for (const int id : ids) {
        m_states.remove(id);
    }
    reload();
    if (m_cb.finished) {
        m_cb.finished();
    }
    return removed;
}

QString ConnectionManagerPanel::copyMemorialOfSelected()
{
    QStringList parts;
    for (const int id : selectedIds()) {
        for (const auto &c : m_connections) {
            if (c.id == id && m_cb.memorial) {
                const auto it = m_states.constFind(id);
                parts << m_cb.memorial(c, it == m_states.constEnd() ? ConnectionState {} : it.value());
            }
        }
    }
    const QString text = parts.join(QStringLiteral("\n\n----------------------------------------\n\n"));
    QApplication::clipboard()->setText(text);
    return text;
}

void ConnectionManagerPanel::goToSelected()
{
    if (const auto *c = selectedConnection(); c && m_cb.focus) {
        m_cb.focus(*c);
    }
}

void ConnectionManagerPanel::openSelected()
{
    if (const auto *c = selectedConnection(); c && m_cb.openDialog) {
        m_cb.openDialog(*c);
    }
}

int ConnectionManagerPanel::applyModelDimensionsToAll()
{
    const int changed = m_cb.applyModelDimensions ? m_cb.applyModelDimensions() : 0;
    reload();   // as ligacoes mudaram: os estados antigos aparecem como desatualizados ate "Verificar todas"
    if (m_cb.finished) {
        m_cb.finished();
    }
    return changed;
}

} // namespace Structura::UI
