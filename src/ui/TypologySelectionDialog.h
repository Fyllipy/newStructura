#pragma once

// U2 (Fase 3, Bloco 2) — Escolha de tipologia (mockup 03_tipologia.html):
//   - Cabecalho com as N ligacoes que serao criadas ("Tipologia para N ligacao(oes)") e chips de cada par;
//   - Busca por texto (sem diferenciar maiusculas/acentos) + filtro "Aplicaveis a todos os pares" / "Todas";
//   - Tabela agrupada nos 3 grupos de capacidade mecanica:
//       1. "Com resposta mecânica completa"
//       2. "Somente resistência — sem rigidez, não permite classificar"
//       3. "Sem modelo mecânico — verifica resistência, comparação ficará indeterminada"
//   - Painel lateral com desenho 2D da tipologia selecionada, tabela "Compatibilidade geométrica por par"
//     (usando as regras reais de familia F6 e dominio de ConnectionService::evaluate) e botao
//     "Aplicar aos N e abrir L-xxx".

#include "app/ProjectDataTypes.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"
#include "app/services/TypologyCapabilityService.h"
#include "ui/ConnectionPreview.h"
#include "ui/ConnectionStyle.h"
#include "ui/NodeMiniature.h"
#include "ui/TableReadability.h"

#include <QApplication>
#include <QButtonGroup>
#include <QDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QSet>
#include <QUuid>
#include <QSplitter>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QVector>

#include <functional>

#include "app/ISelectionHighlighter.h"
#include <optional>
#include <vector>

namespace Structura::UI {

/// Pinta o texto da celula como chip arredondado quando ha cor em Qt::UserRole + 1 (mockup 03_tipologia).
class ChipDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const QVariant color = index.data(Qt::UserRole + 1);
        if (!color.isValid()) {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }
        QStyleOptionViewItem plain = option;
        initStyleOption(&plain, index);
        const QString text = plain.text;
        plain.text.clear();
        const QWidget *widget = option.widget;
        (widget ? widget->style() : QApplication::style())->drawControl(QStyle::CE_ItemViewItem, &plain, painter, widget);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        const QFontMetrics fm(plain.font);
        const QRectF chip(option.rect.left() + 6.0, option.rect.center().y() - fm.height() / 2.0 - 2.0, fm.horizontalAdvance(text) + 16.0, fm.height() + 4.0);
        const QColor ink = color.value<QColor>();
        painter->setPen(QPen(ink, 1.0));
        painter->setBrush(QColor(Qt::white));
        painter->drawRoundedRect(chip, 4.0, 4.0);
        painter->setFont(plain.font);
        painter->drawText(chip, Qt::AlignCenter, text);
        painter->restore();
    }
    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        if (index.data(Qt::UserRole + 1).isValid()) {
            size.rwidth() += 28;
        }
        return size;
    }
};

class TypologySelectionDialog final : public QDialog
{
public:
    using BeamInfo = Structura::App::Services::ConnectionService::BeamInfo;
    using ConnectionService = Structura::App::Services::ConnectionService;
    using NodeConnection = Structura::App::ProjectData::NodeConnection;
    using TypologyRow = Structura::App::Services::TypologyRow;

    /// Dados de uma barra do par para a lista "Barras do par" (numero, papel, perfil, comprimento e nome/grupo).
    struct MemberFacts {
        int id {0};
        QString role;       ///< "viga", "pilar", "diagonal"...
        QString profile;
        double lengthM {-1.0};   ///< < 0 = nao informado
        QString group;      ///< nome do grupo de barras; vazio = sem grupo
    };

    struct TargetPair {
        int connectionId {0};
        int nodeId {0};
        int beamMemberId {0};
        int supportMemberId {0};
        std::optional<BeamInfo> beam;
        std::optional<BeamInfo> support;
        MemberFacts beamFacts;      ///< id 0 = sem dados (a lista mostra so o numero)
        MemberFacts supportFacts;
        bool requiresRigid {false};   ///< X3(e): o requisito do par e ligacao rigida
    };

    struct PairCompatibility {
        QString pairLabel;
        bool compatible {true};
        QString reason;   ///< "✔ compatível" ou "⊘ <motivo>"
    };

    /// `applyBlockedReason` nao vazio: o seletor abre para ESCOLHER/NAVEGAR, mas "Aplicar tipologia" fica desabilitado com a explicacao ao lado (X3a): sem par/viga
    /// selecionada nao ha a quem aplicar, e fechar o dialogo perderia a escolha.
    /// `remembered` (opcional): escolha anterior, reaberta marcada; volta com a tipologia marcada mesmo se o dialogo for fechado (X3a).
    /// `context` (X3h): para o que e a escolha (ex.: "viga 14 selecionada"), no titulo.
    static int pickConnectionType(QWidget *parent = nullptr, const QString &applyBlockedReason = {}, const QString &context = {}, int *remembered = nullptr)
    {
        TypologySelectionDialog picker({}, parent);
        if (!context.isEmpty()) {
            picker.setWindowTitle(QObject::tr("Escolher tipologia da ligação — %1").arg(context));
        }
        picker.setApplyBlockedReason(applyBlockedReason);
        if (remembered) {
            picker.selectType(*remembered);
        }
        const bool accepted = picker.exec() == QDialog::Accepted;
        if (remembered) {
            *remembered = picker.selectedType();
        }
        return accepted ? picker.selectedType() : -1;
    }

