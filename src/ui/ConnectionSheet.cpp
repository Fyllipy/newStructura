#include "ConnectionSheet.h"

#include "app/services/ConnectionCatalog.h"
#include "app/services/MaterialLibrary.h"
#include "ConnectionPreview.h"
#include "MechanicalCurveWidget.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTabWidget>
#include <QSplitter>
#include <QToolButton>
#include <QMenu>
#include "ConnectionChecksTable.h"
#include <QTimer>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace Structura::UI {

using namespace Structura::App::Services;
namespace D = Structura::Design::Connections;

namespace {

/// A roda do mouse so altera o campo com foco (P2): sem foco, rola a ficha.
class WheelSpin final : public QDoubleSpinBox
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

class WheelCombo final : public QComboBox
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

QString number(double v)
{
    return QString::number(v, 'f', std::abs(v - std::round(v)) < 1e-9 ? 0 : 2).replace(QLatin1Char('.'), QLatin1Char(','));
}

} // namespace

ConnectionSheet::ConnectionSheet(Callbacks callbacks, QWidget *parent)
    : QWidget(parent)
    , m_cb(std::move(callbacks))
{
    setObjectName(QStringLiteral("connectionSheet"));
    buildUi();
}

void ConnectionSheet::modelMayHaveChanged()
{
    if (m_editing && !m_modelChanged) {
        m_watch->start();   // reinicia: avisos em rajada viram uma unica checagem (a montagem do contexto custa)
    }
}

