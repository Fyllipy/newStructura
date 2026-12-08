#include "ui/DecimalDisplay.h"
#include "ConnectionSheet.h"

#include "app/services/ConnectionCatalog.h"
#include "app/services/ConnectionHistoryService.h"
#include "app/services/MaterialLibrary.h"
#include "app/services/TypologyCapabilityService.h"
#include "ConnectionPreview.h"
#include "ConnectionStyle.h"
#include "MechanicalCurveWidget.h"
#include "StiffnessRulerWidget.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QTableWidget>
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

namespace {

// ------------------------------------------------------------------------------------------------ DE-2: frases da "Visao geral" (so apresentacao)
using DirectionResult = Structura::Design::JointEngine::ConnectionRequirementComparison;

QString stiffnessText(double v)
{
    return QString::number(v, 'f', std::abs(v) >= 1000.0 ? 0 : 1).replace(QLatin1Char('.'), QLatin1Char(','));
}

QString percentText(double ratio)
{
    const double percent = ratio * 100.0;
    return percent < 1.0 ? QObject::tr("menos de 1") : QString::number(percent, 'f', 0);
}

QString requiredFeminine(Structura::Design::JointEngine::RequiredKind kind)
{
    using K = Structura::Design::JointEngine::RequiredKind;
    switch (kind) {
    case K::Rigid: return QObject::tr("rígida");
    case K::SemiRigid: return QObject::tr("semirrígida");
    case K::Pinned: return QObject::tr("rotulada");
    case K::Undetermined: break;
    }
    return {};
}

bool hasStiffness(const DirectionResult &r)
{
    return r.real.available && std::isfinite(r.real.stiffnessKnm) && r.real.limits.sMin > 0.0 && r.real.limits.sMax > r.real.limits.sMin && !r.real.classLabel.empty();
}

/// "Por que não atende" em uma frase, com o quanto a rigidez representa da meta. Vazio quando faltam dados (o chamador usa a justificativa do núcleo).
QString whyNotSentence(const DirectionResult &pos, const DirectionResult &neg)
{
    using O = Structura::Design::JointEngine::ComparisonOutcome;
    using K = Structura::Design::JointEngine::RequiredKind;
    const bool posFails = pos.outcome == O::DoesNotMeet && hasStiffness(pos);
    const bool negFails = neg.outcome == O::DoesNotMeet && hasStiffness(neg);
    if (!posFails && !negFails) {
        return {};
    }
    const DirectionResult &first = posFails ? pos : neg;
    const QString required = requiredFeminine(first.required);
    if (required.isEmpty()) {
        return {};
    }
    const QString posClass = QString::fromStdString(pos.real.classLabel);
    const QString negClass = QString::fromStdString(neg.real.classLabel);
    QString real;
    if (posFails && negFails) {
        real = posClass == negClass ? QObject::tr("%1 nos dois sentidos").arg(posClass) : QObject::tr("%1 no momento positivo e %2 no negativo").arg(posClass, negClass);
    } else {
        real = posFails ? QObject::tr("%1 no momento positivo").arg(posClass) : QObject::tr("%1 no momento negativo").arg(negClass);
    }
    double low = std::numeric_limits<double>::infinity();
    double high = 0.0;
    for (const DirectionResult *r : {&pos, &neg}) {
        if (r->outcome == O::DoesNotMeet && hasStiffness(*r)) {
            low = std::min(low, r->real.stiffnessKnm);
            high = std::max(high, r->real.stiffnessKnm);
        }
    }
    const double sMin = first.real.limits.sMin;
    const double sMax = first.real.limits.sMax;
    QString measure;
    if (first.required == K::Rigid) {
        measure = low < sMax ? QObject::tr("Rigidez atual: %1 % da meta.").arg(percentText(low / sMax))
                             : QObject::tr("A rigidez atinge a meta, mas Kv/Kp = %1 < 0,1 (NBR 8800, 6.1.2.2).")
                                   .arg(QString::number(first.real.kvKp, 'f', 3).replace(QLatin1Char('.'), QLatin1Char(',')));
    } else if (first.required == K::Pinned) {
        measure = QObject::tr("Rigidez atual: %1 % do limite de rotulada.").arg(percentText(high / sMin));
    } else if (high >= sMax) {
        measure = QObject::tr("Rigidez atual: %1 % do limite de rígida.").arg(percentText(high / sMax));
    } else {
        measure = QObject::tr("Rigidez atual: %1 % do mínimo de semirrígida.").arg(percentText(low / sMin));
    }
    return QObject::tr("%1; o nó requer %2. %3").arg(real, required, measure);
}

/// Linha do cartão "Comportamento requerido": "Requerido rígida · real semirrígida (13600 < 70790 kN·m/rad)".
QString requirementCardLine(const DirectionResult &pos, const DirectionResult &neg)
{
    using K = Structura::Design::JointEngine::RequiredKind;
    if (!hasStiffness(pos) && !hasStiffness(neg)) {
        return {};
    }
    const DirectionResult &worst = !hasStiffness(neg) || (hasStiffness(pos) && pos.real.stiffnessKnm <= neg.real.stiffnessKnm) ? pos : neg;
    const QString required = requiredFeminine(worst.required);
    if (required.isEmpty()) {
        return {};
    }
    const double si = worst.real.stiffnessKnm;
    const double sMin = worst.real.limits.sMin;
    const double sMax = worst.real.limits.sMax;
    QString relation;
    if (worst.required == K::Rigid) {
        relation = QStringLiteral("%1 %2 %3").arg(stiffnessText(si), si < sMax ? QStringLiteral("<") : QStringLiteral("≥"), stiffnessText(sMax));
    } else if (worst.required == K::Pinned) {
        relation = QStringLiteral("%1 %2 %3").arg(stiffnessText(si), si > sMin ? QStringLiteral(">") : QStringLiteral("≤"), stiffnessText(sMin));
    } else {
        relation = QObject::tr("%1; faixa %2 a %3").arg(stiffnessText(si), stiffnessText(sMin), stiffnessText(sMax));
    }
    return QObject::tr("Requerido %1 · real %2 (%3 kN·m/rad)").arg(required, QString::fromStdString(worst.real.classLabel), relation);
}

} // namespace

