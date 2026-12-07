#pragma once

// U1 (Fase 3, Bloco 2) — Tela do no ("No N — analise do requisito", mockup 02_no.html):
//   - Tabela de barras do no (Barra, Papel, Perfil, L (m), Rotacao na extremidade);
//   - "Declaracoes do projeto" (Sistema estrutural, Contraventamento) com aviso quando o requisito vem da continuidade implicita do modelo;
//   - Tabela de pares do no (Par, Tipo, Requerido, Origem, Meta de Si (kN.m/rad), Situacao "— sem ligacao" ou estado);
//   - Botoes "Criar ligacao para X -> Y", "Criar para os N pares viga-pilar" e "Localizar nos semelhantes".
// Reaproveita `RequiredBehaviorAssessment` (NodeBehaviorService::assess): nenhum calculo ou numero muda.

#include "app/ProjectDataTypes.h"
#include "app/services/ConnectionPairRules.h"
#include "app/services/ConnectionStateService.h"
#include "design/jointengine/RequiredBehavior.h"
#include "ui/ConnectionStyle.h"
#include "ui/NodeMiniature.h"
#include "ui/TableReadability.h"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPair>
#include <QPainter>
#include <QPaintEvent>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QVector>
#include <QWidget>

#include <array>
#include <algorithm>
#include <cmath>
#include <functional>

namespace Structura::UI {

class NodeRequirementPanel final : public QWidget
{
public:
    using NodeConnection = Structura::App::ProjectData::NodeConnection;
    using ConnectionState = Structura::App::Services::ConnectionState;
    using Assessment = Structura::Design::JointEngine::RequiredBehaviorAssessment;

    struct Callbacks {
        std::function<void(int nodeId, const QVector<QPair<int, int>> &beamSupportPairs)> createForPairs;
        std::function<void(int structuralSystem, int bracingCondition)> declarationsChanged;
        std::function<int(int nodeId)> findSimilarNodes;
        std::function<void()> back;
    };