    void selectType(int type)
    {
        for (int r = 0; type >= 0 && r < m_table->rowCount(); ++r) {
            const auto *item = m_table->item(r, 0);
            if (item && item->data(Qt::UserRole).isValid() && item->data(Qt::UserRole).toInt() == type) {
                m_table->setCurrentCell(r, 0);
                m_table->scrollToItem(item);
                return;
            }
        }
    }
    [[nodiscard]] QString rigidWarningText() const { return m_rigidWarning->isHidden() ? QString() : m_rigidWarning->text(); }

    void setApplyBlockedReason(const QString &reason)
    {
        m_applyBlockedReason = reason;
        m_applyReasonLabel->setText(reason);
        m_applyReasonLabel->setVisible(!reason.isEmpty());
        m_applyBtn->setEnabled(reason.isEmpty() && m_selectedType >= 0);
        if (!reason.isEmpty()) {
            setWindowTitle(QObject::tr("Escolher tipologia da ligação — nenhuma viga selecionada no modelo"));
        }
    }
    [[nodiscard]] QLabel *applyReasonLabel() const { return m_applyReasonLabel; }

    explicit TypologySelectionDialog(const QVector<TargetPair> &pairs = {}, QWidget *parent = nullptr, bool enableAllTypes = true)
        : QDialog(parent)
        , m_pairs(pairs)
        , m_enableAllTypes(enableAllTypes)
        , m_rows(Structura::App::Services::TypologyCapabilityService::list())
    {
        setObjectName(QStringLiteral("typologySelectionDialog"));
        if (m_pairs.size() == 1) {   // X3(h): o titulo diz para qual no e par e a escolha
            setWindowTitle(QObject::tr("Escolher tipologia — nó %1 · viga %2 → apoio %3").arg(m_pairs.first().nodeId).arg(m_pairs.first().beamMemberId).arg(m_pairs.first().supportMemberId));
        } else if (!m_pairs.isEmpty()) {
            setWindowTitle(QObject::tr("Escolher tipologia — nó %1 · %2 pares").arg(m_pairs.first().nodeId).arg(m_pairs.size()));
        } else {
            setWindowTitle(QObject::tr("Escolher tipologia da ligação"));
        }
        resize(1180, 700);
        setStyleSheet(ConnectionStyle::sharedStyleSheet());

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(10, 10, 10, 10);
        root->setSpacing(8);

        // Cabecalho: botao voltar + "Tipologia para N ligacao(oes)" + chips dos pares
        auto *topRow = new QHBoxLayout;
        topRow->setSpacing(8);
        m_backBtn = new QPushButton(QObject::tr("◂ Voltar"), this);
        QObject::connect(m_backBtn, &QPushButton::clicked, this, &QDialog::reject);
        topRow->addWidget(m_backBtn, 0, Qt::AlignLeft);

        m_titleLabel = new QLabel(this);
        m_titleLabel->setObjectName(QStringLiteral("typologyTitleLabel"));
        m_titleLabel->setStyleSheet(QStringLiteral("font-size:13pt; font-weight:700; color:#1b2430;"));
        topRow->addWidget(m_titleLabel);

        m_pairsChipsLayout = new QHBoxLayout;
        m_pairsChipsLayout->setSpacing(4);
        topRow->addLayout(m_pairsChipsLayout);
        topRow->addStretch(1);
        root->addLayout(topRow);

        // Barra de busca e filtros
        auto *filterRow = new QHBoxLayout;
        filterRow->setSpacing(6);
        m_searchEdit = new QLineEdit(this);
        m_searchEdit->setObjectName(QStringLiteral("typologySearchEdit"));
        m_searchEdit->setPlaceholderText(QObject::tr("Buscar por nome, família ou palavra-chave…"));
        m_searchEdit->setClearButtonEnabled(true);
        filterRow->addWidget(m_searchEdit, 1);

        m_filterApplicableBtn = new QPushButton(QObject::tr("Aplicáveis a todos os pares"), this);
        m_filterApplicableBtn->setObjectName(QStringLiteral("filterApplicableAllBtn"));
        m_filterApplicableBtn->setCheckable(true);
        m_filterAllBtn = new QPushButton(QObject::tr("Todas"), this);
        m_filterAllBtn->setObjectName(QStringLiteral("filterAllBtn"));
        m_filterAllBtn->setCheckable(true);
        m_filterAllBtn->setChecked(true);

        auto *filterGroup = new QButtonGroup(this);
        filterGroup->setExclusive(true);
        filterGroup->addButton(m_filterApplicableBtn, 1);
        filterGroup->addButton(m_filterAllBtn, 0);

        filterRow->addWidget(m_filterApplicableBtn);
        filterRow->addWidget(m_filterAllBtn);
        root->addLayout(filterRow);

        // Corpo: tabela agrupada em 3 grupos (esquerda) + detalhe/desenho/compatibilidade por par (direita)
        auto *bodyLayout = new QHBoxLayout;
        bodyLayout->setSpacing(12);

        m_table = new QTableWidget(0, 3, this);
        m_table->setObjectName(QStringLiteral("typologyTable"));
        m_table->setHorizontalHeaderLabels({QObject::tr("Tipologia"), QObject::tr("Resistência"), QObject::tr("Rigidez e curva M–θ")});
        m_table->setItemDelegate(new ChipDelegate(m_table));
        m_table->setWordWrap(true);
        m_table->verticalHeader()->hide();
        m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_table->setSelectionMode(QAbstractItemView::SingleSelection);
        m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
        m_table->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);   // nomes inteiros (quebram a linha se preciso)
        bodyLayout->addWidget(m_table, 3);