ConnectionSheet::ConnectionSheet(Callbacks callbacks, QWidget *parent)
    : QWidget(parent)
    , m_cb(std::move(callbacks))
{
    setObjectName(QStringLiteral("connectionSheet"));
    setStyleSheet(ConnectionStyle::sharedStyleSheet());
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
    m_header->setObjectName(QStringLiteral("draftBanner"));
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
    m_proposalNotice = new QLabel;
    m_proposalNotice->setObjectName(QStringLiteral("proposalNotice"));
    m_proposalNotice->setWordWrap(true);
    m_proposalNotice->setStyleSheet(m_banner->styleSheet());
    m_proposalNotice->hide();
    root->addWidget(m_proposalNotice);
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
    geoHorizontal->setObjectName(QStringLiteral("geometrySplitter"));
    m_geoSplitter = geoHorizontal;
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
    m_editorForm->setRowWrapPolicy(QFormLayout::DontWrapRows);
    scroll->setWidget(m_editor);
    scroll->hide();
    leftLayout->addWidget(scroll);
    m_editor->setProperty("scroll", QVariant::fromValue<QObject *>(scroll));
    auto *rightHost = new QWidget;
    auto *rightLayout = new QVBoxLayout(rightHost);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    m_geoPreview = new ConnectionPreview;
    m_geoPreview->setObjectName(QStringLiteral("geometryPreview"));
    m_geoPreview->setDimensioned2D(true);
    m_fillDefaults = new QPushButton(tr("Preencher com o valor padrão para eu revisar"));
    m_fillDefaults->setToolTip(tr("Dados ausentes: preenche SÓ os dados que faltam com o valor padrão da tipologia e marca cada uma como \"padrão (revisar)\". Nada é preenchido sozinho."));
    m_fillDefaults->hide();
    connect(m_fillDefaults, &QPushButton::clicked, this, [this]() { ensureDraft(); fillMissingWithDefaults(); });
    m_dimensions = new QLabel;
    m_dimensions->setObjectName(QStringLiteral("dimensionsLegend"));
    m_dimensions->setWordWrap(true);
    m_dimensions->setStyleSheet(QStringLiteral("color:#404a58; font-size:9pt;"));
    m_missingText = new QLabel;
    m_missingText->setObjectName(QStringLiteral("missingDataText"));
    m_missingText->setWordWrap(true);
    m_missingText->setStyleSheet(QStringLiteral("color:#8a5a00; font-size:9pt;"));
    m_missingText->hide();
    rightLayout->addWidget(m_missingText);
    m_goToField = new QPushButton(tr("Ir para o campo"));
    m_goToField->setObjectName(QStringLiteral("goToFieldBtn"));
    m_goToField->setToolTip(tr("Abre a ligação para edição e leva o foco ao primeiro dado que falta."));
    m_goToField->hide();
    connect(m_goToField, &QPushButton::clicked, this, [this]() { goToField(); });
    rightLayout->addWidget(m_goToField);
    rightLayout->addWidget(m_fillDefaults);
    m_markReviewed = new QPushButton(tr("Marcar valores padrão como revisados"));
    m_markReviewed->setObjectName(QStringLiteral("markDefaultsReviewed"));
    m_markReviewed->setToolTip(tr("Confirma os valores marcados como \"padrão (revisar)\" sem mudá-los. Entra no rascunho; use Aplicar para gravar."));
    m_markReviewed->hide();
    connect(m_markReviewed, &QPushButton::clicked, this, [this]() {
        ensureDraft();
        const QStringList pending = ConnectionService::pendingDefaultKeys(current());
        if (!m_editing || m_oldVersion || pending.isEmpty()) {
            return;
        }
        pushUndo();
        for (const QString &key : pending) {
            m_draft.values.remove(QStringLiteral("pad_") + key);
        }
        m_draft.verified = false;
        refresh();
        rebuildEditor();
    });
    rightLayout->addWidget(m_markReviewed);
    // IM-5: a legenda tem area propria com rolagem e altura limitada; o desenho tem altura minima. Nunca um por cima do outro.
    m_geoPreview->setMinimumHeight(60);
    auto *legendScroll = new QScrollArea;
    legendScroll->setWidgetResizable(true);
    legendScroll->setFrameShape(QFrame::NoFrame);
    legendScroll->setWidget(m_dimensions);
    legendScroll->setMinimumHeight(18);
    legendScroll->setMaximumHeight(64);
    rightLayout->addWidget(m_geoPreview, 1);
    rightLayout->addWidget(legendScroll);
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
    auto *overviewPage = new QWidget;   // 3D e texto: ficam abaixo dos vereditos na "Visao geral" (inserida mais adiante)
    overviewPage->setMinimumHeight(240);
    auto *overviewLayout = new QBoxLayout(QBoxLayout::LeftToRight, overviewPage);
    m_overviewLayout = overviewLayout;
    overviewLayout->setContentsMargins(0, 0, 0, 0);
    m_preview = new ConnectionPreview;
    overviewLayout->addWidget(m_preview, 1);
    overviewLayout->addWidget(m_overview, 1);
    m_tabs->addTab(m_geometryPage, tr("Geometria"));
    {
        auto *mechScroll = new QScrollArea;
        mechScroll->setWidgetResizable(true);
        mechScroll->setFrameShape(QFrame::NoFrame);
        auto *mechanicalPage = new QWidget;
        auto *mechanicalLayout = new QVBoxLayout(mechanicalPage);
        mechanicalLayout->setContentsMargins(8, 8, 8, 8);
        mechanicalLayout->setSpacing(8);

        // 4 cartoes KPI reais (QFrame com borda/fundo, rotulo, valor grande e unidade — mockup 05_resultados.html)
        auto *kpiRow = new QHBoxLayout;
        kpiRow->setSpacing(10);
        auto makeKpi = [](const QString &title, const QString &unitHint, const QString &valObjName, QLabel *&valOut) {
            auto *card = new QFrame;
            card->setObjectName(valObjName + QStringLiteral("_card"));
            card->setFrameShape(QFrame::StyledPanel);
            card->setAttribute(Qt::WA_StyledBackground, true);
            card->setStyleSheet(QStringLiteral("QFrame#%1 { background:#ffffff; border:1px solid #cbd5e1; border-radius:6px; }").arg(card->objectName()));
            auto *vl = new QVBoxLayout(card);
            vl->setContentsMargins(10, 8, 10, 8);
            vl->setSpacing(2);
            auto *hdr = new QLabel(title.toUpper(), card);
            hdr->setStyleSheet(QStringLiteral("border:none; background:transparent; color:#5b6777; font-size:7.5pt; font-weight:700;"));
            hdr->setWordWrap(true);
            valOut = new QLabel(QStringLiteral("—"), card);
            valOut->setObjectName(valObjName);
            valOut->setWordWrap(true);
            valOut->setStyleSheet(QStringLiteral("border:none; background:transparent; color:#0a6a9b; font-size:12pt; font-weight:700;"));
            auto *unitLbl = new QLabel(unitHint, card);
            unitLbl->setObjectName(QStringLiteral("kpiUnitHint"));
            unitLbl->setWordWrap(true);
            unitLbl->setStyleSheet(QStringLiteral("border:none; background:transparent; color:#6b7788; font-size:8pt;"));
            vl->addWidget(hdr);
            vl->addWidget(valOut);
            if (!unitHint.isEmpty()) {
                vl->addWidget(unitLbl);
            }
            vl->addStretch(1);
            return card;
        };
        kpiRow->addWidget(makeKpi(tr("Sj,ini (+ / −)"), tr("kN·m/rad (rigidez inicial)"), QStringLiteral("kpiSjIniValue"), m_kpiSjIni), 1);
        kpiRow->addWidget(makeKpi(tr("Mj,Rd (+ / −)"), tr("kN·m (momento resistente)"), QStringLiteral("kpiMjRdValue"), m_kpiMjRd), 1);
        kpiRow->addWidget(makeKpi(tr("Meta rígida"), tr("25 · EIv / Lv (NBR 8800)"), QStringLiteral("kpiRigidTargetValue"), m_kpiRigidTarget), 1);
        kpiRow->addWidget(makeKpi(tr("Componente que limita"), tr("maior parcela da flexibilidade"), QStringLiteral("kpiLimitingValue"), m_kpiLimiting), 1);
        mechanicalLayout->addLayout(kpiRow);

        // Barra "Sobrepor com outra ligacao" do mesmo no
        m_overlayStrip = new QWidget(mechanicalPage);
        m_overlayLayout = new QHBoxLayout(m_overlayStrip);
        m_overlayLayout->setContentsMargins(0, 0, 0, 0);
        m_overlayLayout->setSpacing(6);
        m_overlayStrip->hide();

        // Splitter vertical: grafico + desenho menor lado a lado em cima; tabela de componentes (>= 8 linhas) embaixo
        auto *mechSplit = new QSplitter(Qt::Vertical, mechanicalPage);
        auto *chartHost = new QWidget(mechSplit);
        auto *chartRow = new QHBoxLayout(chartHost);
        chartRow->setContentsMargins(0, 0, 0, 0);
        chartRow->setSpacing(10);
        m_chart = new MechanicalCurveWidget(chartHost);
        m_chart->setObjectName(QStringLiteral("mechanicalChart"));
        m_chart->setMinimumHeight(140);
        m_mechPreview = new ConnectionPreview(chartHost);
        m_mechPreview->setObjectName(QStringLiteral("mechanicalPreview"));
        m_mechPreview->setDimensioned2D(true);
        m_mechPreview->setMinimumSize(200, 0);   // acompanha a altura do grafico (o minimo padrao de 200 px cortava o desenho no painel normal)
        m_mechPreview->setMaximumWidth(270);
        chartRow->addWidget(m_chart, 7);
        chartRow->addWidget(m_mechPreview, 3);
        mechSplit->addWidget(chartHost);

        // Tabela agrupada de componentes (Painel e alma do pilar, Fileira 1, Fileira 2, ...)
        m_componentsTable = new QTableWidget(0, 5, mechSplit);
        m_componentsTable->setObjectName(QStringLiteral("componentsTable"));
        m_componentsTable->setHorizontalHeaderLabels({tr("Componente"), tr("Símb."), tr("k (mm)"),
                                                      tr("Participação na flexibilidade"), tr("F,Rd (kN)")});
        m_componentsTable->verticalHeader()->hide();
        m_componentsTable->verticalHeader()->setDefaultSectionSize(24);
        m_componentsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_componentsTable->setSelectionMode(QAbstractItemView::NoSelection);
        m_componentsTable->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        m_componentsTable->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_componentsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        m_componentsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        m_componentsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
        m_componentsTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
        m_componentsTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
        m_componentsTable->setMinimumHeight(270);
        mechSplit->addWidget(m_componentsTable);
        mechSplit->setStretchFactor(0, 4);
        mechSplit->setStretchFactor(1, 5);
        mechanicalLayout->addWidget(mechSplit, 1);
        mechanicalLayout->addWidget(m_overlayStrip);
        m_methodNote = new QLabel(mechanicalPage);
        m_methodNote->setObjectName(QStringLiteral("mechanicalMethodNote"));
        m_methodNote->setWordWrap(true);
        m_methodNote->setStyleSheet(QStringLiteral("color:#5b6777; font-size:8.5pt;"));
        m_methodNote->hide();
        mechanicalLayout->addWidget(m_methodNote);
        // IM-6: o grafico (e o desenho ao lado) cabem na area visivel; a tabela e a sobreposicao ficam abaixo, na rolagem
        mechScroll->viewport()->installEventFilter(this);
        m_mechViewport = mechScroll->viewport();
        m_mechChartHost = chartHost;
        m_mechKpiRow = kpiRow;

        m_mechanical->setParent(mechanicalPage);
        m_mechanical->hide();   // texto preservado para mechanicalText() sem roubar altura da tabela de componentes
        mechScroll->setWidget(mechanicalPage);
        m_tabs->addTab(mechScroll, tr("Resposta mecânica"));
    }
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
    {
        auto *classScroll = new QScrollArea;
        classScroll->setWidgetResizable(true);
        classScroll->setFrameShape(QFrame::NoFrame);
        classScroll->setStyleSheet(QStringLiteral("QScrollArea { background:#f7f9fc; border:none; }"));
        classScroll->viewport()->setAutoFillBackground(true);
        auto *classPage = new QWidget;
        classPage->setAutoFillBackground(true);
        classPage->setStyleSheet(QStringLiteral("QWidget#verdictPage { background:#f7f9fc; }"));
        classPage->setObjectName(QStringLiteral("verdictPage"));
        auto *classLayout = new QVBoxLayout(classPage);
        classLayout->setContentsMargins(8, 8, 8, 8);
        classLayout->setSpacing(8);

        // DE-2 (mockup 06): vereditos, regua, "por que", sentidos e versoes formam a "Visao geral"
        // Dois cartoes de veredito lado a lado
        auto *cardsRow = new QHBoxLayout;
        cardsRow->setSpacing(10);
        auto makeCard = [](const QString &objName, const QString &badgeObjName, const QString &heading, QLabel *&badgeOut, QLabel *&detailOut) {
            auto *card = new QFrame;
            card->setObjectName(objName);
            card->setAttribute(Qt::WA_StyledBackground, true);
            card->setStyleSheet(QStringLiteral("QFrame#%1 { background:#ffffff; border:1px solid #d5dce6; border-radius:4px; }").arg(objName));
            auto *vl = new QVBoxLayout(card);
            vl->setContentsMargins(10, 8, 10, 8);
            vl->setSpacing(4);
            auto *hdr = new QLabel(heading, card);
            hdr->setStyleSheet(QStringLiteral("color:#5b6777; font-size:8.5pt; font-weight:700;"));
            hdr->setWordWrap(true);
            badgeOut = new QLabel(card);
            badgeOut->setObjectName(badgeObjName);
            badgeOut->setWordWrap(false);
            badgeOut->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
            detailOut = new QLabel(card);
            detailOut->setObjectName(badgeObjName == QLatin1String("verdictReqBadge") ? QStringLiteral("verdictReqDetail") : QStringLiteral("verdictResDetail"));
            detailOut->setWordWrap(true);
            detailOut->setStyleSheet(QStringLiteral("color:#404a58; font-size:8.5pt;"));
            vl->addWidget(hdr);
            vl->addWidget(badgeOut, 0, Qt::AlignLeft);
            vl->addWidget(detailOut);
            vl->addStretch(1);
            return card;
        };
        cardsRow->addWidget(makeCard(QStringLiteral("verdictCardResistance"), QStringLiteral("verdictResBadge"), tr("Resistência (verificações NBR 8800)"), m_verdictResBadge, m_verdictResDetail), 1);
        cardsRow->addWidget(makeCard(QStringLiteral("verdictCardRequirement"), QStringLiteral("verdictReqBadge"), tr("Comportamento requerido do nó"), m_verdictReqBadge, m_verdictReqDetail), 1);
        classLayout->addLayout(cardsRow);

        // Regua logaritmica Rotulada – Semirrigida – Rigida
        m_stiffnessRuler = new StiffnessRulerWidget(classPage);
        classLayout->addWidget(m_stiffnessRuler);

        // Caixa "Por que nao atende"
        m_whyNotMeeting = new QLabel(classPage);
        m_whyNotMeeting->setObjectName(QStringLiteral("whyNotMeetingBox"));
        m_whyNotMeeting->setWordWrap(true);
        m_whyNotMeeting->setStyleSheet(QStringLiteral("QLabel { background:#fff6e0; border-left:4px solid #e0a100; color:#7a4b00; padding:6px 10px; border-radius:3px; }"));
        m_whyNotMeeting->hide();
        classLayout->addWidget(m_whyNotMeeting);

        // Tabela direcional (B1: larguras pelo conteudo em todas as colunas, sem Stretch na col 0, deixando a sobra no fim e mantendo "Comparacao" sobre os vereditos)
        m_directionalTable = new QTableWidget(2, 7, classPage);
        m_directionalTable->setObjectName(QStringLiteral("directionalTable"));
        m_directionalTable->setHorizontalHeaderLabels({tr("Sentido do\nmomento"), tr("Sj,ini\n(kN·m/rad)"), tr("Mj,Rd\n(kN·m)"),
                                                       tr("η =\nSi/(EIv/Lv)"), tr("Classe"), tr("Requerido"), tr("Comparação")});
        m_directionalTable->verticalHeader()->hide();
        m_directionalTable->setFrameShape(QFrame::NoFrame);   // X3(b): cabe na largura minima sem rolagem
        m_directionalTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_directionalTable->setSelectionMode(QAbstractItemView::NoSelection);
        m_directionalTable->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_directionalTable->horizontalHeader()->setStretchLastSection(false);
        for (int c = 0; c < 7; ++c) {
            m_directionalTable->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
        }
        m_directionalTable->setMaximumHeight(132);
        classLayout->addWidget(m_directionalTable);

        // A2 (Fase 4 / C6): bloco "Comparacao entre versoes" (habilitado quando cb.versions esta conectado; placeholder desabilitado quando nao)
        auto *verComp = new QFrame(classPage);
        m_versionComparisonSection = verComp;
        verComp->setObjectName(QStringLiteral("versionComparisonSection"));
        verComp->setAttribute(Qt::WA_StyledBackground, true);
        auto *verLayout = new QVBoxLayout(verComp);
        verLayout->setContentsMargins(10, 8, 10, 8);
        verLayout->setSpacing(6);
        if (!m_cb.versions) {
            verComp->setEnabled(false);
            verComp->setMinimumHeight(76);
            verComp->setStyleSheet(QStringLiteral("QFrame#versionComparisonSection { background:#f4f6fa; border:1px dashed #c8d2de; border-radius:4px; }"));
            auto *verTitle = new QLabel(tr("Comparação entre versões"), verComp);
            verTitle->setStyleSheet(QStringLiteral("border:none; color:#4b5563; font-weight:700; font-size:9.5pt;"));
            auto *verLabel = new QLabel(tr("A comparação lado a lado entre versões da ligação (parâmetros, aproveitamento e curva M–θ) não está disponível nesta janela."), verComp);
            verLabel->setWordWrap(true);
            verLabel->setStyleSheet(QStringLiteral("border:none; color:#6b7788; font-style:italic; font-size:8.5pt;"));
            verLayout->addWidget(verTitle);
            verLayout->addWidget(verLabel);
        } else {
            verComp->setStyleSheet(QStringLiteral("QFrame#versionComparisonSection { background:#ffffff; border:1px solid #d5dce6; border-radius:4px; }"));
            auto *verHdr = new QHBoxLayout;
            auto *verTitle = new QLabel(tr("Comparação entre versões (recalculada sobre o modelo atual)"), verComp);
            ConnectionStyle::markSectionHeader(verTitle);
            verHdr->addWidget(verTitle);
            verHdr->addStretch(1);
            m_compareSelectors = new QWidget(verComp);
            auto *selectors = new QHBoxLayout(m_compareSelectors);
            selectors->setContentsMargins(0, 0, 0, 0);
            selectors->addWidget(new QLabel(tr("Versão A:"), m_compareSelectors));
            m_compareVerACombo = new QComboBox(m_compareSelectors);
            m_compareVerACombo->setObjectName(QStringLiteral("compareVersionACombo"));
            selectors->addWidget(m_compareVerACombo);
            selectors->addWidget(new QLabel(tr("× Versão B:"), m_compareSelectors));
            m_compareVerBCombo = new QComboBox(m_compareSelectors);
            m_compareVerBCombo->setObjectName(QStringLiteral("compareVersionBCombo"));
            selectors->addWidget(m_compareVerBCombo);
            verHdr->addWidget(m_compareSelectors);
            verLayout->addLayout(verHdr);
            m_compareSingleNotice = new QLabel(verComp);
            m_compareSingleNotice->setObjectName(QStringLiteral("versionCompareSingleNotice"));
            m_compareSingleNotice->setWordWrap(true);
            m_compareSingleNotice->setStyleSheet(QStringLiteral("border:none; color:#6b7788;"));
            m_compareSingleNotice->hide();
            verLayout->addWidget(m_compareSingleNotice);
            m_compareBody = new QWidget(verComp);
            auto *bodyLayout = new QVBoxLayout(m_compareBody);
            bodyLayout->setContentsMargins(0, 0, 0, 0);
            bodyLayout->setSpacing(6);

            connect(m_compareVerACombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
                if (!m_updatingCompareCombos) {
                    refreshVersionComparison();
                }
            });
            connect(m_compareVerBCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
                if (!m_updatingCompareCombos) {
                    refreshVersionComparison();
                }
            });

            m_compareIncompatibleLabel = new QLabel(m_compareBody);
            m_compareIncompatibleLabel->setObjectName(QStringLiteral("versionCompareIncompatibleLabel"));
            m_compareIncompatibleLabel->setWordWrap(true);
            m_compareIncompatibleLabel->setStyleSheet(QStringLiteral("QLabel { background:#fdecec; border-left:4px solid #c62828; color:#8b1a1a; padding:5px 8px; border-radius:3px; font-weight:600; }"));
            m_compareIncompatibleLabel->hide();
            bodyLayout->addWidget(m_compareIncompatibleLabel);

            m_compareEraNotice = new QLabel(m_compareBody);
            m_compareEraNotice->setObjectName(QStringLiteral("versionCompareEraNotice"));
            m_compareEraNotice->setWordWrap(true);
            m_compareEraNotice->setStyleSheet(QStringLiteral("QLabel { background:#fff6e0; border-left:4px solid #e0a100; color:#7a4b00; padding:5px 8px; border-radius:3px; }"));
            m_compareEraNotice->hide();
            bodyLayout->addWidget(m_compareEraNotice);

            auto *tablesRow = new QHBoxLayout;
            tablesRow->setSpacing(10);

            m_compareParamsTable = new QTableWidget(0, 4, m_compareBody);
            m_compareParamsTable->setObjectName(QStringLiteral("versionCompareParamsTable"));
            m_compareParamsTable->setHorizontalHeaderLabels({tr("Parâmetro alterado"), tr("Versão A"), tr("Versão B"), tr("Δ")});
            m_compareParamsTable->verticalHeader()->hide();
            m_compareParamsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
            m_compareParamsTable->setSelectionMode(QAbstractItemView::NoSelection);
            m_compareParamsTable->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            m_compareParamsTable->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
            m_compareParamsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
            m_compareParamsTable->horizontalHeader()->setStretchLastSection(true);
            tablesRow->addWidget(m_compareParamsTable, 1);

            m_compareResultsTable = new QTableWidget(0, 3, m_compareBody);
            m_compareResultsTable->setObjectName(QStringLiteral("versionCompareResultsTable"));
            m_compareResultsTable->setHorizontalHeaderLabels({tr("Indicador (modelo atual)"), tr("Versão A"), tr("Versão B")});
            m_compareResultsTable->verticalHeader()->hide();
            m_compareResultsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
            m_compareResultsTable->setSelectionMode(QAbstractItemView::NoSelection);
            m_compareResultsTable->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            m_compareResultsTable->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
            m_compareResultsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
            m_compareResultsTable->horizontalHeader()->setStretchLastSection(true);
            tablesRow->addWidget(m_compareResultsTable, 1);
            bodyLayout->addLayout(tablesRow);

            m_compareChart = new MechanicalCurveWidget(m_compareBody);
            m_compareChart->setObjectName(QStringLiteral("versionCompareChart"));
            m_compareChart->setMinimumHeight(190);
            bodyLayout->addWidget(m_compareChart);
            verLayout->addWidget(m_compareBody);
        }
        classLayout->addWidget(verComp);

        classLayout->addWidget(overviewPage);
        classLayout->addStretch(1);
        classScroll->setWidget(classPage);
        m_tabs->insertTab(0, classScroll, tr("Visão geral"));
        m_tabs->setCurrentIndex(0);
        m_tabs->addTab(m_classification, tr("Classificação"));   // justificativa completa (6.1), em texto
    }
    {
        if (!m_cb.versions) {
            auto *historyPage = new QLabel(tr("O histórico de alterações da ligação não está disponível nesta janela."));
            historyPage->setAlignment(Qt::AlignCenter);
            historyPage->setWordWrap(true);
            const int history = m_tabs->addTab(historyPage, tr("Histórico"));
            m_tabs->setTabEnabled(history, false);
            m_tabs->setTabToolTip(history, tr("histórico indisponível nesta janela"));
        } else {
            auto *historyPage = new QWidget;
            historyPage->setObjectName(QStringLiteral("historyPage"));
            auto *hl = new QVBoxLayout(historyPage);
            hl->setContentsMargins(8, 8, 8, 8);
            hl->setSpacing(6);

            auto *histBar = new QHBoxLayout;
            m_historyCompareCurrentBtn = new QPushButton(tr("Comparar com a atual"), historyPage);
            m_historyCompareCurrentBtn->setObjectName(QStringLiteral("historyCompareCurrentButton"));
            m_historyCompareTwoBtn = new QPushButton(tr("Comparar duas selecionadas"), historyPage);
            m_historyCompareTwoBtn->setObjectName(QStringLiteral("historyCompareTwoButton"));
            m_historyEditNoteBtn = new QPushButton(tr("Editar observação"), historyPage);
            m_historyEditNoteBtn->setObjectName(QStringLiteral("historyEditNoteButton"));
            m_historyPinBtn = new QPushButton(tr("Fixar marco"), historyPage);
            m_historyPinBtn->setObjectName(QStringLiteral("historyPinButton"));
            m_historyRestoreBtn = new QPushButton(tr("Restaurar como nova versão…"), historyPage);
            m_historyRestoreBtn->setObjectName(QStringLiteral("historyRestoreButton"));
            ConnectionStyle::markPrimaryButton(m_historyRestoreBtn);
            for (auto *b : {m_historyCompareCurrentBtn, m_historyCompareTwoBtn, m_historyEditNoteBtn, m_historyPinBtn, m_historyRestoreBtn}) {
                b->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
                histBar->addWidget(b);
            }
            histBar->addStretch(1);
            hl->addLayout(histBar);

            m_historyTable = new QTableWidget(0, 7, historyPage);
            m_historyTable->setObjectName(QStringLiteral("historyTable"));
            m_historyTable->setHorizontalHeaderLabels({tr("Versão"), tr("Data/hora"), tr("Origem"), tr("Tipologia"),
                                                       tr("Resistência na época"), tr("Requerido na época"), tr("Observação")});
            m_historyTable->verticalHeader()->hide();
            m_historyTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
            m_historyTable->setSelectionBehavior(QAbstractItemView::SelectRows);
            m_historyTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
            m_historyTable->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
            m_historyTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
            m_historyTable->horizontalHeader()->setStretchLastSection(true);
            hl->addWidget(m_historyTable, 1);

            connect(m_historyTable, &QTableWidget::itemSelectionChanged, this, [this]() { updateHistoryButtons(); });

            auto selectedVersions = [this]() -> QList<int> {
                QList<int> out;
                if (!m_historyTable) {
                    return out;
                }
                for (const QModelIndex &idx : m_historyTable->selectionModel()->selectedRows()) {
                    if (const auto *it = m_historyTable->item(idx.row(), 0)) {
                        const int v = it->data(Qt::UserRole).toInt();
                        if (v > 0) {
                            out.append(v);
                        }
                    }
                }
                std::sort(out.begin(), out.end());
                return out;
            };

            connect(m_historyCompareCurrentBtn, &QPushButton::clicked, this, [this, selectedVersions]() {
                const auto sel = selectedVersions();
                if (sel.size() == 1) {
                    compareVersionsInClassification(sel.first(), currentVersionNumber());
                }
            });
            connect(m_historyCompareTwoBtn, &QPushButton::clicked, this, [this, selectedVersions]() {
                const auto sel = selectedVersions();
                if (sel.size() == 2) {
                    compareVersionsInClassification(sel.first(), sel.last());
                }
            });
            connect(m_historyEditNoteBtn, &QPushButton::clicked, this, [this, selectedVersions]() {
                const auto sel = selectedVersions();
                if (sel.size() != 1 || !m_cb.setVersionNote) {
                    return;
                }
                const int targetVer = sel.first();
                QString curNote;
                for (const auto &v : m_cachedVersions) {
                    if (v.versionNumber == targetVer) {
                        curNote = v.note;
                        break;
                    }
                }
                std::optional<QString> nextNote;
                if (m_cb.editNotePrompt) {
                    nextNote = m_cb.editNotePrompt(curNote);
                } else {
                    bool ok = false;
                    const QString txt = QInputDialog::getText(this, tr("Observação da versão v%1").arg(targetVer),
                                                              tr("Observação:"), QLineEdit::Normal, curNote, &ok);
                    if (ok) {
                        nextNote = txt;
                    }
                }
                if (nextNote.has_value() && m_cb.setVersionNote(m_base.id, targetVer, *nextNote)) {
                    refreshHistoryTab();
                }
            });
            connect(m_historyPinBtn, &QPushButton::clicked, this, [this, selectedVersions]() {
                const auto sel = selectedVersions();
                if (sel.size() != 1 || !m_cb.setVersionPinned) {
                    return;
                }
                const int targetVer = sel.first();
                bool currentlyPinned = false;
                for (const auto &v : m_cachedVersions) {
                    if (v.versionNumber == targetVer) {
                        currentlyPinned = v.pinned;
                        break;
                    }
                }
                if (m_cb.setVersionPinned(m_base.id, targetVer, !currentlyPinned)) {
                    refreshHistoryTab();
                }
            });
            connect(m_historyRestoreBtn, &QPushButton::clicked, this, [this, selectedVersions]() {
                const auto sel = selectedVersions();
                if (sel.size() != 1 || !m_cb.restoreVersion) {
                    return;
                }
                const int targetVer = sel.first();
                const QString msg = tr("Restaurar a versão v%1 como uma nova versão (v%2) sem apagar o histórico anterior?")
                                        .arg(targetVer).arg(currentVersionNumber() + 1);
                const bool ok = m_cb.confirm ? m_cb.confirm(msg)
                                             : (QMessageBox::question(this, tr("Restaurar versão"), msg, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes);
                if (!ok) {
                    return;
                }
                if (const auto restored = m_cb.restoreVersion(m_base.id, targetVer)) {
                    m_base = *restored;
                    m_draft = m_base;
                    m_editing = false;
                    m_undo.clear();
                    rebuildEditor();
                    refresh();
                }
            });

            const int history = m_tabs->addTab(historyPage, tr("Histórico"));
            m_tabs->setTabEnabled(history, true);
            m_tabs->setTabToolTip(history, tr("Histórico de versões da ligação"));
        }
    }
    if (m_tabs->tabBar()) {
        m_tabs->tabBar()->raise();
    }
    root->addWidget(m_tabs, 1);

    // rodape FIXO (fora das abas, sempre visivel): Editar / Aplicar / Reverter / Desfazer; as demais acoes em "Mais"
    auto *footer = new QHBoxLayout;
    m_edit = new QPushButton(tr("Editar"));
    m_apply = new QPushButton(tr("Aplicar"));
    ConnectionStyle::markPrimaryButton(m_apply);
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
    m_proposalNotice->hide();   // o aviso vale so para o rascunho em que a proposta foi pedida
    const NodeConnection &c = current();
    m_forces = m_cb.forces ? m_cb.forces(c) : std::nullopt;
    StateInputs in = inputs(c);
    in.forces = m_forces;
    in.withMechanical = true;
    m_state = ConnectionStateService::compute(c, in);
    m_evaluation = ConnectionService::evaluate(c, m_forces.value_or(ConnectionService::Forces {}), in.context.lookup);

    if (m_cb.versions) {
        m_cachedVersions = m_cb.versions(m_base.id);
    } else {
        m_cachedVersions.clear();
    }
    // X3(g): "rascunho nao aplicado" so quando ha alteracao; a ficha recem-criada abre em edicao sem nada mudado
    m_header->setText(!m_editing ? QString()
                      : isModified() ? tr("EDIÇÃO (rascunho não aplicado): nada vale até Aplicar")
                                     : tr("Modo de edição: nada foi alterado. Mude os campos e clique em Aplicar para gravar."));
    m_header->setVisible(m_editing);
    m_title->setText(titleText());
    setWindowTitle(hasUnsavedDraft() ? (titleText() + tr(" (rascunho não aplicado)")) : titleText());
    m_subtitle->setText(subtitleText());
    {
        using VS = ConnectionStateService::VisualState;
        auto paint = [](QLabel *label, const QString &text, VS visual) {
            label->setText(text);
            label->setStyleSheet(ConnectionStyle::chipStyleSheet(visual));
        };
        VS resistance = VS::NotCalculated;
        switch (m_state.resistance) {
        case ResistanceStatus::Passes: resistance = VS::Meets; break;
        case ResistanceStatus::Fails: resistance = VS::Fails; break;
        case ResistanceStatus::Unverifiable: resistance = VS::Unverifiable; break;
        case ResistanceStatus::NotRun: break;
        }
        VS requirement = VS::NotCalculated;
        if (m_state.resistance == ResistanceStatus::Unverifiable && m_state.dataMissing) {
            requirement = VS::Unverifiable;
        } else {
            switch (m_state.requirement) {
            case RequirementStatus::Meets:
            case RequirementStatus::NotApplicable: requirement = VS::Meets; break;
            case RequirementStatus::DoesNotMeet: requirement = VS::Attention; break;
            case RequirementStatus::Indeterminate: requirement = VS::Indeterminate; break;
            case RequirementStatus::NotAssessed: break;
            }
        }
        paint(m_chipResistance, resistanceChipText(), resistance);
        paint(m_chipRequirement, requirementChipText(), requirement);
        m_prevButton->setEnabled(canNavigate(-1));
        m_nextButton->setEnabled(canNavigate(1));
        // DE-1 (mockup 04): os botoes dizem para qual ligacao levam
        const int before = canNavigate(-1) ? m_cb.neighbour(m_base.id, -1) : 0;
        const int after = canNavigate(1) ? m_cb.neighbour(m_base.id, 1) : 0;
        m_prevButton->setText(before > 0 ? QStringLiteral("◂ %1").arg(ConnectionStateService::idLabel(before)) : tr("◂ Anterior"));
        m_nextButton->setText(after > 0 ? QStringLiteral("%1 ▸").arg(ConnectionStateService::idLabel(after)) : tr("Próxima ▸"));
        m_backButton->setEnabled(static_cast<bool>(m_cb.back));
    }
    m_overview->setHtml(overviewHtml());
    m_geometryText->setPlainText(geometryText());
    m_mechanical->setPlainText(mechanicalText());
    if (m_methodNote) {
        m_methodNote->setText(ConnectionStateService::stiffnessMethodNote(m_state));
        m_methodNote->setVisible(!m_methodNote->text().isEmpty());
    }
    m_verifications->setPlainText(verificationsText());
    m_classification->setPlainText(classificationText());

    // desenho esquematico: o mesmo do dialogo; perfil incompativel nao e desenhado como viga I (o aviso toma o lugar)
    // grafico M-teta: as duas respostas (cada sentido com o seu modelo; nada e espelhado); sem E, os dois ficam indisponiveis
    ConnectionMechanicalBoth bothMechanical;
    std::optional<Structura::Design::JointEngine::DirectionalComparison> dirComparison;
    {
        const double young = in.youngMPa;
        if (young > 0.0) {
            bothMechanical = ConnectionMechanicalResponseService::evaluateBoth(c, young, 40);
            m_chart->setDual(MechanicalCurveWidget::seriesOf(bothMechanical.positive), MechanicalCurveWidget::seriesOf(bothMechanical.negative));
            if (in.requirement) {
                dirComparison = in.requirement(bothMechanical);
            }
        } else {
            MechanicalCurveWidget::Series none;
            none.message = tr("módulo de elasticidade do aço da viga não informado");
            m_chart->setDual(none, none);
        }
    }

    // U3 (06_classificacao.html): atualiza cartoes de veredito, regua logaritmica, caixa "Por que nao atende" e tabela direcional
    if (m_verdictResBadge && m_verdictReqBadge && m_stiffnessRuler && m_directionalTable && m_whyNotMeeting) {
        using VS = ConnectionStateService::VisualState;
        VS resVis = VS::NotCalculated;
        switch (m_state.resistance) {
        case ResistanceStatus::Passes: resVis = VS::Meets; break;
        case ResistanceStatus::Fails: resVis = VS::Fails; break;
        case ResistanceStatus::Unverifiable: resVis = VS::Unverifiable; break;
        case ResistanceStatus::NotRun: break;
        }
        m_verdictResBadge->setText(ConnectionStateService::resistanceText(m_state));
        m_verdictResBadge->setStyleSheet(ConnectionStyle::chipStyleSheet(resVis));
        QString resDetail;
        if (m_state.resistance == ResistanceStatus::Passes || m_state.resistance == ResistanceStatus::Fails) {
            const auto split = ConnectionService::splitUtilization(m_evaluation);
            resDetail = tr("Resistência (esforços): %1% · Governante: %2")
                            .arg(split.resistanceEta * 100.0, 0, 'f', 1)
                            .arg(split.resistanceGoverning.isEmpty() ? QStringLiteral("—") : split.resistanceGoverning);
            resDetail += tr("\nDetalhamento (regras geométricas): %1% · Governante: %2")
                             .arg(split.detailingEta * 100.0, 0, 'f', 1)
                             .arg(split.detailingGoverning.isEmpty() ? QStringLiteral("—") : split.detailingGoverning);
        } else if (!m_state.cause.isEmpty()) {
            resDetail = m_state.cause;
        } else {
            resDetail = tr("Rode a análise ou verifique a ligação para obter os esforços.");
        }
        m_verdictResDetail->setText(resDetail);

        VS reqVis = VS::NotCalculated;
        if (m_state.resistance == ResistanceStatus::Unverifiable && m_state.dataMissing) {
            reqVis = VS::Unverifiable;
        } else {
            switch (m_state.requirement) {
            case RequirementStatus::Meets:
            case RequirementStatus::NotApplicable: reqVis = VS::Meets; break;
            case RequirementStatus::DoesNotMeet: reqVis = VS::Attention; break;
            case RequirementStatus::Indeterminate: reqVis = VS::Indeterminate; break;
            case RequirementStatus::NotAssessed: break;
            }
        }
        m_verdictReqBadge->setText(ConnectionStateService::requirementText(m_state));
        m_verdictReqBadge->setStyleSheet(ConnectionStyle::chipStyleSheet(reqVis));
        QString reqDetail = m_state.requirementSummary;
        if (reqDetail.isEmpty()) {
            reqDetail = tr("Requerido: %1 · Classe (+/−): %2 / %3")
                            .arg(m_state.requiredKind.isEmpty() ? tr("não avaliado") : m_state.requiredKind,
                                 m_state.positiveClass.isEmpty() ? QStringLiteral("—") : m_state.positiveClass,
                                 m_state.negativeClass.isEmpty() ? QStringLiteral("—") : m_state.negativeClass);
        }
        m_verdictReqDetail->setText(reqDetail);

        auto fmtNum = [](double v, int dec = 1) {
            return std::isfinite(v) && v > 0.0 ? QString::number(v, 'f', dec).replace(QLatin1Char('.'), QLatin1Char(',')) : QStringLiteral("—");
        };
        double sMin = std::numeric_limits<double>::quiet_NaN();
        double sMax = std::numeric_limits<double>::quiet_NaN();
        double siPos = std::numeric_limits<double>::quiet_NaN();
        double siNeg = std::numeric_limits<double>::quiet_NaN();
        QString reqLabel = m_state.requiredKind;
        QStringList whyLines;

        auto fillDirRow = [&](int row, const QString &dirName, const Structura::Design::JointEngine::ConnectionRequirementComparison *cmp,
                              const Structura::App::Services::ConnectionMechanicalResult &mech) {
            const auto series = MechanicalCurveWidget::seriesOf(mech);
            const double sj = cmp && std::isfinite(cmp->real.initialStiffnessKnm) ? cmp->real.initialStiffnessKnm
                            : (series.available && series.sIni > 0.0 ? series.sIni : std::numeric_limits<double>::quiet_NaN());
            const double mj = (series.available || series.resistanceOnly) && series.mjRd > 0.0 ? series.mjRd : std::numeric_limits<double>::quiet_NaN();
            const double etaVal = cmp ? cmp->real.eta : std::numeric_limits<double>::quiet_NaN();
            const QString cls = cmp && !cmp->real.classLabel.empty() ? QString::fromStdString(cmp->real.classLabel) : QStringLiteral("—");
            const QString req = cmp ? QString::fromStdString(Structura::Design::JointEngine::requiredKindName(cmp->required)) : (reqLabel.isEmpty() ? QStringLiteral("—") : reqLabel);
            QString out = tr("○ Não avaliado");
            if (cmp) {
                using O = Structura::Design::JointEngine::ComparisonOutcome;
                switch (cmp->outcome) {
                case O::Meets: out = tr("✔ Atende"); break;
                case O::DoesNotMeet: out = tr("✖ Não atende"); break;
                case O::Indeterminate: out = tr("Indeterminado"); break;
                case O::NotApplicable: out = tr("— Não aplicável"); break;
                }
            }
            m_directionalTable->setItem(row, 0, new QTableWidgetItem(dirName));
            m_directionalTable->setItem(row, 1, new QTableWidgetItem(fmtNum(sj, 1)));
            m_directionalTable->setItem(row, 2, new QTableWidgetItem(fmtNum(mj, 1)));
            m_directionalTable->setItem(row, 3, new QTableWidgetItem(fmtNum(etaVal, 2)));
            m_directionalTable->setItem(row, 4, new QTableWidgetItem(cls));
            m_directionalTable->setItem(row, 5, new QTableWidgetItem(req));
            m_directionalTable->setItem(row, 6, new QTableWidgetItem(out));
        };

        if (dirComparison) {
            const auto &pos = dirComparison->positive;
            const auto &neg = dirComparison->negative;
            if (pos.real.limits.sMin > 0.0 && pos.real.limits.sMax > pos.real.limits.sMin) {
                sMin = pos.real.limits.sMin;
                sMax = pos.real.limits.sMax;
            } else if (neg.real.limits.sMin > 0.0 && neg.real.limits.sMax > neg.real.limits.sMin) {
                sMin = neg.real.limits.sMin;
                sMax = neg.real.limits.sMax;
            }
            siPos = pos.real.stiffnessKnm;
            siNeg = neg.real.stiffnessKnm;
            if (reqLabel.isEmpty()) {
                reqLabel = QString::fromStdString(Structura::Design::JointEngine::requiredKindName(pos.required));
            }
            fillDirRow(0, tr("Momento positivo (+)"), &pos, bothMechanical.positive);
            fillDirRow(1, tr("Momento negativo (−)"), &neg, bothMechanical.negative);
            if (dirComparison->overall == Structura::Design::JointEngine::ComparisonOutcome::DoesNotMeet) {
                const QString sentence = whyNotSentence(pos, neg);
                if (!sentence.isEmpty()) {
                    whyLines << sentence;
                } else if (!pos.reasons.empty()) {
                    whyLines << QString::fromStdString(pos.reasons.front());
                } else if (!pos.summary.empty()) {
                    whyLines << QString::fromStdString(pos.summary);
                }
            }
            const QString detail = requirementCardLine(pos, neg);
            if (!detail.isEmpty()) {
                m_verdictReqDetail->setText(detail);
            }
        } else {
            fillDirRow(0, tr("Momento positivo (+)"), nullptr, bothMechanical.positive);
            fillDirRow(1, tr("Momento negativo (−)"), nullptr, bothMechanical.negative);
            if (m_state.requirement == RequirementStatus::DoesNotMeet && !m_state.requirementSummary.isEmpty()) {
                whyLines << m_state.requirementSummary;
            }
        }
        fitDirectionalTable();
        m_stiffnessRuler->setData(sMin, sMax, siPos, siNeg, reqLabel);
        if (m_chart) {
            m_chart->setStiffnessLimits(sMin, sMax);
        }
        if (!whyLines.isEmpty()) {
            m_whyNotMeeting->setText(tr("Por que não atende: %1").arg(whyLines.join(QStringLiteral(" · "))));
            m_whyNotMeeting->show();
        } else {
            m_whyNotMeeting->clear();
            m_whyNotMeeting->hide();
        }

        // U5 (05_resultados.html / A5): atualiza KPIs, chips de sobreposicao, desenho com limitante e tabela agrupada de componentes
        if (m_kpiSjIni && m_kpiMjRd && m_kpiRigidTarget && m_kpiLimiting && m_componentsTable && m_mechPreview) {
            const auto &pos = bothMechanical.positive;
            const auto &neg = bothMechanical.negative;
            const QString sjPos = pos.available ? fmtNum(pos.initialStiffnessKnm, 1) : QStringLiteral("—");
            const QString sjNeg = neg.available ? fmtNum(neg.initialStiffnessKnm, 1) : QStringLiteral("—");
            m_kpiSjIni->setText((pos.available || neg.available) ? QStringLiteral("%1 / %2 kN·m/rad").arg(sjPos, sjNeg) : QStringLiteral("—"));

            const double mjP = pos.available || pos.resistanceOnly ? (pos.resistanceKnm > 0.0 ? pos.resistanceKnm : pos.nbrResistanceKnm) : 0.0;
            const double mjN = neg.available || neg.resistanceOnly ? (neg.resistanceKnm > 0.0 ? neg.resistanceKnm : neg.nbrResistanceKnm) : 0.0;
            m_kpiMjRd->setText((mjP > 0.0 || mjN > 0.0) ? QStringLiteral("%1 / %2 kN·m").arg(fmtNum(mjP, 1), fmtNum(mjN, 1)) : QStringLiteral("—"));

            m_kpiRigidTarget->setText(std::isfinite(sMax) && sMax > 0.0 ? QStringLiteral("≥ %1 kN·m/rad").arg(fmtNum(sMax, 0)) : QStringLiteral("—"));

            // Componente que limita (prioriza governingContribution do metodo dos componentes ou componente de maior flexibilidade)
            QString limiting = QString::fromStdString(pos.governingContribution);
            if (limiting.isEmpty() && !pos.components.empty()) {
                double bestShare = -1.0;
                for (const auto &comp : pos.components) {
                    const double sh = comp.row == 0 ? comp.shareOfTotal : comp.shareInRow;
                    if (sh > bestShare) {
                        bestShare = sh;
                        limiting = QString::fromStdString(comp.name);
                    }
                }
            }
            if (limiting.isEmpty() && !m_evaluation.governing.isEmpty()) {
                limiting = m_evaluation.governing;
            }
            m_kpiLimiting->setText(limiting.isEmpty() ? QStringLiteral("—") : limiting);
            m_mechPreview->setConnection(c, m_evaluation.maxRatio);
            m_mechPreview->setHighlightedComponent(limiting);

            // Tabela agrupada de componentes (Painel e alma do pilar, Fileira 1, Fileira 2, ...)
            m_componentsTable->setRowCount(0);
            const auto &comps = !pos.components.empty() ? pos.components : neg.components;
            QList<int> rowGroups;
            for (const auto &comp : comps) {
                if (!rowGroups.contains(comp.row)) {
                    rowGroups.append(comp.row);
                }
            }
            std::sort(rowGroups.begin(), rowGroups.end());
            for (const int grp : rowGroups) {
                const int hdrRow = m_componentsTable->rowCount();
                m_componentsTable->insertRow(hdrRow);
                m_componentsTable->setSpan(hdrRow, 0, 1, 5);
                auto *hdr = new QTableWidgetItem(grp == 0 ? tr("Painel e alma do pilar") : tr("Fileira %1").arg(grp));
                hdr->setFlags(Qt::NoItemFlags);
                QFont hf = hdr->font();
                hf.setBold(true);
                hdr->setFont(hf);
                hdr->setBackground(QColor(0xe3, 0xeb, 0xf6));
                hdr->setForeground(QColor(0x0a, 0x6a, 0x9b));
                m_componentsTable->setItem(hdrRow, 0, hdr);

                for (const auto &comp : comps) {
                    if (comp.row != grp) {
                        continue;
                    }
                    const int r = m_componentsTable->rowCount();
                    m_componentsTable->insertRow(r);
                    m_componentsTable->setItem(r, 0, new QTableWidgetItem(QString::fromStdString(comp.name)));
                    m_componentsTable->setItem(r, 1, new QTableWidgetItem(QString::fromStdString(comp.symbol)));
                    m_componentsTable->setItem(r, 2, new QTableWidgetItem(comp.rigid ? tr("∞ (rígido)") : fmtNum(comp.stiffnessMm, 2)));
                    const double pct = (comp.row == 0 ? comp.shareOfTotal : comp.shareInRow) * 100.0;
                    const int bars = std::clamp(static_cast<int>(std::round(pct / 10.0)), 0, 10);
                    const QString barStr = QString(bars, QChar(0x2588)) + QString(10 - bars, QChar(0x2591));
                    m_componentsTable->setItem(r, 3, new QTableWidgetItem(QStringLiteral("%1 %2%").arg(barStr).arg(pct, 0, 'f', 1)));
                    m_componentsTable->setItem(r, 4, new QTableWidgetItem(comp.resistanceKn >= 0.0 ? fmtNum(comp.resistanceKn, 1) : QStringLiteral("—")));
                }
            }

            // Chips "Sobrepor com outra ligacao" do mesmo no (in.context.sameNode)
            if (m_overlayStrip && m_overlayLayout) {
                while (auto *item = m_overlayLayout->takeAt(0)) {
                    if (auto *w = item->widget()) {
                        delete w;
                    }
                    delete item;
                }
                QVector<NodeConnection> siblings;
                for (const auto &other : in.context.sameNode) {
                    if (other.id != c.id) {
                        siblings.append(other);
                    }
                }
                if (siblings.isEmpty()) {
                    m_overlayConnId = 0;
                    m_chart->clearOverlay();
                    m_overlayStrip->hide();
                } else {
                    auto *lbl = new QLabel(tr("Sobrepor com outra ligação do nó:"), m_overlayStrip);
                    lbl->setStyleSheet(QStringLiteral("color:#5b6777; font-weight:600; font-size:8.5pt;"));
                    m_overlayLayout->addWidget(lbl);
                    const double young = in.youngMPa;
                    bool keptSelection = false;
                    for (const auto &sib : siblings) {
                        auto *btn = new QPushButton(QStringLiteral("%1 · viga %2").arg(ConnectionStateService::idLabel(sib.id)).arg(sib.memberId), m_overlayStrip);
                        btn->setObjectName(QStringLiteral("overlayConn_%1").arg(sib.id));
                        btn->setCheckable(true);
                        const bool active = (m_overlayConnId == sib.id);
                        btn->setChecked(active);
                        if (active) {
                            keptSelection = true;
                        }
                        connect(btn, &QPushButton::toggled, this, [this, sib, young, btn](bool on) {
                            if (on) {
                                m_overlayConnId = sib.id;
                                for (auto *otherBtn : m_overlayStrip->findChildren<QPushButton *>()) {
                                    if (otherBtn != btn && otherBtn->isChecked()) {
                                        otherBtn->blockSignals(true);
                                        otherBtn->setChecked(false);
                                        otherBtn->blockSignals(false);
                                    }
                                }
                                if (young > 0.0) {
                                    const auto sibBoth = ConnectionMechanicalResponseService::evaluateBoth(sib, young, 40);
                                    m_chart->setOverlaySeries(MechanicalCurveWidget::seriesOf(sibBoth.positive),
                                                              MechanicalCurveWidget::seriesOf(sibBoth.negative),
                                                              ConnectionStateService::idLabel(sib.id));
                                }
                            } else if (m_overlayConnId == sib.id) {
                                m_overlayConnId = 0;
                                m_chart->clearOverlay();
                            }
                        });
                        m_overlayLayout->addWidget(btn);
                    }
                    m_overlayLayout->addStretch(1);
                    m_overlayStrip->show();
                    if (!keptSelection) {
                        m_overlayConnId = 0;
                        m_chart->clearOverlay();
                    }
                }
            }
        }
    }
    m_preview->setConnection(c, m_evaluation.maxRatio);
    m_geoPreview->setConnection(c, m_evaluation.maxRatio);   // A3: o desenho acompanha o rascunho
    m_checksVerif->setChecks(m_evaluation.checks);
    m_checksGeo->setChecks(m_evaluation.checks);
    m_dimensions->setText(dimensionsText());
    QString notice;
    const auto profViolations = m_cb.modelMember ? ConnectionService::profileViolations(c, m_cb.modelMember) : QStringList {};
    if (!profViolations.isEmpty()) {
        notice = tr("Desenho indisponível: o perfil da barra não é compatível com esta tipologia.\n\n%1").arg(profViolations.join(QStringLiteral("\n")));
    }
    m_preview->setNotice(notice);
    m_geoPreview->setNotice(notice);
    if (m_mechPreview) {
        m_mechPreview->setNotice(notice);
    }
    m_useModel->setEnabled(m_editing && !m_oldVersion && hasModelDivergence());
    m_fillDefaults->setVisible(!missingRequiredKeys().isEmpty());
    {
        const QString missingText = missingDataText();
        m_missingText->setText(missingText);
        m_missingText->setVisible(!missingText.isEmpty());
        m_goToField->setVisible(!missingText.isEmpty() && !m_oldVersion);
    }
    m_presumed->setText(presumedWarningText());
    m_markReviewed->setVisible(!m_oldVersion && !ConnectionService::pendingDefaultKeys(current()).isEmpty());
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
    if (m_cb.versions) {
        refreshHistoryTab();
        refreshVersionComparison();
    }
    applyMechanicalVisibility(TypologyCapabilityService::mechanicalModelValidated(c.type));
}