    explicit NodeRequirementPanel(Callbacks callbacks = {}, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_cb(std::move(callbacks))
    {
        setObjectName(QStringLiteral("nodeRequirementPanel"));
        setStyleSheet(ConnectionStyle::sharedStyleSheet());

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(8, 8, 8, 8);
        root->setSpacing(6);

        auto *topRow = new QHBoxLayout;
        m_backBtn = new QPushButton(QObject::tr("◂ Gerenciador"), this);
        m_backBtn->setVisible(static_cast<bool>(m_cb.back));
        QObject::connect(m_backBtn, &QPushButton::clicked, this, [this]() {
            if (m_cb.back) {
                m_cb.back();
            }
        });
        topRow->addWidget(m_backBtn, 0, Qt::AlignLeft);

        auto *titleBox = new QVBoxLayout;
        m_title = new QLabel(this);
        m_title->setObjectName(QStringLiteral("nodeScreenTitle"));
        m_title->setStyleSheet(QStringLiteral("font-size:13pt; font-weight:700; color:#1b2430;"));
        m_subtitle = new QLabel(QObject::tr("Selecione um ou mais pares para criar os objetos de ligação."), this);
        m_subtitle->setStyleSheet(QStringLiteral("color:#5b6777;"));
        titleBox->addWidget(m_title);
        titleBox->addWidget(m_subtitle);
        topRow->addLayout(titleBox, 1);
        root->addLayout(topRow);

        // Linha central (mockup 02_no): miniatura do modelo a esquerda; barras do no e declaracoes do projeto a direita
        auto *midRow = new QHBoxLayout;
        midRow->setSpacing(12);
        m_miniature = new NodeMiniature(this);
        midRow->addWidget(m_miniature, 3);
        auto *rightColumn = new QVBoxLayout;
        rightColumn->setSpacing(6);

        m_barsTable = new QTableWidget(0, 5, this);
        m_barsTable->setObjectName(QStringLiteral("nodeBarsTable"));
        m_barsTable->setHorizontalHeaderLabels({QObject::tr("Barra"), QObject::tr("Papel"), QObject::tr("Perfil"), QObject::tr("L (m)"), QObject::tr("Rotação na extremidade")});
        m_barsTable->verticalHeader()->hide();
        m_barsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_barsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_barsTable->setSelectionMode(QAbstractItemView::SingleSelection);
        m_barsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        m_barsTable->horizontalHeader()->setStretchLastSection(true);
        rightColumn->addWidget(m_barsTable, 1);

        auto *declBox = new QVBoxLayout;
        auto *declHeader = new QLabel(QObject::tr("Declarações do projeto"), this);
        ConnectionStyle::markSectionHeader(declHeader);
        declBox->addWidget(declHeader);

        auto *declGrid = new QGridLayout;
        declGrid->addWidget(new QLabel(QObject::tr("Sistema estrutural"), this), 0, 0);
        m_systemCombo = new QComboBox(this);
        m_systemCombo->setObjectName(QStringLiteral("structuralSystemCombo"));
        m_systemCombo->addItem(QObject::tr("Não declarado"), 0);
        m_systemCombo->addItem(QObject::tr("Pórtico de vigas e pilares"), 1);
        m_systemCombo->addItem(QObject::tr("Galpão"), 2);
        m_systemCombo->addItem(QObject::tr("Treliça"), 3);
        m_systemCombo->addItem(QObject::tr("Outro"), 4);
        declGrid->addWidget(m_systemCombo, 0, 1);

        declGrid->addWidget(new QLabel(QObject::tr("Contraventamento"), this), 1, 0);
        m_bracingCombo = new QComboBox(this);
        m_bracingCombo->setObjectName(QStringLiteral("bracingCombo"));
        m_bracingCombo->addItem(QObject::tr("Não declarada"), 0);
        m_bracingCombo->addItem(QObject::tr("Contraventada"), 1);
        m_bracingCombo->addItem(QObject::tr("Não contraventada"), 2);
        declGrid->addWidget(m_bracingCombo, 1, 1);
        declBox->addLayout(declGrid);

        m_continuityWarning = new QLabel(this);
        m_continuityWarning->setObjectName(QStringLiteral("continuityWarning"));
        m_continuityWarning->setWordWrap(true);
        m_continuityWarning->setStyleSheet(QStringLiteral("QLabel { border-left:4px solid #e0a100; background:#fff6e0; padding:5px 8px; color:#7a4b00; }"));
        m_continuityWarning->hide();
        declBox->addWidget(m_continuityWarning);
        rightColumn->addLayout(declBox);
        midRow->addLayout(rightColumn, 4);
        root->addLayout(midRow);

        auto notifyDecl = [this]() {
            if (!m_updating && m_cb.declarationsChanged) {
                m_cb.declarationsChanged(m_systemCombo->currentData().toInt(), m_bracingCombo->currentData().toInt());
            }
        };
        QObject::connect(m_systemCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [notifyDecl](int) { notifyDecl(); });
        QObject::connect(m_bracingCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [notifyDecl](int) { notifyDecl(); });

        auto *pairsHeader = new QLabel(QObject::tr("Pares do nó"), this);
        ConnectionStyle::markSectionHeader(pairsHeader);
        root->addWidget(pairsHeader);

        m_pairsTable = new QTableWidget(0, 6, this);
        m_pairsTable->setObjectName(QStringLiteral("nodePairsTable"));
        m_pairsTable->setHorizontalHeaderLabels({QObject::tr("Par"), QObject::tr("Tipo"), QObject::tr("Requerido"), QObject::tr("Origem"), QObject::tr("Meta de Si (kN·m/rad)"), QObject::tr("Situação")});
        m_pairsTable->verticalHeader()->hide();
        m_pairsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_pairsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_pairsTable->setSelectionMode(QAbstractItemView::SingleSelection);
        m_pairsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        m_pairsTable->horizontalHeader()->setStretchLastSection(true);
        root->addWidget(m_pairsTable, 1);
        m_emptyPairs = new QLabel(this);
        m_emptyPairs->setObjectName(QStringLiteral("emptyPairsNotice"));
        m_emptyPairs->setWordWrap(true);
        m_emptyPairs->setAlignment(Qt::AlignCenter);
        m_emptyPairs->setStyleSheet(QStringLiteral("color:#5b6777; font-size:10.5pt; padding:16px;"));
        m_emptyPairs->hide();
        root->addWidget(m_emptyPairs, 1);

        QObject::connect(m_pairsTable, &QTableWidget::itemSelectionChanged, this, [this]() {
            updateActionButtons();
            syncMiniatureHighlight();
        });

        auto *btnRow = new QHBoxLayout;
        m_createSelectedBtn = new QPushButton(QObject::tr("Criar ligação para o par selecionado"), this);
        m_createSelectedBtn->setObjectName(QStringLiteral("createSelectedPairButton"));
        ConnectionStyle::markPrimaryButton(m_createSelectedBtn);
        m_createAllBeamColumnBtn = new QPushButton(QObject::tr("Criar para os 0 pares viga–pilar"), this);
        m_createAllBeamColumnBtn->setObjectName(QStringLiteral("createAllBeamColumnButton"));
        m_findSimilarBtn = new QPushButton(QObject::tr("Localizar nós semelhantes"), this);
        m_findSimilarBtn->setObjectName(QStringLiteral("findSimilarNodesButton"));
        btnRow->addWidget(m_createSelectedBtn);
        btnRow->addWidget(m_createAllBeamColumnBtn);
        btnRow->addWidget(m_findSimilarBtn);
        btnRow->addStretch(1);
        root->addLayout(btnRow);

        QObject::connect(m_createSelectedBtn, &QPushButton::clicked, this, [this]() { createForSelectedPair(); });
        QObject::connect(m_createAllBeamColumnBtn, &QPushButton::clicked, this, [this]() { createForAllBeamColumnPairs(); });
        QObject::connect(m_findSimilarBtn, &QPushButton::clicked, this, [this]() {
            if (m_cb.findSimilarNodes) {
                m_cb.findSimilarNodes(m_assessment.nodeId);
            }
        });
    }

    void setNodeData(const Assessment &assessment, int structuralSystem, int bracingCondition,
                     const QVector<NodeConnection> &connections = {}, const QHash<int, ConnectionState> &states = {})
    {
        namespace JE = Structura::Design::JointEngine;
        namespace JS = Structura::Design::JointClass;
        m_updating = true;
        m_assessment = assessment;
        m_title->setText(QObject::tr("Nó %1 — análise do requisito").arg(assessment.nodeId));

        const int sysIdx = m_systemCombo->findData(structuralSystem);
        m_systemCombo->setCurrentIndex(sysIdx >= 0 ? sysIdx : 0);
        const int brIdx = m_bracingCombo->findData(bracingCondition);
        m_bracingCombo->setCurrentIndex(brIdx >= 0 ? brIdx : 0);

        m_barsTable->setRowCount(static_cast<int>(assessment.members.size()));
        for (int r = 0; r < m_barsTable->rowCount(); ++r) {
            const JE::NodeMemberFacts &m = assessment.members[static_cast<std::size_t>(r)];
            m_barsTable->setItem(r, 0, new QTableWidgetItem(QString::number(m.memberId)));
            m_barsTable->setItem(r, 1, new QTableWidgetItem(QString::fromStdString(JE::nodeMemberRoleName(m.role))));
            m_barsTable->setItem(r, 2, new QTableWidgetItem(m.label.empty() ? QStringLiteral("—") : QString::fromStdString(m.label)));
            m_barsTable->setItem(r, 3, new QTableWidgetItem(std::isfinite(m.lengthM) ? QString::number(m.lengthM, 'f', 3).replace(QLatin1Char('.'), QLatin1Char(',')) : QStringLiteral("—")));
            QString cond = QString::fromStdString(JE::rotationalConditionName(m.condition));
            if (m.condition == JE::RotationalCondition::Spring && std::isfinite(m.springKnm)) {
                cond += QStringLiteral(" (k = %1 kN·m/rad)").arg(QString::number(m.springKnm, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(',')));
            }
            m_barsTable->setItem(r, 4, new QTableWidgetItem(cond));
        }

        bool implicitContinuity = false;
        bool kvKpIndeterminate = false;
        m_pairsTable->setRowCount(static_cast<int>(assessment.items.size()));
        m_pairHasConnection.fill(false, m_pairsTable->rowCount());
        int firstUncoveredBeamCol = -1;
        int firstUncoveredAny = -1;
        for (int r = 0; r < m_pairsTable->rowCount(); ++r) {
            const JE::RequiredBehaviorItem &item = assessment.items[static_cast<std::size_t>(r)];
            if (item.basis == JE::RequirementBasis::ModelImplicitContinuity) {
                implicitContinuity = true;
            }
            if (item.kind == JS::JointKind::BeamColumn && item.required == JE::RequiredKind::Rigid && !std::isfinite(item.kvKp)) {
                kvKpIndeterminate = true;
            }
            m_pairsTable->setItem(r, 0, new QTableWidgetItem(pairText(item.beamId, item.otherId)));
            m_pairsTable->setItem(r, 1, new QTableWidgetItem(QString::fromStdString(JS::kindName(item.kind))));
            const QString reqText = item.basis == JE::RequirementBasis::NotApplicable ? QObject::tr("Não aplicável")
                                                                                       : QString::fromStdString(JE::requiredKindName(item.required));
            m_pairsTable->setItem(r, 2, new QTableWidgetItem(reqText));
            m_pairsTable->setItem(r, 3, new QTableWidgetItem(QString::fromStdString(JE::requirementBasisName(item.basis))));

            QString meta = QStringLiteral("—");
            if (item.basis != JE::RequirementBasis::NotApplicable) {
                if (item.required == JE::RequiredKind::Rigid && std::isfinite(item.rigidMinKnm)) {
                    meta = QStringLiteral("≥ %1").arg(QString::number(item.rigidMinKnm, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(',')));
                } else if (item.required == JE::RequiredKind::Pinned && std::isfinite(item.pinnedMaxKnm)) {
                    meta = QStringLiteral("≤ %1").arg(QString::number(item.pinnedMaxKnm, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(',')));
                } else if (item.required == JE::RequiredKind::SemiRigid && std::isfinite(item.pinnedMaxKnm) && std::isfinite(item.rigidMinKnm)) {
                    meta = QStringLiteral("%1 .. %2").arg(QString::number(item.pinnedMaxKnm, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(',')),
                                                          QString::number(item.rigidMinKnm, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(',')));
                }
            }
            m_pairsTable->setItem(r, 4, new QTableWidgetItem(meta));

            // Parte 1A: regra unica de cobertura compartilhada com o gerenciador (ConnectionPairRules)
            QString situation = QObject::tr("— sem ligação");
            for (const auto &c : connections) {
                if (Structura::App::Services::pairCoveredByConnection(c, assessment.nodeId, item.beamId, item.otherId, item.kind)) {
                    m_pairHasConnection[r] = true;
                    const auto it = states.constFind(c.id);
                    situation = it != states.constEnd() ? QStringLiteral("%1 · %2").arg(Structura::App::Services::ConnectionStateService::idLabel(c.id)).arg(Structura::App::Services::ConnectionStateService::overallText(it.value()))
                                                        : QStringLiteral("%1 · ○ não calculado").arg(Structura::App::Services::ConnectionStateService::idLabel(c.id));
                    break;
                }
            }
            if (!m_pairHasConnection[r]) {
                if (firstUncoveredAny < 0) {
                    firstUncoveredAny = r;
                }
                if (Structura::App::Services::isApplicableProposalPair(item) && firstUncoveredBeamCol < 0) {
                    firstUncoveredBeamCol = r;
                }
            }
            m_pairsTable->setItem(r, 5, new QTableWidgetItem(situation));
        }

        if (implicitContinuity) {
            QString warn = QObject::tr("Requisito vem da continuidade do modelo (decisão não declarada).");
            if (kvKpIndeterminate) {
                warn += QObject::tr(" Kv/Kp indeterminado.");
            }
            m_continuityWarning->setText(warn);
            m_continuityWarning->show();
        } else {
            m_continuityWarning->clear();
            m_continuityWarning->hide();
        }

        // X3(c): sem pares, a tabela em branco vira uma explicacao
        const bool noPairs = m_pairsTable->rowCount() == 0;
        m_emptyPairs->setText(assessment.members.size() == 1 ? QObject::tr("Este nó tem 1 barra: não há par viga–pilar para ligar")
                                                             : QObject::tr("Este nó não tem par viga–pilar para ligar"));
        m_emptyPairs->setVisible(noPairs);
        m_pairsTable->setVisible(!noPairs);

        if (m_pairsTable->rowCount() > 0) {
            const int defaultRow = firstUncoveredBeamCol >= 0 ? firstUncoveredBeamCol : (firstUncoveredAny >= 0 ? firstUncoveredAny : 0);
            m_pairsTable->selectRow(defaultRow);
        }
        m_updating = false;
        updateActionButtons();
    }

    using Point3 = NodeMiniature::Point3;
    /// IM-15 (mockup 02_no): miniatura do modelo com o no destacado.
    void setMiniature(const QVector<NodeMiniature::Bar> &bars, const Point3 &node, int barsAtNode)
    {
        m_miniature->setBars(bars, node, QObject::tr("Nó %1 · %2 barras").arg(m_assessment.nodeId > 0 ? QString::number(m_assessment.nodeId) : QStringLiteral("—")).arg(barsAtNode));
        syncMiniatureHighlight();
    }
    void setMiniature(const QVector<QPair<Point3, Point3>> &bars, const Point3 &node, int barsAtNode)
    {
        m_miniature->setModel(bars, node, QObject::tr("Nó %1 · %2 barras").arg(m_assessment.nodeId > 0 ? QString::number(m_assessment.nodeId) : QStringLiteral("—")).arg(barsAtNode));
    }

    /// X3(e): o requisito do par e ligacao rigida?
    [[nodiscard]] bool pairRequiresRigid(int beamId, int otherId) const
    {
        for (const auto &item : m_assessment.items) {
            if (item.beamId == beamId && item.otherId == otherId && item.basis != Structura::Design::JointEngine::RequirementBasis::NotApplicable) {
                return item.required == Structura::Design::JointEngine::RequiredKind::Rigid;
            }
        }
        return false;
    }
    [[nodiscard]] QString emptyPairsText() const { return m_emptyPairs->isHidden() ? QString() : m_emptyPairs->text(); }
    /// Rotulo do par, igual em toda a interface: "viga 14 — apoio 18 (pilar)".
    [[nodiscard]] QString pairText(int beamId, int otherId) const
    {
        const QString role = memberRole(otherId);
        return QObject::tr("viga %1 — apoio %2%3").arg(beamId).arg(otherId).arg(role.isEmpty() || role == QObject::tr("não classificada") ? QString() : QStringLiteral(" (%1)").arg(role));
    }
    [[nodiscard]] QString memberRole(int memberId) const
    {
        for (const auto &m : m_assessment.members) {
            if (m.memberId == memberId) {
                return QString::fromStdString(Structura::Design::JointEngine::nodeMemberRoleName(m.role));
            }
        }
        return {};
    }
    [[nodiscard]] QString memberProfile(int memberId) const
    {
        for (const auto &m : m_assessment.members) {
            if (m.memberId == memberId) {
                return QString::fromStdString(m.label);
            }
        }
        return {};
    }
    [[nodiscard]] double memberLengthM(int memberId) const
    {
        for (const auto &m : m_assessment.members) {
            if (m.memberId == memberId) {
                return m.lengthM;
            }
        }
        return std::nan("");
    }
    [[nodiscard]] QStringList miniatureBarLabels() const { return m_miniature->barLabels(); }
    [[nodiscard]] QStringList miniatureHighlightedMembers() const { return m_miniature->property("highlightedMembers").toStringList(); }
    [[nodiscard]] QString titleText() const { return m_title->text(); }
    [[nodiscard]] int barRowCount() const { return m_barsTable->rowCount(); }
    [[nodiscard]] QString barCell(int row, int col) const { return m_barsTable->item(row, col) ? m_barsTable->item(row, col)->text() : QString(); }
    [[nodiscard]] int pairRowCount() const { return m_pairsTable->rowCount(); }
    [[nodiscard]] QString pairCell(int row, int col) const { return m_pairsTable->item(row, col) ? m_pairsTable->item(row, col)->text() : QString(); }
    [[nodiscard]] QString continuityWarningText() const { return m_continuityWarning->isHidden() ? QString() : m_continuityWarning->text(); }
    [[nodiscard]] QString createSelectedButtonText() const { return m_createSelectedBtn->text(); }
    [[nodiscard]] QString createAllBeamColumnButtonText() const { return m_createAllBeamColumnBtn->text(); }
    void selectPairRow(int row) { m_pairsTable->selectRow(row); }
    void createForSelectedPair()
    {
        const int row = targetPairRowForSingleButton();
        if (row < 0 || row >= static_cast<int>(m_assessment.items.size()) || !m_cb.createForPairs) {
            return;
        }
        const auto &item = m_assessment.items[static_cast<std::size_t>(row)];
        m_cb.createForPairs(m_assessment.nodeId, {{item.beamId, item.otherId}});
    }
    void createForAllBeamColumnPairs()
    {
        namespace JS = Structura::Design::JointClass;
        if (!m_cb.createForPairs) {
            return;
        }
        QVector<QPair<int, int>> pairs;
        for (int r = 0; r < static_cast<int>(m_assessment.items.size()); ++r) {
            const auto &item = m_assessment.items[static_cast<std::size_t>(r)];
            if (item.kind == JS::JointKind::BeamColumn && !m_pairHasConnection.value(r, false)) {
                pairs.append({item.beamId, item.otherId});
            }
        }
        if (!pairs.isEmpty()) {
            m_cb.createForPairs(m_assessment.nodeId, pairs);
        }
    }

private:
    [[nodiscard]] int targetPairRowForSingleButton() const
    {
        namespace JS = Structura::Design::JointClass;
        const int row = m_pairsTable->currentRow();
        if (row >= 0 && row < static_cast<int>(m_assessment.items.size())
            && m_assessment.items[static_cast<std::size_t>(row)].kind == JS::JointKind::BeamColumn
            && !m_pairHasConnection.value(row, false)) {
            return row;
        }
        for (int r = 0; r < static_cast<int>(m_assessment.items.size()); ++r) {
            if (m_assessment.items[static_cast<std::size_t>(r)].kind == JS::JointKind::BeamColumn && !m_pairHasConnection.value(r, false)) {
                return r;
            }
        }
        return -1;
    }

    /// Destaca na miniatura as duas barras do par selecionado na tabela.
    void syncMiniatureHighlight()
    {
        QSet<int> ids;
        const int row = m_pairsTable ? m_pairsTable->currentRow() : -1;
        if (row >= 0 && row < static_cast<int>(m_assessment.items.size())) {
            ids.insert(m_assessment.items[static_cast<std::size_t>(row)].beamId);
            ids.insert(m_assessment.items[static_cast<std::size_t>(row)].otherId);
        }
        m_miniature->setHighlightedMembers(ids);
    }

    void updateActionButtons()
    {
        namespace JS = Structura::Design::JointClass;
        const int row = targetPairRowForSingleButton();
        if (row >= 0 && row < static_cast<int>(m_assessment.items.size())) {
            const auto &item = m_assessment.items[static_cast<std::size_t>(row)];
            const QString role = memberRole(item.otherId);
            m_createSelectedBtn->setText(QObject::tr("Criar ligação para viga %1 → %2 %3")
                                             .arg(item.beamId)
                                             .arg(role.isEmpty() || role == QObject::tr("não classificada") ? QObject::tr("apoio") : role.toLower())
                                             .arg(item.otherId));
            m_createSelectedBtn->setEnabled(true);
        } else {
            m_createSelectedBtn->setText(QObject::tr("Nenhum par viga–pilar sem ligação"));
            m_createSelectedBtn->setEnabled(false);
        }
        int bcCount = 0;
        for (int r = 0; r < static_cast<int>(m_assessment.items.size()); ++r) {
            if (m_assessment.items[static_cast<std::size_t>(r)].kind == JS::JointKind::BeamColumn && !m_pairHasConnection.value(r, false)) {
                ++bcCount;
            }
        }
        m_createAllBeamColumnBtn->setText(bcCount == 1 ? QObject::tr("Criar para 1 par viga–pilar")
                                                       : QObject::tr("Criar para os %1 pares viga–pilar").arg(bcCount));
        m_createAllBeamColumnBtn->setEnabled(bcCount > 0);
    }

    Callbacks m_cb;
    Assessment m_assessment;
    QVector<bool> m_pairHasConnection;
    bool m_updating {false};
    QPushButton *m_backBtn {nullptr};
    QLabel *m_title {nullptr};
    QLabel *m_subtitle {nullptr};
    NodeMiniature *m_miniature {nullptr};
    QTableWidget *m_barsTable {nullptr};
    QComboBox *m_systemCombo {nullptr};
    QComboBox *m_bracingCombo {nullptr};
    QLabel *m_continuityWarning {nullptr};
    QTableWidget *m_pairsTable {nullptr};
    QLabel *m_emptyPairs {nullptr};
    QPushButton *m_createSelectedBtn {nullptr};
    QPushButton *m_createAllBeamColumnBtn {nullptr};
    QPushButton *m_findSimilarBtn {nullptr};
};

} // namespace Structura::UI