        auto *detailCard = new QWidget(this);
        detailCard->setObjectName(QStringLiteral("typologyDetailCard"));
        detailCard->setMinimumWidth(360);
        detailCard->setMaximumWidth(440);
        detailCard->setStyleSheet(QStringLiteral("QWidget#typologyDetailCard { background:#ffffff; border:1px solid #d5dce6; border-radius:4px; }"));
        auto *detailLayout = new QVBoxLayout(detailCard);
        detailLayout->setContentsMargins(10, 10, 10, 10);
        detailLayout->setSpacing(6);

        m_detailTitle = new QLabel(detailCard);
        m_detailTitle->setObjectName(QStringLiteral("typologyDetailTitle"));
        m_detailTitle->setWordWrap(true);
        m_detailTitle->setStyleSheet(QStringLiteral("font-weight:700; font-size:10.5pt; color:#1b2430;"));
        detailLayout->addWidget(m_detailTitle);

        m_detailSummary = new QLabel(detailCard);
        m_detailSummary->setObjectName(QStringLiteral("typologyDetailSummary"));
        m_detailSummary->setWordWrap(true);
        m_detailSummary->setStyleSheet(QStringLiteral("color:#5b6777; font-size:8.5pt;"));
        detailLayout->addWidget(m_detailSummary);

        // Barras de cada par: miniatura do no com os numeros e lista (numero, papel, perfil, comprimento, nome/grupo)
        m_miniature = new NodeMiniature(detailCard);
        m_miniature->setMinimumSize(200, 120);
        m_miniature->setMaximumHeight(150);
        m_miniature->hide();
        detailLayout->addWidget(m_miniature);
        m_membersTable = new QTableWidget(0, 5, detailCard);
        m_membersTable->setObjectName(QStringLiteral("typologyMembersTable"));
        m_membersTable->setHorizontalHeaderLabels({QObject::tr("Barra"), QObject::tr("Papel"), QObject::tr("Perfil"), QObject::tr("L (m)"), QObject::tr("Nome / grupo")});
        m_membersTable->verticalHeader()->hide();
        m_membersTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_membersTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_membersTable->setSelectionMode(QAbstractItemView::SingleSelection);
        m_membersTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        m_membersTable->horizontalHeader()->setStretchLastSection(true);
        m_membersTable->setMaximumHeight(150);
        detailLayout->addWidget(m_membersTable);
        QObject::connect(m_membersTable, &QTableWidget::itemSelectionChanged, this, [this]() {
            const int row = m_membersTable->currentRow();
            if (row >= 0 && !m_rebuildingMembers) {
                m_activePair = row / 2;
                notifyHighlight();
            }
        });
        QObject::connect(this, &QDialog::finished, this, [this](int) {
            if (m_highlight) {
                m_highlight({});   // ao fechar, o modelo volta ao normal
            }
        });

        m_previewDrawing = new ConnectionPreview(detailCard);
        m_previewDrawing->setObjectName(QStringLiteral("typologyPreview"));
        m_previewDrawing->setDimensioned2D(true);   // desenho cotado nas tipologias com cotas; nas demais, o 3D de exemplo
        m_previewDrawing->setMinimumHeight(230);
        detailLayout->addWidget(m_previewDrawing, 2);

        auto *compatTitle = new QLabel(QObject::tr("Compatibilidade geométrica por par"), detailCard);
        compatTitle->setStyleSheet(QStringLiteral("font-weight:700; color:#5b6777; margin-top:4px;"));
        detailLayout->addWidget(compatTitle);

        m_pairCompatTable = new QTableWidget(0, 2, detailCard);
        m_pairCompatTable->setObjectName(QStringLiteral("pairCompatibilityTable"));
        m_pairCompatTable->setHorizontalHeaderLabels({QObject::tr("Par"), QObject::tr("Situação")});
        m_pairCompatTable->verticalHeader()->hide();
        m_pairCompatTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_pairCompatTable->setSelectionMode(QAbstractItemView::NoSelection);
        m_pairCompatTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
        m_pairCompatTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        detailLayout->addWidget(m_pairCompatTable, 1);