void ConnectionSheet::buildUi()
{
    m_watch = new QTimer(this);   // so debounce do aviso do programa: NAO ha verificacao periodica
    m_watch->setSingleShot(true);
    m_watch->setInterval(250);
    connect(m_watch, &QTimer::timeout, this, [this]() {
        if (m_editing && !m_modelChanged) {
            checkModelChanged();
        }
    });
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    // A2: cabecalho = [◂ Gerenciador] titulo + linha de contexto + chips de Resistencia e Ao requerido + ◂ anterior / proxima ▸
    auto *headerRow = new QHBoxLayout;
    m_backButton = new QPushButton(tr("◂ Gerenciador"));
    m_backButton->setToolTip(tr("Volta à lista de ligações. Se houver rascunho alterado, pergunta antes de descartá-lo."));
    auto *titleBox = new QVBoxLayout;
    m_title = new QLabel;
    m_title->setStyleSheet(QStringLiteral("font-weight:700; font-size:12pt;"));
    m_subtitle = new QLabel;
    m_subtitle->setStyleSheet(QStringLiteral("color:#5a6472;"));
    titleBox->addWidget(m_title);
    titleBox->addWidget(m_subtitle);
    m_chipResistance = new QLabel;
    m_chipResistance->setObjectName(QStringLiteral("chipResistance"));
    m_chipRequirement = new QLabel;
    m_chipRequirement->setObjectName(QStringLiteral("chipRequirement"));
    m_prevButton = new QPushButton(tr("◂ Anterior"));
    m_nextButton = new QPushButton(tr("Próxima ▸"));
    m_prevButton->setToolTip(tr("Ligação anterior, na ordem da tabela do gerenciador (com o filtro e a busca atuais)."));
    m_nextButton->setToolTip(tr("Próxima ligação, na ordem da tabela do gerenciador (com o filtro e a busca atuais)."));
    for (auto *label : {m_subtitle, m_title}) {
        label->setWordWrap(true);   // textos longos quebram linha; o cabecalho nunca alarga a ficha
    }
    for (auto *chip : {m_chipResistance, m_chipRequirement}) {
        chip->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);   // chip pequeno, nao barra de largura total
    }
    headerRow->addWidget(m_backButton);
    headerRow->addLayout(titleBox, 1);
    headerRow->addWidget(m_prevButton);
    headerRow->addWidget(m_nextButton);
    root->addLayout(headerRow);
    auto *chipsRow = new QHBoxLayout;
    chipsRow->addWidget(m_chipResistance);
    chipsRow->addWidget(m_chipRequirement);
    chipsRow->addStretch(1);
    root->addLayout(chipsRow);
    m_header = new QLabel;   // linha de edicao/rascunho (o titulo e o contexto ficam no cabecalho acima)
    m_header->setWordWrap(true);
    m_header->setStyleSheet(QStringLiteral("font-weight:700; color:#7a4b00;"));
    root->addWidget(m_header);
    m_presumed = new QLabel;
    m_presumed->setWordWrap(true);
    m_presumed->setObjectName(QStringLiteral("presumedWarning"));
    m_presumed->setStyleSheet(QStringLiteral("QLabel { color:#7a4b00; background:#fff6e0; border-left:4px solid #e0a100; padding:4px 8px; }"));
    m_presumed->hide();
    root->addWidget(m_presumed);
    connect(m_backButton, &QPushButton::clicked, this, [this]() { goBack(); });
    connect(m_prevButton, &QPushButton::clicked, this, [this]() { navigate(-1); });
    connect(m_nextButton, &QPushButton::clicked, this, [this]() { navigate(1); });

    m_banner = new QLabel;
    m_banner->setWordWrap(true);
    m_banner->setStyleSheet(QStringLiteral("QLabel { background:#fff4e5; border:1px solid #e0a040; border-radius:4px; padding:6px; color:#7a4b00; font-weight:600; }"));
    m_banner->hide();
    root->addWidget(m_banner);
    auto *bannerButtons = new QHBoxLayout;
    m_reload = new QPushButton(tr("Recarregar do modelo (descarta o rascunho)"));
    m_keepOld = new QPushButton(tr("Continuar com o rascunho sobre o modelo atual"));
    m_reload->hide();
    m_keepOld->hide();
    bannerButtons->addWidget(m_reload);
    bannerButtons->addWidget(m_keepOld);
    bannerButtons->addStretch(1);
    root->addLayout(bannerButtons);

    m_tabs = new QTabWidget;
    auto readOnly = [](QTextEdit *edit) {
        edit->setReadOnly(true);
        edit->setLineWrapMode(QTextEdit::WidgetWidth);
        return edit;
    };
    m_overview = readOnly(new QTextEdit);
    m_mechanical = readOnly(new QTextEdit);
    m_verifications = readOnly(new QTextEdit);
    m_classification = readOnly(new QTextEdit);
    m_geometryPage = new QWidget;
    auto *geometryLayout = new QVBoxLayout(m_geometryPage);
    geometryLayout->setContentsMargins(0, 0, 0, 0);
    // A3: campos a esquerda, desenho dimensionado a direita, tabela de verificacoes (ordenada pela razao) embaixo
    auto *geoVertical = new QSplitter(Qt::Vertical);
    auto *geoHorizontal = new QSplitter(Qt::Horizontal);
    auto *leftHost = new QWidget;
    auto *leftLayout = new QVBoxLayout(leftHost);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    m_geometryText = readOnly(new QTextEdit);
    leftLayout->addWidget(m_geometryText);
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFrameShape(QFrame::NoFrame);
    m_editor = new QWidget;
    m_editorForm = new QFormLayout(m_editor);
    m_editorForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_editorForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    scroll->setWidget(m_editor);
    scroll->hide();
    leftLayout->addWidget(scroll);
    m_editor->setProperty("scroll", QVariant::fromValue<QObject *>(scroll));
    auto *rightHost = new QWidget;
    auto *rightLayout = new QVBoxLayout(rightHost);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    m_geoPreview = new ConnectionPreview;
    m_fillDefaults = new QPushButton(tr("Preencher com o valor padrão para eu revisar"));
    m_fillDefaults->setToolTip(tr("Dados ausentes: preenche SÓ as chaves que faltam com o valor padrão da tipologia e marca cada uma como \"padrão (revisar)\". Nada é preenchido sozinho."));
    m_fillDefaults->hide();
    connect(m_fillDefaults, &QPushButton::clicked, this, [this]() { ensureDraft(); fillMissingWithDefaults(); });
    m_dimensions = new QLabel;
    m_dimensions->setObjectName(QStringLiteral("dimensionsLegend"));
    m_dimensions->setWordWrap(true);
    m_dimensions->setStyleSheet(QStringLiteral("color:#404a58; font-size:9pt;"));
    rightLayout->addWidget(m_fillDefaults);
    rightLayout->addWidget(m_geoPreview, 1);
    rightLayout->addWidget(m_dimensions);
    geoHorizontal->addWidget(leftHost);
    geoHorizontal->addWidget(rightHost);
    geoHorizontal->setStretchFactor(0, 3);
    geoHorizontal->setStretchFactor(1, 2);
    m_checksGeo = new ConnectionChecksTable;
    m_checksGeo->setObjectName(QStringLiteral("geometryChecksTable"));
    m_checksGeo->setMinimumHeight(160);   // altura util: nao 2 a 3 linhas
    geoVertical->addWidget(geoHorizontal);
    geoVertical->addWidget(m_checksGeo);
    geoVertical->setStretchFactor(0, 3);
    geoVertical->setStretchFactor(1, 2);
    geometryLayout->addWidget(geoVertical);
    auto *overviewPage = new QWidget;
    auto *overviewLayout = new QHBoxLayout(overviewPage);
    overviewLayout->setContentsMargins(0, 0, 0, 0);
    m_preview = new ConnectionPreview;
    overviewLayout->addWidget(m_preview, 1);
    overviewLayout->addWidget(m_overview, 1);
    m_tabs->addTab(overviewPage, tr("Visão geral"));
    m_tabs->addTab(m_geometryPage, tr("Geometria"));
    auto *mechanicalPage = new QWidget;
    auto *mechanicalLayout = new QVBoxLayout(mechanicalPage);
    mechanicalLayout->setContentsMargins(0, 0, 0, 0);
    m_chart = new MechanicalCurveWidget(mechanicalPage);
    mechanicalLayout->addWidget(m_chart, 2);
    mechanicalLayout->addWidget(m_mechanical, 1);
    m_tabs->addTab(mechanicalPage, tr("Resposta mecânica"));
    {
        auto *verifPage = new QWidget;
        auto *verifLayout = new QVBoxLayout(verifPage);
        verifLayout->setContentsMargins(0, 0, 0, 0);
        m_checksVerif = new ConnectionChecksTable;
        verifLayout->addWidget(m_checksVerif, 1);
        m_memorialToggle = new QPushButton(tr("▸ Memorial completo"));
        m_memorialToggle->setCheckable(true);
        m_memorialToggle->setToolTip(tr("Mostra o memorial de cálculo completo (o mesmo texto de \"Copiar memorial\")."));
        verifLayout->addWidget(m_memorialToggle);
        verifLayout->addWidget(m_verifications, 1);
        m_verifications->hide();
        connect(m_memorialToggle, &QPushButton::toggled, this, [this](bool on) { setMemorialExpanded(on); });
        m_tabs->addTab(verifPage, tr("Verificações"));
    }
    m_tabs->addTab(m_classification, tr("Classificação"));
    {
        auto *historyPage = new QLabel(tr("O histórico de alterações da ligação estará disponível na Fase 4."));
        historyPage->setAlignment(Qt::AlignCenter);
        const int history = m_tabs->addTab(historyPage, tr("Histórico"));
        m_tabs->setTabEnabled(history, false);
        m_tabs->setTabToolTip(history, tr("disponível na Fase 4"));
    }
    root->addWidget(m_tabs, 1);

    // rodape FIXO (fora das abas, sempre visivel): Editar / Aplicar / Reverter / Desfazer; as demais acoes em "Mais"
    auto *footer = new QHBoxLayout;
    m_edit = new QPushButton(tr("Editar"));
    m_apply = new QPushButton(tr("Aplicar"));
    m_revert = new QPushButton(tr("Reverter"));
    m_undoButton = new QPushButton(tr("Desfazer"));
    m_support = new QPushButton(tr("Barra de apoio…"));
    m_propose = new QPushButton(tr("Propor mais leve que atende"));
    m_useModel = new QPushButton(tr("Usar as dimensões do modelo"));
    m_goTo = new QPushButton(tr("Ir para a viga"));
    m_copy = new QPushButton(tr("Copiar memorial"));
    for (auto *b : {m_edit, m_apply, m_revert, m_undoButton}) {
        footer->addWidget(b);
    }
    footer->addStretch(1);
    auto *more = new QPushButton(tr("Mais ▾"));
    auto *moreMenu = new QMenu(more);
    const QList<QPushButton *> secondary {m_support, m_useModel, m_propose, m_goTo, m_copy};
    QList<QPair<QPushButton *, QAction *>> moreActions;
    for (auto *b : secondary) {
        b->setParent(this);
        b->hide();
        moreActions.append({b, moreMenu->addAction(b->text(), this, [b]() { b->click(); })});
    }
    connect(moreMenu, &QMenu::aboutToShow, this, [moreActions]() {
        for (const auto &pair : moreActions) {
            pair.second->setEnabled(pair.first->isEnabled());
            pair.second->setToolTip(pair.first->toolTip());
        }
    });
    more->setMenu(moreMenu);
    footer->addWidget(more);
    for (auto *b : {m_edit, m_apply, m_revert, m_undoButton, m_support, m_useModel, m_propose, m_goTo, m_copy}) {
        b->setStyleSheet(QStringLiteral("QPushButton:disabled { background: #d5dbe2; color: #7b8794; border: 1px dashed #9aa5b1; }"));
    }
    root->addLayout(footer);

    connect(m_edit, &QPushButton::clicked, this, [this]() { beginEdit(); });
    connect(m_apply, &QPushButton::clicked, this, [this]() { applyEdit(); });
    connect(m_revert, &QPushButton::clicked, this, [this]() { revertEdit(); });
    connect(m_undoButton, &QPushButton::clicked, this, [this]() { undo(); });
    connect(m_support, &QPushButton::clicked, this, [this]() { chooseSupport(); });
    connect(m_useModel, &QPushButton::clicked, this, [this]() { useModelDimensions(); });
    connect(m_propose, &QPushButton::clicked, this, [this]() { proposeLighter(); });
    connect(m_goTo, &QPushButton::clicked, this, [this]() {
        if (m_cb.focus) {
            m_cb.focus(m_base);
        }
    });
    connect(m_copy, &QPushButton::clicked, this, [this]() { QApplication::clipboard()->setText(memorial()); });
    connect(m_reload, &QPushButton::clicked, this, [this]() { reloadFromModel(); });
    connect(m_keepOld, &QPushButton::clicked, this, [this]() { keepDraftOnCurrentModel(); });
    m_review = new QPushButton(tr("Conferi o novo estado: liberar Aplicar"));
    m_review->hide();
    bannerButtons->addWidget(m_review);
    connect(m_review, &QPushButton::clicked, this, [this]() { confirmReview(); });
    refresh();
}