// R7: tipologia sem modelo mecanico validado mostra so resistencia. Nada do calculo muda: apenas o que e exibido (abas, regua de rigidez, tabela direcional, grafico M-theta, classificacao).
void ConnectionSheet::applyMechanicalVisibility(bool validated)
{
    if (!m_noMechanicalLine && m_verdictResBadge && m_verdictResBadge->parentWidget() && m_verdictResBadge->parentWidget()->parentWidget()) {
        m_noMechanicalLine = new QLabel(tr("Modelo mecânico (rigidez e curva M–θ): não disponível para esta ligação"), m_verdictResBadge->parentWidget()->parentWidget());
        m_noMechanicalLine->setObjectName(QStringLiteral("noMechanicalModelLine"));
        m_noMechanicalLine->setWordWrap(true);
        m_noMechanicalLine->setStyleSheet(QStringLiteral("QLabel { color:#404a58; background:#eef2f7; border-left:4px solid #5f7d8c; padding:6px 10px; }"));
        if (auto *lay = qobject_cast<QVBoxLayout *>(m_verdictResBadge->parentWidget()->parentWidget()->layout())) {
            lay->insertWidget(1, m_noMechanicalLine);
        }
    }
    const bool show = validated;
    for (QWidget *w : std::initializer_list<QWidget *> {m_stiffnessRuler, m_directionalTable, m_chipRequirement, m_compareChart}) {
        if (w) {
            w->setVisible(show);
        }
    }
    if (m_verdictReqBadge && m_verdictReqBadge->parentWidget()) {
        m_verdictReqBadge->parentWidget()->setVisible(show);   // cartao "Comportamento requerido do no" (classificacao)
    }
    if (m_whyNotMeeting && !show) {
        m_whyNotMeeting->hide();
    }
    if (m_noMechanicalLine) {
        m_noMechanicalLine->setVisible(!show);
    }
    for (int i = 0; i < m_tabs->count(); ++i) {
        const QString t = m_tabs->tabText(i);
        if (t == tr("Resposta mecânica") || t == tr("Classificação")) {
            m_tabs->setTabVisible(i, show);
        }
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
    lines << decimalComma(ConnectionService::partsText(m_evaluation));
    lines << tr("Resistência: %1").arg(ConnectionStateService::resistanceText(m_state));
    if (TypologyCapabilityService::mechanicalModelValidated(c.type)) {
        lines << tr("Requerido: %1").arg(ConnectionStateService::requirementText(m_state));
        lines << tr("Resposta mecânica: %1").arg(ConnectionStateService::mechanicalText(m_state));
    } else {
        lines << tr("Modelo mecânico (rigidez e curva M–θ): não disponível para esta ligação");
    }
    lines << tr("Situação geral: %1").arg(ConnectionStateService::overallText(m_state));
    if (!m_state.cause.isEmpty()) {
        lines << tr("Causa: %1").arg(m_state.cause);
    }
    if (m_state.requiredKind == QString::fromStdString(Structura::Design::JointEngine::requiredKindName(Structura::Design::JointEngine::RequiredKind::Rigid))) {
        if (const QString warning = ConnectionService::flexibleAgainstRigidWarning(c.type); !warning.isEmpty()) {
            lines << warning;
        }
    }
    if (const QStringList premises = ConnectionService::assumedPremises(c); !premises.isEmpty()) {
        lines << QString();
        lines << tr("Premissas adotadas (não informadas por você):");
        for (const QString &p : premises) {
            lines << QStringLiteral("• ") + p;
        }
        lines << tr("• Método de cálculo versão 3: resultados salvos antes podem mudar por mudança de método (caminhos do bloco de cisalhamento e largura do furo, 6.5.6 e 5.2.4.1).");
    }
    return lines.join(QLatin1Char('\n'));
}

QString ConnectionSheet::overviewHtml() const
{
    // X3(j): o mesmo conteudo de overviewText() em tabela curta; o simbolo de "indeterminado" (que aparecia como "??") vira palavra, com legenda
    QString rows, other;
    bool indeterminate = false, premises = false;
    const QStringList lines = overviewText().split(QLatin1Char('\n'));
    for (QString line : lines) {
        if (line.contains(QChar(0x2047))) {
            indeterminate = true;
            line.remove(QString(QChar(0x2047)) + QLatin1Char(' '));
            line.remove(QChar(0x2047));
        }
        premises = premises || line.startsWith(tr("Premissas adotadas"));
        const int colon = line.indexOf(QStringLiteral(": "));
        if (!premises && colon > 0 && colon <= 40) {
            rows += QStringLiteral("<tr><td style='padding:1px 8px 1px 0'><b>%1</b></td><td style='padding:1px 0'>%2</td></tr>")
                        .arg(line.left(colon).toHtmlEscaped(), line.mid(colon + 2).toHtmlEscaped());
        } else if (!line.isEmpty()) {
            other += QStringLiteral("<p style='margin:2px 0'>%1</p>").arg(line.toHtmlEscaped());
        }
    }
    if (indeterminate) {
        other += QStringLiteral("<p style='margin:4px 0; color:#5b6777'><i>%1</i></p>")
                     .arg(tr("Legenda — indeterminado: o programa não tem modelo ou dados para decidir; não é aprovação nem reprovação.").toHtmlEscaped());
    }
    return QStringLiteral("<table cellspacing='0'>%1</table>%2").arg(rows, other);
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
    if (m_state.baseMjRdKnm > 0.0) {
        lines << tr("Mj,Rd da base com tração nos chumbadores (EN 1993-1-8, complementar à NBR) = %1 kN·m").arg(number(m_state.baseMjRdKnm));
    }
    if (!m_state.baseMjRdNote.isEmpty()) {
        lines << m_state.baseMjRdNote;
    }
    if (const QString method = ConnectionStateService::stiffnessMethodNote(m_state); !method.isEmpty()) {
        lines << method;
    }
    return lines.join(QLatin1Char('\n'));
}

QString ConnectionSheet::chartStatusText(bool positive) const
{
    return m_chart ? (positive ? m_chart->accessibleDescription() : m_chart->accessibleName()) : QString();
}

QString ConnectionSheet::verificationsText() const
{
    const QString body = ConnectionService::memorialText(current(), m_forces, m_evaluation, ConnectionStateService::requirementVerdict(m_state));
    if (!m_cb.versions) {
        return body;
    }
    const QString tag = QStringLiteral("L-%1 · v%2").arg(m_base.id, 3, 10, QLatin1Char('0')).arg(currentVersionNumber());
    const QString prefix = hasUnsavedDraft() ? tr("%1 (rascunho não aplicado)\n").arg(tag) : (tag + QLatin1Char('\n'));
    return prefix + body;
}

QString ConnectionSheet::classificationText() const
{
    QStringList lines;
    lines << tr("Comportamento requerido: %1").arg(ConnectionStateService::requirementText(m_state));
    if (const QString method = ConnectionStateService::stiffnessMethodNote(m_state); !method.isEmpty()) {
        lines << method;
    }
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
    if (key == QLatin1String("tRows") && m_draft.type == NodeConnection::kEndPlate) {
        QTimer::singleShot(0, this, [this]() { rebuildEditor(); });
    }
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
    QStringList lines = ConnectionService::presumedWarnings(current());
    lines << ConnectionService::materialSteelWarnings(current(), m_cb.modelMember);   // F9: so aviso
    // Fase 5.1 (classe ii): declara explicitamente quando o desenho/3D usa dimensoes presumidas por chaves ausentes (sem efeito no calculo)
    const QStringList missing = missingRequiredKeys();
    if (!missing.isEmpty()) {
        QStringList labels;
        for (const QString &key : missing) {
            labels << ConnectionService::fieldPlace(current().type, key);
        }
        lines << tr("Desenho/3D exibido com dimensões presumidas para os dados ausentes (%1) — não afeta o cálculo.").arg(labels.join(QStringLiteral("; ")));
    }
    return lines.join(QLatin1Char(10));
}

QStringList ConnectionSheet::missingRequiredKeys() const
{
    return ConnectionService::requiredMissingKeys(current(), m_cb.modelMember ? m_cb.modelMember : ConnectionService::withoutModel());
}

QStringList ConnectionSheet::pendingDefaultKeys() const
{
    return ConnectionService::pendingDefaultKeys(current());
}

QString ConnectionSheet::missingDataText() const
{
    const NodeConnection &c = current();
    return ConnectionService::missingDataMessage(c.type, ConnectionService::missingKeysOf(c, m_cb.modelMember ? m_cb.modelMember : ConnectionService::withoutModel()));
}

bool ConnectionSheet::fieldVisible(const QString &key) const
{
    for (QWidget *w : findChildren<QWidget *>()) {
        if (w->property("fieldKey").toString() == key) {
            return w->isVisibleTo(m_tabs->currentWidget());
        }
    }
    return false;
}

QString ConnectionSheet::focusedFieldKey() const
{
    for (QWidget *w = QApplication::focusWidget(); w; w = w->parentWidget()) {
        if (const QString key = w->property("fieldKey").toString(); !key.isEmpty()) {
            return key;
        }
    }
    return {};
}

bool ConnectionSheet::goToField(const QString &requestedKey)
{
    if (m_oldVersion) {
        return false;
    }
    const NodeConnection &base = current();
    QString key = requestedKey;
    if (key.isEmpty()) {
        const QStringList missing = ConnectionService::missingKeysOf(base, m_cb.modelMember ? m_cb.modelMember : ConnectionService::withoutModel());
        if (missing.isEmpty()) {
            return false;
        }
        key = missing.first();
    }
    ensureDraft();
    if (m_tabs && m_geometryPage) {
        m_tabs->setCurrentWidget(m_geometryPage);
    }
    for (const ConnectionService::FieldDef &def : ConnectionService::fields(current().type)) {   // grupo recolhido: abre antes de procurar o campo
        if (def.key == key && m_collapsedGroups.contains(def.group)) {
            m_collapsedGroups.remove(def.group);
            rebuildEditor();
            break;
        }
    }
    const auto focusField = [this, key]() -> bool {
        for (QWidget *w : findChildren<QWidget *>()) {
            if (w->property("fieldKey").toString() != key) {
                continue;
            }
            for (QWidget *p = w->parentWidget(); p; p = p->parentWidget()) {
                if (auto *scroll = qobject_cast<QScrollArea *>(p)) {
                    scroll->ensureWidgetVisible(w);
                    break;
                }
            }
            w->setFocus(Qt::OtherFocusReason);
            return true;
        }
        return false;
    };
    const bool found = focusField();
    if (found) {
        m_lastGoToKey = key;
        QTimer::singleShot(0, this, [focusField]() { focusField(); });   // o formulario pode ser refeito logo apos o rascunho abrir: o foco volta ao campo
    }
    return found;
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
    if (m_cb.versions) {
        return tr("L-%1 · v%2 — %3").arg(m_base.id, 3, 10, QLatin1Char('0')).arg(currentVersionNumber()).arg(ConnectionService::typeName(current().type));
    }
    return tr("%1 — %2").arg(ConnectionStateService::idLabel(m_base.id)).arg(ConnectionService::typeName(current().type));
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
    return tr("Resistência: %1").arg(ConnectionStateService::resistanceChip(m_state));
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

int ConnectionSheet::currentVersionNumber() const
{
    int maxVer = 1;
    for (const auto &v : m_cachedVersions) {
        maxVer = std::max(maxVer, v.versionNumber);
    }
    return maxVer;
}

void ConnectionSheet::refreshHistoryTab()
{
    if (!m_historyTable || !m_cb.versions) {
        return;
    }
    m_cachedVersions = m_cb.versions(m_base.id);
    const int latest = currentVersionNumber();
    QVector<Structura::App::ProjectData::ConnectionVersion> ordered = m_cachedVersions;
    std::sort(ordered.begin(), ordered.end(), [](const auto &a, const auto &b) { return a.versionNumber > b.versionNumber; });

    auto verdictColor = [](const QString &text) -> QColor {
        if (text.contains(QStringLiteral("✔"))) {
            return QColor(QStringLiteral("#1b7a3d"));
        }
        if (text.contains(QStringLiteral("✖"))) {
            return QColor(QStringLiteral("#c62828"));
        }
        if (text.contains(QStringLiteral("⊘")) || text.contains(QStringLiteral("▲")) || text.contains(QStringLiteral("⁇"))) {
            return QColor(QStringLiteral("#8a5a00"));
        }
        return QColor(QStringLiteral("#5b6777"));
    };

    m_historyTable->setRowCount(ordered.size());
    for (int r = 0; r < ordered.size(); ++r) {
        const auto &v = ordered.at(r);
        QString verLabel = QStringLiteral("v%1").arg(v.versionNumber);
        if (v.versionNumber == latest) {
            verLabel += tr(" (atual)");
        }
        if (v.pinned) {
            verLabel += QStringLiteral(" ★");
        }
        auto *verItem = new QTableWidgetItem(verLabel);
        verItem->setData(Qt::UserRole, v.versionNumber);
        m_historyTable->setItem(r, 0, verItem);

        const QString dateStr = v.timestampEpoch > 0
            ? QDateTime::fromSecsSinceEpoch(v.timestampEpoch).toString(QStringLiteral("dd/MM/yyyy HH:mm"))
            : QStringLiteral("—");
        m_historyTable->setItem(r, 1, new QTableWidgetItem(dateStr));
        m_historyTable->setItem(r, 2, new QTableWidgetItem(v.origin.isEmpty() ? QStringLiteral("—") : v.origin));
        m_historyTable->setItem(r, 3, new QTableWidgetItem(ConnectionService::typeName(v.snapshot.type)));

        const QString resTxt = v.era.resistanceVerdict.isEmpty() ? tr("— sem registro") : v.era.resistanceVerdict;
        auto *resItem = new QTableWidgetItem(resTxt);
        resItem->setForeground(verdictColor(resTxt));
        m_historyTable->setItem(r, 4, resItem);

        const QString reqTxt = v.era.requirementVerdict.isEmpty() ? tr("— sem registro") : v.era.requirementVerdict;
        auto *reqItem = new QTableWidgetItem(reqTxt);
        reqItem->setForeground(verdictColor(reqTxt));
        m_historyTable->setItem(r, 5, reqItem);

        m_historyTable->setItem(r, 6, new QTableWidgetItem(v.note));
    }

    // Atualiza combos da comparacao (padrao: penultima x atual sempre que o conjunto de versoes muda)
    if (m_compareVerACombo && m_compareVerBCombo) {
        const bool countChanged = m_compareVerACombo->count() != ordered.size();
        const int prevA = m_compareVerACombo->currentData().toInt();
        const int prevB = m_compareVerBCombo->currentData().toInt();
        m_updatingCompareCombos = true;
        m_compareVerACombo->clear();
        m_compareVerBCombo->clear();
        for (const auto &v : ordered) {
            const QString label = v.versionNumber == latest
                ? tr("v%1 (atual) — %2").arg(v.versionNumber).arg(v.origin)
                : tr("v%1 — %2").arg(v.versionNumber).arg(v.origin);
            m_compareVerACombo->addItem(label, v.versionNumber);
            m_compareVerBCombo->addItem(label, v.versionNumber);
        }
        const int defaultB = ordered.isEmpty() ? 0 : ordered.first().versionNumber;
        const int defaultA = ordered.size() >= 2 ? ordered.at(1).versionNumber : defaultB;
        const int idxA = m_compareVerACombo->findData((!countChanged && prevA > 0) ? prevA : defaultA);
        const int idxB = m_compareVerBCombo->findData((!countChanged && prevB > 0) ? prevB : defaultB);
        m_compareVerACombo->setCurrentIndex(idxA >= 0 ? idxA : (ordered.size() >= 2 ? 1 : 0));
        m_compareVerBCombo->setCurrentIndex(idxB >= 0 ? idxB : 0);
        m_updatingCompareCombos = false;
    }
    // X3(i): com uma unica versao nao ha o que comparar: o bloco some
    if (m_versionComparisonSection && m_cb.versions) {
        m_versionComparisonSection->setVisible(ordered.size() >= 2);
    }

    updateHistoryButtons();
}

void ConnectionSheet::updateHistoryButtons()
{
    if (!m_historyTable || !m_historyCompareCurrentBtn) {
        return;
    }
    QList<int> sel;
    for (const QModelIndex &idx : m_historyTable->selectionModel()->selectedRows()) {
        if (const auto *it = m_historyTable->item(idx.row(), 0)) {
            sel.append(it->data(Qt::UserRole).toInt());
        }
    }
    const int latest = currentVersionNumber();
    const bool one = sel.size() == 1;
    const bool oneNotLatest = one && sel.first() != latest;
    m_historyCompareCurrentBtn->setEnabled(oneNotLatest);
    m_historyCompareTwoBtn->setEnabled(sel.size() == 2);
    m_historyEditNoteBtn->setEnabled(one && static_cast<bool>(m_cb.setVersionNote));
    m_historyPinBtn->setEnabled(one && static_cast<bool>(m_cb.setVersionPinned));
    m_historyRestoreBtn->setEnabled(oneNotLatest && static_cast<bool>(m_cb.restoreVersion));
}

void ConnectionSheet::compareVersionsInClassification(int verA, int verB)
{
    if (!m_compareVerACombo || !m_compareVerBCombo) {
        return;
    }
    m_updatingCompareCombos = true;
    const int idxA = m_compareVerACombo->findData(verA);
    const int idxB = m_compareVerBCombo->findData(verB);
    if (idxA >= 0) {
        m_compareVerACombo->setCurrentIndex(idxA);
    }
    if (idxB >= 0) {
        m_compareVerBCombo->setCurrentIndex(idxB);
    }
    m_updatingCompareCombos = false;
    refreshVersionComparison();
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (m_tabs->tabText(i) == tr("Visão geral")) {
            m_tabs->setCurrentIndex(i);
            break;
        }
    }
}

void ConnectionSheet::refreshVersionComparison()
{
    if (!m_compareVerACombo || !m_compareVerBCombo || !m_compareParamsTable || !m_compareResultsTable || !m_compareChart) {
        return;
    }
    const bool comparable = m_cachedVersions.size() >= 2;   // com uma so versao nao se compara a versao com ela mesma
    m_compareSelectors->setVisible(comparable);
    m_compareBody->setVisible(comparable);
    m_compareSingleNotice->setVisible(!comparable);
    if (!comparable) {
        m_compareSingleNotice->setText(m_cachedVersions.isEmpty() ? tr("Ainda não há versão registrada desta ligação.")
                                                                  : tr("Só há uma versão desta ligação: não há o que comparar."));
    }
    const int verA = m_compareVerACombo->currentData().toInt();
    const int verB = m_compareVerBCombo->currentData().toInt();
    const Structura::App::ProjectData::ConnectionVersion *vA = nullptr;
    const Structura::App::ProjectData::ConnectionVersion *vB = nullptr;
    for (const auto &v : m_cachedVersions) {
        if (v.versionNumber == verA) {
            vA = &v;
        }
        if (v.versionNumber == verB) {
            vB = &v;
        }
    }
    if (!vA || !vB) {
        m_compareParamsTable->setRowCount(0);
        m_compareResultsTable->setRowCount(0);
        m_compareIncompatibleLabel->hide();
        m_compareEraNotice->hide();
        return;
    }

    // 1. Parametros alterados com rotulo legivel e unidade (nunca chave crua; ignora derivadas/visuais via lista unica)
    auto readableLabel = [&](const QString &key) -> QString {
        if (key == QLatin1String("type")) return tr("Tipologia");
        if (key == QLatin1String("grade")) return tr("Parafuso");
        if (key == QLatin1String("atEnd")) return tr("Extremidade da barra");
        if (key == QLatin1String("nodeId")) return tr("Nó");
        if (key == QLatin1String("memberId")) return tr("Viga");
        auto findIn = [&](int type) -> QString {
            for (const auto &f : ConnectionService::fields(type)) {
                if (f.key == key) {
                    const QString unit = f.suffix.trimmed();
                    return unit.isEmpty() ? f.label : QStringLiteral("%1 (%2)").arg(f.label, unit);
                }
            }
            return {};
        };
        if (const QString lbl = findIn(vB->snapshot.type); !lbl.isEmpty()) {
            return lbl;
        }
        if (const QString lbl = findIn(vA->snapshot.type); !lbl.isEmpty()) {
            return lbl;
        }
        return key;
    };

    const auto diffs = ConnectionHistoryService::diffParameters(vA->snapshot, vB->snapshot);
    m_compareParamsTable->setRowCount(diffs.size());
    for (int r = 0; r < diffs.size(); ++r) {
        const auto &d = diffs.at(r);
        m_compareParamsTable->setItem(r, 0, new QTableWidgetItem(readableLabel(d.key)));
        m_compareParamsTable->setItem(r, 1, new QTableWidgetItem(d.key == QLatin1String("type") ? ConnectionService::typeName(d.valueA.toInt()) : d.valueA));
        m_compareParamsTable->setItem(r, 2, new QTableWidgetItem(d.key == QLatin1String("type") ? ConnectionService::typeName(d.valueB.toInt()) : d.valueB));
        const QString deltaStr = d.numeric ? QStringLiteral("%1%2").arg(d.delta > 0.0 ? QStringLiteral("+") : QString()).arg(QString::number(d.delta, 'g', 6)) : QStringLiteral("—");
        m_compareParamsTable->setItem(r, 3, new QTableWidgetItem(deltaStr));
    }

    // 2. Checagem de compatibilidade com o modelo atual (E5)
    const StateInputs baseIn = inputs(m_base);
    const auto lookup = baseIn.context.lookup ? baseIn.context.lookup : m_cb.modelMember;
    const auto compatA = ConnectionHistoryService::checkCompatibilityWithCurrentModel(*vA, m_base, lookup);
    const auto compatB = ConnectionHistoryService::checkCompatibilityWithCurrentModel(*vB, m_base, lookup);

    QStringList incompatMsgs;
    if (!compatA.compatible) {
        incompatMsgs << tr("v%1: %2 (%3)").arg(vA->versionNumber).arg(compatA.statusText, compatA.detail);
    }
    if (!compatB.compatible && verB != verA) {
        incompatMsgs << tr("v%1: %2 (%3)").arg(vB->versionNumber).arg(compatB.statusText, compatB.detail);
    }
    if (!incompatMsgs.isEmpty()) {
        m_compareIncompatibleLabel->setText(incompatMsgs.join(QLatin1Char('\n')));
        m_compareIncompatibleLabel->show();
    } else {
        m_compareIncompatibleLabel->hide();
    }

    // 3. Aviso quando o fingerprint do modelo/analise na epoca difere do atual (mostra resumo da epoca a parte).
    // A1(b): compara com `baseIn.context.analysisFingerprint` (do modelo/analise), nunca com `m_state.fingerprint` (que inclui a propria ligacao).
    const QString currentModelFp = baseIn.context.analysisFingerprint;
    QStringList eraNotices;
    auto checkEra = [&](const Structura::App::ProjectData::ConnectionVersion &v) {
        if (!v.era.modelFingerprint.isEmpty() && !currentModelFp.isEmpty() && v.era.modelFingerprint != currentModelFp) {
            if (!TypologyCapabilityService::mechanicalModelValidated(current().type)) {
                eraNotices << tr("O modelo mudou desde v%1 — resumo registrado na época: Resistência %2 | η = %3")
                                  .arg(v.versionNumber)
                                  .arg(v.era.resistanceVerdict.isEmpty() ? tr("— sem registro") : v.era.resistanceVerdict)
                                  .arg(QString::number(v.era.etaMax, 'f', 2));
                return;
            }
            eraNotices << tr("O modelo mudou desde v%1 — resumo registrado na época: Resistência %2 | Requerido %3 | η = %4 | Sj,ini (+/−) = %5 / %6 kN·m/rad | Mj,Rd (+/−) = %7 / %8 kN·m")
                              .arg(v.versionNumber)
                              .arg(v.era.resistanceVerdict.isEmpty() ? tr("— sem registro") : v.era.resistanceVerdict)
                              .arg(v.era.requirementVerdict.isEmpty() ? tr("— sem registro") : v.era.requirementVerdict)
                              .arg(QString::number(v.era.etaMax, 'f', 2))
                              .arg(QString::number(v.era.sjIniPos, 'f', 1))
                              .arg(QString::number(v.era.sjIniNeg, 'f', 1))
                              .arg(QString::number(v.era.mjRdPos, 'f', 1))
                              .arg(QString::number(v.era.mjRdNeg, 'f', 1));
        }
    };
    checkEra(*vA);
    if (verB != verA) {
        checkEra(*vB);
    }
    if (!eraNotices.isEmpty()) {
        m_compareEraNotice->setText(eraNotices.join(QLatin1Char('\n')));
        m_compareEraNotice->show();
    } else {
        m_compareEraNotice->hide();
    }

    // 4. Recalculo sobre o modelo atual (resistencia + resposta mecanica + requerido)
    struct EvalPair {
        bool compatible {true};
        ConnectionState st;
        ConnectionService::Evaluation ev;
        ConnectionMechanicalBoth mech;
    };
    auto evalOnCurrentModel = [&](const Structura::App::ProjectData::ConnectionVersion &v, bool compat) -> EvalPair {
        EvalPair ep;
        ep.compatible = compat;
        if (!compat) {
            return ep;
        }
        StateInputs in = inputs(v.snapshot);
        in.forces = m_cb.forces ? m_cb.forces(v.snapshot) : m_forces;
        in.withMechanical = true;
        ep.st = ConnectionStateService::compute(v.snapshot, in);
        ep.ev = ConnectionService::evaluate(v.snapshot, in.forces.value_or(ConnectionService::Forces {}), in.context.lookup);
        if (in.youngMPa > 0.0) {
            ep.mech = ConnectionMechanicalResponseService::evaluateBoth(v.snapshot, in.youngMPa, 40);
        }
        return ep;
    };
    const EvalPair rA = evalOnCurrentModel(*vA, compatA.compatible);
    const EvalPair rB = evalOnCurrentModel(*vB, compatB.compatible);

    auto fmtVal = [](const EvalPair &ep, const std::function<QString(const EvalPair &)> &fn) -> QString {
        return ep.compatible ? fn(ep) : ConnectionHistoryService::incompatibleModelStatusText();
    };
    auto fmtPair = [](double p, double n) {
        return QStringLiteral("%1 / %2").arg(p > 0.0 ? QString::number(p, 'f', 1) : QStringLiteral("—"),
                                             n > 0.0 ? QString::number(n, 'f', 1) : QStringLiteral("—"));
    };

    QList<QPair<QString, std::function<QString(const EvalPair &)>>> rows {
        {tr("Resistência"), [](const EvalPair &ep) { return ConnectionStateService::resistanceText(ep.st); }},
        {tr("η máx"), [](const EvalPair &ep) { return ep.st.resistance == ResistanceStatus::Unverifiable ? QStringLiteral("—") : QString::number(ep.st.eta, 'f', 2); }},
        {tr("Verificação governante"), [](const EvalPair &ep) { return ep.ev.governing.isEmpty() ? QStringLiteral("—") : ep.ev.governing; }},
        {tr("Sj,ini (+ / −) (kN·m/rad)"), [&](const EvalPair &ep) { return fmtPair(ep.mech.positive.initialStiffnessKnm, ep.mech.negative.initialStiffnessKnm); }},
        {tr("Mj,Rd (+ / −) (kN·m)"), [&](const EvalPair &ep) {
             const double mp = ep.mech.positive.available ? ep.mech.positive.resistanceKnm : ep.mech.positive.nbrResistanceKnm;
             const double mn = ep.mech.negative.available ? ep.mech.negative.resistanceKnm : ep.mech.negative.nbrResistanceKnm;
             return fmtPair(mp, mn);
         }},
        {tr("Classe (+ / −)"), [](const EvalPair &ep) {
             return QStringLiteral("%1 / %2").arg(ep.st.positiveClass.isEmpty() ? QStringLiteral("—") : ep.st.positiveClass,
                                                  ep.st.negativeClass.isEmpty() ? QStringLiteral("—") : ep.st.negativeClass);
         }},
        {tr("Ao requerido"), [](const EvalPair &ep) { return ConnectionStateService::requirementText(ep.st); }},
    };

    if (!TypologyCapabilityService::mechanicalModelValidated(current().type)) {
        // R7/T1: sem modelo mecanico validado nao ha rigidez, classe nem comparacao com o requerido nas versoes
        const QStringList hidden {tr("Sj,ini (+ / −) (kN·m/rad)"), tr("Classe (+ / −)"), tr("Ao requerido")};
        rows.erase(std::remove_if(rows.begin(), rows.end(), [&hidden](const auto &row) { return hidden.contains(row.first); }), rows.end());
    }
    m_compareResultsTable->setHorizontalHeaderLabels({tr("Indicador (modelo atual)"), tr("v%1").arg(verA), tr("v%1").arg(verB)});
    m_compareResultsTable->setRowCount(rows.size());
    for (int r = 0; r < rows.size(); ++r) {
        m_compareResultsTable->setItem(r, 0, new QTableWidgetItem(rows.at(r).first));
        m_compareResultsTable->setItem(r, 1, new QTableWidgetItem(fmtVal(rA, rows.at(r).second)));
        m_compareResultsTable->setItem(r, 2, new QTableWidgetItem(fmtVal(rB, rows.at(r).second)));
    }
    // B2: exibe todas as linhas das tabelas de comparacao sem rolagem interna (rolagem apenas na aba)
    auto fitTableHeight = [](QTableWidget *tbl) {
        tbl->resizeRowsToContents();
        const int hdr = std::max(tbl->horizontalHeader()->height(), tbl->horizontalHeader()->sizeHint().height());
        int total = hdr + 6;
        for (int r = 0; r < tbl->rowCount(); ++r) {
            total += std::max(tbl->rowHeight(r), 24);
        }
        tbl->setFixedHeight(std::max(total, hdr + 32));
    };
    fitTableHeight(m_compareParamsTable);
    fitTableHeight(m_compareResultsTable);

    // 5. Curva M-teta sobreposta das duas versoes (setOverlaySeries)
    if (rB.compatible) {
        m_compareChart->setDual(MechanicalCurveWidget::seriesOf(rB.mech.positive), MechanicalCurveWidget::seriesOf(rB.mech.negative));
    } else {
        m_compareChart->setDual({}, {});
    }
    if (rA.compatible && verA != verB) {
        m_compareChart->setOverlaySeries(MechanicalCurveWidget::seriesOf(rA.mech.positive),
                                         MechanicalCurveWidget::seriesOf(rA.mech.negative),
                                         QStringLiteral("v%1").arg(verA));
    } else {
        m_compareChart->clearOverlay();
    }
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
    return tr("Limite da verificação NBR da mesa do pilar: alavanca na mesa do pilar validada pelo programa só para 1 fileira tracionada; "
              "a norma não impõe esse limite (NBR 8800:2024, 6.3.5.4). Com %1 fileiras essa verificação obrigatória fica NÃO VERIFICÁVEL. "
              "\"Usar 1 fileira tracionada\" reduz a capacidade dos parafusos tracionados.").arg(rows);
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

int ConnectionSheet::preferredTopHeight(int total)
{
    return static_cast<int>(total * 0.80);   // o 3D fica com o restante; a divisoria continua arrastavel e a escolha e lembrada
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
        const int base = ConnectionCatalog::baseType(proposed.type);
        const bool endPlate = base == NodeConnection::kEndPlate || proposed.type == 147 || proposed.type == 135;
        m_proposalNotice->setText(endPlate ? tr("Nenhuma chapa atende todas as verificações; sem proposta.") : tr("Nenhuma combinação atende todas as verificações; sem proposta."));
        m_proposalNotice->show();
        return false;
    }
    pushUndo();
    m_draft = proposed;
    refresh();
    rebuildEditor();
    return true;
}

int ConnectionSheet::desiredEditorColumns() const
{
    return 1;   // X3(b): uma coluna de campos, com o rotulo perto do valor
}

void ConnectionSheet::fitDirectionalTable()
{
    if (!m_directionalTable) {
        return;
    }
    QHeaderView *h = m_directionalTable->horizontalHeader();
    h->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_directionalTable->resizeColumnsToContents();
    // X3(b): so quando o conteudo nao cabe, as colunas repartem a largura e o texto quebra linha (sem rolagem horizontal)
    const int available = width() - 46;   // largura util da aba (o viewport so e dimensionado depois do layout)
    if (available > 0 && h->length() > available) {
        h->setSectionResizeMode(QHeaderView::Stretch);
    }
    m_directionalTable->setWordWrap(true);
    m_directionalTable->resizeRowsToContents();
}

void ConnectionSheet::arrangeForWidth()
{
    fitDirectionalTable();
    const bool narrow = width() < kStackBelowWidth;
    if (m_geoSplitter && (m_geoSplitter->orientation() == Qt::Vertical) != narrow) {
        // estreita: desenho cotado ACIMA dos campos; larga: campos a esquerda e desenho a direita
        QWidget *drawing = m_geoPreview->parentWidget();
        m_geoSplitter->setOrientation(narrow ? Qt::Vertical : Qt::Horizontal);
        m_geoSplitter->insertWidget(narrow ? 0 : 1, drawing);
        m_geoSplitter->setStretchFactor(0, narrow ? 2 : 3);
        m_geoSplitter->setStretchFactor(1, narrow ? 3 : 2);
    }
    if (m_overviewLayout) {
        m_overviewLayout->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        m_overviewLayout->parentWidget()->setMinimumHeight(narrow ? 460 : 240);
    }
}

bool ConnectionSheet::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_mechViewport && (event->type() == QEvent::Resize || event->type() == QEvent::Show)) {
        fitMechanicalChart();
    }
    return QWidget::eventFilter(watched, event);
}