        m_applyBtn = new QPushButton(detailCard);
        m_applyBtn->setObjectName(QStringLiteral("applyTypologyBtn"));
        m_applyBtn->setProperty("primaryAction", true);
        QObject::connect(m_applyBtn, &QPushButton::clicked, this, [this]() {
            if (m_selectedType >= 0) {
                accept();
            }
        });
        m_rigidWarning = new QLabel(detailCard);
        m_rigidWarning->setObjectName(QStringLiteral("flexibleAgainstRigidWarning"));
        m_rigidWarning->setWordWrap(true);
        m_rigidWarning->setStyleSheet(QStringLiteral("QLabel { border-left:4px solid #e0a100; background:#fff6e0; padding:5px 8px; color:#7a4b00; }"));
        m_rigidWarning->hide();
        detailLayout->addWidget(m_rigidWarning);
        m_applyReasonLabel = new QLabel(detailCard);
        m_applyReasonLabel->setObjectName(QStringLiteral("applyBlockedReason"));
        m_applyReasonLabel->setWordWrap(true);
        m_applyReasonLabel->setStyleSheet(QStringLiteral("color:#8a4b00; font-size:9pt;"));
        m_applyReasonLabel->setVisible(false);
        detailLayout->addWidget(m_applyReasonLabel);
        detailLayout->addWidget(m_applyBtn);

        bodyLayout->addWidget(detailCard, 1);
        root->addLayout(bodyLayout, 1);

        QObject::connect(m_searchEdit, &QLineEdit::textChanged, this, [this]() { rebuildTable(); });
        QObject::connect(m_filterApplicableBtn, &QPushButton::toggled, this, [this]() { rebuildTable(); });
        QObject::connect(m_table, &QTableWidget::currentCellChanged, this, [this](int row, int, int, int) {
            onRowSelected(row);
        });
        QObject::connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
            onRowSelected(row);
            if (m_selectedType >= 0) {
                accept();
            }
        });

        updateHeader();
        rebuildMembers();
        rebuildTable();
    }

    /// Ids de cena das barras cujo numero do modelo esta em `memberIds` (para destaca-las no 3D). `Bars` = qualquer lista de barras com `id` e `externalId`.
    template <class Bars>
    [[nodiscard]] static QSet<QUuid> barIdsForMembers(const Bars &bars, const QVector<int> &memberIds)
    {
        QSet<QUuid> ids;
        for (const auto &bar : bars) {
            if (memberIds.contains(bar.externalId)) {
                ids.insert(bar.id);
            }
        }
        return ids;
    }

    /// Selecao a aplicar no modelo 3D para o destaque do dialogo: as barras de `memberIds`, ou a selecao anterior quando a lista vem vazia (dialogo fechado).
    /// E exatamente o que MainWindow passa a SceneController::setSelectedBars (a funcao e testada sem a janela principal).
    template <class Bars>
    [[nodiscard]] static QSet<QUuid> highlightSelection(const Bars &bars, const QVector<int> &memberIds, const QSet<QUuid> &previous)
    {
        return memberIds.isEmpty() ? previous : barIdsForMembers(bars, memberIds);
    }

    /// Callback de destaque do dialogo "Nova ligacao" sobre a porta `ISelectionHighlighter` (o SceneController no programa, um duplo nos testes): ao selecionar as barras de um
    /// par o destaque aparece; com a lista vazia (dialogo fechado) volta a selecao anterior. `bars` entrega a lista atual de barras (com `id` e `externalId`).
    template <class BarsFn>
    [[nodiscard]] static std::function<void(const QVector<int> &)> highlightCallback(Structura::App::ISelectionHighlighter &highlighter, BarsFn bars, QSet<QUuid> previous)
    {
        return [&highlighter, bars, previous](const QVector<int> &memberIds) { highlighter.setSelectedBars(highlightSelection(bars(), memberIds, previous)); };
    }

    /// Miniatura do no (barras com numero) mostrada no painel lateral.
    void setMiniature(const QVector<NodeMiniature::Bar> &bars, const NodeMiniature::Point3 &node, const QString &caption)
    {
        m_miniature->setBars(bars, node, caption);
        m_miniature->show();
        notifyHighlight();
    }
    /// Chamado com os numeros das barras do par selecionado (e vazio ao fechar), para destaca-las no modelo 3D.
    void setHighlightCallback(std::function<void(const QVector<int> &)> callback)
    {
        m_highlight = std::move(callback);
        notifyHighlight();
    }
    [[nodiscard]] QTableWidget *membersTable() const { return m_membersTable; }
    [[nodiscard]] NodeMiniature *miniature() const { return m_miniature; }
    [[nodiscard]] int activePair() const { return m_activePair; }
    void selectPair(int index)
    {
        if (index >= 0 && index < m_pairs.size()) {
            m_membersTable->selectRow(index * 2);
        }
    }

    [[nodiscard]] int selectedType() const { return m_selectedType; }
    [[nodiscard]] QTableWidget *table() const { return m_table; }
    [[nodiscard]] QTableWidget *pairCompatibilityTable() const { return m_pairCompatTable; }
    [[nodiscard]] QLineEdit *searchEdit() const { return m_searchEdit; }
    [[nodiscard]] QPushButton *filterApplicableButton() const { return m_filterApplicableBtn; }
    [[nodiscard]] QPushButton *filterAllButton() const { return m_filterAllBtn; }
    [[nodiscard]] QPushButton *applyButton() const { return m_applyBtn; }
    [[nodiscard]] QLabel *titleLabel() const { return m_titleLabel; }

    void setOnlyApplicableFilter(bool onlyApplicable)
    {
        if (onlyApplicable) {
            m_filterApplicableBtn->setChecked(true);
        } else {
            m_filterAllBtn->setChecked(true);
        }
        rebuildTable();
    }

    bool selectTypology(int type)
    {
        for (int r = 0; r < m_table->rowCount(); ++r) {
            if (const auto *item = m_table->item(r, 0); item && item->data(Qt::UserRole).isValid() && item->data(Qt::UserRole).toInt() == type) {
                m_table->selectRow(r);
                onRowSelected(r);
                return true;
            }
        }
        return false;
    }

    /// Avalia a compatibilidade geometrica e de familia (F6 + dominio) de uma tipologia para um par viga-apoio.
    [[nodiscard]] static PairCompatibility checkPairCompatibility(int type, const TargetPair &pair)
    {
        PairCompatibility out;
        if (pair.connectionId > 0) {
            out.pairLabel = QStringLiteral("%1 (%2→%3)").arg(Structura::App::Services::ConnectionStateService::idLabel(pair.connectionId)).arg(pair.beamMemberId).arg(pair.supportMemberId);
        } else {
            out.pairLabel = QStringLiteral("%1→%2").arg(pair.beamMemberId).arg(pair.supportMemberId);
        }
        if (!pair.beam.has_value()) {
            out.compatible = true;
            out.reason = QObject::tr("✔ compatível");
            return out;
        }
        const BeamInfo beam = *pair.beam;
        NodeConnection probe = ConnectionService::makeDefault(type, beam, beam.fy > 0.0 ? beam.fy : 250.0, beam.fu > 0.0 ? beam.fu : 400.0);
        probe.nodeId = pair.nodeId;
        probe.memberId = pair.beamMemberId;
        if (pair.supportMemberId > 0) {
            probe.values[QStringLiteral("supMember")] = static_cast<double>(pair.supportMemberId);
            probe.values[QStringLiteral("supConfirmed")] = 1.0;
        }
        auto lookup = [pair](int memberId) -> std::optional<BeamInfo> {
            if (memberId == pair.beamMemberId && pair.beam.has_value()) {
                return pair.beam;
            }
            if (memberId == pair.supportMemberId && pair.support.has_value()) {
                return pair.support;
            }
            return std::nullopt;
        };
        ConnectionService::applyModelDimensions(probe, lookup);
        const QStringList profViol = ConnectionService::profileViolations(probe, lookup);
        if (!profViol.isEmpty()) {
            out.compatible = false;
            out.reason = QStringLiteral("⊘ ") + profViol.first();
            return out;
        }
        const auto domViol = ConnectionService::domainViolations(probe);
        if (!domViol.isEmpty()) {
            out.compatible = false;
            out.reason = QStringLiteral("⊘ ") + domViol.first().message();
            return out;
        }
        out.compatible = true;
        out.reason = QObject::tr("✔ compatível");
        return out;
    }