QStringList ConnectionSheet::tabTitles() const
{
    QStringList titles;
    for (int i = 0; i < m_tabs->count(); ++i) {
        titles << m_tabs->tabText(i);
    }
    return titles;
}

void ConnectionSheet::showConnection(const NodeConnection &connection)
{
    m_base = connection;
    m_draft = connection;
    m_editing = false;
    m_modelChanged = false;
    m_oldVersion = false;
    m_reviewPending = false;
    m_undo.clear();
    refresh();
    rebuildEditor();
}

StateInputs ConnectionSheet::inputs(const NodeConnection &c) const
{
    StateInputs in = m_cb.stateInputs ? m_cb.stateInputs(c) : StateInputs {};
    if (!in.context.lookup) {
        in.context.lookup = m_cb.modelMember;
    }
    return in;
}

void ConnectionSheet::refresh()
{
    const NodeConnection &c = current();
    m_forces = m_cb.forces ? m_cb.forces(c) : std::nullopt;
    StateInputs in = inputs(c);
    in.forces = m_forces;
    in.withMechanical = true;
    m_state = ConnectionStateService::compute(c, in);
    m_evaluation = ConnectionService::evaluate(c, m_forces.value_or(ConnectionService::Forces {}), in.context.lookup);

    m_header->setText(m_editing ? tr("EDIÇÃO (rascunho): nada vale até Aplicar") : QString());
    m_header->setVisible(m_editing);
    m_title->setText(titleText());
    m_subtitle->setText(subtitleText());
    {
        using VS = ConnectionStateService::VisualState;
        auto paint = [](QLabel *label, const QString &text, VS visual) {
            label->setText(text);
            label->setStyleSheet(QStringLiteral("QLabel { background:%1; color:white; border-radius:9px; padding:3px 10px; font-weight:600; }").arg(ConnectionStateService::visualColorHex(visual)));
        };
        VS resistance = VS::NotCalculated;
        switch (m_state.resistance) {
        case ResistanceStatus::Passes: resistance = VS::Meets; break;
        case ResistanceStatus::Fails: resistance = VS::Fails; break;
        case ResistanceStatus::Unverifiable: resistance = VS::Unverifiable; break;
        case ResistanceStatus::NotRun: break;
        }
        VS requirement = VS::NotCalculated;
        switch (m_state.requirement) {
        case RequirementStatus::Meets:
        case RequirementStatus::NotApplicable: requirement = VS::Meets; break;
        case RequirementStatus::DoesNotMeet: requirement = VS::Attention; break;
        case RequirementStatus::Indeterminate: requirement = VS::Indeterminate; break;
        case RequirementStatus::NotAssessed: break;
        }
        paint(m_chipResistance, resistanceChipText(), resistance);
        paint(m_chipRequirement, requirementChipText(), requirement);
        m_prevButton->setEnabled(canNavigate(-1));
        m_nextButton->setEnabled(canNavigate(1));
        m_backButton->setEnabled(static_cast<bool>(m_cb.back));
    }
    m_overview->setPlainText(overviewText());
    m_geometryText->setPlainText(geometryText());
    m_mechanical->setPlainText(mechanicalText());
    m_verifications->setPlainText(verificationsText());
    m_classification->setPlainText(classificationText());

    // desenho esquematico: o mesmo do dialogo; perfil incompativel nao e desenhado como viga I (o aviso toma o lugar)
    // grafico M-teta: as duas respostas (cada sentido com o seu modelo; nada e espelhado); sem E, os dois ficam indisponiveis
    {
        const double young = in.youngMPa;
        if (young > 0.0) {
            const auto both = ConnectionMechanicalResponseService::evaluateBoth(c, young, 40);
            m_chart->setDual(MechanicalCurveWidget::seriesOf(both.positive), MechanicalCurveWidget::seriesOf(both.negative));
        } else {
            MechanicalCurveWidget::Series none;
            none.message = tr("módulo de elasticidade do aço da viga não informado");
            m_chart->setDual(none, none);
        }
    }
    m_preview->setConnection(c, m_evaluation.maxRatio);
    m_geoPreview->setConnection(c, m_evaluation.maxRatio);   // A3: o desenho acompanha o rascunho
    m_checksVerif->setChecks(m_evaluation.checks);
    m_checksGeo->setChecks(m_evaluation.checks);
    m_dimensions->setText(dimensionsText());
    QString notice;
    for (const auto &check : m_evaluation.checks) {
        if (check.name == "Perfil incompatível com a tipologia") {
            notice = tr("Desenho indisponível: o perfil da barra não é compatível com esta tipologia.\n\n%1").arg(QString::fromStdString(check.reason));
            break;
        }
    }
    m_preview->setNotice(notice);
    m_geoPreview->setNotice(notice);
    m_useModel->setEnabled(m_editing && !m_oldVersion && hasModelDivergence());
    m_fillDefaults->setVisible(!missingRequiredKeys().isEmpty());
    m_presumed->setText(presumedWarningText());
    m_presumed->setVisible(!m_presumed->text().isEmpty());
    m_edit->setEnabled(!m_editing);
    m_apply->setEnabled(applyEnabled());
    m_revert->setEnabled(m_editing);
    m_undoButton->setEnabled(m_editing && canUndo());
    m_support->setEnabled(m_editing && static_cast<bool>(m_cb.chooseSupport));
    m_propose->setEnabled(proposalAvailable());
    m_propose->setToolTip(!m_editing ? tr("Disponível na edição.") : proposalAvailable() ? tr("Procura a combinação mais leve que atende aos esforços.") : tr("Indisponível: a ligação está NÃO VERIFICÁVEL (%1).").arg(ConnectionService::unverifiableCategory(m_evaluation)));
    m_reload->setVisible(m_modelChanged);
    m_keepOld->setVisible(m_modelChanged && canKeepDraft());
    m_review->setVisible(m_reviewPending);
    m_banner->setVisible(m_modelChanged || m_reviewPending);
    if (m_modelChanged) {
        m_banner->setText(tr("O modelo mudou durante a edição (seção, material, aço, comprimento, esforços, declarações ou outra ligação do nó). Aplicar está bloqueado; nada foi gravado."));
    } else if (m_reviewPending) {
        m_banner->setText(reviewText());
    }
}