void ConnectionSheet::fitMechanicalChart()
{
    if (!m_mechViewport || !m_mechChartHost || !m_mechKpiRow) {
        return;
    }
    const int available = m_mechViewport->height();
    const bool compact = available < 420;   // painel baixo (faixa normal): cartoes sem a linha de unidade
    for (auto *hint : m_mechViewport->findChildren<QLabel *>(QStringLiteral("kpiUnitHint"))) {
        hint->setVisible(!compact);
    }
    // cartoes baixos no painel normal: o que se ganha em altura vai para a tabela de componentes
    for (int i = 0; i < m_mechKpiRow->count(); ++i) {
        if (auto *card = m_mechKpiRow->itemAt(i)->widget(); card && card->layout()) {
            card->layout()->setContentsMargins(10, compact ? 2 : 8, 10, compact ? 2 : 8);
        }
    }
    m_mechKpiRow->invalidate();
    if (available >= 640) {
        m_mechChartHost->setMinimumHeight(0);
        m_mechChartHost->setMaximumHeight(QWIDGETSIZE_MAX);
        m_componentsTable->setMinimumHeight(270);
        return;
    }
    auto *page = m_mechChartHost->window() ? m_mechChartHost->parentWidget()->parentWidget() : nullptr;
    const int above = (page && page->layout() ? page->layout()->contentsMargins().top() + page->layout()->spacing() : 12) + m_mechKpiRow->sizeHint().height();
    const int rest = available - above - 4;
    // painel medio: o grafico fica fixo e a tabela de componentes aparece logo abaixo, com rolagem propria; painel muito baixo: so o grafico, a pagina rola
    constexpr int kChartMin = 140;
    constexpr int kTableMin = 76;
    m_componentsTable->setMinimumHeight(kTableMin);
    const int chart = rest >= kChartMin + kTableMin + 6 ? std::max(kChartMin, rest - 6 - std::max(kTableMin, rest * 2 / 5)) : std::max(140, rest);
    m_mechChartHost->setFixedHeight(chart);
}