private:
    enum class GroupKind {
        FullMechanical = 0,
        ResistanceOnly = 1,
        NoMechanicalModel = 2,
        NotValidated = 3   ///< sem modelo mecanico validado: so verificacao de resistencia (decisao do dono, rodada R7)
    };

    [[nodiscard]] static GroupKind classifyGroup(const TypologyRow &row)
    {
        if (!row.mechanicalValidated) {
            return GroupKind::NotValidated;
        }
        if (row.momentRotation || row.mechanicalModelId == "EnComponentMethod") {
            return GroupKind::FullMechanical;
        }
        if (row.mechanicalModelId == "NbrResistanceOnly") {
            return GroupKind::ResistanceOnly;
        }
        return GroupKind::NoMechanicalModel;
    }

    [[nodiscard]] static QString groupTitle(GroupKind kind)
    {
        switch (kind) {
        case GroupKind::FullMechanical:
            return QObject::tr("Com resposta mecânica completa");
        case GroupKind::ResistanceOnly:
            return QObject::tr("Somente resistência — sem rigidez, não permite classificar");
        case GroupKind::NoMechanicalModel:
            return QObject::tr("Bases de pilar — só rigidez inicial Sj,ini (sem tração nos chumbadores), sem curva M–θ");
        case GroupKind::NotValidated:
            return QObject::tr("Verificação de resistência — sem modelo mecânico validado");
        }
        return {};
    }

    [[nodiscard]] static QString foldSearch(const QString &s)
    {
        const QString d = s.normalized(QString::NormalizationForm_D).toLower();
        QString out;
        out.reserve(d.size());
        for (const QChar ch : d) {
            if (ch.category() != QChar::Mark_NonSpacing) {
                out.append(ch);
            }
        }
        return out;
    }

    static QString lengthText(double lengthM)
    {
        return lengthM >= 0.0 ? QString::number(lengthM, 'f', 3).replace(QLatin1Char('.'), QLatin1Char(',')) : QStringLiteral("—");
    }

    void rebuildMembers()
    {
        m_rebuildingMembers = true;
        m_membersTable->setRowCount(static_cast<int>(m_pairs.size()) * 2);
        for (int i = 0; i < m_pairs.size(); ++i) {
            const TargetPair &pair = m_pairs.at(i);
            for (int k = 0; k < 2; ++k) {
                MemberFacts f = k == 0 ? pair.beamFacts : pair.supportFacts;
                const int id = k == 0 ? pair.beamMemberId : pair.supportMemberId;
                if (f.id <= 0) {
                    f.id = id;
                }
                if (f.role.isEmpty()) {
                    f.role = k == 0 ? QObject::tr("viga") : QObject::tr("apoio");
                }
                const auto &beam = k == 0 ? pair.beam : pair.support;
                if (f.profile.isEmpty() && beam) {
                    f.profile = beam->name;
                }
                const int row = i * 2 + k;
                m_membersTable->setItem(row, 0, new QTableWidgetItem(f.id > 0 ? QString::number(f.id) : QStringLiteral("—")));
                m_membersTable->setItem(row, 1, new QTableWidgetItem(f.role));
                m_membersTable->setItem(row, 2, new QTableWidgetItem(f.profile.isEmpty() ? QStringLiteral("—") : f.profile));
                m_membersTable->setItem(row, 3, new QTableWidgetItem(lengthText(f.lengthM)));
                m_membersTable->setItem(row, 4, new QTableWidgetItem(f.group.isEmpty() ? QStringLiteral("—") : f.group));
                if (k == 0 && m_pairs.size() > 1) {   // separa visualmente os pares
                    for (int c = 0; c < 5; ++c) {
                        m_membersTable->item(row, c)->setBackground(i % 2 == 0 ? QColor(0xf4, 0xf7, 0xfb) : QColor(Qt::white));
                    }
                } else if (m_pairs.size() > 1) {
                    for (int c = 0; c < 5; ++c) {
                        m_membersTable->item(row, c)->setBackground(i % 2 == 0 ? QColor(0xf4, 0xf7, 0xfb) : QColor(Qt::white));
                    }
                }
            }
        }
        m_rebuildingMembers = false;
        m_membersTable->setVisible(!m_pairs.isEmpty());
        if (!m_pairs.isEmpty()) {
            m_membersTable->selectRow(0);
            m_activePair = 0;
        }
    }

    [[nodiscard]] QVector<int> activeMembers() const
    {
        QVector<int> ids;
        if (m_activePair >= 0 && m_activePair < m_pairs.size()) {
            ids << m_pairs.at(m_activePair).beamMemberId;
            if (m_pairs.at(m_activePair).supportMemberId > 0) {
                ids << m_pairs.at(m_activePair).supportMemberId;
            }
        }
        return ids;
    }

    void notifyHighlight()
    {
        const QVector<int> ids = activeMembers();
        QSet<int> set(ids.begin(), ids.end());
        m_miniature->setHighlightedMembers(set);
        if (m_highlight) {
            m_highlight(ids);
        }
    }

    void updateHeader()
    {
        const int n = std::max(1, static_cast<int>(m_pairs.size()));
        m_titleLabel->setText(n == 1 ? QObject::tr("Tipologia para 1 ligação")
                                     : QObject::tr("Tipologia para %1 ligações").arg(n));
        while (auto *item = m_pairsChipsLayout->takeAt(0)) {
            if (auto *w = item->widget()) {
                delete w;
            }
            delete item;
        }
        for (const auto &p : m_pairs) {
            const QString txt = p.connectionId > 0
                ? QObject::tr("%1 · viga %2 — apoio %3").arg(Structura::App::Services::ConnectionStateService::idLabel(p.connectionId)).arg(p.beamMemberId).arg(p.supportMemberId)
                : QObject::tr("viga %1 — apoio %2").arg(p.beamMemberId).arg(p.supportMemberId);
            auto *chip = new QLabel(txt, this);
            chip->setStyleSheet(QStringLiteral("background:#eef2f8; border:1px solid #d5dce6; border-radius:9px; padding:1px 8px; font-weight:600; font-size:8.5pt; color:#1b2430;"));
            m_pairsChipsLayout->addWidget(chip);
        }
        if (!m_pairs.isEmpty()) {
            const int firstId = m_pairs.first().connectionId;
            if (m_pairs.size() > 1 && firstId > 0) {
                m_applyBtn->setText(QObject::tr("Aplicar aos %1 e abrir %2").arg(m_pairs.size()).arg(Structura::App::Services::ConnectionStateService::idLabel(firstId)));
            } else if (m_pairs.size() == 1 && firstId > 0) {
                m_applyBtn->setText(QObject::tr("Aplicar a %1 e abrir").arg(Structura::App::Services::ConnectionStateService::idLabel(firstId)));
            } else if (m_pairs.size() > 1) {
                m_applyBtn->setText(QObject::tr("Aplicar aos %1 pares").arg(m_pairs.size()));
            } else {
                m_applyBtn->setText(QObject::tr("Aplicar tipologia"));
            }
        } else {
            m_applyBtn->setText(QObject::tr("Aplicar tipologia"));
        }
    }

    void rebuildTable()
    {
        const QString query = foldSearch(m_searchEdit->text().trimmed());
        const bool onlyApplicable = m_filterApplicableBtn->isChecked();

        m_table->setRowCount(0);
        int firstSelectableRow = -1;

        for (const GroupKind group : {GroupKind::FullMechanical, GroupKind::ResistanceOnly, GroupKind::NoMechanicalModel, GroupKind::NotValidated}) {
            std::vector<const TypologyRow *> groupRows;
            for (const auto &row : m_rows) {
                if (classifyGroup(row) != group) {
                    continue;
                }
                if (!query.isEmpty()) {
                    const QString hay = foldSearch(row.name + QLatin1Char(' ') + row.group + QLatin1Char(' ') + ConnectionService::typeSummary(row.type));
                    if (!hay.contains(query)) {
                        continue;
                    }
                }
                int compatCount = 0;
                for (const auto &p : m_pairs) {
                    if (checkPairCompatibility(row.type, p).compatible) {
                        ++compatCount;
                    }
                }
                const bool allCompat = m_pairs.isEmpty() || compatCount == m_pairs.size();
                if (onlyApplicable && !allCompat) {
                    continue;
                }
                groupRows.push_back(&row);
            }
            if (groupRows.empty()) {
                continue;
            }
            // X3(n): as incompativeis com todos os pares selecionados vao para o fim do grupo
            if (!m_pairs.isEmpty()) {
                std::stable_partition(groupRows.begin(), groupRows.end(), [this](const TypologyRow *row) {
                    return std::any_of(m_pairs.cbegin(), m_pairs.cend(), [this, row](const TargetPair &p) { return checkPairCompatibility(row->type, p).compatible; });
                });
            }

            // Linha de cabecalho do grupo (nao selecionavel)
            const int headerRow = m_table->rowCount();
            m_table->insertRow(headerRow);
            m_table->setSpan(headerRow, 0, 1, 3);
            auto *hdr = new QTableWidgetItem(groupTitle(group));
            hdr->setFlags(Qt::NoItemFlags);
            QFont f = hdr->font();
            f.setBold(true);
            hdr->setFont(f);
            hdr->setBackground(QColor(0xe3, 0xeb, 0xf6));
            hdr->setForeground(QColor(0x0a, 0x6a, 0x9b));
            m_table->setItem(headerRow, 0, hdr);

            for (const TypologyRow *row : groupRows) {
                const int r = m_table->rowCount();
                m_table->insertRow(r);
                if (firstSelectableRow < 0) {
                    firstSelectableRow = r;
                }
                auto *nameItem = new QTableWidgetItem(row->name);   // nome inteiro; o grupo e a descricao vao na dica
                nameItem->setData(Qt::UserRole, row->type);
                nameItem->setToolTip(QStringLiteral("%1 — %2").arg(row->group, ConnectionService::typeSummary(row->type)));
                if (!m_pairs.isEmpty()) {
                    int compatCount = 0;
                    for (const auto &pair : m_pairs) {
                        if (checkPairCompatibility(row->type, pair).compatible) {
                            ++compatCount;
                        }
                    }
                    const int total = static_cast<int>(m_pairs.size());
                    if (compatCount == 0) {
                        nameItem->setText(total == 1 ? QObject::tr("%1  (incompatível com o par selecionado)").arg(row->name)
                                                     : QObject::tr("%1  (incompatível com os pares selecionados)").arg(row->name));
                        nameItem->setForeground(QColor(0x80, 0x87, 0x90));
                    } else if (compatCount < total) {   // so quando nao serve a todos: o detalhe por par fica ao lado
                        nameItem->setText(QObject::tr("%1  (⊘ serve a %2 de %3 pares)").arg(row->name).arg(compatCount).arg(total));
                    }
                }
                m_table->setItem(r, 0, nameItem);

                auto *resistanceItem = new QTableWidgetItem(row->normativeDesign ? QObject::tr("● NBR") : QStringLiteral("—"));
                m_table->setItem(r, 1, resistanceItem);

                QString mechText;
                QString mechTip;
                QColor chipColor;
                if (group == GroupKind::FullMechanical) {
                    mechText = QObject::tr("● completa");
                    mechTip = QObject::tr("Resistência · Sj,ini · Mj,Rd · curva M–θ · classificação");
                    chipColor = QColor(0x2e, 0x7d, 0x32);
                } else if (group == GroupKind::NotValidated) {
                    mechText = QObject::tr("○ só resistência");
                    mechTip = QObject::tr("Verificação de resistência NBR 8800:2024; modelo mecânico (rigidez e curva M–θ) não validado");
                    chipColor = QColor(0x5f, 0x7d, 0x8c);
                } else if (group == GroupKind::ResistanceOnly) {
                    mechText = QObject::tr("◐ só Mj,Rd");
                    mechTip = QObject::tr("Resistência · Mj,Rd · sem Sj,ini");
                    chipColor = QColor(0xb2, 0x6a, 0x00);
                } else {
                    mechText = QObject::tr("◐ só Sj,ini");
                    mechTip = QObject::tr("Resistência NBR e rigidez inicial Sj,ini (sem tração nos chumbadores); sem curva M–θ");
                    chipColor = QColor(0x5f, 0x7d, 0x8c);
                }
                auto *mechItem = new QTableWidgetItem(mechText);
                mechItem->setToolTip(mechTip);
                mechItem->setData(Qt::UserRole + 1, chipColor);
                m_table->setItem(r, 2, mechItem);
            }
        }

        if (firstSelectableRow >= 0) {
            m_table->selectRow(firstSelectableRow);
            onRowSelected(firstSelectableRow);
        } else {
            m_selectedType = -1;
            m_detailTitle->setText(QObject::tr("Nenhuma tipologia encontrada"));
            m_detailSummary->clear();
            m_previewDrawing->clear();
            m_pairCompatTable->setRowCount(0);
            m_applyBtn->setEnabled(false);
        }
    }

    /// Desenho da tipologia com os dados do 1o par (ou uma viga de exemplo): mesmas dimensoes padrao da criacao.
    void showPreview()
    {
        BeamInfo beam;
        beam.family = QStringLiteral("W Laminado");
        beam.depth = 310.0;
        beam.bf = 165.0;
        beam.tf = 9.7;
        beam.tw = 5.8;
        beam.geometry = {{QStringLiteral("d"), 310.0}, {QStringLiteral("bf"), 165.0}, {QStringLiteral("tf"), 9.7}, {QStringLiteral("tw"), 5.8}};
        if (!m_pairs.isEmpty() && m_pairs.first().beam) {
            beam = *m_pairs.first().beam;
        }
        NodeConnection example = ConnectionService::makeDefault(m_selectedType, beam, 250.0, 400.0);
        if (!m_pairs.isEmpty()) {
            const TargetPair pair = m_pairs.first();
            example.nodeId = pair.nodeId;
            example.memberId = pair.beamMemberId;
            if (pair.supportMemberId > 0) {
                example.values[QStringLiteral("supMember")] = static_cast<double>(pair.supportMemberId);
            }
            ConnectionService::applyModelDimensions(example, [pair](int memberId) -> std::optional<BeamInfo> {
                if (memberId == pair.beamMemberId) {
                    return pair.beam;
                }
                return memberId == pair.supportMemberId ? pair.support : std::nullopt;
            });
        }
        m_previewDrawing->setConnection(example);
    }

    void onRowSelected(int row)
    {
        if (row < 0 || row >= m_table->rowCount()) {
            return;
        }
        const auto *item = m_table->item(row, 0);
        if (!item || !item->data(Qt::UserRole).isValid()) {
            return;
        }
        m_selectedType = item->data(Qt::UserRole).toInt();
        m_detailTitle->setText(ConnectionService::typeName(m_selectedType));
        m_detailSummary->setText(ConnectionService::typeSummary(m_selectedType));
        showPreview();
        m_applyBtn->setEnabled(m_applyBlockedReason.isEmpty());
        const bool rigidPair = std::any_of(m_pairs.cbegin(), m_pairs.cend(), [](const TargetPair &p) { return p.requiresRigid; });
        const QString warning = rigidPair ? ConnectionService::flexibleAgainstRigidWarning(m_selectedType) : QString();
        m_rigidWarning->setText(warning);
        m_rigidWarning->setVisible(!warning.isEmpty());

        m_pairCompatTable->setRowCount(static_cast<int>(m_pairs.size()));
        for (int i = 0; i < m_pairCompatTable->rowCount(); ++i) {
            const PairCompatibility c = checkPairCompatibility(m_selectedType, m_pairs.at(i));
            m_pairCompatTable->setItem(i, 0, new QTableWidgetItem(c.pairLabel));
            m_pairCompatTable->setItem(i, 1, new QTableWidgetItem(c.reason));
        }
    }

    QVector<TargetPair> m_pairs;
    bool m_enableAllTypes {true};
    std::vector<TypologyRow> m_rows;
    int m_selectedType {-1};

    QPushButton *m_backBtn {nullptr};
    QLabel *m_titleLabel {nullptr};
    QHBoxLayout *m_pairsChipsLayout {nullptr};
    NodeMiniature *m_miniature {nullptr};
    QTableWidget *m_membersTable {nullptr};
    std::function<void(const QVector<int> &)> m_highlight;
    int m_activePair {0};
    bool m_rebuildingMembers {false};
    QLineEdit *m_searchEdit {nullptr};
    QPushButton *m_filterApplicableBtn {nullptr};
    QPushButton *m_filterAllBtn {nullptr};
    QTableWidget *m_table {nullptr};
    QLabel *m_detailTitle {nullptr};
    QLabel *m_detailSummary {nullptr};
    ConnectionPreview *m_previewDrawing {nullptr};
    QTableWidget *m_pairCompatTable {nullptr};
    QPushButton *m_applyBtn {nullptr};
    QLabel *m_applyReasonLabel {nullptr};
    QLabel *m_rigidWarning {nullptr};
    QString m_applyBlockedReason;
};

} // namespace Structura::UI