QString ConnectionSheet::overviewText() const
{
    const NodeConnection &c = current();
    QStringList lines;
    lines << tr("%1 — nó %2, viga %3 (%4)").arg(ConnectionService::typeName(c.type)).arg(c.nodeId).arg(c.memberId).arg(c.atEnd ? tr("extremidade final") : tr("extremidade inicial"));
    lines << ConnectionService::describe(c);
    if (m_forces) {
        lines << tr("Esforços de cálculo: V = %1 kN, N = %2 kN, M = %3 kN·m").arg(m_forces->shear / 1000.0, 0, 'f', 1).arg(m_forces->axial / 1000.0, 0, 'f', 1).arg(m_forces->moment / 1.0e6, 0, 'f', 1);
    } else {
        lines << tr("Esforços de cálculo: indisponíveis (rode a análise)");
    }
    lines << ConnectionService::partsText(m_evaluation);
    lines << tr("Resistência: %1").arg(ConnectionStateService::resistanceText(m_state));
    lines << tr("Requerido: %1").arg(ConnectionStateService::requirementText(m_state));
    lines << tr("Resposta mecânica: %1").arg(ConnectionStateService::mechanicalText(m_state));
    lines << tr("Situação geral: %1").arg(ConnectionStateService::overallText(m_state));
    if (!m_state.cause.isEmpty()) {
        lines << tr("Causa: %1").arg(m_state.cause);
    }
    return lines.join(QLatin1Char('\n'));
}

QString ConnectionSheet::geometryText() const
{
    const NodeConnection &c = current();
    QStringList lines;
    if (ConnectionService::usesBolts(c.type)) {
        lines << tr("Parafuso: %1").arg(c.grade);
    }
    for (const auto &def : ConnectionService::fields(c.type)) {
        if (!def.options.isEmpty()) {
            const int index = std::clamp(static_cast<int>(c.values.value(def.key, 0.0) + 0.5), 0, static_cast<int>(def.options.size()) - 1);
            lines << QStringLiteral("%1: %2").arg(def.label, def.options.at(index));
            continue;
        }
        QString line = QStringLiteral("%1: %2 %3").arg(def.label, number(c.values.value(def.key, def.min)), def.suffix);
        if (const auto fromModel = ConnectionService::modelDimension(c, def.key, m_cb.modelMember)) {
            const double stored = c.values.value(def.key);
            const bool same = std::abs(stored - fromModel->model) <= std::max(0.05, 0.005 * std::abs(fromModel->model));
            line += same ? tr("  — do modelo") : tr("  — modelo: %1 %2 (DIVERGE)").arg(number(fromModel->model), fromModel->unit);
        }
        lines << line;
    }
    return lines.join(QLatin1Char('\n'));
}

QString ConnectionSheet::mechanicalText() const
{
    QStringList lines;
    lines << tr("Resposta mecânica: %1").arg(ConnectionStateService::mechanicalText(m_state));
    if (m_state.mjRdKnm > 0.0) {
        lines << tr("Mj,Rd = %1 kN·m").arg(number(m_state.mjRdKnm));
    }
    if (!m_state.mechanicalNote.isEmpty()) {
        lines << m_state.mechanicalNote;
    }
    return lines.join(QLatin1Char('\n'));
}

QString ConnectionSheet::chartStatusText(bool positive) const
{
    return m_chart ? (positive ? m_chart->accessibleDescription() : m_chart->accessibleName()) : QString();
}

QString ConnectionSheet::verificationsText() const
{
    return ConnectionService::memorialText(current(), m_forces, m_evaluation, ConnectionStateService::requirementVerdict(m_state));
}