void ConnectionSheet::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    arrangeForWidth();
    if (m_editor && m_editorColumns > 0 && desiredEditorColumns() != m_editorColumns) {
        bool anyFocused = false;
        for (auto it = m_fieldBoxes.constBegin(); it != m_fieldBoxes.constEnd(); ++it) {
            anyFocused = anyFocused || (it.value() && it.value()->hasFocus());
        }
        if (!anyFocused) {
            rebuildEditor();
        }
    }
}

void ConnectionSheet::rebuildEditor()
{
    auto *scroll = qobject_cast<QScrollArea *>(m_editor->property("scroll").value<QObject *>());
    m_geometryText->hide();   // ajuste 0.2: os campos ficam sempre visiveis e editaveis (rascunho so vale ao Aplicar); o texto continua para leitura (geometryText)
    if (scroll) {
        scroll->show();
    }
    const int editorCols = desiredEditorColumns();
    m_editorColumns = editorCols;
    m_fieldBoxes.clear();
    while (m_editorForm->rowCount() > 0) {
        m_editorForm->removeRow(0);
    }
    const bool readOnlyResult = m_oldVersion;
    const NodeConnection &c = m_draft;
    if (!readOnlyResult && c.type == NodeConnection::kEndPlate && c.values.value(QStringLiteral("tRows"), 2.0) >= 1.5) {
        auto *notice = new QLabel(oneRowNotice());
        notice->setWordWrap(true);
        notice->setStyleSheet(QStringLiteral("QLabel { color:#7a4b00; background:#fff6e0; border-left:4px solid #e0a100; padding:6px 8px; }"));
        auto *button = new QPushButton(tr("Usar 1 fileira tracionada"));
        connect(button, &QPushButton::clicked, this, [this]() { ensureDraft(); useOneRow(); });
        m_editorForm->addRow(notice);
        m_editorForm->addRow(button);
    }
    if (!ConnectionService::steelKeys(c.type).first.isEmpty()) {
        auto *preset = new WheelCombo;
        preset->addItem(tr("(escolher…)"), QString());
        preset->setToolTip(tr("Escolher o aço preenche fy/fu da chapa/cantoneira."));
        for (const auto &s : MaterialLibrary::steelGrades()) {
            preset->addItem(QStringLiteral("%1  (fy %2 / fu %3 MPa)").arg(s.name).arg(s.fy).arg(s.fu), s.name);
        }
        preset->setMinimumWidth(140);
        preset->setMaximumWidth(210);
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
        grade->setMinimumWidth(140);
        grade->setMaximumWidth(200);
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
    // Fase 9: o que o arquivo nao traz e o modelo entrega entra na verificacao com o valor do modelo; o formulario mostra esse mesmo valor, com a origem
    QStringList modelFilled;
    NodeConnection withModel = c;
    if (m_cb.modelMember) {
        withModel = ConnectionService::withModelFill(c, m_cb.modelMember, &modelFilled);
    }
    QString currentGroup = QStringLiteral("\x01");
    QGridLayout *targetGrid = nullptr;
    int groupItemIndex = 0;
    auto addGroupPair = [&](QWidget *labelWidget, QWidget *fieldWidget) {
        if (!targetGrid) {
            m_editorForm->addRow(labelWidget, fieldWidget);
            return;
        }
        const int row = groupItemIndex / editorCols;
        const int col = (groupItemIndex % editorCols) * 2;
        ++groupItemIndex;
        targetGrid->addWidget(labelWidget, row, col);
        targetGrid->addWidget(fieldWidget, row, col + 1, Qt::AlignLeft | Qt::AlignVCenter);
    };
    // IM-4: um so controle por valor (algumas tipologias repetem a chave em mais de um grupo; o arquivo guarda um valor so)
    QVector<ConnectionService::FieldDef> uniqueFields;
    {
        QSet<QString> seen;
        for (const auto &def : ConnectionService::fields(c.type)) {
            if (!seen.contains(def.key)) {
                seen.insert(def.key);
                uniqueFields.append(def);
            }
        }
    }
    for (const auto &def : uniqueFields) {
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
            auto *groupGrid = new QGridLayout(container);
            groupGrid->setContentsMargins(12, 2, 4, 6);
            groupGrid->setHorizontalSpacing(10);
            groupGrid->setVerticalSpacing(4);
            for (int cIdx = 0; cIdx < editorCols; ++cIdx) {
                groupGrid->setColumnStretch(cIdx * 2, 0);
                groupGrid->setColumnStretch(cIdx * 2 + 1, 0);
            }
            groupGrid->setColumnStretch(editorCols * 2, 1);   // a sobra fica depois do valor, nao entre o rotulo e o valor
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
            targetGrid = groupGrid;
            groupItemIndex = 0;
        }
        if (!def.options.isEmpty()) {
            auto *choice = new WheelCombo;
            choice->addItems(def.options);
            choice->setCurrentIndex(std::clamp(static_cast<int>(c.values.value(def.key, 0.0) + 0.5), 0, static_cast<int>(def.options.size()) - 1));
            choice->setMinimumWidth(140);
            choice->setMaximumWidth(210);
            choice->setEnabled(!readOnlyResult);
            choice->setFocusPolicy(Qt::StrongFocus);
            choice->setProperty("fieldKey", def.key);
            const QString key = def.key;
            connect(choice, &QComboBox::currentIndexChanged, this, [this, key](int index) { ensureDraft(); setDraftValue(key, index); });
            auto *choiceLabel = new QLabel(def.label);
            choiceLabel->setWordWrap(true);
            choiceLabel->setFixedWidth(kFieldLabelWidth);
            choiceLabel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
            addGroupPair(choiceLabel, choice);
            continue;
        }
        auto *box = new WheelSpin;
        box->setProperty("fieldKey", def.key);
        const bool fromModelOnly = modelFilled.contains(def.key);
        const double stored = fromModelOnly ? withModel.values.value(def.key, def.min) : c.values.value(def.key, def.min);
        box->setRange(std::min(def.min, stored), std::max(def.max, stored));   // o valor gravado nunca e recortado (F1)
        box->setDecimals(std::max(def.decimals, std::abs(stored - std::round(stored)) < 1e-9 ? 0 : 2));
        box->setSuffix(def.suffix);
        box->setValue(stored);
        box->setMinimumWidth(140);
        box->setMaximumWidth(180);
        box->setFocusPolicy(Qt::StrongFocus);
        const bool locked = isFieldLocked(def.key);
        box->setEnabled(!locked && !readOnlyResult);
        QString label = def.label;
        const bool outOfDomain = stored < def.min - 1e-9 || stored > def.max + 1e-9;
        if (locked) {
            label += tr(" — do modelo");
        } else if (fromModelOnly) {
            label += tr(" — do modelo (ainda não gravado na ligação)");
        }
        if (divergent.contains(def.key)) {
            if (const auto fromModel = ConnectionService::modelDimension(c, def.key, m_cb.modelMember)) {
                label = QStringLiteral("⚠ %1 — %2").arg(label, tr("modelo: %1 %2 (difere)").arg(number(fromModel->model), fromModel->unit));
            } else {
                label = QStringLiteral("⚠ %1 — %2").arg(label, tr("difere da seção do modelo"));
            }
        }
        if (ConnectionService::pendingDefaultKeys(c).contains(def.key)) {
            label += tr(" — padrão (revisar)");
        }
        if (outOfDomain) {
            label = QStringLiteral("⚠ %1 — %2").arg(label, tr("fora do domínio [%1; %2]").arg(def.min).arg(def.max));
        }
        auto *labelWidget = new QLabel(label);
        labelWidget->setWordWrap(true);
        labelWidget->setFixedWidth(kFieldLabelWidth);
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
        addGroupPair(labelWidget, box);
    }
}

} // namespace Structura::UI