QString ConnectionSheet::classificationText() const
{
    QStringList lines;
    lines << tr("Comportamento requerido: %1").arg(ConnectionStateService::requirementText(m_state));
    lines << tr("Classe da ligação — sentido positivo: %1; sentido negativo: %2").arg(m_state.positiveClass.isEmpty() ? tr("não classificada") : m_state.positiveClass, m_state.negativeClass.isEmpty() ? tr("não classificada") : m_state.negativeClass);
    if (!m_state.requirementSummary.isEmpty()) {
        lines << m_state.requirementSummary;
    }
    return lines.join(QLatin1Char('\n'));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- edicao

void ConnectionSheet::ensureDraft()
{
    if (m_editing) {
        return;
    }
    m_draft = m_base;
    m_editing = true;
    m_modelChanged = false;
    m_oldVersion = false;
    m_reviewPending = false;
    m_undo.clear();
    m_baselineFingerprint = ConnectionStateService::fingerprint(m_base, inputs(m_base).context);
    refresh();
}

int ConnectionSheet::editableFieldCount() const
{
    int n = 0;
    for (auto it = m_fieldBoxes.constBegin(); it != m_fieldBoxes.constEnd(); ++it) {
        n += it.value()->isEnabled() ? 1 : 0;
    }
    return n;
}

bool ConnectionSheet::editField(const QString &key, double value)
{
    auto *box = m_fieldBoxes.value(key, nullptr);
    if (!box || !box->isEnabled()) {
        return false;
    }
    box->setValue(value);   // dispara o mesmo caminho do usuario (valueChanged)
    return true;
}

void ConnectionSheet::beginEdit()
{
    if (m_editing) {
        return;
    }
    m_draft = m_base;
    m_editing = true;
    m_modelChanged = false;
    m_oldVersion = false;
    m_reviewPending = false;
    m_undo.clear();
    m_baselineFingerprint = ConnectionStateService::fingerprint(m_base, inputs(m_base).context);
    refresh();
    rebuildEditor();
}

bool ConnectionSheet::isFieldLocked(const QString &key) const
{
    const NodeConnection &c = current();
    const auto fromModel = ConnectionService::modelDimension(c, key, m_cb.modelMember);
    if (!fromModel) {
        return false;
    }
    return std::abs(c.values.value(key) - fromModel->model) <= std::max(0.05, 0.005 * std::abs(fromModel->model));
}

void ConnectionSheet::pushUndo()
{
    m_undo.push_back(m_draft);
    if (m_undo.size() > 100) {
        m_undo.erase(m_undo.begin());
    }
}

void ConnectionSheet::setDraftValue(const QString &key, double value)
{
    if (!m_editing || m_oldVersion || isFieldLocked(key)) {
        return;
    }
    if (std::abs(m_draft.values.value(key) - value) < 1e-12 && m_draft.values.contains(key)) {
        return;
    }
    pushUndo();
    m_draft.values[key] = value;
    m_draft.values.remove(QStringLiteral("pad_") + key);   // o usuario revisou o campo: deixa de ser "padrao (revisar)"
    m_draft.verified = false;
    refresh();
}

bool ConnectionSheet::undo()
{
    if (!m_editing || m_undo.empty()) {
        return false;
    }
    m_draft = m_undo.back();
    m_undo.pop_back();
    refresh();
    rebuildEditor();
    return true;
}

void ConnectionSheet::revertEdit()
{
    if (!m_editing) {
        return;
    }
    m_draft = m_base;
    m_undo.clear();
    refresh();
    rebuildEditor();
}

bool ConnectionSheet::checkModelChanged()
{
    if (!m_editing || m_oldVersion) {
        return m_modelChanged;
    }
    const QString now = ConnectionStateService::fingerprint(m_base, inputs(m_base).context);
    const bool changed = now != m_baselineFingerprint;
    if (changed != m_modelChanged) {
        m_modelChanged = changed;
        refresh();
    }
    return m_modelChanged;
}

QStringList ConnectionSheet::editorGroupTitles() const
{
    QStringList titles;
    for (const auto *toggle : m_editor->findChildren<QToolButton *>(QStringLiteral("groupToggle"))) {
        titles << toggle->property("groupTitle").toString();
    }
    return titles;
}

void ConnectionSheet::setEditorGroupCollapsed(const QString &title, bool collapsed)
{
    for (auto *toggle : m_editor->findChildren<QToolButton *>(QStringLiteral("groupToggle"))) {
        if (toggle->property("groupTitle").toString() == title) {
            toggle->setChecked(!collapsed);
        }
    }
}

QString ConnectionSheet::presumedWarningText() const
{
    return ConnectionService::presumedWarnings(current()).join(QLatin1Char(10));
}

QStringList ConnectionSheet::missingRequiredKeys() const
{
    return ConnectionService::requiredMissingKeys(current(), m_cb.modelMember ? m_cb.modelMember : ConnectionService::withoutModel());
}

QStringList ConnectionSheet::pendingDefaultKeys() const
{
    return ConnectionService::pendingDefaultKeys(current());
}

bool ConnectionSheet::fillMissingWithDefaults()
{
    if (!m_editing || m_oldVersion || missingRequiredKeys().isEmpty()) {
        return false;
    }
    pushUndo();
    NodeConnection copy = m_draft;
    const QStringList filled = ConnectionService::fillMissingWithDefaults(copy, m_cb.modelMember ? m_cb.modelMember : ConnectionService::withoutModel());
    if (filled.isEmpty()) {
        m_undo.pop_back();
        return false;
    }
    m_draft = copy;
    refresh();
    rebuildEditor();
    return true;
}

QStringList ConnectionSheet::divergentFieldKeys() const
{
    QStringList keys;
    NodeConnection copy = current();
    const auto lookup = m_cb.modelMember;
    if (!lookup) {
        return keys;
    }
    ConnectionService::applyModelDimensions(copy, lookup);
    for (auto it = copy.values.constBegin(); it != copy.values.constEnd(); ++it) {
        if (std::abs(it.value() - current().values.value(it.key(), it.value())) > 1e-6) {
            keys << it.key();
        }
    }
    return keys;
}

QString ConnectionSheet::dimensionsText() const
{
    const NodeConnection &c = current();
    QStringList parts;
    for (const auto &def : ConnectionService::fields(c.type)) {
        if (def.suffix.trimmed() == QStringLiteral("mm") && c.values.contains(def.key)) {
            parts << QStringLiteral("%1 = %2 mm").arg(def.label.section(QLatin1Char('('), 0, 0).trimmed()).arg(c.values.value(def.key), 0, 'f', def.decimals);
        }
    }
    return parts.isEmpty() ? QString() : tr("Dimensões do desenho: ") + parts.join(QStringLiteral(" · "));
}

QStringList ConnectionSheet::footerButtonTexts() const
{
    return {m_edit->text(), m_apply->text(), m_revert->text(), m_undoButton->text()};
}

void ConnectionSheet::setMemorialExpanded(bool expanded)
{
    m_verifications->setVisible(expanded);
    m_memorialToggle->blockSignals(true);
    m_memorialToggle->setChecked(expanded);
    m_memorialToggle->blockSignals(false);
    m_memorialToggle->setText(expanded ? tr("▾ Memorial completo") : tr("▸ Memorial completo"));
}

bool ConnectionSheet::memorialExpanded() const
{
    return m_verifications->isVisibleTo(m_memorialToggle->parentWidget());
}

QString ConnectionSheet::titleText() const
{
    return tr("Ligação %1 — %2").arg(m_base.id).arg(ConnectionService::typeName(current().type));
}

QString ConnectionSheet::subtitleText() const
{
    const NodeConnection &c = current();
    const int support = static_cast<int>(c.values.value(QStringLiteral("supMember"), 0.0) + 0.5);
    const QString required = m_state.requiredKind.isEmpty() ? tr("não avaliado") : m_state.requiredKind;
    return tr("nó %1 · viga %2 → %3 · requerido: %4").arg(c.nodeId).arg(c.memberId).arg(support > 0 ? tr("apoio %1").arg(support) : tr("sem apoio")).arg(required);
}

QString ConnectionSheet::resistanceChipText() const
{
    return tr("Resistência: %1").arg(ConnectionStateService::resistanceText(m_state));
}

QString ConnectionSheet::requirementChipText() const
{
    return tr("Ao requerido: %1").arg(ConnectionStateService::requirementText(m_state));
}

bool ConnectionSheet::historyTabEnabled() const
{
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (m_tabs->tabText(i) == tr("Histórico")) {
            return m_tabs->isTabEnabled(i);
        }
    }
    return false;
}

bool ConnectionSheet::canNavigate(int direction) const
{
    return m_cb.neighbour && m_cb.openConnection && m_cb.neighbour(m_base.id, direction) > 0;
}

bool ConnectionSheet::askDiscard()
{
    if (!hasUnsavedDraft()) {
        return true;
    }
    const QString text = tr("Há rascunho alterado e não aplicado na ficha da ligação %1. Descartar o rascunho e continuar?").arg(m_base.id);
    if (!m_cb.confirm || !m_cb.confirm(text)) {
        return false;
    }
    revertEdit();
    return true;
}

bool ConnectionSheet::goBack()
{
    if (!m_cb.back || !askDiscard()) {
        return false;
    }
    m_cb.back();
    return true;
}

bool ConnectionSheet::navigate(int direction)
{
    if (!canNavigate(direction) || !askDiscard()) {
        return false;
    }
    m_cb.openConnection(m_cb.neighbour(m_base.id, direction));
    return true;
}

bool ConnectionSheet::confirmDiscard(const QList<ConnectionSheet *> &sheets, const std::function<bool(const QString &)> &ask)
{
    QStringList ids;
    for (const ConnectionSheet *sheet : sheets) {
        if (sheet && sheet->hasUnsavedDraft()) {
            ids << QString::number(sheet->m_base.id);
        }
    }
    if (ids.isEmpty()) {
        return true;
    }
    return ask(tr("Há rascunho alterado e não aplicado na ficha da(s) ligação(ões) %1. Descartar o rascunho e continuar?").arg(ids.join(QStringLiteral(", "))));
}

bool ConnectionSheet::isModified() const
{
    return m_editing && (m_draft.values != m_base.values || m_draft.grade != m_base.grade);
}

bool ConnectionSheet::applyEnabled() const
{
    return m_editing && isModified() && !m_modelChanged && !m_oldVersion && !m_reviewPending;
}

bool ConnectionSheet::applyEdit()
{
    if (!m_editing) {
        return false;
    }
    checkModelChanged();   // nenhuma gravacao sobre um modelo que mudou
    if (!applyEnabled()) {
        return false;
    }
    NodeConnection result = m_draft;
    result.eta = m_state.resistance == ResistanceStatus::Passes || m_state.resistance == ResistanceStatus::Fails ? m_state.eta : m_evaluation.maxRatio;
    result.governing = m_evaluation.governing;
    result.verified = m_forces.has_value();
    if (m_cb.apply) {
        m_cb.apply(result);   // MESMO id: a ligacao e atualizada, nunca recriada
    }
    m_base = result;
    m_draft = result;
    m_editing = false;
    m_undo.clear();
    refresh();
    rebuildEditor();
    emit applied(result.id);
    return true;
}

void ConnectionSheet::reloadFromModel()
{
    if (m_cb.reload) {
        if (const auto fresh = m_cb.reload(m_base.id)) {
            m_base = *fresh;
        }
    }
    m_draft = m_base;
    m_editing = false;
    m_modelChanged = false;
    m_oldVersion = false;
    m_reviewPending = false;
    m_undo.clear();
    refresh();
    rebuildEditor();
}

bool ConnectionSheet::canKeepDraft() const
{
    return m_editing && static_cast<bool>(m_cb.forces) && static_cast<bool>(m_cb.stateInputs);
}

void ConnectionSheet::keepDraftOnCurrentModel()
{
    if (!canKeepDraft() || !m_modelChanged) {
        return;
    }
    // reavalia o RASCUNHO com o modelo de agora (secoes, aco, esforcos, outras ligacoes do no) e novo ponto de referencia; Aplicar so apos a conferencia
    m_baselineFingerprint = ConnectionStateService::fingerprint(m_base, inputs(m_base).context);
    m_modelChanged = false;
    m_reviewPending = true;
    refresh();
    rebuildEditor();
}

void ConnectionSheet::confirmReview()
{
    if (!m_reviewPending) {
        return;
    }
    m_reviewPending = false;
    refresh();
}

QString ConnectionSheet::reviewText() const
{
    return tr("O modelo mudou e o rascunho foi REAVALIADO com o modelo atual. Novo estado: %1 | Requerido: %2. Confira e libere Aplicar.").arg(ConnectionStateService::resistanceText(m_state), ConnectionStateService::requirementText(m_state));
}

bool ConnectionSheet::oneRowAvailable() const
{
    return m_editing && !m_oldVersion && m_draft.type == NodeConnection::kEndPlate && m_draft.values.value(QStringLiteral("tRows"), 2.0) >= 1.5;
}

QString ConnectionSheet::oneRowNotice() const
{
    const int rows = static_cast<int>(m_draft.values.value(QStringLiteral("tRows"), 2.0) + 0.5);
    return tr("Limite da verificação NBR da mesa do pilar: o efeito de alavanca (NBR 8800:2024, 6.3.5.4) só está liberado para 1 fileira tracionada. Com %1 fileiras essa "
              "verificação obrigatória fica NÃO VERIFICÁVEL. \"Usar 1 fileira\" reduz a resistência da ligação.").arg(rows);
}

bool ConnectionSheet::useOneRow()
{
    if (!oneRowAvailable()) {
        return false;
    }
    setDraftValue(QStringLiteral("tRows"), 1.0);
    rebuildEditor();
    return true;
}

QStringList ConnectionSheet::presetSteelNames() const
{
    QStringList names;
    for (const auto &steel : MaterialLibrary::steelGrades()) {
        names << steel.name;
    }
    return names;
}

bool ConnectionSheet::applyPresetSteel(const QString &name)
{
    const auto keys = ConnectionService::steelKeys(m_draft.type);
    const auto steel = MaterialLibrary::findSteel(name);
    if (!m_editing || m_oldVersion || keys.first.isEmpty() || !steel) {
        return false;
    }
    pushUndo();
    m_draft.values[keys.first] = steel->fy;
    m_draft.values[keys.second] = steel->fu;
    m_draft.verified = false;
    refresh();
    rebuildEditor();
    return true;
}

void ConnectionSheet::setThread(bool throughThread)
{
    setDraftValue(QStringLiteral("thread"), throughThread ? 1.0 : 0.0);
}

bool ConnectionSheet::thread() const
{
    return current().values.value(QStringLiteral("thread"), 1.0) != 0.0;
}

bool ConnectionSheet::chooseSupport()
{
    if (!m_editing || !m_cb.chooseSupport) {
        return false;
    }
    NodeConnection edited = m_draft;
    if (!m_cb.chooseSupport(edited)) {
        return false;
    }
    pushUndo();
    m_draft = edited;
    m_draft.verified = false;
    refresh();
    rebuildEditor();
    return true;
}

bool ConnectionSheet::hasModelDivergence() const
{
    return !ConnectionService::modelDivergences(current(), m_cb.modelMember).isEmpty();
}

bool ConnectionSheet::useModelDimensions()
{
    if (!m_editing || m_oldVersion || !hasModelDivergence()) {
        return false;
    }
    NodeConnection edited = m_draft;
    if (ConnectionService::applyModelDimensions(edited, m_cb.modelMember) == 0) {
        return false;
    }
    pushUndo();
    m_draft = edited;
    m_draft.verified = false;
    refresh();
    rebuildEditor();
    return true;
}

bool ConnectionSheet::proposalAvailable() const
{
    return m_editing && !m_oldVersion && ConnectionService::hasProposal(m_draft.type) && !ConnectionService::gateBlocked(m_evaluation);
}

bool ConnectionSheet::proposeLighter()
{
    if (!proposalAvailable() || !m_forces) {
        return false;
    }
    NodeConnection proposed = m_draft;
    if (!ConnectionService::propose(proposed, *m_forces)) {
        return false;
    }
    pushUndo();
    m_draft = proposed;
    refresh();
    rebuildEditor();
    return true;
}

void ConnectionSheet::rebuildEditor()
{
    auto *scroll = qobject_cast<QScrollArea *>(m_editor->property("scroll").value<QObject *>());
    m_geometryText->hide();   // ajuste 0.2: os campos ficam sempre visiveis e editaveis (rascunho so vale ao Aplicar); o texto continua para leitura (geometryText)
    if (scroll) {
        scroll->show();
    }
    m_fieldBoxes.clear();
    while (m_editorForm->rowCount() > 0) {
        m_editorForm->removeRow(0);
    }
    const bool readOnlyResult = m_oldVersion;
    const NodeConnection &c = m_draft;
    if (oneRowAvailable()) {
        auto *notice = new QLabel(oneRowNotice());
        notice->setWordWrap(true);
        notice->setStyleSheet(QStringLiteral("QLabel { color:#7a4b00; background:#fff6e0; border-left:4px solid #e0a100; padding:6px 8px; }"));
        auto *button = new QPushButton(tr("Usar 1 fileira"));
        connect(button, &QPushButton::clicked, this, [this]() { ensureDraft(); useOneRow(); });
        m_editorForm->addRow(notice);
        m_editorForm->addRow(button);
    }
    if (!ConnectionService::steelKeys(c.type).first.isEmpty()) {
        auto *preset = new WheelCombo;
        preset->addItem(tr("(escolher para preencher fy/fu da chapa/cantoneira)"), QString());
        for (const auto &s : MaterialLibrary::steelGrades()) {
            preset->addItem(QStringLiteral("%1  (fy %2 / fu %3 MPa)").arg(s.name).arg(s.fy).arg(s.fu), s.name);
        }
        preset->setEnabled(!readOnlyResult);
        preset->setFocusPolicy(Qt::StrongFocus);
        connect(preset, &QComboBox::activated, this, [this, preset](int index) {
            const QString name = preset->itemData(index).toString();
            if (!name.isEmpty()) {
                ensureDraft();
                applyPresetSteel(name);
            }
        });
        m_editorForm->addRow(tr("Aço da chapa / cantoneira"), preset);
    }
    if (ConnectionService::usesBolts(c.type)) {
        auto *thread = new QCheckBox(tr("Plano de corte passa pela rosca"));
        thread->setChecked(c.values.value(QStringLiteral("thread"), 1.0) != 0.0);
        thread->setEnabled(!readOnlyResult);
        connect(thread, &QCheckBox::toggled, this, [this](bool on) { ensureDraft(); setThread(on); });
        m_editorForm->addRow(thread);
    }
    if (ConnectionService::usesBolts(c.type)) {
        auto *grade = new WheelCombo;
        for (const auto &g : D::boltGrades()) {
            grade->addItem(QString::fromStdString(g.name));
        }
        const int idx = grade->findText(c.grade);
        grade->setCurrentIndex(idx >= 0 ? idx : 2);
        grade->setEnabled(!readOnlyResult);
        grade->setFocusPolicy(Qt::StrongFocus);
        connect(grade, &QComboBox::currentTextChanged, this, [this](const QString &text) {
            if (m_draft.grade != text) {
                ensureDraft();
                pushUndo();
                m_draft.grade = text;
                refresh();
            }
        });
        m_editorForm->addRow(tr("Parafuso"), grade);
    }
    const QStringList divergent = divergentFieldKeys();
    QString currentGroup = QStringLiteral("\x01");
    QFormLayout *target = m_editorForm;
    for (const auto &def : ConnectionService::fields(c.type)) {
        if (def.group != currentGroup) {
            currentGroup = def.group;
            const QString title = def.group.isEmpty() ? tr("Dados") : def.group;
            auto *toggle = new QToolButton;
            toggle->setObjectName(QStringLiteral("groupToggle"));
            toggle->setProperty("groupTitle", title);
            toggle->setCheckable(true);
            toggle->setToolButtonStyle(Qt::ToolButtonTextOnly);
            toggle->setStyleSheet(QStringLiteral("QToolButton { border:none; font-weight:700; text-align:left; padding:4px 2px; }"));
            auto *container = new QWidget;
            auto *groupForm = new QFormLayout(container);
            groupForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
            groupForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
            groupForm->setContentsMargins(12, 0, 0, 6);
            const bool collapsed = m_collapsedGroups.contains(title);
            toggle->setChecked(!collapsed);
            toggle->setText(QStringLiteral("%1 %2").arg(collapsed ? QStringLiteral("▸") : QStringLiteral("▾"), title));
            container->setVisible(!collapsed);
            connect(toggle, &QToolButton::toggled, this, [this, toggle, container, title](bool open) {
                container->setVisible(open);
                toggle->setText(QStringLiteral("%1 %2").arg(open ? QStringLiteral("▾") : QStringLiteral("▸"), title));
                if (open) {
                    m_collapsedGroups.remove(title);
                } else {
                    m_collapsedGroups.insert(title);
                }
            });
            m_editorForm->addRow(toggle);
            m_editorForm->addRow(container);
            target = groupForm;
        }
        if (!def.options.isEmpty()) {
            auto *choice = new WheelCombo;
            choice->addItems(def.options);
            choice->setCurrentIndex(std::clamp(static_cast<int>(c.values.value(def.key, 0.0) + 0.5), 0, static_cast<int>(def.options.size()) - 1));
            choice->setEnabled(!readOnlyResult);
            choice->setFocusPolicy(Qt::StrongFocus);
            const QString key = def.key;
            connect(choice, &QComboBox::currentIndexChanged, this, [this, key](int index) { ensureDraft(); setDraftValue(key, index); });
            target->addRow(def.label, choice);
            continue;
        }
        auto *box = new WheelSpin;
        const double stored = c.values.value(def.key, def.min);
        box->setRange(std::min(def.min, stored), std::max(def.max, stored));   // o valor gravado nunca e recortado (F1)
        box->setDecimals(std::max(def.decimals, std::abs(stored - std::round(stored)) < 1e-9 ? 0 : 2));
        box->setSuffix(def.suffix);
        box->setValue(stored);
        box->setFocusPolicy(Qt::StrongFocus);
        const bool locked = isFieldLocked(def.key);
        box->setEnabled(!locked && !readOnlyResult);
        QString label = def.label;
        const bool outOfDomain = stored < def.min - 1e-9 || stored > def.max + 1e-9;
        if (locked) {
            label += tr(" — do modelo");
        }
        if (divergent.contains(def.key)) {
            label = QStringLiteral("⚠ %1 — %2").arg(label, tr("difere da seção do modelo"));
        }
        if (ConnectionService::pendingDefaultKeys(c).contains(def.key)) {
            label += tr(" — padrão (revisar)");
        }
        if (outOfDomain) {
            label = QStringLiteral("⚠ %1 — %2").arg(label, tr("fora do domínio [%1; %2]").arg(def.min).arg(def.max));
        }
        auto *labelWidget = new QLabel(label);
        labelWidget->setWordWrap(true);
        labelWidget->setMinimumWidth(110);
        labelWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);   // a altura acompanha a largura (heightForWidth): nomes de duas linhas nao sao cortados
        if (divergent.contains(def.key)) {
            labelWidget->setStyleSheet(QStringLiteral("QLabel { color:#8a5a00; font-weight:600; }"));
            labelWidget->setToolTip(tr("O valor gravado diverge da seção atual da barra no modelo. Use \"Usar as dimensões do modelo\" para corrigir; nada é alterado sem você pedir."));
        }
        if (outOfDomain) {
            labelWidget->setStyleSheet(QStringLiteral("QLabel { color:#c0392b; font-weight:600; }"));
        }
        const QString key = def.key;
        m_fieldBoxes.insert(key, box);
        connect(box, &QDoubleSpinBox::valueChanged, this, [this, key](double v) {
            if (!m_editing && std::abs(m_base.values.value(key) - v) < 1e-12) {
                return;   // nada mudou: nao abre rascunho
            }
            ensureDraft();
            setDraftValue(key, v);
            // o rotulo de dominio acompanha o valor; reconstruir o formulario inteiro perderia o foco, entao so a validacao (estado) e atualizada
        });
        target->addRow(labelWidget, box);
    }
}

} // namespace Structura::UI
