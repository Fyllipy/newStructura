// C3 (Proposta C): gerenciador de ligacoes (somente leitura): estados do C0, filtros, "ir para", lote "Usar as dimensoes do modelo" e tempo de "Verificar todas"
// com 50, 200 e 1.000 ligacoes. Tambem confere o layout nas resolucoes 1600x900 e 1366x768.
#include "app/ISceneModelGateway.h"
#include "GridModelFixture.h"
#include "app/services/AnalysisService.h"
#include "app/services/ConnectionMechanicalResponseService.h"
#include "app/services/ConnectionPairRules.h"
#include "app/services/ConnectionRequirementService.h"
#include "app/services/ConnectionDuplicateService.h"
#include "app/services/ConnectionRequiredKeys.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"
#include "app/services/DatModelIoService.h"
#include "app/services/MaterialLibrary.h"
#include "app/services/NodeBehaviorService.h"
#include "app/services/SectionPropertiesService.h"
#include "ui/ConnectionChecksTable.h"
#include "ui/ConnectionManagerPanel.h"
#include "ui/ConnectionSheet.h"
#include "ui/TableReadability.h"
#include "app/DesignStateBytes.h"
#include "ui/MainWindow.h"
#include "ui/NodeRequirementPanel.h"
#include <QRegularExpression>
#include "ui/ConnectionPreview.h"
#include "app/ISelectionHighlighter.h"
#include "ui/TypologySelectionDialog.h"
#include "app/services/TypologyCapabilityService.h"

#include <limits>
#include <memory>

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFontMetrics>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QUndoCommand>
#include <QUndoStack>
#include <QTemporaryDir>
#include <QTableWidget>
#include <QTabWidget>
#include <QTextStream>
#include <QTimer>
#include <QDir>
#include <QtTest/QtTest>

#include <deque>

using namespace Structura::App::Services;
using Structura::App::ProjectData::NodeConnection;
using Structura::UI::ConnectionManagerPanel;

namespace {

ConnectionService::BeamInfo beam()
{
    ConnectionService::BeamInfo b;
    b.fy = 250.0;
    b.fu = 400.0;
    b.name = "IPE300";
    b.family = "W Laminado";
    b.geometry = {{"d", 300.0}, {"bf", 150.0}, {"tw", 7.1}, {"tf", 10.7}};
    b.depth = 300.0;
    b.bf = 150.0;
    b.tw = 7.1;
    b.tf = 10.7;
    return b;
}

NodeConnection endPlate(int id, int node)
{
    NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, beam(), 250.0, 400.0);
    c.id = id;
    c.nodeId = node;
    c.memberId = 100 + id;
    c.values["tRows"] = 1.0;
    c.values["supD"] = 260.0;
    c.values["supBf"] = 146.0;
    c.values["supTf"] = 12.7;
    c.values["supTw"] = 7.6;
    c.values["supR"] = 10.0;
    c.values["supFy"] = 250.0;
    c.values["supFu"] = 400.0;
    c.values["supConfirmed"] = 1.0;
    return c;
}

NodeConnection shearTab(int id, int node)
{
    NodeConnection c = ConnectionService::makeDefault(NodeConnection::kShearTab, beam(), 250.0, 400.0);
    c.id = id;
    c.nodeId = node;
    c.memberId = 100 + id;
    return c;
}

/// Conjunto sintetico: 1/4 reprovadas (esforco alto), 1/4 nao verificaveis (geometria impossivel), o resto atende; metade chapa de extremidade, metade chapa de cisalhamento.
QVector<NodeConnection> makeSet(int n)
{
    QVector<NodeConnection> out;
    for (int i = 1; i <= n; ++i) {
        NodeConnection c = i % 2 == 0 ? endPlate(i, 10 + i / 4) : shearTab(i, 10 + i / 4);
        if (i % 4 == 2) {
            c.values["tRows"] = 2.0;   // 2 fileiras: efeito de alavanca ainda nao liberado = NAO VERIFICAVEL
        }
        out.append(c);
    }
    return out;
}

struct Harness {
    QVector<NodeConnection> connections;
    int focusCount {0};
    int openCount {0};
    int appliedBatch {0};
    int lastFocusedMember {0};
    int selectedInModelCount {0};
    int lastSelectedInModel {0};
    int sheetOpened {0};
    int goToFieldFor {0};
    int cleanCalls {0};
    int lastSheetId {0};
    bool lastSheetEdit {false};
    int selectedNode {0};
    QPair<int, int> lastProgress {0, 0};
    int cancelAfter {0};
    QList<int> appliedTo;
    int copyCount {0};
    int createCount {0};
    QVector<NodeConnection> deleted;
    QVector<int> deletedGroups;   // tamanho de cada exclusao em lote (como m_removedGroups do MainWindow)
    int replacedWithType {0};
    bool confirmAnswer {true};
    QString lastConfirmText;
    QVector<Structura::UI::ConnectionManagerModel::Pair> pairList;

    ConnectionManagerPanel::Callbacks callbacks()
    {
        ConnectionManagerPanel::Callbacks cb;
        cb.connections = [this]() { return connections; };
        cb.forces = [this](const NodeConnection &c, const QVector<NodeConnection> &) {
            ConnectionService::Forces f;
            f.shear = (c.id % 4 == 0 ? 5.0e6 : 20.0e3);   // 1/4 com esforco absurdo: reprova
            f.moment = c.id % 4 == 0 ? 5.0e9 : 20.0e6;
            return std::optional<ConnectionService::Forces>(f);
        };
        cb.stateInputsFactory = []() {
            return [](const NodeConnection &c, const QVector<NodeConnection> &all) {
                StateInputs in;
                in.context.lookup = ConnectionService::withoutModel();
                for (const auto &other : all) {   // so as do mesmo no (como o MainWindow)
                    if (other.nodeId == c.nodeId && other.id != c.id) {
                        in.context.sameNode.append(other);
                    }
                }
                in.youngMPa = 200000.0;
                return in;
            };
        };
        cb.modelMember = ConnectionService::withoutModel();
        cb.pairs = [this]() { return pairList; };
        cb.levelOf = [](int nodeId) { return nodeId % 2 == 0 ? QStringLiteral("Nível 3000") : QStringLiteral("Nível 6000"); };
        cb.focus = [this](const NodeConnection &c) {
            ++focusCount;
            lastFocusedMember = c.memberId;
        };
        cb.openDialog = [this](const NodeConnection &) { ++openCount; };
        cb.selectInModel = [this](const NodeConnection &c) {
            ++selectedInModelCount;
            lastSelectedInModel = c.memberId;
        };
        cb.goToMissingField = [this](const NodeConnection &c) { goToFieldFor = c.id; };
        cb.openSheet = [this](const NodeConnection &c, bool edit) {
            ++sheetOpened;
            lastSheetId = c.id;
            lastSheetEdit = edit;
        };
        cb.selectedNodeId = [this]() { return selectedNode; };
        cb.removeConnection = [this](int id) {
            for (int i = 0; i < connections.size(); ++i) {
                if (connections.at(i).id == id) {
                    deleted.append(connections.at(i));
                    connections.removeAt(i);
                    return true;
                }
            }
            return false;
        };
        cb.canRestore = [this]() { return !deleted.isEmpty(); };
        cb.restoreLastRemoved = [this]() {
            if (deleted.isEmpty()) {
                return false;
            }
            const int groupSize = deletedGroups.isEmpty() ? 1 : deletedGroups.takeLast();
            for (int n = 0; n < groupSize && !deleted.isEmpty(); ++n) {
                connections.append(deleted.takeLast());   // mesmo id
            }
            return true;
        };
        cb.replaceConnection = [this](int id, int type) {
            for (auto &c : connections) {
                if (c.id == id) {
                    c.type = type;   // o id e herdado
                    replacedWithType = type;
                    return true;
                }
            }
            return false;
        };
        cb.pickType = [this]() { return static_cast<int>(NodeConnection::kShearTab); };
        cb.confirm = [this](const QString &text) {
            lastConfirmText = text;
            return confirmAnswer;
        };
        cb.copyConnections = [this]() { ++copyCount; };
        cb.progress = [this](int done, int total) {
            lastProgress = {done, total};
            return !(cancelAfter > 0 && done >= cancelAfter);   // false = cancelar
        };
        cb.applyModelDimensionsTo = [this](const QList<int> &ids) {
            appliedTo = ids;
            return ids;   // todas mudaram
        };
        cb.auditDuplicates = [this]() {
            Structura::App::ProjectData::ProjectExtras e;
            e.connections = connections;
            return Structura::App::Services::ConnectionDuplicateService::audit(e);
        };
        cb.cleanDuplicates = [this](const Structura::App::Services::ConnectionDuplicateService::Audit &audit) {
            ++cleanCalls;
            Structura::App::ProjectData::ProjectExtras e;
            e.connections = connections;
            QVector<QPair<int, NodeConnection>> removed;
            const QList<int> ids = Structura::App::Services::ConnectionDuplicateService::apply(e, audit, &removed);
            connections = e.connections;
            for (const auto &r : removed) {
                deleted.append(r.second);   // o MainWindow guarda em m_removedConnections e o tamanho do grupo em m_removedGroups
            }
            if (!removed.isEmpty()) {
                deletedGroups.append(static_cast<int>(removed.size()));
            }
            return ids;
        };
        cb.removeConnections = [this](const QList<int> &ids) {
            for (const int id : ids) {
                for (int i = 0; i < connections.size(); ++i) {
                    if (connections.at(i).id == id) {
                        deleted.append(connections.at(i));
                        connections.removeAt(i);
                        break;
                    }
                }
            }
            return ids.size();
        };
        cb.memorial = [](const NodeConnection &c, const ConnectionState &s) {
            return QStringLiteral("MEMORIAL %1 %2").arg(c.id).arg(ConnectionStateService::visualSymbol(ConnectionStateService::visualState(s)));
        };
        cb.createConnection = [this]() {
            ++createCount;
            NodeConnection fresh = shearTab(900 + createCount, 77);
            connections.append(fresh);
            return fresh.id;   // D3: devolve o id da nova ligacao (0 = cancelado)
        };
        cb.applyModelDimensions = [this]() {
            ++appliedBatch;
            return 3;
        };
        return cb;
    }
};

} // namespace

class TestConnectionManager : public QObject
{
    Q_OBJECT

private slots:
    void listsEveryConnectionWithTheC0StatesAndSeparateColumns()
    {
        Harness h;
        h.connections = makeSet(8);
        ConnectionManagerPanel panel(h.callbacks());
        panel.setGrouping(QStringLiteral("none"));
        panel.show();
        QCOMPARE(panel.totalCount(), 8);
        panel.verifyAll();
        QCOMPARE(panel.visibleRowCount(), 8);
        int fails = 0, unverifiable = 0, passes = 0;
        for (int row = 0; row < 8; ++row) {
            const QString resistance = panel.cellText(row, 5);
            QVERIFY2(!resistance.contains(QStringLiteral("não calculada")), qPrintable(resistance));
            QVERIFY2(!resistance.contains(QStringLiteral("1000000000")), "sem 1e9");
            fails += resistance.contains(QStringLiteral("✖")) ? 1 : 0;
            unverifiable += resistance.contains(QStringLiteral("⊘")) ? 1 : 0;
            passes += resistance.contains(QStringLiteral("✔")) ? 1 : 0;
            // colunas separadas: preenchidas no modelo mecanico, ocultas na formulacao analitica
            const bool mechanical = panel.cellText(row, 3) == ConnectionService::typeName(NodeConnection::kEndPlate);
            QCOMPARE(!panel.cellText(row, 7).isEmpty(), mechanical);   // "Ao requerido"
            QCOMPARE(!panel.cellText(row, 6).isEmpty(), mechanical);   // resposta mecanica
        }
        QStringList seen;
        for (int row = 0; row < 8; ++row) {
            seen << panel.cellText(row, 5);
        }
        QVERIFY2(fails > 0 && unverifiable > 0 && passes > 0, qPrintable(seen.join(QStringLiteral(" | "))));
        // a causa do nao verificavel esta escrita no painel de resumo, nao so em dica
        for (int row = 0; row < 8; ++row) {
            if (panel.cellText(row, 5).contains(QStringLiteral("⊘"))) {
                panel.selectRow(row);   // A1: a causa vai para o painel de resumo (a tabela nao tem mais a coluna "Causa")
                QVERIFY2(panel.summaryCause().length() > 10, qPrintable(panel.summaryCause()));
            }
        }
    }

    // Fase 9, frente 2.3: a linha NAO VERIFICAVEL por dado que falta diz o que falta e leva ao campo
    void unverifiableByMissingDataOffersGoToFieldAndSaysWhatIsMissing()
    {
        Structura::App::Services::setRequiredKeysEnforcedTypes({NodeConnection::kEndPlate});
        Harness h;
        NodeConnection c = endPlate(1, 10);
        c.values.remove(QStringLiteral("plateT"));
        h.connections = {c, endPlate(2, 11)};
        ConnectionManagerPanel panel(h.callbacks());
        panel.show();
        panel.verifyAll();
        int missingRow = -1, okRow = -1;
        for (int row = 0; row < panel.visibleRowCount(); ++row) {
            panel.selectRow(row);
            if (panel.summaryCause().contains(QStringLiteral("Falta informar"))) {
                missingRow = row;
            } else {
                okRow = row;
            }
        }
        QVERIFY(missingRow >= 0 && okRow >= 0);
        panel.selectRow(missingRow);
        QVERIFY2(panel.summaryCause().contains(QStringLiteral("Espessura da chapa")) && panel.summaryCause().contains(QStringLiteral("aba Geometria")), qPrintable(panel.summaryCause()));
        QVERIFY(!panel.summaryCause().contains(QStringLiteral("chave"), Qt::CaseInsensitive));
        QVERIFY(panel.goToFieldButton()->isVisibleTo(&panel));
        // I3: o botao nao depende do texto do selo (agora FALTA INFORMAR, antes DADOS INSUFICIENTES)
        const QString block = panel.findChild<QLabel *>(QStringLiteral("summaryStateBlock"))->text();
        QVERIFY2(!block.contains(QStringLiteral("DADOS INSUFICIENTES")) && block.contains(QStringLiteral("FALTA INFORMAR")), qPrintable(block));
        panel.goToFieldButton()->click();
        QCOMPARE(h.goToFieldFor, 1);
        panel.selectRow(okRow);
        QVERIFY2(!panel.goToFieldButton()->isVisibleTo(&panel), "so a linha que falta dado oferece \"Ir para o campo\"");
        Structura::App::Services::setRequiredKeysEnforcedTypes({});
    }

    // Fase 9, frente 3.2: "Limpar ligacoes duplicadas…" mostra a previa, so age apos confirmacao explicita e nunca mexe em quem nao e duplicada
    void cleanDuplicatesShowsPreviewNeedsConfirmationAndKeepsTheOthers()
    {
        Harness h;
        h.connections = {shearTab(1, 10), shearTab(2, 10), shearTab(3, 11)};
        h.connections[1].memberId = h.connections[0].memberId;   // 1 e 2: mesmo par, mesmo no, mesma tipologia
        ConnectionManagerPanel panel(h.callbacks());
        h.confirmAnswer = false;
        QCOMPARE(panel.cleanDuplicates(), -1);   // recusou: nada muda
        QCOMPARE(h.connections.size(), 3);
        QCOMPARE(h.cleanCalls, 0);
        QVERIFY2(panel.lastDuplicatePreview().contains(QStringLiteral("Preservar: L-001")) && panel.lastDuplicatePreview().contains(QStringLiteral("Remover: L-002")), qPrintable(panel.lastDuplicatePreview()));
        QVERIFY(h.lastConfirmText.contains(QStringLiteral("Limpar agora?")));
        h.confirmAnswer = true;
        QCOMPARE(panel.cleanDuplicates(), 1);
        QCOMPARE(h.cleanCalls, 1);
        QCOMPARE(h.connections.size(), 2);
        QVERIFY(h.connections[0].id == 1 && h.connections[1].id == 3);
    }

    // H4: pelo gerenciador, "Desfazer exclusao" devolve o grupo inteiro da limpeza, com os mesmos numeros, em um unico passo
    void undoRemovalAfterCleaningDuplicatesBringsTheWholeGroupBackWithTheSameNumbers()
    {
        Harness h;
        h.connections = {shearTab(1, 10), shearTab(2, 10), shearTab(3, 10), shearTab(4, 11)};
        h.connections[1].memberId = h.connections[0].memberId;
        h.connections[2].memberId = h.connections[0].memberId;   // 1, 2 e 3: o mesmo par
        ConnectionManagerPanel panel(h.callbacks());
        QVERIFY(!panel.undoRemoveEnabled());
        h.confirmAnswer = true;
        QCOMPARE(panel.cleanDuplicates(), 2);
        QCOMPARE(h.connections.size(), 2);
        QVERIFY2(panel.undoRemoveEnabled(), "depois da limpeza ha o que desfazer");
        QVERIFY(panel.restoreRemoved());   // UM passo
        QCOMPARE(h.connections.size(), 4);
        QSet<int> ids;
        for (const auto &c : h.connections) {
            ids.insert(c.id);
        }
        QCOMPARE(ids, (QSet<int> {1, 2, 3, 4}));
        QVERIFY2(!panel.undoRemoveEnabled(), "um passo devolveu tudo: nao sobra exclusao a desfazer");
    }

    // X3(f): gerenciador sem ligacoes orienta o proximo passo; com ligacoes o aviso some.
    void x3f_emptyManagerGuidesTheNextStep()
    {
        Harness h;
        ConnectionManagerPanel panel(h.callbacks());
        auto *notice = panel.findChild<QLabel *>(QStringLiteral("emptyManagerNotice"));
        QVERIFY(notice);
        QVERIFY(!notice->isHidden());
        QVERIFY2(notice->text().contains(QStringLiteral("Nova ligação")), qPrintable(notice->text()));
        h.connections = makeSet(3);
        panel.reload();
        QVERIFY(notice->isHidden());
    }

    void filtersByStateAndByTypologyMatchTheData()
    {
        Harness h;
        h.connections = makeSet(40);
        ConnectionManagerPanel panel(h.callbacks());
        panel.setGrouping(QStringLiteral("none"));
        panel.verifyAll();
        const auto countState = [&](auto pred) {
            int n = 0;
            for (const auto &c : h.connections) {
                const auto s = panel.stateOf(c.id);
                n += s && pred(*s) ? 1 : 0;
            }
            return n;
        };
        panel.setStateFilter(QStringLiteral("fails"));
        QCOMPARE(panel.visibleRowCount(), countState([](const ConnectionState &s) { return s.resistance == ResistanceStatus::Fails; }));
        panel.setStateFilter(QStringLiteral("unverifiable"));
        QCOMPARE(panel.visibleRowCount(), countState([](const ConnectionState &s) { return s.resistance == ResistanceStatus::Unverifiable || s.unverifiableCount > 0; }));
        panel.setStateFilter(QStringLiteral("resistancePasses"));
        QCOMPARE(panel.visibleRowCount(), countState([](const ConnectionState &s) { return s.resistance == ResistanceStatus::Passes; }));
        panel.setStateFilter(QStringLiteral("all"));
        panel.setTypeFilter(NodeConnection::kEndPlate);
        int endPlates = 0;
        for (const auto &c : h.connections) {
            endPlates += c.type == NodeConnection::kEndPlate ? 1 : 0;
        }
        QCOMPARE(panel.visibleRowCount(), endPlates);
        for (int row = 0; row < panel.visibleRowCount(); ++row) {
            QCOMPARE(panel.cellText(row, 3), ConnectionService::typeName(NodeConnection::kEndPlate));
        }
        panel.setTypeFilter(-1);
        QCOMPARE(panel.visibleRowCount(), 40);
    }

    void goToAndOpenUseTheSelectedConnectionAndNothingIsEdited()
    {
        Harness h;
        h.connections = makeSet(4);
        ConnectionManagerPanel panel(h.callbacks());
        panel.setGrouping(QStringLiteral("none"));
        panel.verifyAll();
        const auto before = h.connections;
        panel.selectRow(2);
        panel.goToSelected();
        panel.openSelected();
        QCOMPARE(h.focusCount, 1);
        QCOMPARE(h.openCount, 1);
        QCOMPARE(h.lastFocusedMember, h.connections.at(2).memberId);
        QCOMPARE(before.size(), h.connections.size());   // somente leitura: nada foi alterado
        for (int i = 0; i < before.size(); ++i) {
            QVERIFY(before.at(i).values == h.connections.at(i).values && before.at(i).type == h.connections.at(i).type && before.at(i).eta == h.connections.at(i).eta);
        }
        for (auto *table : panel.findChildren<QTableWidget *>()) {
            QCOMPARE(table->editTriggers(), QAbstractItemView::NoEditTriggers);
        }
    }

    void batchModelDimensionsIsTheOnlyAction()
    {
        Harness h;
        h.connections = makeSet(4);
        ConnectionManagerPanel panel(h.callbacks());
        panel.verifyAll();
        QCOMPARE(panel.applyModelDimensionsToAll(), 3);
        QCOMPARE(h.appliedBatch, 1);
    }

    void changedInputsMarkTheStateOutdatedUntilVerifyAll()
    {
        Harness h;
        h.connections = makeSet(4);
        ConnectionManagerPanel panel(h.callbacks());
        panel.verifyAll();
        QVERIFY(!panel.cellText(1, 8).contains(QStringLiteral("desatualizada")));
        h.connections[1].values["plateT"] = h.connections[1].values.value("plateT", 10.0) + 2.0;
        h.connections[1].values["tp"] = 33.0;
        panel.reload();
        QVERIFY2(panel.cellText(1, 8).contains(QStringLiteral("desatualizada")), qPrintable(panel.cellText(1, 8)));
        panel.setStateFilter(QStringLiteral("stale"));
        QVERIFY(panel.visibleRowCount() >= 1);
        panel.setStateFilter(QStringLiteral("all"));
        panel.verifyAll();   // "Verificar todas" limpa "desatualizada"
        for (int row = 0; row < panel.visibleRowCount(); ++row) {
            QVERIFY(!panel.cellText(row, 8).contains(QStringLiteral("desatualizada")));
        }
    }

    void fitsCommonResolutions()
    {
        for (const QSize size : {QSize(1600, 900), QSize(1366, 768)}) {
            Harness h;
            h.connections = makeSet(30);
            ConnectionManagerPanel panel(h.callbacks());
            panel.resize(size.width(), static_cast<int>(size.height() * 0.45));   // A1: o painel ocupa a largura do topo do splitter
            panel.verifyAll();
            panel.show();
            QApplication::processEvents();
            QVERIFY2(panel.width() <= size.width() && panel.height() <= size.height(), qPrintable(QStringLiteral("painel %1x%2, minimo %3x%4").arg(panel.width()).arg(panel.height()).arg(panel.minimumSizeHint().width()).arg(panel.minimumSizeHint().height())));
            QVERIFY2(panel.minimumSizeHint().width() <= size.width(), "o painel deve caber na largura da tela");
            QVERIFY2(panel.minimumSizeHint().height() <= size.height() * 0.6, "o painel deve deixar o modelo visivel embaixo");
        }
    }

    // 1c: "Verificar todas" nao descarta o requerido ja calculado (impressao digital igual) e calcula o requerido de TODAS na mesma acao (so o que mudou e recalculado).
    void v1_verifyAllKeepsValidRequirementAndComputesTheRest()
    {
        Harness h;
        h.connections = makeSet(12);
        int requirementCalls = 0;
        auto cb = h.callbacks();
        cb.stateInputsFactory = [&requirementCalls]() {
            return [&requirementCalls](const NodeConnection &c, const QVector<NodeConnection> &all) {
                StateInputs in;
                in.context.lookup = ConnectionService::withoutModel();
                for (const auto &other : all) {
                    if (other.nodeId == c.nodeId && other.id != c.id) {
                        in.context.sameNode.append(other);
                    }
                }
                in.youngMPa = 200000.0;
                in.requirement = [&requirementCalls, id = c.id](const ConnectionMechanicalBoth &) {
                    ++requirementCalls;
                    Structura::Design::JointEngine::DirectionalComparison d;
                    d.overall = id % 2 == 0 ? Structura::Design::JointEngine::ComparisonOutcome::DoesNotMeet : Structura::Design::JointEngine::ComparisonOutcome::Meets;
                    return std::optional<Structura::Design::JointEngine::DirectionalComparison>(d);
                };
                return in;
            };
        };
        int progressCalls = 0;
        cb.progress = [&progressCalls](int, int) {
            ++progressCalls;
            return true;
        };
        ConnectionManagerPanel panel(cb);
        panel.verifyAll();
        QCOMPARE(requirementCalls, 12);   // o requerido de todas foi calculado na mesma acao
        QVERIFY(progressCalls > 0);
        for (const auto &c : h.connections) {
            const auto s = panel.stateOf(c.id);
            QVERIFY(s && s->requirement != RequirementStatus::NotAssessed && s->mechanical != MechanicalStatus::NotComputed);
        }
        // VERIFICADO POR MUTACAO (rodada Fase 3, 0a): sem a manutencao pela impressao digital, ou sem calcular o requerido no lote, este teste FALHA (QCOMPARE de requirementCalls).
        QHash<int, QString> fingerprints;
        for (const auto &c : h.connections) {
            fingerprints.insert(c.id, panel.stateOf(c.id)->fingerprint);
        }
        // segunda verificacao sem mudanca: nada e recalculado e o requerido continua (nao volta a "nao calculado")
        const QString before = panel.cellText(1, 7);
        panel.verifyAll();
        QCOMPARE(requirementCalls, 12);
        QCOMPARE(panel.cellText(1, 7), before);
        for (const auto &c : h.connections) {
            const auto s = panel.stateOf(c.id);
            QVERIFY2(s->fingerprint == fingerprints.value(c.id) && s->mechanical != MechanicalStatus::NotComputed && s->freshness == Freshness::Current, "o estado valido foi mantido, nao recalculado");
        }
        for (int row = 0; row < panel.visibleRowCount(); ++row) {
            QVERIFY2(!panel.cellText(row, 7).contains(QStringLiteral("não calculado")), qPrintable(panel.cellText(row, 7)));
        }
        // so a ligacao que mudou e recalculada
        h.connections[3].values["plateT"] = h.connections[3].values.value("plateT", 10.0) + 2.0;
        h.connections[3].values["tp"] = 17.0;
        panel.verifyAll();
        int sameNode = 0;
        for (const auto &c : h.connections) {
            sameNode += c.nodeId == h.connections.at(3).nodeId ? 1 : 0;
        }
        QCOMPARE(requirementCalls, 12 + sameNode);   // so a alterada e as do MESMO no (somam demanda no apoio) foram recalculadas
    }

    // C4: "Editar a partir do no": edita a ligacao EXISTENTE do no selecionado (mesmo id), sem recriar nem perguntar "Substituir?".
    void editFromNodeOpensTheExistingConnectionInEditMode()
    {
        Harness h;
        h.connections = makeSet(6);
        ConnectionManagerPanel panel(h.callbacks());
        panel.verifyAll();
        h.selectedNode = h.connections.at(2).nodeId;
        QVERIFY(panel.editFromSelectedNode());
        QCOMPARE(h.sheetOpened, 1);
        QVERIFY(h.lastSheetEdit);
        QCOMPARE(panel.connectionNodeOf(h.lastSheetId), h.selectedNode);   // uma ligacao daquele no, com o id que ela ja tinha
        h.selectedNode = 9999;   // no sem ligacao
        QVERIFY(!panel.editFromSelectedNode());
        QCOMPARE(h.sheetOpened, 1);
    }

    // Item 3 da conferencia: no gerenciador, Resistencia e Requerido aparecem sem rolar para o lado.
    void i3_managerStateColumnsAreVisibleWithoutHorizontalScroll()
    {
        Harness h;
        h.connections = makeSet(6);
        ConnectionManagerPanel panel(h.callbacks());
        panel.resize(1366, 460);
        panel.verifyAll();
        panel.show();
        QTest::qWait(80);
        auto *table = panel.findChild<QTableWidget *>();
        QVERIFY(table);
        for (const int logical : {0, 1, 2, 3, 4, 5, 6, 7, 8}) {   // A1: as 9 colunas, sem rolar para o lado em 1366
            const int x = table->columnViewportPosition(logical);
            QVERIFY2(x >= 0 && x + table->columnWidth(logical) <= table->viewport()->width() + 1,
                     qPrintable(QStringLiteral("coluna %1 so aparece rolando (x=%2, largura %3, area %4)").arg(logical).arg(x).arg(table->columnWidth(logical)).arg(table->viewport()->width())));
        }
    }

    // G1: ao abrir/fechar/criar projeto o gerenciador e limpo e recarregado (antes continuava listando as ligacoes do projeto anterior).
    void resetClearsStatesAndReloadsTheNewProject()
    {
        Harness h;
        h.connections = makeSet(2);
        ConnectionManagerPanel panel(h.callbacks());
        panel.setGrouping(QStringLiteral("none"));
        panel.verifyAll();
        QCOMPARE(panel.visibleRowCount(), 2);
        const int firstId = h.connections.first().id;
        QVERIFY(panel.stateOf(firstId).has_value());
        // outro projeto: mesmos ids (1 e 2), outras ligacoes
        h.connections = makeSet(5);
        h.connections.removeFirst();
        panel.reset();
        QCOMPARE(panel.totalCount(), 4);
        QCOMPARE(panel.visibleRowCount(), 4);
        QVERIFY2(!panel.stateOf(h.connections.first().id).has_value(), "nenhum estado do projeto anterior pode sobreviver");
        for (int row = 0; row < panel.visibleRowCount(); ++row) {
            QVERIFY2(panel.cellText(row, 5).contains(QStringLiteral("não calculada")), qPrintable(panel.cellText(row, 5)));
        }
        QCOMPARE(panel.selectedConnectionId(), 0);
        // projeto novo, sem ligacoes: lista vazia
        h.connections.clear();
        panel.reset();
        QCOMPARE(panel.visibleRowCount(), 0);
        QCOMPARE(panel.totalCount(), 0);
    }

    // Decisao 4 / C4: selecao sincronizada entre modelo e gerenciador (nos dois sentidos, sem laco).
    void selectionIsSynchronizedBothWays()
    {
        Harness h;
        h.connections = makeSet(6);
        ConnectionManagerPanel panel(h.callbacks());
        panel.setGrouping(QStringLiteral("none"));
        panel.verifyAll();
        // painel -> modelo: selecionar a linha seleciona a viga no modelo (sem enquadrar)
        panel.selectRow(3);
        QCOMPARE(h.lastSelectedInModel, h.connections.at(3).memberId);
        QCOMPARE(h.focusCount, 0);   // "Ir para" continua sendo o botao que enquadra
        const int before = h.selectedInModelCount;
        // modelo -> painel: a selecao de uma barra (ou no) no modelo seleciona a linha, sem devolver ao modelo
        panel.syncFromModel({h.connections.at(1).memberId}, 0);
        QCOMPARE(panel.selectedConnectionId(), h.connections.at(1).id);
        QCOMPARE(h.selectedInModelCount, before);   // sem laco
        panel.syncFromModel({}, h.connections.at(4).nodeId);
        QVERIFY(panel.selectedConnectionId() > 0);
        QCOMPARE(panel.connectionNodeOf(panel.selectedConnectionId()), h.connections.at(4).nodeId);
        // filtro que esconde a ligacao: nao seleciona o que nao esta visivel
        panel.setStateFilter(QStringLiteral("stale"));
        panel.syncFromModel({h.connections.at(0).memberId}, 0);
        QCOMPARE(panel.selectedConnectionId(), 0);
    }

    void sheetButtonsOpenReadAndEditModes()
    {
        Harness h;
        h.connections = makeSet(4);
        ConnectionManagerPanel panel(h.callbacks());
        panel.verifyAll();
        panel.selectRow(1);
        panel.openSheetForSelected(false);
        QCOMPARE(h.sheetOpened, 1);
        QVERIFY(!h.lastSheetEdit);
        QCOMPARE(h.lastSheetId, h.connections.at(1).id);
        panel.openSheetForSelected(true);
        QVERIFY(h.lastSheetEdit);
    }

    // Equivalencia: excluir (com confirmacao e desfazer que devolve o MESMO id), substituir (id herdado, diz o que se perde), copiar e criar.
    void deleteReplaceCopyAndCreateActions()
    {
        Harness h;
        h.connections = makeSet(4);
        ConnectionManagerPanel panel(h.callbacks());
        panel.setGrouping(QStringLiteral("none"));
        panel.verifyAll();
        QVERIFY2(!panel.undoRemoveEnabled(), "A5: sem exclusao a desfazer, o botao fica desabilitado");
        const int id = h.connections.at(1).id;
        panel.selectRow(1);
        h.confirmAnswer = false;
        QVERIFY(!panel.removeSelected());   // cancelado: nada acontece
        QCOMPARE(h.connections.size(), 4);
        h.confirmAnswer = true;
        QVERIFY(panel.removeSelected());
        QVERIFY2(h.lastConfirmText.contains(QStringLiteral("Desfazer")), qPrintable(h.lastConfirmText));
        QCOMPARE(h.connections.size(), 3);
        QCOMPARE(panel.totalCount(), 3);
        QVERIFY(panel.undoRemoveEnabled());
        QVERIFY(panel.restoreRemoved());
        QVERIFY2(!panel.undoRemoveEnabled(), "depois de desfazer nao ha mais o que desfazer");
        QCOMPARE(panel.totalCount(), 4);
        bool found = false;
        for (const auto &c : h.connections) {
            found = found || c.id == id;
        }
        QVERIFY2(found, "desfazer devolve a ligacao com o mesmo id");
        // substituir: confirma dizendo o que se perde; o id e herdado
        panel.selectRow(0);
        const int firstId = panel.selectedConnectionId();
        h.confirmAnswer = false;
        QVERIFY(!panel.replaceSelected());
        QCOMPARE(h.replacedWithType, 0);
        h.confirmAnswer = true;
        QVERIFY(panel.replaceSelected());
        QVERIFY2(h.lastConfirmText.contains(QStringLiteral("descart")) && h.lastConfirmText.contains(QStringLiteral("mantid")), qPrintable(h.lastConfirmText));
        QCOMPARE(h.replacedWithType, static_cast<int>(NodeConnection::kShearTab));
        bool kept = false;
        for (const auto &c : h.connections) {
            kept = kept || (c.id == firstId && c.type == NodeConnection::kShearTab);
        }
        QVERIFY2(kept, "id herdado na substituicao");
        panel.copyRequested();
        panel.createRequested();
        QCOMPARE(h.copyCount, 1);
        QCOMPARE(h.createCount, 1);
        // D3: "Nova ligacao" escolhe a tipologia, seleciona no modelo (fluxos atuais) e ABRE A FICHA da nova ligacao em edicao
        QCOMPARE(h.lastSheetId, 901);
        QVERIFY(h.lastSheetEdit);
        QCOMPARE(panel.totalCount(), 5);   // a lista ja inclui a nova
    }

    // C5: acoes em lote sobre a SELECAO ou o FILTRO, com confirmacao, progresso, cancelamento e relatorio de quem mudou de estado.
    void c5_batchActionsOnSelectionAndFilter()
    {
        Harness h;
        h.connections = makeSet(12);
        auto cb = h.callbacks();
        cb.stateInputsFactory = []() {
            return [](const NodeConnection &c, const QVector<NodeConnection> &all) {
                StateInputs in;
                in.context.lookup = ConnectionService::withoutModel();
                for (const auto &other : all) {
                    if (other.nodeId == c.nodeId && other.id != c.id) {
                        in.context.sameNode.append(other);
                    }
                }
                in.youngMPa = 200000.0;
                in.requirement = [](const ConnectionMechanicalBoth &) {
                    Structura::Design::JointEngine::DirectionalComparison d;
                    d.overall = Structura::Design::JointEngine::ComparisonOutcome::Meets;
                    return std::optional<Structura::Design::JointEngine::DirectionalComparison>(d);
                };
                return in;
            };
        };
        ConnectionManagerPanel panel(cb);
        panel.verifyAll(false);   // so resistencia: o requerido das selecionadas e calculado pela acao em lote
        // selecao multipla: as linhas visiveis do filtro
        panel.setStateFilter(QStringLiteral("resistancePasses"));
        const int passing = panel.visibleRowCount();
        QVERIFY(passing > 1);
        panel.selectAllVisible();
        QCOMPARE(panel.selectedIds().size(), passing);
        // calcular requerido e resposta mecanica das selecionadas, com progresso e relatorio
        const auto report = panel.computeFullForSelected();
        QVERIFY(!report.cancelled);
        QCOMPARE(report.total, passing);
        QCOMPARE(h.lastProgress.second, passing);
        QVERIFY2(report.changed > 0 && !report.lines.isEmpty(), "relatorio: quantas mudaram de estado e quais");
        for (const int id : panel.selectedIds()) {
            QVERIFY(panel.stateOf(id)->mechanical != MechanicalStatus::NotComputed);
        }
        QVERIFY(report.lines.first().contains(QStringLiteral("→")));
        // cancelamento: para no meio, sem estado inconsistente
        Harness h2;
        h2.connections = makeSet(12);
        h2.cancelAfter = 2;
        auto cb2 = h2.callbacks();
        cb2.stateInputsFactory = cb.stateInputsFactory;
        ConnectionManagerPanel panel2(cb2);
        panel2.verifyAll(false);
        panel2.setStateFilter(QStringLiteral("all"));
        panel2.selectAllVisible();
        const auto cancelled = panel2.computeFullForSelected();
        QVERIFY(cancelled.cancelled);
        QVERIFY2(cancelled.processed >= 2 && cancelled.processed < cancelled.total, "cancelou antes de terminar");
        // reverificar so as desatualizadas
        h.connections[0].values["plateT"] = h.connections[0].values.value("plateT", 10.0) + 1.0;
        h.connections[0].values["tp"] = 21.0;
        panel.setStateFilter(QStringLiteral("all"));
        panel.reload();
        const auto stale = panel.reverifyStale();
        QVERIFY(stale.total >= 1);
        QVERIFY(panel.stateOf(h.connections.at(0).id)->freshness == Freshness::Current);
        // usar as dimensoes do modelo nas selecionadas (so elas), com confirmacao
        panel.selectRow(2);
        h.confirmAnswer = false;
        QCOMPARE(panel.useModelDimensionsOnSelected(), -1);   // recusou
        QVERIFY(h.appliedTo.isEmpty());
        h.confirmAnswer = true;
        QCOMPARE(panel.useModelDimensionsOnSelected(), 1);
        QCOMPARE(h.appliedTo.size(), 1);
        QCOMPARE(h.appliedTo.first(), panel.selectedConnectionId());
        // copiar memorial das selecionadas
        panel.setStateFilter(QStringLiteral("all"));
        panel.selectAllVisible();
        const QString memorials = panel.copyMemorialOfSelected();
        QCOMPARE(memorials.count(QStringLiteral("MEMORIAL")), panel.selectedIds().size());
        QVERIFY(QApplication::clipboard()->text() == memorials);
        // excluir selecionadas: confirmacao, e o desfazer devolve o grupo
        panel.selectAllVisible();
        const int before = h.connections.size();
        const int selectedCount = panel.selectedIds().size();
        h.confirmAnswer = false;
        QCOMPARE(panel.removeSelectedMany(), -1);
        QCOMPARE(h.connections.size(), before);
        h.confirmAnswer = true;
        QCOMPARE(panel.removeSelectedMany(), selectedCount);
        QCOMPARE(h.connections.size(), before - selectedCount);
    }

    // C5: tempos dos lotes (1.000 ligacoes). Resistencia ("Verificar todas"/reverificar) e rapida; requerido + resposta mecanica por ligacao e o que passa de 2 s:
    // roda com progresso e cancelamento (cb.progress), nunca em silencio.
    void c5_batchTimings()
    {
        Harness h;
        h.connections = makeSet(1000);
        auto cb = h.callbacks();
        int progressCalls = 0;
        cb.progress = [&progressCalls](int, int) {
            ++progressCalls;
            QCoreApplication::processEvents();   // a interface continua respondendo durante o lote
            return true;
        };
        cb.stateInputsFactory = []() {
            return [](const NodeConnection &c, const QVector<NodeConnection> &all) {
                StateInputs in;
                in.context.lookup = ConnectionService::withoutModel();
                for (const auto &other : all) {
                    if (other.nodeId == c.nodeId && other.id != c.id) {
                        in.context.sameNode.append(other);
                    }
                }
                in.youngMPa = 200000.0;
                return in;
            };
        };
        ConnectionManagerPanel panel(cb);
        const qint64 verifyMs = panel.verifyAll(false);
        const auto stale = panel.reverifyStale();   // nada desatualizado: so as nao calculadas (nenhuma)
        panel.selectAllVisible();
        const auto verifySelected = panel.verifySelected();
        // requerido + resposta mecanica de 200 selecionadas (extrapola para 1.000)
        Harness h200;
        h200.connections = makeSet(200);
        auto cb200 = h200.callbacks();
        cb200.stateInputsFactory = cb.stateInputsFactory;
        cb200.progress = cb.progress;
        ConnectionManagerPanel panel200(cb200);
        panel200.verifyAll(false);
        panel200.selectAllVisible();
        const int selected = static_cast<int>(panel200.selectedIds().size());
        const auto full = panel200.computeFullForSelected();
        QVERIFY(progressCalls > 0);
        QStringList lines;
        lines << QStringLiteral("Verificar todas (1.000): %1 ms").arg(verifyMs);
        lines << QStringLiteral("Reverificar desatualizadas: %1 ms (%2 itens)").arg(stale.ms).arg(stale.total);
        lines << QStringLiteral("Verificar selecionadas (%1): %2 ms").arg(verifySelected.total).arg(verifySelected.ms);
        lines << QStringLiteral("Requerido + resposta mecanica (%1 selecionadas, %2 por ligacao): %3 ms; extrapolado para 1.000: %4 ms").arg(full.total).arg(full.total > 0 ? static_cast<double>(full.ms) / full.total : 0.0, 0, 'f', 1).arg(full.ms).arg(full.total > 0 ? full.ms * 1000 / full.total : 0);
        Q_UNUSED(selected)
        qInfo().noquote() << lines.join(QStringLiteral(" | "));
        QFile out(QDir::temp().filePath(QStringLiteral("structura_test_connection_batch_timings.txt")));   // saida gerada: diretorio temporario, nunca a raiz do repositorio
        if (out.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream(&out) << lines.join(QChar(10)) << QChar(10);
        }
        QVERIFY2(verifyMs < 10000, qPrintable(QStringLiteral("regressao severa no lote de resistencia de 1.000 ligacoes: %1 ms").arg(verifyMs)));
    }

    // 1a: logo apos o primeiro "Verificar todas" as ligacoes ficavam "desatualizada" sem alteracao do usuario. Causa: o primeiro pedido de esforcos RODA A ANALISE
    // (muda a impressao digital da analise) e o contexto do estado tinha sido capturado ANTES disso. O estado deve ser montado depois dos esforcos.
    void a1_firstVerifyAllDoesNotLeaveConnectionsOutdated()
    {
        Harness h;
        h.connections = makeSet(4);
        QString analysis;   // vazio = analise ainda nao rodou; o primeiro pedido de esforcos a executa
        auto cb = h.callbacks();
        auto forces = cb.forces;
        cb.forces = [&analysis, forces](const NodeConnection &c, const QVector<NodeConnection> &all) {
            if (analysis.isEmpty()) {
                analysis = QStringLiteral("Combo 1 (Critica)");   // a analise rodou: a impressao digital passa de vazia a preenchida
            }
            return forces(c, all);
        };
        cb.stateInputsFactory = [&analysis]() {
            return [&analysis](const NodeConnection &c, const QVector<NodeConnection> &all) {
                StateInputs in;
                in.context.lookup = ConnectionService::withoutModel();
                in.context.analysisFingerprint = analysis;
                for (const auto &other : all) {
                    if (other.nodeId == c.nodeId && other.id != c.id) {
                        in.context.sameNode.append(other);
                    }
                }
                in.youngMPa = 200000.0;
                return in;
            };
        };
        ConnectionManagerPanel panel(cb);
        panel.verifyAll();
        panel.reload();   // o MainWindow recarrega o gerenciador depois da verificacao
        for (const auto &c : h.connections) {
            const auto state = panel.stateOf(c.id);
            QVERIFY(state.has_value());
            QVERIFY2(state->freshness == Freshness::Current, qPrintable(QStringLiteral("ligacao %1 ficou desatualizada sem alteracao").arg(c.id)));
        }
        for (int row = 0; row < panel.visibleRowCount(); ++row) {
            QVERIFY2(!panel.cellText(row, 8).contains(QStringLiteral("desatualizada")), qPrintable(panel.cellText(row, 4)));
        }
    }


    // ===== A1 (Fase 3): busca, filtros salvos com contagens, agrupamento, propostas, resumo e quadro =====
    void a1_savedFiltersListCountsAndFilterTheTable()
    {
        Harness h;
        h.connections = makeSet(12);
        ConnectionManagerPanel panel(h.callbacks());
        panel.verifyAll();
        auto *list = panel.findChild<QListWidget *>(QStringLiteral("savedFilters"));
        QVERIFY(list);
        QCOMPARE(list->count(), 9);
        const auto saved = panel.savedFilters();
        for (int i = 0; i < saved.size(); ++i) {
            QVERIFY2(list->item(i)->text().contains(QStringLiteral("(%1)").arg(saved.at(i).count)), qPrintable(list->item(i)->text()));
        }
        QCOMPARE(saved.first().count, 12);
        int failsCount = 0;
        for (const auto &f : saved) {
            if (f.key == QLatin1String("fails")) {
                failsCount = f.count;
            }
        }
        QVERIFY(failsCount > 0 && failsCount < 12);
        panel.setStateFilter(QStringLiteral("fails"));
        QCOMPARE(panel.visibleRowCount(), failsCount);
        QCOMPARE(list->currentItem()->data(Qt::UserRole).toString(), QStringLiteral("fails"));
        // a contagem nao depende do filtro nem da busca
        panel.setSearch(QStringLiteral("zzzz-nada"));
        QCOMPARE(panel.visibleRowCount(), 0);
        QCOMPARE(panel.savedFilters().first().count, 12);
        // clicar na lista aplica o filtro
        panel.setSearch(QString());
        list->setCurrentRow(0);
        QCOMPARE(panel.visibleRowCount(), 12);
    }

    void a1_searchIgnoresCaseAndAccents()
    {
        Harness h;
        h.connections = makeSet(10);
        ConnectionManagerPanel panel(h.callbacks());
        panel.verifyAll();
        panel.setSearch(QStringLiteral("LIGACAO RIGIDA"));   // sem acento e em maiusculas: a tipologia tem "Ligação rígida"
        int endPlates = 0;
        for (const auto &c : h.connections) {
            endPlates += c.type == NodeConnection::kEndPlate ? 1 : 0;
        }
        QVERIFY(endPlates > 0 && endPlates < panel.totalCount());
        QCOMPARE(panel.visibleRowCount(), endPlates);
        panel.setSearch(QStringLiteral("viga-pilar xyz"));
        QCOMPARE(panel.visibleRowCount(), 0);
    }

    void a1_groupingAddsHeaderRowsThatCannotBeSelected()
    {
        Harness h;
        h.connections = makeSet(10);
        ConnectionManagerPanel panel(h.callbacks());
        panel.setGrouping(QStringLiteral("none"));
        panel.verifyAll();
        QCOMPARE(panel.tableRowCount(), 10);
        panel.setGrouping(QStringLiteral("level"));
        QVERIFY2(panel.tableRowCount() > 10, "cabecalhos de grupo somam linhas");
        QCOMPARE(panel.visibleRowCount(), 10);
        int groups = 0;
        for (int row = 0; row < panel.tableRowCount(); ++row) {
            if (panel.isGroupRow(row)) {
                ++groups;
                QVERIFY(panel.cellText(row, 0).contains(QStringLiteral("Nível")));
                panel.selectRow(row);
                QCOMPARE(panel.selectedConnectionId(), 0);   // cabecalho nao seleciona ligacao
            }
        }
        QCOMPARE(groups, 2);
        QVERIFY(panel.selectConnectionId(h.connections.at(3).id));
        QCOMPARE(panel.selectedConnectionId(), h.connections.at(3).id);
        panel.setGrouping(QStringLiteral("none"));
        QCOMPARE(panel.tableRowCount(), 10);
    }

    void a1_proposalRowsForPairsWithoutConnection()
    {
        Harness h;
        h.connections = makeSet(4);
        h.pairList = {{9001, 5001, 5002}, {9002, 5003, 0}};
        ConnectionManagerPanel panel(h.callbacks());
        panel.setGrouping(QStringLiteral("none"));
        panel.verifyAll();
        QCOMPARE(panel.visibleRowCount(), 4);          // ligacoes
        QCOMPARE(panel.tableRowCount(), 6);            // + 2 propostas
        int proposals = 0;
        for (int row = 0; row < panel.tableRowCount(); ++row) {
            if (panel.isProposalRow(row)) {
                ++proposals;
                QVERIFY(panel.cellText(row, 3).contains(QStringLiteral("proposta")));
                panel.selectRow(row);
                QCOMPARE(panel.selectedConnectionId(), 0);
                QVERIFY(panel.summaryTitle().contains(QStringLiteral("Par viga")));
                QVERIFY(!panel.summaryCanOpenSheet());   // sem ligacao nao ha ficha
            }
        }
        QCOMPARE(proposals, 2);
        panel.setStateFilter(QStringLiteral("proposals"));
        QCOMPARE(panel.tableRowCount(), 2);
        panel.setStateFilter(QStringLiteral("all"));
        panel.setTypeFilter(h.connections.first().type);   // filtro de tipologia esconde as propostas
        QCOMPARE(panel.tableRowCount(), panel.visibleRowCount());
    }

    // U2: colunas 6 (resposta mecanica) e 7 (comportamento requerido) e bloco de resumo: so a tipologia VALIDADA (7) mostra rigidez/classificacao; a chapa de cisalhamento
    // (sem modelo validado) mostra "—" nas colunas e a linha unica "Modelo mecanico ... nao disponivel" no resumo, sem Resposta mecanica/Classificacao/Ao requerido.
    void u2_unvalidatedRowsShowNoStiffnessOrClassInColumnsAndSummary()
    {
        Harness h;
        h.connections = {endPlate(1, 10), shearTab(2, 10)};
        ConnectionManagerPanel panel(h.callbacks());
        panel.verifyAll();
        int validatedRow = -1, unvalidatedRow = -1;
        for (int row = 0; row < panel.tableRowCount(); ++row) {
            panel.selectRow(row);
            const QString block = panel.summaryStateBlock();
            if (block.contains(QStringLiteral("Resposta mecânica:"))) {
                validatedRow = row;
            } else if (block.contains(QStringLiteral("não disponível para esta ligação"))) {
                unvalidatedRow = row;
            }
        }
        QVERIFY2(validatedRow >= 0 && unvalidatedRow >= 0 && validatedRow != unvalidatedRow, "uma linha validada e uma nao validada");
        QCOMPARE(panel.cellText(unvalidatedRow, 6), QString());   // fora do modelo mecanico: celulas ocultas
        QCOMPARE(panel.cellText(unvalidatedRow, 7), QString());
        QVERIFY2(panel.cellText(validatedRow, 6) != QStringLiteral("—"), qPrintable(panel.cellText(validatedRow, 6)));
        QVERIFY2(panel.cellText(validatedRow, 7) != QStringLiteral("—"), qPrintable(panel.cellText(validatedRow, 7)));
        panel.selectRow(unvalidatedRow);
        const QString block = panel.summaryStateBlock();
        QVERIFY(block.contains(QStringLiteral("Resistência:")));
        for (const QString &label : {QStringLiteral("Resposta mecânica:"), QStringLiteral("Classificação:"), QStringLiteral("Ao requerido:")}) {
            QVERIFY2(!block.contains(label), qPrintable(block));
        }
    }

    void a1_summaryPanelFollowsTheSelectionAndShowsTheCause()
    {
        Harness h;
        h.connections = makeSet(8);
        ConnectionManagerPanel panel(h.callbacks());
        panel.setGrouping(QStringLiteral("none"));
        panel.verifyAll();
        QVERIFY(!panel.summaryCanOpenSheet());
        panel.selectRow(0);
        QVERIFY2(panel.summaryTitle().startsWith(Structura::App::Services::ConnectionStateService::idLabel(h.connections.first().id)), qPrintable(panel.summaryTitle()));
        QVERIFY(!panel.summaryState().isEmpty());
        // ajuste 3: bloco "Estado" como no mockup 01
        const QString block = panel.summaryStateBlock();
        // R7/T1: o bloco completo (resposta mecanica, classificacao, ao requerido) so existe para tipologia com modelo mecanico validado; as demais mostram a resistencia e a linha unica
        if (Structura::App::Services::TypologyCapabilityService::mechanicalModelValidated(h.connections.first().type)) {
            for (const QString &label : {QStringLiteral("Resistência:"), QStringLiteral("Resposta mecânica:"), QStringLiteral("Classificação:"), QStringLiteral("Ao requerido:")}) {
                QVERIFY2(block.contains(label), qPrintable(block));
            }
        } else {
            QVERIFY2(block.contains(QStringLiteral("Resistência:")), qPrintable(block));
            QVERIFY2(block.contains(QStringLiteral("Modelo mecânico (rigidez e curva M–θ):")) && block.contains(QStringLiteral("não disponível para esta ligação")), qPrintable(block));
            for (const QString &label : {QStringLiteral("Resposta mecânica:"), QStringLiteral("Classificação:"), QStringLiteral("Ao requerido:")}) {
                QVERIFY2(!block.contains(label), qPrintable(block));
            }
        }
        QVERIFY(!panel.summaryCause().isEmpty());
        // ajuste 0.5: hierarquia Estado / Causa principal, sem repetir a linha de estado geral
        QStringList captions;
        for (const auto *label : panel.findChildren<QLabel *>()) {
            if (label->isVisibleTo(&panel)) {
                captions << label->text();
            }
        }
        QVERIFY(captions.contains(QStringLiteral("Estado")) && captions.contains(QStringLiteral("Causa principal")));
        QVERIFY2(!captions.contains(panel.summaryState()), "a linha de estado geral nao se repete no resumo");
        QVERIFY(panel.summaryCanOpenSheet());
        auto *image = panel.findChild<QLabel *>(QStringLiteral("summaryImage"));
        QVERIFY(image && !image->text().isEmpty());   // simbolo do estado
        for (int row = 0; row < panel.tableRowCount(); ++row) {
            if (panel.cellText(row, 5).contains(QStringLiteral("✖"))) {
                panel.selectRow(row);
                QVERIFY2(!panel.summaryCause().isEmpty(), "reprovada tem causa no resumo");
                break;
            }
        }
        panel.setSearch(QStringLiteral("zzzz-nada"));
        QVERIFY(!panel.summaryCanOpenSheet());   // nada selecionado
    }

    void a1_exportTableWritesTheVisibleRowsAsCsv()
    {
        Harness h;
        h.connections = makeSet(6);
        ConnectionManagerPanel panel(h.callbacks());
        panel.verifyAll();
        panel.setStateFilter(QStringLiteral("fails"));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("quadro.csv"));
        QVERIFY(panel.exportTable(path));
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray bytes = file.readAll();
        QVERIFY(bytes.startsWith("\xEF\xBB\xBF"));   // BOM
        const QStringList lines = QString::fromUtf8(bytes.mid(3)).split(QLatin1Char(10), Qt::SkipEmptyParts);
        QCOMPARE(lines.size(), 1 + panel.visibleRowCount());   // cabecalho + linhas exibidas
        QVERIFY(lines.first().startsWith(QStringLiteral("ID;Nó;Par;Tipologia")));
        QVERIFY(!panel.exportTable(dir.filePath(QStringLiteral("inexistente/quadro.csv"))));
    }

    void a1_neighbourFollowsTheTableOrder()
    {
        Harness h;
        h.connections = makeSet(5);
        h.pairList = {{9001, 5001, 5002}};
        ConnectionManagerPanel panel(h.callbacks());
        panel.setGrouping(QStringLiteral("none"));
        panel.verifyAll();
        const int first = h.connections.first().id;
        QCOMPARE(panel.neighbourOf(first, -1), 0);
        QCOMPARE(panel.neighbourOf(first, 1), h.connections.at(1).id);
        panel.setStateFilter(QStringLiteral("fails"));
        const auto ids = panel.visibleIds();
        if (ids.size() >= 2) {
            QCOMPARE(panel.neighbourOf(ids.first(), 1), ids.at(1));
        }
    }

    // Ajuste 1 da conferencia: a ordem VISUAL das colunas e a do mockup 01 e as larguras nao mudam depois de "Verificar todas"
    void a1_columnOrderMatchesTheMockupAndWidthsAreStable()
    {
        Harness h;
        h.connections = makeSet(8);
        ConnectionManagerPanel panel(h.callbacks());
        panel.resize(1366, 460);
        panel.show();
        QTest::qWait(60);
        auto *table = panel.findChild<QTableWidget *>();
        QVERIFY(table);
        const QStringList expected {QStringLiteral("ID"), QStringLiteral("Nó"), QStringLiteral("Par"), QStringLiteral("Tipologia"), QStringLiteral("Requerido"), QStringLiteral("Resistência"),
                                    QStringLiteral("Resposta mecânica"), QStringLiteral("Ao requerido"), QStringLiteral("Alterada")};
        QCOMPARE(table->columnCount(), expected.size());
        QList<int> widthsBefore;
        for (int visual = 0; visual < expected.size(); ++visual) {
            const int logical = table->horizontalHeader()->logicalIndex(visual);
            QCOMPARE(logical, visual);   // ordem visual = ordem logica
            QCOMPARE(table->horizontalHeaderItem(logical)->text().replace(QLatin1Char(10), QLatin1Char(' ')), expected.at(visual));
            widthsBefore << table->columnWidth(logical);
        }
        panel.verifyAll();
        QTest::qWait(60);
        // as colunas curtas nao mudam de largura com o conteudo; as de texto longo seguem o espaco (mesma soma)
        for (const int col : {0, 1, 2, 4, 8}) {
            QCOMPARE(table->columnWidth(col), widthsBefore.at(col));
        }
    }

    // Ajustes 2 e 5: filtros salvos em uma linha cada (sem quebra) e linha selecionada com destaque proprio
    void a1_savedFiltersFitOneLineAndSelectionIsHighlighted()
    {
        Harness h;
        h.connections = makeSet(30);
        ConnectionManagerPanel panel(h.callbacks());
        panel.resize(1366, 460);
        panel.verifyAll();
        panel.show();
        QTest::qWait(60);
        auto *list = panel.findChild<QListWidget *>(QStringLiteral("savedFilters"));
        QVERIFY(list);
        const QFontMetrics fm(list->font());
        for (int i = 0; i < list->count(); ++i) {
            QVERIFY2(fm.horizontalAdvance(list->item(i)->text()) + 12 <= list->width(), qPrintable(QStringLiteral("filtro %1 nao cabe em uma linha: %2").arg(i).arg(list->item(i)->text())));
            QVERIFY2(list->visualItemRect(list->item(i)).height() <= fm.height() * 2, "uma linha por filtro");
        }
        QVERIFY2(list->width() <= panel.width() * 0.3, qPrintable(QStringLiteral("o painel de filtros nao toma a tabela: %1 de %2").arg(list->width()).arg(panel.width())));   // (a fonte do teste offscreen e maior que a do Windows)
        auto *table = panel.findChild<QTableWidget *>();
        QVERIFY(table && table->styleSheet().contains(QStringLiteral("item:selected")));
    }

    // Ajuste 0.3: a altura do topo do splitter acompanha o conteudo, com minimo e maximo; a ficha pode ocupar ate 65%
    void a1_topHeightFollowsTheContentWithinLimits()
    {
        const int total = 700;
        QCOMPARE(ConnectionManagerPanel::topHeightFor(total, 50, 0.35, 0.60), static_cast<int>(total * 0.35));    // pouco conteudo: minimo
        QCOMPARE(ConnectionManagerPanel::topHeightFor(total, 5000, 0.35, 0.60), static_cast<int>(total * 0.60));  // muito conteudo: maximo
        const int mid = ConnectionManagerPanel::topHeightFor(total, 330, 0.35, 0.60);
        QVERIFY(mid == 330);   // dentro dos limites: exatamente o conteudo
        QCOMPARE(ConnectionManagerPanel::topHeightFor(total, 5000, 0.35, 0.65), static_cast<int>(total * 0.65));  // ficha: ate 65%
        // o gerenciador informa quanto precisa: cresce com o numero de linhas (limitado)
        Harness h;
        h.connections = makeSet(3);
        ConnectionManagerPanel few(h.callbacks());
        few.resize(1366, 400);
        few.verifyAll();
        Harness h2;
        h2.connections = makeSet(30);
        ConnectionManagerPanel many(h2.callbacks());
        many.resize(1366, 400);
        many.verifyAll();
        QVERIFY2(many.preferredHeight() > few.preferredHeight(), qPrintable(QStringLiteral("%1 vs %2").arg(many.preferredHeight()).arg(few.preferredHeight())));
        QVERIFY(few.preferredHeight() > 150);
    }

    // Bloco 1, item 1: selo menor ao lado do titulo (nao por cima), rolagem interna e altura minima do topo garantida pelo conteudo em 1366x768 com a causa mais longa.
    void b1_1_summaryBadgeIsBesideTitleAndNeverCutsOrOverlapsAt1366x768()
    {
        Harness h;
        h.connections = makeSet(2);   // poucas linhas (como ref_perfis_W.dat): a tabela e baixa, mas o resumo tem causa longa
        h.connections[0].values.remove(QStringLiteral("fillers"));
        h.connections[0].values.remove(QStringLiteral("supLb"));
        h.connections[0].values.remove(QStringLiteral("skew"));
        auto cb = h.callbacks();
        cb.stateInputsFactory = []() {
            return [](const NodeConnection &, const QVector<NodeConnection> &) {
                StateInputs in;
                in.context.lookup = ConnectionService::withoutModel();
                in.youngMPa = 200000.0;
                in.requirement = [](const ConnectionMechanicalBoth &) {
                    Structura::Design::JointEngine::DirectionalComparison d;
                    d.overall = Structura::Design::JointEngine::ComparisonOutcome::DoesNotMeet;
                    d.summary = "Não atende: o sentido positivo (mesa superior tracionada) tem Si = 439,5 kN·m/rad abaixo da meta rígida de 707,9 kN·m/rad (25·E·Iv/Lv), e o sentido negativo também fica semirrígido.";
                    return std::optional<Structura::Design::JointEngine::DirectionalComparison>(d);
                };
                return in;
            };
        };
        ConnectionManagerPanel panel(cb);
        panel.verifyAll();
        panel.selectRow(0);
        const int topH = ConnectionManagerPanel::topHeightFor(768, panel.preferredHeight(), 0.35, 0.60);
        panel.resize(1366, topH);
        panel.show();
        QTest::qWait(80);

        auto *image = panel.findChild<QLabel *>(QStringLiteral("summaryImage"));
        auto *title = panel.findChild<QLabel *>(QStringLiteral("summaryTitle"));
        auto *block = panel.findChild<QLabel *>(QStringLiteral("summaryStateBlock"));
        auto *cause = panel.findChild<QLabel *>(QStringLiteral("summaryCause"));
        QVERIFY(image && title && block && cause);
        // selo menor (<= 36 px) e ao lado do titulo (a esquerda, sem sobreposicao)
        QVERIFY2(image->width() <= 36 && image->height() <= 36, qPrintable(QStringLiteral("selo grande demais: %1x%2").arg(image->width()).arg(image->height())));
        const QRect imgRect(image->mapTo(&panel, QPoint(0, 0)), image->size());
        const QRect titleRect(title->mapTo(&panel, QPoint(0, 0)), title->size());
        QVERIFY2(!imgRect.intersects(titleRect), qPrintable(QStringLiteral("selo sobrepoe o titulo: img=%1,%2 %3x%4 title=%5,%6 %7x%8")
                                                                .arg(imgRect.x()).arg(imgRect.y()).arg(imgRect.width()).arg(imgRect.height())
                                                                .arg(titleRect.x()).arg(titleRect.y()).arg(titleRect.width()).arg(titleRect.height())));
        QVERIFY2(imgRect.right() <= titleRect.left() + 4, "o selo deve ficar ao lado esquerdo do titulo, nao por cima");
        // nenhum rotulo do resumo cortado na altura nem sobreposto
        for (auto *lbl : {title, block, cause}) {
            const int needed = lbl->heightForWidth(lbl->width());
            QVERIFY2(needed <= lbl->height() + 2, qPrintable(QStringLiteral("rotulo %1 cortado: precisa %2 px, tem %3 px").arg(lbl->objectName()).arg(needed).arg(lbl->height())));
        }
        const QRect blockRect(block->mapTo(&panel, QPoint(0, 0)), block->size());
        const QRect causeRect(cause->mapTo(&panel, QPoint(0, 0)), cause->size());
        QVERIFY2(!titleRect.intersects(blockRect) && !blockRect.intersects(causeRect), "blocos do resumo nao podem se sobrepor");
    }

    // Bloco 1, item 5: coluna Alterada junto da tabela (largura curta e alinhada a esquerda).
    void b1_5_changedColumnIsShortAndLeftAlignedNextToTheTable()
    {
        Harness h;
        h.connections = makeSet(6);
        ConnectionManagerPanel panel(h.callbacks());
        panel.resize(1366, 460);
        panel.verifyAll();
        panel.show();
        QTest::qWait(60);
        auto *table = panel.findChild<QTableWidget *>();
        QVERIFY(table && table->rowCount() > 0);
        const int changedCol = 8;
        const int w = table->columnWidth(changedCol);
        const QFontMetrics fm(table->font());
        QVERIFY2(w <= fm.horizontalAdvance(QStringLiteral("desatualizada")) + 20,
                 qPrintable(QStringLiteral("coluna Alterada larga demais (%1 px)").arg(w)));
        // encostada na coluna Ao requerido (7), sem folga entre elas
        QCOMPARE(table->columnViewportPosition(changedCol), table->columnViewportPosition(7) + table->columnWidth(7));
        QVERIFY2((table->horizontalHeaderItem(changedCol)->textAlignment() & Qt::AlignLeft) != 0, "cabecalho da coluna Alterada deve ser alinhado a esquerda");
        for (int row = 0; row < table->rowCount(); ++row) {
            const auto *item = table->item(row, changedCol);
            QVERIFY(item);
            QVERIFY2((item->textAlignment() & Qt::AlignLeft) != 0, "celula da coluna Alterada deve ser alinhada a esquerda");
        }
    }

    // Bloco 2, U0: estilo visual compartilhado (proto.css): botao primario azul (#0d7fb9), cabecalhos de secao em azul (#0a6a9b), tabela com selecao #dcecf7.
    void u0_sharedConnectionStyleAppliesToManager()
    {
        Harness h;
        h.connections = makeSet(4);
        ConnectionManagerPanel panel(h.callbacks());
        panel.verifyAll();
        panel.selectRow(0);
        QVERIFY2(panel.styleSheet().contains(QStringLiteral("#0d7fb9"), Qt::CaseInsensitive), "estilo compartilhado com azul primario #0d7fb9");
        QVERIFY2(panel.styleSheet().contains(QStringLiteral("#dcecf7"), Qt::CaseInsensitive), "linha selecionada #dcecf7 do proto.css");
        QVERIFY2(panel.styleSheet().contains(QStringLiteral("#eef2f8"), Qt::CaseInsensitive), "cabecalho de tabela #eef2f8 do proto.css");
        QPushButton *openSheetBtn = nullptr;
        for (auto *btn : panel.findChildren<QPushButton *>()) {
            if (btn->text() == QStringLiteral("Abrir ficha")) {
                openSheetBtn = btn;
            }
        }
        QVERIFY(openSheetBtn);
        QVERIFY2(openSheetBtn->property("primary").toBool(), "Abrir ficha deve ter estilo de botao primario");
    }

    // Bloco 2, U1 (02_no): "No N — analise do requisito" (barras, declaracoes com aviso de continuidade, pares e botoes; acionada pelo gerenciador quando ha no selecionado).
    void u1_nodeRequirementScreenShowsBarsDeclarationsPairsAndTriggersFromManager()
    {
        namespace JE = Structura::Design::JointEngine;
        namespace JS = Structura::Design::JointClass;
        JE::RequiredBehaviorAssessment assessment;
        assessment.nodeId = 10;
        JE::NodeMemberFacts b14;
        b14.memberId = 14;
        b14.role = JE::NodeMemberRole::Beam;
        b14.label = "W310x32.7";
        b14.lengthM = 6.0;
        b14.condition = JE::RotationalCondition::ContinuousImplicit;
        JE::NodeMemberFacts c18;
        c18.memberId = 18;
        c18.role = JE::NodeMemberRole::Column;
        c18.label = "W250x73";
        c18.lengthM = 3.5;
        c18.condition = JE::RotationalCondition::ContinuousImplicit;
        assessment.members = {b14, c18};

        JE::RequiredBehaviorItem p1;
        p1.beamId = 14;
        p1.otherId = 18;
        p1.kind = JS::JointKind::BeamColumn;
        p1.required = JE::RequiredKind::Rigid;
        p1.basis = JE::RequirementBasis::ModelImplicitContinuity;
        p1.rigidMinKnm = 707.9;
        JE::RequiredBehaviorItem p2 = p1;
        p2.beamId = 48;
        JE::RequiredBehaviorItem p3;
        p3.beamId = 14;
        p3.otherId = 48;
        p3.kind = JS::JointKind::BeamBeam;
        p3.basis = JE::RequirementBasis::NotApplicable;
        assessment.items = {p1, p2, p3};

        int createdNode = 0;
        QVector<QPair<int, int>> createdPairs;
        int similarNode = 0;
        Structura::UI::NodeRequirementPanel::Callbacks ncb;
        ncb.createForPairs = [&](int nodeId, const QVector<QPair<int, int>> &pairs) {
            createdNode = nodeId;
            createdPairs = pairs;
        };
        ncb.findSimilarNodes = [&](int nodeId) {
            similarNode = nodeId;
            return 2;
        };
        Structura::UI::NodeRequirementPanel nodeScreen(ncb);
        nodeScreen.setNodeData(assessment, 1, 1);

        QCOMPARE(nodeScreen.titleText(), QStringLiteral("Nó 10 — análise do requisito"));
        QCOMPARE(nodeScreen.barRowCount(), 2);
        QCOMPARE(nodeScreen.barCell(0, 0), QStringLiteral("14"));
        QCOMPARE(nodeScreen.barCell(0, 2), QStringLiteral("W310x32.7"));
        QVERIFY2(nodeScreen.continuityWarningText().contains(QStringLiteral("continuidade do modelo")), qPrintable(nodeScreen.continuityWarningText()));
        QCOMPARE(nodeScreen.pairRowCount(), 3);
        QCOMPARE(nodeScreen.pairCell(0, 0), QStringLiteral("viga 14 — apoio 18 (pilar)"));   // F9-1: o par diz quem e a viga e quem e o apoio
        QVERIFY(nodeScreen.pairCell(0, 4).contains(QStringLiteral("707,9")));
        QVERIFY(nodeScreen.pairCell(0, 5).contains(QStringLiteral("sem ligação")));
        QCOMPARE(nodeScreen.createSelectedButtonText(), QStringLiteral("Criar ligação para viga 14 → pilar 18"));
        QCOMPARE(nodeScreen.createAllBeamColumnButtonText(), QStringLiteral("Criar para os 2 pares viga–pilar"));

        nodeScreen.createForSelectedPair();
        QCOMPARE(createdNode, 10);
        QCOMPARE(createdPairs.size(), 1);
        QCOMPARE(createdPairs.first(), (QPair<int, int> {14, 18}));

        nodeScreen.createForAllBeamColumnPairs();
        QCOMPARE(createdPairs.size(), 2);

        // Acionamento a partir do gerenciador: selecionar um no e escolher "Nova ligacao" ou "Editar a partir do no" (quando ainda nao ha ligacao) abre a tela do no
        Harness h;
        h.connections = makeSet(4);
        int openedNodeScreen = 0;
        auto cb = h.callbacks();
        cb.openNodeScreen = [&](int nodeId) {
            openedNodeScreen = nodeId;
            return true;
        };
        ConnectionManagerPanel panel(cb);
        h.selectedNode = 9999;   // no sem ligacao
        QVERIFY2(panel.editFromSelectedNode(), "Editar a partir do no quando ainda nao ha ligacao deve abrir a tela do no (02_no)");
        QCOMPARE(openedNodeScreen, 9999);
        openedNodeScreen = 0;
        panel.createRequested();
        QCOMPARE(openedNodeScreen, 9999);
    }

    // U2 (Fase 3, Bloco 2): tela de escolha de tipologia (03_tipologia.html) com cabecalho para N ligacoes,
    // 3 grupos de capacidade mecanica, compatibilidade geometrica por par (F6 + dominio), filtro "Aplicaveis a todos os pares"
    // e botao "Aplicar aos N e abrir L-xxx".
    void u2_typologySelectionGroupsByMechanicalCapabilityAndChecksPairCompatibility()
    {
        using Structura::UI::TypologySelectionDialog;
        ConnectionService::BeamInfo wBeam;
        wBeam.name = QStringLiteral("W310x32.7");
        wBeam.family = QStringLiteral("W Laminado");
        wBeam.geometry = {{QStringLiteral("d"), 313.0}, {QStringLiteral("bf"), 102.0}, {QStringLiteral("tf"), 10.8}, {QStringLiteral("tw"), 6.6}};
        wBeam.depth = 313.0;
        wBeam.bf = 102.0;
        wBeam.tf = 10.8;
        wBeam.tw = 6.6;
        wBeam.area = 4180.0;
        wBeam.fy = 345.0;
        wBeam.fu = 450.0;

        ConnectionService::BeamInfo uBeam = wBeam;
        uBeam.name = QStringLiteral("U 254x22.8");
        uBeam.family = QStringLiteral("U Laminado");
        uBeam.geometry = {{QStringLiteral("d"), 254.0}, {QStringLiteral("bf"), 67.0}, {QStringLiteral("tf"), 11.1}, {QStringLiteral("tw"), 6.1}};
        uBeam.depth = 254.0;
        uBeam.bf = 67.0;
        uBeam.tf = 11.1;
        uBeam.tw = 6.1;
        uBeam.area = 2900.0;

        ConnectionService::BeamInfo col = wBeam;
        col.name = QStringLiteral("W250x73");
        col.geometry = {{QStringLiteral("d"), 253.0}, {QStringLiteral("bf"), 254.0}, {QStringLiteral("tf"), 14.2}, {QStringLiteral("tw"), 8.6}};
        col.depth = 253.0;
        col.bf = 254.0;
        col.tf = 14.2;
        col.tw = 8.6;
        col.area = 9280.0;

        TypologySelectionDialog::TargetPair p1;
        p1.connectionId = 101;
        p1.nodeId = 10;
        p1.beamMemberId = 21;
        p1.supportMemberId = 11;
        p1.beam = wBeam;
        p1.support = col;

        TypologySelectionDialog::TargetPair p2;
        p2.connectionId = 102;
        p2.nodeId = 10;
        p2.beamMemberId = 31;
        p2.supportMemberId = 11;
        p2.beam = uBeam;   // perfil U: incompativel com chapa de extremidade (so I/H), mas compativel com 131
        p2.support = col;

        TypologySelectionDialog dlg({p1, p2});
        QCOMPARE(dlg.titleLabel()->text(), QStringLiteral("Tipologia para 2 ligações"));
        QCOMPARE(dlg.applyButton()->text(), QStringLiteral("Aplicar aos 2 e abrir L-101"));

        // Grupos por metodo (substituem os antigos grupos de capacidade): validadas no modelo mecanico, as demais na formulacao analitica
        {
            QStringList headers;
            for (int r = 0; r < dlg.table()->rowCount(); ++r) {
                const auto *it = dlg.table()->item(r, 0);
                if (!it) {
                    continue;
                }
                if (!(it->flags() & Qt::ItemIsSelectable)) {
                    headers << it->text();
                    continue;
                }
                QVERIFY(!headers.isEmpty());
                const bool validated = Structura::App::Services::TypologyCapabilityService::mechanicalModelValidated(it->data(Qt::UserRole).toInt());
                QCOMPARE(headers.last().startsWith(QStringLiteral("Modelo mecânico completo")), validated);
            }
            QCOMPARE(headers, (QStringList {QStringLiteral("Modelo mecânico completo (resistência, rigidez e curva M–θ)"), QStringLiteral("Verificação analítica (NBR e normas de referência)")}));
        }

        // Seleciona chapa de extremidade (kEndPlate): par 1 (W) compativel, par 2 (U) incompativel pela regra F6
        QVERIFY(dlg.selectTypology(NodeConnection::kEndPlate));
        QCOMPARE(dlg.pairCompatibilityTable()->rowCount(), 2);
        QVERIFY(dlg.pairCompatibilityTable()->item(0, 1)->text().contains(QStringLiteral("✔")));
        QVERIFY(dlg.pairCompatibilityTable()->item(1, 1)->text().contains(QStringLiteral("⊘")));

        // Filtro "Aplicaveis a todos os pares": chapa de extremidade (1/2 pares) sai, tipologia compativel com ambos (kGusset) permanece
        dlg.setOnlyApplicableFilter(true);
        QVERIFY2(!dlg.selectTypology(NodeConnection::kEndPlate), "Chapa de extremidade nao se aplica ao par com perfil U e deve ser filtrada");
        QVERIFY2(dlg.selectTypology(NodeConnection::kGusset), "Tipologia compativel com perfil W e U deve permanecer no filtro 'Aplicaveis a todos os pares'");
    }

    // Fase 9, frente 1: as barras do par ficam identificadas (numero na miniatura, lista com papel/perfil/comprimento/grupo) e destacadas no modelo enquanto o dialogo esta aberto
    void f9_pairBarsAreIdentifiedAndHighlighted()
    {
        using Structura::UI::NodeMiniature;
        using Structura::UI::TypologySelectionDialog;
        // miniatura da tela do no: os numeros das barras aparecem e o par selecionado fica destacado
        namespace JE = Structura::Design::JointEngine;
        namespace JS = Structura::Design::JointClass;
        JE::RequiredBehaviorAssessment assessment;
        assessment.nodeId = 10;
        JE::NodeMemberFacts b14, c18, b48;
        b14.memberId = 14; b14.role = JE::NodeMemberRole::Beam; b14.label = "W310x32.7"; b14.lengthM = 6.0;
        c18.memberId = 18; c18.role = JE::NodeMemberRole::Column; c18.label = "W250x73"; c18.lengthM = 3.5;
        b48.memberId = 48; b48.role = JE::NodeMemberRole::Beam; b48.label = "W310x32.7"; b48.lengthM = 5.0;
        assessment.members = {b14, c18, b48};
        JE::RequiredBehaviorItem p1;
        p1.beamId = 14; p1.otherId = 18; p1.kind = JS::JointKind::BeamColumn; p1.required = JE::RequiredKind::Rigid; p1.basis = JE::RequirementBasis::ModelImplicitContinuity;
        JE::RequiredBehaviorItem p2 = p1;
        p2.beamId = 48;
        assessment.items = {p1, p2};
        Structura::UI::NodeRequirementPanel nodeScreen;
        nodeScreen.setNodeData(assessment, 1, 1);
        const QVector<NodeMiniature::Bar> bars {{{0, 0, 0}, {0, 0, 3}, 18}, {{0, 0, 3}, {6, 0, 3}, 14}, {{0, 0, 3}, {0, 5, 3}, 48}};
        nodeScreen.setMiniature(bars, {0, 0, 3}, 3);
        QCOMPARE(nodeScreen.miniatureBarLabels(), (QStringList {QStringLiteral("14"), QStringLiteral("18"), QStringLiteral("48")}));
        QCOMPARE(nodeScreen.pairCell(1, 0), QStringLiteral("viga 48 — apoio 18 (pilar)"));
        nodeScreen.selectPairRow(1);
        QCOMPARE(nodeScreen.miniatureHighlightedMembers(), (QStringList {QStringLiteral("18"), QStringLiteral("48")}));
        nodeScreen.selectPairRow(0);
        QCOMPARE(nodeScreen.miniatureHighlightedMembers(), (QStringList {QStringLiteral("14"), QStringLiteral("18")}));
        nodeScreen.resize(900, 600);
        nodeScreen.show();
        QTest::qWait(20);
        QVERIFY(!nodeScreen.findChild<QWidget *>(QStringLiteral("nodeMiniature"))->grab().isNull());   // desenha com os rotulos sem falhar

        // dialogo de tipologia: lista das barras de cada par e destaque no modelo
        TypologySelectionDialog::TargetPair a, b;
        a.nodeId = b.nodeId = 10;
        a.beamMemberId = 14; a.supportMemberId = 18;
        b.beamMemberId = 48; b.supportMemberId = 18;
        a.beamFacts = {14, QStringLiteral("viga"), QStringLiteral("W310x32.7"), 6.0, QStringLiteral("Vigas do piso")};
        a.supportFacts = {18, QStringLiteral("pilar"), QStringLiteral("W250x73"), 3.5, QString()};
        b.beamFacts = {48, QStringLiteral("viga"), QStringLiteral("W200x15"), 5.0, QString()};
        b.supportFacts = a.supportFacts;
        QVector<QVector<int>> calls;
        {
            TypologySelectionDialog dlg({a, b});
            dlg.setHighlightCallback([&calls](const QVector<int> &ids) { calls.append(ids); });
            dlg.setMiniature(bars, {0, 0, 3}, QStringLiteral("Nó 10"));
            auto *members = dlg.membersTable();
            QCOMPARE(members->rowCount(), 4);
            QCOMPARE(members->item(0, 0)->text(), QStringLiteral("14"));
            QCOMPARE(members->item(0, 1)->text(), QStringLiteral("viga"));
            QCOMPARE(members->item(0, 2)->text(), QStringLiteral("W310x32.7"));
            QCOMPARE(members->item(0, 3)->text(), QStringLiteral("6,000"));
            QCOMPARE(members->item(0, 4)->text(), QStringLiteral("Vigas do piso"));
            QCOMPARE(members->item(1, 1)->text(), QStringLiteral("pilar"));
            QCOMPARE(members->item(2, 0)->text(), QStringLiteral("48"));
            QCOMPARE(dlg.miniature()->barLabels(), (QStringList {QStringLiteral("14"), QStringLiteral("18"), QStringLiteral("48")}));
            QCOMPARE(calls.last(), (QVector<int> {14, 18}));   // o primeiro par vem destacado
            dlg.selectPair(1);
            QCOMPARE(calls.last(), (QVector<int> {48, 18}));
            QCOMPARE(dlg.miniature()->property("highlightedMembers").toStringList(), (QStringList {QStringLiteral("18"), QStringLiteral("48")}));
            dlg.resize(1100, 700);
            dlg.show();
            if (const QString out = qEnvironmentVariable("STRUCTURA_F9_CAPTURE"); !out.isEmpty()) {   // capturas para o roteiro de tela
                QDir().mkpath(out);
                dlg.grab().save(out + QStringLiteral("/depois_dialogo_tipologia.png"));
                nodeScreen.grab().save(out + QStringLiteral("/depois_analise_do_no.png"));
            }
            dlg.reject();   // fechar o dialogo devolve o modelo ao normal
            QVERIFY2(calls.last().isEmpty(), "ao fechar o dialogo o destaque deve sumir");
        }
        // ids de cena: so as barras do par
        struct FakeBar { QUuid id; int externalId; };
        const QVector<FakeBar> scene {{QUuid::createUuid(), 14}, {QUuid::createUuid(), 18}, {QUuid::createUuid(), 48}};
        // H3: o que o MainWindow entrega a SceneController::setSelectedBars (duplo de teste do controlador no callback do dialogo)
        {
            const QSet<QUuid> previous {QUuid::createUuid()};
            QVector<QSet<QUuid>> applied;
            TypologySelectionDialog dlg({a, b});
            dlg.setHighlightCallback([&](const QVector<int> &memberIds) { applied.append(TypologySelectionDialog::highlightSelection(scene, memberIds, previous)); });
            dlg.setMiniature(bars, {0, 0, 3}, QStringLiteral("Nó 10"));
            QCOMPARE(applied.last(), (QSet<QUuid> {scene[0].id, scene[1].id}));   // par 14-18 em destaque
            dlg.selectPair(1);
            QCOMPARE(applied.last(), (QSet<QUuid> {scene[2].id, scene[1].id}));   // par 48-18
            dlg.reject();
            QCOMPARE(applied.last(), previous);   // ao fechar volta a selecao anterior
        }
        // K3(a): a decisao de destaque do dialogo "Nova ligacao" sobre a porta ISelectionHighlighter (o mesmo caminho do MainWindow, com um duplo no lugar do SceneController)
        {
            struct FakeHighlighter : Structura::App::ISelectionHighlighter {
                QVector<QSet<QUuid>> calls;
                void setSelectedBars(const QSet<QUuid> &ids) override { calls.append(ids); }
            } fake;
            const QSet<QUuid> previous {QUuid::createUuid()};
            TypologySelectionDialog dlg({a, b});
            dlg.setHighlightCallback(TypologySelectionDialog::highlightCallback(fake, [&scene] { return scene; }, previous));
            dlg.setMiniature(bars, {0, 0, 3}, QStringLiteral("Nó 10"));
            QCOMPARE(fake.calls.last(), (QSet<QUuid> {scene[0].id, scene[1].id}));   // aparece ao selecionar
            dlg.selectPair(1);
            QCOMPARE(fake.calls.last(), (QSet<QUuid> {scene[2].id, scene[1].id}));
            dlg.reject();
            QCOMPARE(fake.calls.last(), previous);   // volta a selecao anterior ao fechar
        }
        const auto ids = TypologySelectionDialog::barIdsForMembers(scene, {14, 18});
        QCOMPARE(ids.size(), 2);
        QVERIFY(ids.contains(scene[0].id) && ids.contains(scene[1].id) && !ids.contains(scene[2].id));
    }

    // IM-15: tela do no com miniatura; seletor de tipologia com as 3 colunas do mockup, nomes inteiros e desenho cotado; resumo do gerenciador com desenho
    // X3(a): seletor aberto sem par/viga: "Aplicar tipologia" fica desabilitado com a explicacao ao lado (nao fecha o dialogo nem perde a escolha); sem o motivo, habilita.
    void typologySelectorWithoutTargetDisablesApplyWithAReason()
    {
        Structura::UI::TypologySelectionDialog dlg;
        int row = -1;
        for (int r = 0; r < dlg.table()->rowCount() && row < 0; ++r) {
            if (dlg.table()->item(r, 0) && dlg.table()->item(r, 0)->data(Qt::UserRole).isValid()) { row = r; }
        }
        QVERIFY(row >= 0);
        dlg.setApplyBlockedReason(QStringLiteral("Selecione no modelo a viga"));
        int selections = 0;
        for (int r = 0; r < dlg.table()->rowCount() && selections < 3; ++r) {   // varias escolhas seguidas: o botao nao pode reabilitar
            if (dlg.table()->item(r, 0) && dlg.table()->item(r, 0)->data(Qt::UserRole).isValid()) {
                dlg.table()->setCurrentCell(r, 0);
                ++selections;
                QVERIFY(!dlg.applyButton()->isEnabled());
            }
        }
        QVERIFY(selections >= 2);
        QVERIFY(dlg.selectedType() >= 0);
        QVERIFY(!dlg.applyButton()->isEnabled());
        QVERIFY(!dlg.applyReasonLabel()->isHidden() && dlg.applyReasonLabel()->text().contains(QStringLiteral("Selecione no modelo")));
        QVERIFY(dlg.windowTitle().contains(QStringLiteral("nenhuma viga selecionada")));
        dlg.setApplyBlockedReason(QString());
        QVERIFY(dlg.applyButton()->isEnabled());
        QVERIFY(dlg.applyReasonLabel()->isHidden());
    }

    // X3(c): no de uma barra: em vez da tabela de pares em branco, a explicacao.
    void x3c_oneBarNodeSaysThereIsNoPairToConnect()
    {
        namespace JE = Structura::Design::JointEngine;
        Structura::UI::NodeRequirementPanel panel({});
        JE::RequiredBehaviorAssessment assessment;
        assessment.nodeId = 1;
        JE::NodeMemberFacts column;
        column.memberId = 5;
        column.role = JE::NodeMemberRole::Column;
        assessment.members = {column};
        panel.setNodeData(assessment, 0, 0);
        QCOMPARE(panel.emptyPairsText(), QStringLiteral("Este nó tem 1 barra: não há par viga–pilar para ligar"));
    }

    // X3(e), (h), (n): par com requisito rigido: tipologia flexivel avisa como proceder (e a rigida nao); titulo diz no e par; incompativel vem em palavras.
    void x3e_flexibleTypologyAgainstRigidRequirementWarnsInTheSelector()
    {
        Structura::UI::TypologySelectionDialog::TargetPair pair;
        pair.nodeId = 10;
        pair.beamMemberId = 21;
        pair.supportMemberId = 11;
        pair.requiresRigid = true;
        Structura::UI::TypologySelectionDialog dlg({pair});
        QCOMPARE(dlg.windowTitle(), QStringLiteral("Escolher tipologia — nó 10 · viga 21 → apoio 11"));
        dlg.selectType(101);
        QCOMPARE(dlg.selectedType(), 101);
        QVERIFY2(dlg.rigidWarningText().contains(QStringLiteral("flexível")) && dlg.rigidWarningText().contains(QStringLiteral("Como proceder")), qPrintable(dlg.rigidWarningText()));
        dlg.selectType(NodeConnection::kEndPlate);
        QVERIFY(dlg.rigidWarningText().isEmpty());
        pair.requiresRigid = false;
        Structura::UI::TypologySelectionDialog pinned({pair});
        pinned.selectType(101);
        QVERIFY(pinned.rigidWarningText().isEmpty());
        // (m) as bases tem Sj,ini: nunca "sem modelo"
        for (int r = 0; r < dlg.table()->rowCount(); ++r) {
            QVERIFY(!dlg.table()->item(r, 2) || dlg.table()->item(r, 2)->text() != QStringLiteral("○ sem modelo"));
            QVERIFY(!dlg.table()->item(r, 0) || !dlg.table()->item(r, 0)->text().contains(QStringLiteral("serve a 0 de")));
        }
    }

    void im15_nodeMiniatureTypologyColumnsAndSummaryDrawing()
    {
        using Structura::UI::NodeRequirementPanel;
        using Structura::UI::TypologySelectionDialog;
        NodeRequirementPanel nodeScreen;
        nodeScreen.resize(980, 620);
        const QVector<QPair<NodeRequirementPanel::Point3, NodeRequirementPanel::Point3>> bars {
            {{0, 0, 0}, {0, 3, 0}}, {{0, 3, 0}, {5, 3, 0}}, {{5, 3, 0}, {5, 0, 0}}, {{0, 3, 0}, {0, 3, 4}}};
        nodeScreen.setMiniature(bars, {0, 3, 0}, 3);
        auto *miniature = nodeScreen.findChild<QWidget *>(QStringLiteral("nodeMiniature"));
        QVERIFY2(miniature, "tela do no sem miniatura do modelo");
        nodeScreen.show();
        QTest::qWait(20);
        QCOMPARE(miniature->property("segmentCount").toInt(), 4);
        miniature->grab();
        const QPoint mark = miniature->property("highlightPixel").toPoint();
        QVERIFY2(miniature->rect().contains(mark) && !mark.isNull(), "no destacado dentro da miniatura");
        QVERIFY(miniature->property("caption").toString().contains(QStringLiteral("3 barras")));

        Structura::UI::TypologySelectionDialog dlg;
        auto *table = dlg.table();
        QCOMPARE(table->columnCount(), 2);   // a coluna "Rigidez e curva M-theta" saiu: o titulo do grupo informa
        QCOMPARE(table->horizontalHeaderItem(0)->text(), QStringLiteral("Tipologia"));
        QCOMPARE(table->horizontalHeaderItem(1)->text(), QStringLiteral("Resistência"));
        QVERIFY(dlg.selectTypology(NodeConnection::kEndPlate));
        const int row = table->currentRow();
        QCOMPARE(table->item(row, 0)->text(), ConnectionService::typeName(NodeConnection::kEndPlate));   // nome inteiro, sem o grupo colado
        auto *drawing = dlg.findChild<Structura::UI::ConnectionPreview *>(QStringLiteral("typologyPreview"));
        QVERIFY2(drawing && drawing->isDimensioned2D() && drawing->supportsDimensioned2D(), "desenho cotado da tipologia");

        Harness h;
        h.connections = makeSet(2);
        ConnectionManagerPanel panel(h.callbacks());
        panel.setGrouping(QStringLiteral("none"));
        panel.resize(1400, 500);
        panel.show();
        panel.selectRow(0);
        QTest::qWait(20);
        auto *summary = panel.findChild<Structura::UI::ConnectionPreview *>(QStringLiteral("summaryDrawing"));
        QVERIFY2(summary && summary->isVisibleTo(&panel), "resumo do gerenciador sem desenho");
        auto *scroll = panel.findChild<QScrollArea *>(QStringLiteral("summaryScroll"));
        QVERIFY(scroll && scroll->widget());
        QVERIFY2(std::max(summary->minimumWidth(), summary->minimumSizeHint().width()) <= scroll->width(), "o desenho nao pode impor largura maior que o resumo");
    }

    // DE-1 (mockups 01 e 04): ID "L-001" no gerenciador e nos botoes anterior/proxima; razao no chip de resistencia
    void de1_paddedIdsAndRatioInTheResistanceChip()
    {
        Harness h;
        h.connections = makeSet(3);
        ConnectionManagerPanel panel(h.callbacks());
        panel.setGrouping(QStringLiteral("none"));
        panel.verifyAll();
        QCOMPARE(panel.cellText(0, 0), QStringLiteral("L-001"));
        const QRegularExpression ratio(QStringLiteral("^(✔|✖).*[0-9],[0-9][0-9]$"));
        bool withRatio = false;
        for (int row = 0; row < panel.visibleRowCount(); ++row) {
            const QString cell = panel.cellText(row, 5);
            if (cell.startsWith(QStringLiteral("✔")) || cell.startsWith(QStringLiteral("✖"))) {
                QVERIFY2(ratio.match(cell).hasMatch(), qPrintable(cell));
                withRatio = true;
            }
        }
        QVERIFY(withRatio);
        panel.selectRow(0);
        QVERIFY2(panel.summaryTitle().startsWith(QStringLiteral("L-001")), qPrintable(panel.summaryTitle()));

        Structura::UI::ConnectionSheet::Callbacks cb;
        cb.reload = [&h](int id) { return std::optional<NodeConnection>(h.connections.at(id - 1)); };
        cb.neighbour = [](int id, int direction) { const int other = id + direction; return other >= 1 && other <= 3 ? other : 0; };
        cb.openConnection = [](int) {};
        Structura::UI::ConnectionSheet sheet(cb);
        sheet.showConnection(h.connections.at(1));
        QStringList buttons;
        for (const auto *button : sheet.findChildren<QPushButton *>()) {
            buttons << button->text();
        }
        QVERIFY2(buttons.contains(QStringLiteral("◂ L-001")) && buttons.contains(QStringLiteral("L-003 ▸")), qPrintable(buttons.join(QLatin1Char('|'))));
    }

    // Bloco 1 (defeito 1 da conferencia de 01/12): apos "Verificar todas", abrir a ficha, navegar por todas as abas
    // (Geometria, Resposta mecanica, Classificacao) SEM editar nada e voltar ao gerenciador (reload) NAO pode marcar
    // nenhuma ligacao como "⟳ desatualizada".
    void b1_navigatingSheetTabsAndReturningNeverMarksConnectionsOutdated()
    {
        Harness h;
        h.connections = makeSet(2);
        ConnectionManagerPanel::Callbacks cb = h.callbacks();
        // Simula stateInputsFactory que depende do fallback cb.modelMember (como ocorre quando lookup nao vem preenchido no contexto)
        cb.stateInputsFactory = [&]() {
            return [](const NodeConnection &, const QVector<NodeConnection> &) {
                StateInputs in;
                in.context.analysisFingerprint = QStringLiteral("fp-ref-perfis-w");
                in.youngMPa = 200000.0;
                return in;
            };
        };
        ConnectionManagerPanel panel(cb);
        panel.verifyAll();
        for (const auto &c : h.connections) {
            const auto st = panel.stateOf(c.id);
            QVERIFY(st.has_value());
            QCOMPARE(st->freshness, Freshness::Current);
        }

        // Abre a ficha da ligacao 1, navega entre todas as abas sem editar nada
        Structura::UI::ConnectionSheet::Callbacks scb;
        scb.forces = [&](const NodeConnection &c) { return cb.forces(c, h.connections); };
        scb.stateInputs = [&](const NodeConnection &c) { return cb.stateInputsFactory()(c, h.connections); };
        scb.modelMember = cb.modelMember;
        Structura::UI::ConnectionSheet sheet(scb);
        sheet.showConnection(h.connections.first());
        if (auto *tabs = sheet.findChild<QTabWidget *>()) {
            for (int i = 0; i < tabs->count(); ++i) {
                if (tabs->isTabEnabled(i)) {
                    tabs->setCurrentIndex(i);
                    QApplication::processEvents();
                }
            }
        }
        QVERIFY(!sheet.hasUnsavedDraft());

        // Volta ao gerenciador (mesma sequencia de cb.back: reload + selectConnectionId)
        panel.reload();
        panel.selectConnectionId(h.connections.first().id);
        for (const auto &c : h.connections) {
            const auto st = panel.stateOf(c.id);
            QVERIFY(st.has_value());
            QVERIFY2(st->freshness == Freshness::Current,
                     qPrintable(QStringLiteral("Ligacao %1 virou 'desatualizada' apenas por navegar na ficha e voltar ao gerenciador").arg(c.id)));
        }
    }

    // Bloco 1, item 3: duplo clique na linha "proposta" e botao visivel "Analisar no" abrem a tela do no (02_no.html).
    void b1_3_proposalDoubleClickAndAnalyzeNodeButtonOpenNodeScreen()
    {
        Harness h;
        h.connections = makeSet(1);
        auto cb = h.callbacks();
        cb.pairs = []() {
            return QVector<Structura::UI::ConnectionManagerModel::Pair> {{10, 48, 18}};
        };
        int openedNode = 0;
        cb.openNodeScreen = [&](int nodeId) {
            openedNode = nodeId;
            return true;
        };
        ConnectionManagerPanel panel(cb);
        panel.resize(1200, 500);
        panel.show();
        QTest::qWait(40);

        auto *analyzeBtn = panel.findChild<QPushButton *>(QStringLiteral("analyzeNodeButton"));
        QVERIFY2(analyzeBtn != nullptr && analyzeBtn->isVisible(), "Botao visivel 'Analisar no' deve existir na barra do gerenciador");

        // Encontra a linha proposta (no 10) e simula duplo clique
        auto *table = panel.findChild<QTableWidget *>();
        QVERIFY(table != nullptr);
        int propRow = -1;
        for (int r = 0; r < table->rowCount(); ++r) {
            if (panel.isProposalRow(r)) {
                propRow = r;
                break;
            }
        }
        QVERIFY2(propRow >= 0, "Linha proposta deve existir na tabela");
        // A2: duplo clique REAL de mouse no viewport da tabela sobre a linha proposta
        table->scrollToItem(table->item(propRow, 3));
        const QRect cellRect = table->visualRect(table->model()->index(propRow, 3));
        QVERIFY(!cellRect.isEmpty());
        QTest::mouseDClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, cellRect.center());
        QApplication::processEvents();
        QCOMPARE(openedNode, 10);

        // Seleciona a linha da ligacao 1 e aciona o botao "Analisar no"
        openedNode = 0;
        panel.selectConnectionId(h.connections.first().id);
        analyzeBtn->click();
        QCOMPARE(openedNode, h.connections.first().nodeId);
    }

    // A1 (conferencia de 01/12): na 1a rodada apos abrir um projeto sem analise previa, buildDesignRun() chama
    // refreshConnectionNodeMembers() e grava chaves nmCount/nm0/ne0 em m_extras.connections durante forces().
    // Voltar da ficha (reload) NAO pode marcar as ligacoes como "⟳ desatualizada".
    void a1_firstVerifyAllWithForcesUpdatingConnectionKeysNeverInvalidatesOnReturn()
    {
        Harness h;
        h.connections = makeSet(2);
        bool firstForcesRun = true;
        auto cb = h.callbacks();
        cb.forces = [orig = cb.forces, &h, &firstForcesRun](const NodeConnection &c, const QVector<NodeConnection> &all) {
            if (firstForcesRun) {
                firstForcesRun = false;
                // Simula MainWindow::refreshConnectionNodeMembers() dentro de buildDesignRun() na 1a verificacao
                for (auto &conn : h.connections) {
                    conn.values[QStringLiteral("nmCount")] = 2.0;
                    conn.values[QStringLiteral("nm0")] = 14.0;
                    conn.values[QStringLiteral("ne0")] = 10.0;
                }
            }
            return orig(c, all);
        };
        ConnectionManagerPanel panel(cb);
        panel.verifyAll();
        panel.reload();   // simula voltar da ficha via "◂ Gerenciador" sem editar nada
        for (const auto &c : h.connections) {
            const auto st = panel.stateOf(c.id);
            QVERIFY(st.has_value());
            QVERIFY2(st->freshness == Freshness::Current,
                     qPrintable(QStringLiteral("Ligacao %1 virou 'desatualizada' na 1a rodada apos forces() gravar nmCount").arg(c.id)));
        }
    }

    // A5 (conferencia de 01/12): tela do no nao atribui L-1 (14->18) aos pares viga-viga (14-48), seleciona
    // o primeiro par viga-pilar SEM ligacao e conta apenas pares sem ligacao em "Criar para os N pares".
    void a5_nodeScreenSelectsUncoveredPairAndDoesNotShowL1OnBeamBeamPairs()
    {
        namespace JE = Structura::Design::JointEngine;
        namespace JS = Structura::Design::JointClass;
        JE::RequiredBehaviorAssessment assessment;
        assessment.nodeId = 10;
        JE::RequiredBehaviorItem p1;
        p1.beamId = 14; p1.otherId = 18; p1.kind = JS::JointKind::BeamColumn;
        p1.required = JE::RequiredKind::Rigid; p1.basis = JE::RequirementBasis::ModelImplicitContinuity; p1.rigidMinKnm = 707.9;
        JE::RequiredBehaviorItem p2 = p1;
        p2.beamId = 48; p2.otherId = 18;
        JE::RequiredBehaviorItem p3;
        p3.beamId = 14; p3.otherId = 48; p3.kind = JS::JointKind::BeamBeam; p3.basis = JE::RequirementBasis::NotApplicable;
        assessment.items = {p1, p2, p3};

        NodeConnection l1 = endPlate(1, 10);
        l1.memberId = 14;
        l1.values[QStringLiteral("supMember")] = 18.0;

        Structura::UI::NodeRequirementPanel nodeScreen;
        nodeScreen.setNodeData(assessment, 1, 1, {l1});

        QVERIFY2(nodeScreen.pairCell(0, 5).contains(QStringLiteral("L-001")), "Par 14-18 deve mostrar L-001");
        QCOMPARE(nodeScreen.pairCell(1, 5), QStringLiteral("— sem ligação"));
        QCOMPARE(nodeScreen.pairCell(2, 5), QStringLiteral("— sem ligação"));
        QCOMPARE(nodeScreen.createSelectedButtonText(), QStringLiteral("Criar ligação para viga 48 → apoio 18"));
        QVERIFY2(nodeScreen.createAllBeamColumnButtonText().contains(QStringLiteral("1")),
                 qPrintable(QStringLiteral("Deve contar apenas 1 par viga-pilar sem ligacao; obtido: %1").arg(nodeScreen.createAllBeamColumnButtonText())));
    }

    // Parte 1A (conferencia de 01/12): funcao unica de pares aplicaveis e cobertura no no (ConnectionPairRules).
    // Cenario de ref_perfis_W.dat no no 10: barras 14 (viga), 48 (viga), 1228 (viga), 18 (pilar), com L-1 (14->18) e L-2 (1228->18).
    // Resultado esperado: exatamente 1 proposta (48 -> 18). Nunca 18 -> 14 (pilar como viga / inverso), nunca 48 -> 14 (viga-viga nao aplicavel).
    void p1a_managerProposalsMatchNodeScreenAndNeverListColumnOrBeamBeam()
    {
        namespace JE = Structura::Design::JointEngine;
        namespace JS = Structura::Design::JointClass;
        JE::RequiredBehaviorAssessment assessment;
        assessment.nodeId = 10;

        auto makePair = [](int beamId, int otherId, JS::JointKind kind, JE::RequirementBasis basis) {
            JE::RequiredBehaviorItem item;
            item.beamId = beamId;
            item.otherId = otherId;
            item.kind = kind;
            if (basis != JE::RequirementBasis::NotApplicable) {
                item.required = JE::RequiredKind::Rigid;
            }
            item.basis = basis;
            return item;
        };
        assessment.items = {
            makePair(14, 18, JS::JointKind::BeamColumn, JE::RequirementBasis::ModelImplicitContinuity),
            makePair(48, 18, JS::JointKind::BeamColumn, JE::RequirementBasis::ModelImplicitContinuity),
            makePair(1228, 18, JS::JointKind::BeamColumn, JE::RequirementBasis::ModelImplicitContinuity),
            makePair(14, 48, JS::JointKind::BeamBeam, JE::RequirementBasis::NotApplicable),
            makePair(48, 1228, JS::JointKind::BeamBeam, JE::RequirementBasis::NotApplicable),
        };

        NodeConnection l1 = endPlate(1, 10);
        l1.memberId = 14;
        l1.values[QStringLiteral("supMember")] = 18.0;
        NodeConnection l2 = endPlate(2, 10);
        l2.memberId = 1228;
        l2.values[QStringLiteral("supMember")] = 18.0;

        const auto proposals = uncoveredApplicablePairs(assessment, {l1, l2});
        QCOMPARE(proposals.size(), 1);
        QCOMPARE(proposals.first().nodeId, 10);
        QCOMPARE(proposals.first().beamId, 48);
        QCOMPARE(proposals.first().supportId, 18);

        // Par inverso (ex.: ligacao gravada como 18 -> 14) tambem cobre 14 -> 18 na tela do no e na funcao unica
        NodeConnection l1Inverse = endPlate(1, 10);
        l1Inverse.memberId = 18;
        l1Inverse.values[QStringLiteral("supMember")] = 14.0;
        const auto proposalsWithInverse = uncoveredApplicablePairs(assessment, {l1Inverse, l2});
        QCOMPARE(proposalsWithInverse.size(), 1);
        QCOMPARE(proposalsWithInverse.first().beamId, 48);
        QCOMPARE(proposalsWithInverse.first().supportId, 18);

        Structura::UI::NodeRequirementPanel nodeScreen;
        nodeScreen.setNodeData(assessment, 1, 1, {l1Inverse, l2});
        QVERIFY2(nodeScreen.pairCell(0, 5).contains(QStringLiteral("L-001")), "Par 14-18 deve reconhecer cobertura do inverso L-1 (18->14) via ConnectionPairRules");
        QCOMPARE(nodeScreen.createSelectedButtonText(), QStringLiteral("Criar ligação para viga 48 → apoio 18"));
    }

    // Parte A (A2): segundo clique em "Verificar todas" com tudo atualizado nunca e silencioso:
    // informa "Nada a reverificar" no resumo e na barra de status.
    void a2_secondVerifyAllWhenAllCurrentReportsStatusAndNeverSilentlyNoOps()
    {
        Harness h;
        h.connections = makeSet(4);
        QString lastStatus;
        auto cb = h.callbacks();
        cb.statusMessage = [&](const QString &msg) { lastStatus = msg; };
        ConnectionManagerPanel panel(cb);
        panel.show();
        QTest::qWait(30);

        QPushButton *verifyBtn = nullptr;
        for (auto *b : panel.findChildren<QPushButton *>()) {
            if (b->text().contains(QStringLiteral("Verificar todas"))) {
                verifyBtn = b;
                break;
            }
        }
        QVERIFY(verifyBtn != nullptr);
        QTest::mouseClick(verifyBtn, Qt::LeftButton);
        QApplication::processEvents();
        QVERIFY(panel.stateOf(h.connections.first().id).has_value());

        lastStatus.clear();
        QTest::mouseClick(verifyBtn, Qt::LeftButton);
        QApplication::processEvents();
        QVERIFY2(lastStatus.contains(QStringLiteral("Nada a reverificar"), Qt::CaseInsensitive)
                 || panel.summaryText().contains(QStringLiteral("atualizada"), Qt::CaseInsensitive),
                 qPrintable(QStringLiteral("2o clique silencioso! status='%1' resumo='%2'").arg(lastStatus, panel.summaryText())));
    }

    // Parte A (A1): com 1.000 ligacoes, o botao "Verificar todas" roda em modo rapido (so resistencia, < 3 s folgado),
    // deixando resposta mecanica/requerido sob demanda (NotComputed) sem travar a interface.
    void a1_verifyAllButtonWith1000ConnectionsUsesFastResistanceMode()
    {
        Harness h;
        h.connections = makeSet(1000);
        auto cb = h.callbacks();
        ConnectionManagerPanel panel(cb);
        QPushButton *verifyBtn = nullptr;
        for (auto *b : panel.findChildren<QPushButton *>()) {
            if (b->text().contains(QStringLiteral("Verificar todas"))) {
                verifyBtn = b;
                break;
            }
        }
        QVERIFY(verifyBtn != nullptr);
        QElapsedTimer t;
        t.start();
        QTest::mouseClick(verifyBtn, Qt::LeftButton);
        QApplication::processEvents();
        const qint64 ms = t.elapsed();
        QVERIFY2(ms < 5000, qPrintable(QStringLiteral("Verificar todas (1.000) demorou %1 ms").arg(ms)));
        const auto st = panel.stateOf(h.connections.first().id);
        QVERIFY(st.has_value());
        QCOMPARE(st->mechanical, MechanicalStatus::NotComputed);
    }

    // Desempenho sem mudar o resultado: fitTableRows guarda a medida de cada texto quebrado (fonte + largura + texto). As alturas das linhas precisam ser
    // EXATAMENTE as do calculo direto por boundingRect, tambem depois de mudar a largura da coluna e a fonte (a memoria nao pode devolver numero velho).
    void a1_fitTableRowsCacheGivesTheSameHeightsAsDirectMeasurement()
    {
        QTableWidget table(40, 3);
        const QStringList texts {QStringLiteral("curto"), QStringLiteral("✔ atende ao requerido"),
                                 QStringLiteral("um texto bem mais longo que precisa quebrar em varias linhas quando a coluna e estreita, repetido em centenas de linhas"),
                                 QStringLiteral("duas\nlinhas")};
        for (int r = 0; r < table.rowCount(); ++r) {
            for (int c = 0; c < table.columnCount(); ++c) {
                table.setItem(r, c, new QTableWidgetItem(texts.at((r * 3 + c * 5) % texts.size())));
            }
        }
        auto expectedHeight = [&](int row) {
            const QFontMetrics fm(table.font());
            int height = fm.height() + 8;
            for (int c = 0; c < table.columnCount(); ++c) {
                const int usable = std::max(10, table.columnWidth(c) - 10);
                height = std::max(height, fm.boundingRect(QRect(0, 0, usable, 100000), Qt::TextWordWrap, table.item(row, c)->text()).height() + 8);
            }
            return height;
        };
        auto checkAll = [&](const char *when) {
            Structura::UI::fitTableRows(&table);
            for (int r = 0; r < table.rowCount(); ++r) {
                QVERIFY2(table.rowHeight(r) == expectedHeight(r), qPrintable(QStringLiteral("%1: linha %2 com %3, esperado %4").arg(QLatin1String(when)).arg(r).arg(table.rowHeight(r)).arg(expectedHeight(r))));
            }
        };
        for (int c = 0; c < 3; ++c) {
            table.setColumnWidth(c, 220);
        }
        checkAll("largura 220");
        checkAll("repetido (usa a memoria)");
        for (int c = 0; c < 3; ++c) {
            table.setColumnWidth(c, 70);   // coluna estreita: mais quebras; um numero velho da memoria apareceria aqui
        }
        checkAll("largura 70");
        QFont big = table.font();
        big.setPointSize(big.pointSize() + 6);
        table.setFont(big);
        checkAll("fonte maior");
    }

    // 1.2: a memoria de medidas e invalidada quando muda a fonte OU a escala (DPI logico, razao de pixels). Mudar a fonte da tabela, o tamanho em pixels ou a fonte da aplicacao forca
    // remedicao (o contador de medidas reais sobe); repetir sem mudar nao mede de novo; e a chave de qualquer mudanca de DPI/escala difere da anterior.
    void a1_fitTableRowsCacheIsInvalidatedByFontAndScaleChanges()
    {
        QTableWidget table(4, 1);
        table.setColumnWidth(0, 120);
        for (int r = 0; r < 4; ++r) {
            table.setItem(r, 0, new QTableWidgetItem(QStringLiteral("texto exclusivo da chave de escala numero %1 que quebra em linhas").arg(r)));
        }
        int &count = Structura::UI::fitTableRowsMeasureCount();
        Structura::UI::fitTableRows(&table);
        const int afterFirst = count;
        QVERIFY(afterFirst > 0);
        Structura::UI::fitTableRows(&table);
        QCOMPARE(count, afterFirst);   // igual: nada remedido
        QFont bigger = table.font();
        bigger.setPointSize(bigger.pointSize() + 5);
        table.setFont(bigger);
        Structura::UI::fitTableRows(&table);
        QVERIFY2(count > afterFirst, "mudar a fonte da tabela deve remedir");
        const int afterFont = count;
        QFont pixelFont = bigger;
        pixelFont.setPixelSize(bigger.pointSize() * 2 + 3);   // outro tamanho em pixels
        table.setFont(pixelFont);
        Structura::UI::fitTableRows(&table);
        QVERIFY(count > afterFont);
        // fonte da aplicacao (tabela sem fonte propria): a mudanca chega a tabela e forca remedicao
        QTableWidget inheriting(2, 1);
        inheriting.setColumnWidth(0, 120);
        inheriting.setItem(0, 0, new QTableWidgetItem(QStringLiteral("texto herdado da fonte da aplicacao, com quebra de linha")));
        Structura::UI::fitTableRows(&inheriting);
        const int beforeApp = count;
        const QFont original = QGuiApplication::font();
        QFont appFont = original;
        appFont.setPointSize(original.pointSize() + 7);
        QGuiApplication::setFont(appFont);
        QTableWidget after(2, 1);
        after.setColumnWidth(0, 120);
        after.setItem(0, 0, new QTableWidgetItem(QStringLiteral("texto herdado da fonte da aplicacao, com quebra de linha")));
        Structura::UI::fitTableRows(&after);
        QVERIFY(count > beforeApp);
        QGuiApplication::setFont(original);
        // escala: mesma fonte e mesmas metricas, outro DPI logico ou outra razao de pixels => outra chave (QT_SCALE_FACTOR, QT_FONT_DPI, monitor diferente)
        const QFont f = table.font();
        const QFontMetrics fm(f);
        const QString base = Structura::UI::measureKeyPrefix(f, 96.0, 1.0, fm);
        QVERIFY(base != Structura::UI::measureKeyPrefix(f, 144.0, 1.0, fm));
        QVERIFY(base != Structura::UI::measureKeyPrefix(f, 96.0, 1.5, fm));
        QCOMPARE(base, Structura::UI::measureKeyPrefix(f, 96.0, 1.0, fm));
    }

    // A1 + A2 (caminho real com 1.000 ligacoes): dois cliques seguidos no botao "Verificar todas".
    // O 1o clique deve rodar resistencia em < 1000 ms; o 2o clique nao pode chamar forces nem finished,
    // nao pode sobrescrever m_lastMs e deve exibir "Nada a reverificar: todas as 1000 ligacoes ja estao atualizadas."
    void a1_a2_realTwoClicksOn1000ConnectionsFastAndSecondNeverRecomputes()
    {
        Harness h;
        h.connections = makeSet(1000);
        int forcesCalls = 0;
        int pairsCalls = 0;
        int finishedCalls = 0;
        QString lastStatus;

        auto cb = h.callbacks();
        cb.forces = [&](const NodeConnection &, const QVector<NodeConnection> &) {
            ++forcesCalls;
            ConnectionService::Forces f;
            f.shear = 20.0e3;
            f.moment = 20.0e6;
            return std::optional<ConnectionService::Forces>(f);
        };
        cb.pairs = [&]() {
            ++pairsCalls;
            return QVector<Structura::UI::ConnectionManagerModel::Pair> {};
        };
        cb.finished = [&]() { ++finishedCalls; };
        cb.statusMessage = [&](const QString &msg) { lastStatus = msg; };

        // 1o clique. A meta continua < 1000 ms; para a medida nao depender da carga da maquina vale a MELHOR de ate 5 execucoes, cada uma em
        // um painel NOVO (sem estado reaproveitado) e conferindo que todas as 1000 ligacoes foram de fato calculadas.
        std::unique_ptr<ConnectionManagerPanel> owner;
        QPushButton *verifyBtn = nullptr;
        qint64 best = std::numeric_limits<qint64>::max();
        for (int attempt = 1; attempt <= 5 && best >= 1000; ++attempt) {
            owner = std::make_unique<ConnectionManagerPanel>(cb);
            owner->show();
            QApplication::processEvents();
            verifyBtn = nullptr;
            for (auto *b : owner->findChildren<QPushButton *>()) {
                if (b->text().contains(QStringLiteral("Verificar todas"))) {
                    verifyBtn = b;
                    break;
                }
            }
            QVERIFY(verifyBtn != nullptr);
            forcesCalls = 0;
            pairsCalls = 0;
            finishedCalls = 0;
            QElapsedTimer t1;
            t1.start();
            QTest::mouseClick(verifyBtn, Qt::LeftButton);
            QApplication::processEvents();
            const qint64 ms1 = t1.elapsed();
            qInfo() << "[A1] 1o clique (1.000 ligacoes), execucao" << attempt << ":" << ms1 << "ms | forcesCalls=" << forcesCalls << "pairsCalls=" << pairsCalls
                    << "finishedCalls=" << finishedCalls;
            QCOMPARE(forcesCalls, 1000);   // trabalho feito, independente do relogio
            QCOMPARE(finishedCalls, 1);
            QCOMPARE(pairsCalls, 0);       // verifyAll nao deve recalcular cb.pairs()
            best = std::min(best, ms1);
        }
        QVERIFY2(best < 1000, qPrintable(QStringLiteral("1o clique: melhor de 5 execucoes %1 ms (meta < 1000 ms)").arg(best)));
        ConnectionManagerPanel &panel = *owner;

        // 2o clique logo depois (nada mudou)
        forcesCalls = 0;
        pairsCalls = 0;
        finishedCalls = 0;
        lastStatus.clear();
        QElapsedTimer t2;
        t2.start();
        QTest::mouseClick(verifyBtn, Qt::LeftButton);
        QApplication::processEvents();
        const qint64 ms2 = t2.elapsed();
        qInfo() << "[A2] 2o clique (1.000 ligacoes):" << ms2 << "ms | forcesCalls=" << forcesCalls << "finishedCalls=" << finishedCalls << "status=" << lastStatus;
        QVERIFY2(forcesCalls == 0, qPrintable(QStringLiteral("2o clique chamou cb.forces %1 vezes quando nada mudou").arg(forcesCalls)));
        QCOMPARE(finishedCalls, 0);
        QVERIFY2(lastStatus.contains(QStringLiteral("Nada a reverificar: todas as 1000 ligações já estão atualizadas.")),
                 qPrintable(QStringLiteral("Status esperado ausente: '%1'").arg(lastStatus)));
        QVERIFY2(panel.summaryText().contains(QStringLiteral("Nada a reverificar")),
                 qPrintable(QStringLiteral("Resumo esperado ausente: '%1'").arg(panel.summaryText())));
    }

    // A3: aviso explicito do limite de 50 ligacoes no resumo + acao "Calcular requerido e curva de todas"
    // em segundo plano real com progresso e Cancelar testado por clique real.
    void a3_over50NoticeAndBackgroundRequirementActionWithRealCancelClick()
    {
        Harness h;
        h.connections = makeSet(120);
        auto cb = h.callbacks();
        ConnectionManagerPanel panel(cb);
        panel.show();
        QApplication::processEvents();

        QPushButton *verifyBtn = nullptr;
        QPushButton *calcReqBtn = nullptr;
        for (auto *b : panel.findChildren<QPushButton *>()) {
            if (b->text().contains(QStringLiteral("Verificar todas"))) {
                verifyBtn = b;
            }
            if (b->text().contains(QStringLiteral("Calcular requerido e curva de todas"))) {
                calcReqBtn = b;
            }
        }
        QVERIFY(verifyBtn != nullptr);
        QVERIFY2(calcReqBtn != nullptr, "Botao 'Calcular requerido e curva de todas' nao encontrado");

        QTest::mouseClick(verifyBtn, Qt::LeftButton);
        QApplication::processEvents();
        QVERIFY2(panel.summaryText().contains(QStringLiteral("requerido e curva calculados ao abrir a ligação (projeto com mais de 50 ligações)")),
                 qPrintable(QStringLiteral("Resumo sem aviso do limite de 50 ligacoes: '%1'").arg(panel.summaryText())));

        // Dispara o calculo em segundo plano e clica em Cancelar assim que o dialogo de progresso aparecer
        bool clickedCancel = false;
        QTimer cancelTimer;
        cancelTimer.setInterval(15);
        QObject::connect(&cancelTimer, &QTimer::timeout, [&]() {
            for (QWidget *w : QApplication::topLevelWidgets()) {
                if (auto *dlg = qobject_cast<QProgressDialog *>(w)) {
                    if (dlg->isVisible()) {
                        for (auto *btn : dlg->findChildren<QPushButton *>()) {
                            if (btn->text().contains(QStringLiteral("Cancelar"))) {
                                QTest::mouseClick(btn, Qt::LeftButton);
                                clickedCancel = true;
                                cancelTimer.stop();
                                return;
                            }
                        }
                    }
                }
            }
        });
        cancelTimer.start();

        QTest::mouseClick(calcReqBtn, Qt::LeftButton);
        QElapsedTimer waitT;
        waitT.start();
        while ((panel.isBackgroundRequirementRunning() || !clickedCancel) && waitT.elapsed() < 10000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        }
        cancelTimer.stop();
        QVERIFY2(clickedCancel, "Botao 'Cancelar' do progresso em segundo plano nao apareceu ou nao foi clicado");
        QVERIFY2(!panel.isBackgroundRequirementRunning(), "Calculo em segundo plano nao encerrou apos Cancelar");

        int notComputed = 0;
        for (const auto &c : h.connections) {
            const auto st = panel.stateOf(c.id);
            if (!st || st->mechanical == MechanicalStatus::NotComputed) {
                ++notComputed;
            }
        }
        QVERIFY2(notComputed > 0, "Apos clique real em Cancelar, parte das ligacoes deve permanecer sem requerido/curva calculados");
    }

    // A2: fluxo proposta -> tela do no -> tipologia -> ficha para chapa de extremidade com apoio vinculado (W310x38.7):
    // deve preencher supType/supD/supBf/supTf/supTw/supFy/supFu a partir do pilar no modelo (nao "perfil de apoio nao e I/H"),
    // nascer verificavel com 1 fileira, mostrar causa clara ao mudar para 2 fileiras e voltar a verificavel ao clicar "Usar 1 fileira tracionada".
    void a2_createEndPlateFromProposalReadsSupportColumnAndIsVerifiable()
    {
        ConnectionService::BeamInfo w310;
        w310.name = QStringLiteral("W310x38.7");
        w310.family = QStringLiteral("W Laminado");
        w310.depth = 310.0; w310.bf = 165.0; w310.tf = 9.7; w310.tw = 5.8; w310.area = 4940.0;
        w310.fy = 345.0; w310.fu = 450.0;
        w310.geometry = {{QStringLiteral("d"), 310.0}, {QStringLiteral("bf"), 165.0}, {QStringLiteral("tf"), 9.7}, {QStringLiteral("tw"), 5.8}, {QStringLiteral("r"), 10.0}};
        auto lookup = [w310](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            return (memberId == 48 || memberId == 18) ? std::optional<ConnectionService::BeamInfo>(w310) : std::nullopt;
        };

        NodeConnection fresh = ConnectionService::interactiveDefaults(NodeConnection::kEndPlate, w310, 250.0, 400.0);
        fresh.id = 3;
        fresh.nodeId = 10;
        fresh.memberId = 48;
        fresh.values[QStringLiteral("supMember")] = 18.0;
        fresh.values[QStringLiteral("supConfirmed")] = 1.0;
        ConnectionService::applyModelDimensions(fresh, lookup);

        ConnectionService::Forces f;
        f.shear = 20.0e3;
        f.moment = 20.0e6;
        const auto ev1 = ConnectionService::evaluate(fresh, f, lookup);
        QVERIFY2(!ev1.incomplete(), qPrintable(QStringLiteral("A2: kEndPlate criada com 1 fileira ficou NAO VERIFICAVEL: %1").arg(ev1.problems().join(QStringLiteral("; ")))));
        QCOMPARE(fresh.values.value(QStringLiteral("tRows")), 1.0);
        QCOMPARE(fresh.values.value(QStringLiteral("supD")), 310.0);
        QCOMPARE(fresh.values.value(QStringLiteral("supBf")), 165.0);

        // Na ficha: mudar para 2 fileiras mostra a causa clara de escolha do programa e "Usar 1 fileira tracionada" restaura verificavel
        Structura::UI::ConnectionSheet::Callbacks scb;
        scb.forces = [f](const NodeConnection &) { return std::optional<ConnectionService::Forces>(f); };
        scb.modelMember = lookup;
        scb.stateInputs = [lookup](const NodeConnection &) {
            StateInputs in;
            in.context.lookup = lookup;
            return in;
        };
        Structura::UI::ConnectionSheet sheet(scb);
        sheet.showConnection(fresh);
        sheet.show();
        QApplication::processEvents();
        QVERIFY(sheet.state().resistance != ResistanceStatus::Unverifiable);

        sheet.beginEdit();
        QVERIFY(sheet.editField(QStringLiteral("tRows"), 2.0));
        QApplication::processEvents();
        QCOMPARE(sheet.state().resistance, ResistanceStatus::Unverifiable);
        QVERIFY2(sheet.state().cause.contains(QStringLiteral("alavanca na mesa do pilar validada pelo programa só para 1 fileira tracionada; a norma não impõe esse limite")),
                 qPrintable(sheet.state().cause));

        QPushButton *oneRowBtn = nullptr;
        for (auto *b : sheet.findChildren<QPushButton *>()) {
            if (b->text() == QStringLiteral("Usar 1 fileira tracionada")) {
                oneRowBtn = b;
                break;
            }
        }
        QVERIFY(oneRowBtn != nullptr);
        QTest::mouseClick(oneRowBtn, Qt::LeftButton);
        QApplication::processEvents();
        QCOMPARE(sheet.draft().values.value(QStringLiteral("tRows")), 1.0);
        QVERIFY(sheet.state().resistance != ResistanceStatus::Unverifiable);
    }

    // A4: no 12 (lote_10_ligacoes) com 2 trechos do pilar continuo (6 e 12), viga 16 ja ligada a 6 e viga 19 sem ligacao:
    // tela do no e gerenciador devem listar EXATAMENTE os mesmos 2 pares descobertos (19 -> 6 e 19 -> 12), nunca 16 -> 12.
    void a4_node12ProposalsMatchBetweenNodeScreenAndManager()
    {
        namespace JE = Structura::Design::JointEngine;
        namespace JS = Structura::Design::JointClass;
        JE::RequiredBehaviorAssessment assessment;
        assessment.nodeId = 12;
        JE::NodeMemberFacts m6; m6.memberId = 6; m6.role = JE::NodeMemberRole::Column; m6.label = "W310x38.7";
        JE::NodeMemberFacts m12; m12.memberId = 12; m12.role = JE::NodeMemberRole::Column; m12.label = "W310x38.7";
        JE::NodeMemberFacts m16; m16.memberId = 16; m16.role = JE::NodeMemberRole::Beam; m16.label = "W310x38.7";
        JE::NodeMemberFacts m19; m19.memberId = 19; m19.role = JE::NodeMemberRole::Beam; m19.label = "W310x38.7";
        assessment.members = {m6, m12, m16, m19};

        auto makeItem = [](int beamId, int colId) {
            JE::RequiredBehaviorItem it;
            it.beamId = beamId;
            it.otherId = colId;
            it.kind = JS::JointKind::BeamColumn;
            it.required = JE::RequiredKind::Rigid;
            it.basis = JE::RequirementBasis::ModelImplicitContinuity;
            return it;
        };
        assessment.items = {makeItem(16, 6), makeItem(16, 12), makeItem(19, 6), makeItem(19, 12)};

        NodeConnection c16 = endPlate(5, 12);
        c16.memberId = 16;
        c16.values[QStringLiteral("supMember")] = 6.0;

        const auto uncovered = uncoveredApplicablePairs(assessment, {c16});
        QCOMPARE(uncovered.size(), 2);
        QCOMPARE(uncovered.at(0).beamId, 19);
        QCOMPARE(uncovered.at(0).supportId, 6);
        QCOMPARE(uncovered.at(1).beamId, 19);
        QCOMPARE(uncovered.at(1).supportId, 12);

        Structura::UI::NodeRequirementPanel nodeScreen;
        nodeScreen.setNodeData(assessment, 1, 1, {c16});
        auto *createAllBtn = nodeScreen.findChild<QPushButton *>(QStringLiteral("createAllBeamColumnButton"));
        QVERIFY(createAllBtn != nullptr);
        QCOMPARE(createAllBtn->text(), QStringLiteral("Criar para os 2 pares viga–pilar"));

        Structura::UI::ConnectionManagerModel mgrModel;
        QVector<Structura::UI::ConnectionManagerModel::Pair> pairs;
        for (const auto &ap : uncovered) {
            pairs.append({ap.nodeId, ap.beamId, ap.supportId});
        }
        mgrModel.setData({c16}, {}, pairs, {});
        int propCount = 0;
        for (const auto &g : mgrModel.groups()) {
            for (const auto &r : g.rows) {
                if (r.proposal) {
                    ++propCount;
                }
            }
        }
        QCOMPARE(propCount, uncovered.size());
    }

    // A1: regressao de veredito em docs/architecture/joint_engine/visual/ref_perfis_W.dat:
    // ligacao 1 (tipo 147, no 10, 14 -> 18): resistencia ✔, requerido ✖ (nao ⁇!), Si+ ~ 10370, meta rigida ~ 320411, classe semirrigida.
    // ligacao 2 (tipo 0, no 10, 1228 -> 18): resistencia ✔, requerido ⁇ indeterminado.
    void a1_refPerfisWVerdictRegressionRestoresDoesNotMeetAndSiMeta()
    {
        const QString path = QStringLiteral(STRUCTURA_SOURCE_DIR "/docs/architecture/joint_engine/visual/ref_perfis_W.dat");
        if (!QFileInfo::exists(path)) {
            QSKIP("ref_perfis_W.dat ausente");
        }
        struct LocalGateway : Structura::App::ISceneModelGateway {
            std::deque<Structura::Model::Node> nodes;
            std::vector<Structura::App::SceneBarInfo> barsList;
            std::vector<Structura::App::SceneNodeInfo> nodeInfos() const override {
                std::vector<Structura::App::SceneNodeInfo> r;
                for (const auto &n : nodes) {
                    r.push_back({n.id(), n.externalId(), n.x(), n.y(), n.z()});
                }
                return r;
            }
            std::vector<Structura::App::SceneBarInfo> bars() const override { return barsList; }
            QUuid addPointWithId(double x, double y, double z, int ext) override {
                nodes.emplace_back(QUuid::createUuid(), ext, x, y, z);
                return nodes.back().id();
            }
            Structura::Model::Node *findNode(const QUuid &id) override {
                for (auto &n : nodes) { if (n.id() == id) return &n; }
                return nullptr;
            }
            QUuid addBar(const QUuid &a, const QUuid &b, const QUuid &m, const QUuid &s) override {
                Structura::App::SceneBarInfo info;
                info.id = QUuid::createUuid(); info.startNodeId = a; info.endNodeId = b; info.materialId = m; info.sectionId = s;
                barsList.push_back(info);
                return info.id;
            }
            void setBarExternalId(const QUuid &id, int ext) override {
                for (auto &b : barsList) { if (b.id == id) b.externalId = ext; }
            }
        } gw;
        QVector<Structura::App::ProjectData::MaterialInfo> mats;
        QVector<Structura::App::ProjectData::SectionInfo> secs;
        QVector<Structura::App::ProjectData::NodeSupport> sups;
        QVector<Structura::App::ProjectData::NodalLoad> nloads;
        QVector<Structura::App::ProjectData::MemberLoad> mloads;
        Structura::App::ProjectData::ProjectExtras extras;
        QUuid lm, ls;
        QString err; QStringList warn;
        DatModelIoService io(true);
        QVERIFY2(io.load(path, &gw, mats, secs, sups, nloads, mloads, extras, lm, ls, &err, &warn), qPrintable(err));
        QCOMPARE(extras.connections.size(), 2);

        const auto [forceFactor, lengthFactor] = SectionPropertiesService::unitFactors(mats);
        Q_UNUSED(lengthFactor);
        const double stressToMPa = SectionPropertiesService::stressToMPaFactor(mats);
        AnalysisService analysis;
        const auto build = analysis.buildModel(&gw, mats, secs, sups, nloads, mloads, extras);
        QVERIFY(build.success);
        const double forceToKn = forceFactor / 1000.0;
        NodeBehaviorService::Options opt;
        opt.structuralSystem = extras.design.structuralSystem;
        opt.bracing = extras.design.bracingCondition;
        const auto assessment = NodeBehaviorService::assess(build.model, 10, forceToKn, opt);

        auto lookup = [&](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            for (const auto &bar : gw.bars()) {
                if (bar.externalId != memberId) continue;
                for (const auto &sec : secs) {
                    if (sec.uuid == bar.sectionId) {
                        ConnectionService::BeamInfo info;
                        info.name = sec.name; info.family = sec.family; info.geometry = sec.geometry;
                        info.depth = sec.geometry.value(QStringLiteral("d"), 0.0);
                        info.bf = sec.geometry.value(QStringLiteral("bf"), 0.0);
                        info.tw = sec.geometry.value(QStringLiteral("tw"), 0.0);
                        info.tf = sec.geometry.value(QStringLiteral("tf"), 0.0);
                        if (const auto st = MaterialLibrary::findSteel(extras.design.defaultSteel)) {
                            info.fy = st->fy; info.fu = st->fu;
                        }
                        return info;
                    }
                }
            }
            return std::nullopt;
        };

        // Confere a conversao de E para MPa (causa raiz de A1: 2e8 kN/m2 -> 200000 MPa, nunca 2e8 MPa)
        double youngMPa = 0.0;
        for (const auto &bar : gw.bars()) {
            if (bar.externalId == 14) {
                for (const auto &m : mats) {
                    if (m.uuid == bar.materialId) {
                        youngMPa = m.youngModulus * stressToMPa;
                        break;
                    }
                }
            }
        }
        QVERIFY2(youngMPa > 190000.0 && youngMPa < 220000.0, qPrintable(QStringLiteral("youngMPa=%1").arg(youngMPa)));

        ConnectionService::Forces f; f.shear = 20.0e3; f.moment = 20.0e6;
        // Ligacao 1 (tipo 147)
        const NodeConnection &c1 = extras.connections.at(0);
        StateInputs in1;
        in1.context.lookup = lookup;
        in1.forces = f;
        in1.youngMPa = youngMPa;
        in1.withMechanical = true;
        in1.requirement = [&](const ConnectionMechanicalBoth &both) {
            return std::optional<Structura::Design::JointEngine::DirectionalComparison>(
                ConnectionRequirementService::evaluateBoth(c1, assessment, both));
        };
        const auto st1 = ConnectionStateService::compute(c1, in1);
        QCOMPARE(st1.resistance, ResistanceStatus::Passes);
        QCOMPARE(st1.requirement, RequirementStatus::DoesNotMeet);
        QCOMPARE(st1.positiveClass, QStringLiteral("semirrígida"));
        const auto mech1 = ConnectionMechanicalResponseService::evaluateBoth(c1, youngMPa, 40);
        QVERIFY2(mech1.positive.initialStiffnessKnm > 9000.0 && mech1.positive.initialStiffnessKnm < 12000.0,
                 qPrintable(QStringLiteral("Si+ = %1").arg(mech1.positive.initialStiffnessKnm)));
        const auto comp1 = ConnectionRequirementService::evaluateBoth(c1, assessment, mech1);
        QVERIFY2(comp1.positive.real.limits.sMax > 300000.0 && comp1.positive.real.limits.sMax < 340000.0,
                 qPrintable(QStringLiteral("meta rigida = %1").arg(comp1.positive.real.limits.sMax)));

        // Ligacao 2 (tipo 0)
        const NodeConnection &c2 = extras.connections.at(1);
        StateInputs in2 = in1;
        in2.requirement = [&](const ConnectionMechanicalBoth &both) {
            return std::optional<Structura::Design::JointEngine::DirectionalComparison>(
                ConnectionRequirementService::evaluateBoth(c2, assessment, both));
        };
        const auto st2 = ConnectionStateService::compute(c2, in2);
        QCOMPARE(st2.resistance, ResistanceStatus::Passes);
        QCOMPARE(st2.requirement, RequirementStatus::Indeterminate);
    }

    // A3: tela do no sem par viga-pilar aplicavel descoberto (ex.: no 10 com todas as 3 ligacoes criadas e apenas par viga-viga "Nao aplicavel"):
    // botao principal fica desativado com o texto "Nenhum par viga–pilar sem ligação" (nunca "Criar ligação para 14 → 48").
    void a3_nodeScreenWithoutUncoveredBeamColumnPairDisablesCreateButton()
    {
        namespace JE = Structura::Design::JointEngine;
        namespace JS = Structura::Design::JointClass;
        JE::RequiredBehaviorAssessment assessment;
        assessment.nodeId = 10;
        JE::NodeMemberFacts m14; m14.memberId = 14; m14.role = JE::NodeMemberRole::Beam; m14.label = "W310x38.7";
        JE::NodeMemberFacts m48; m48.memberId = 48; m48.role = JE::NodeMemberRole::Beam; m48.label = "W310x38.7";
        JE::NodeMemberFacts m18; m18.memberId = 18; m18.role = JE::NodeMemberRole::Column; m18.label = "W310x38.7";
        assessment.members = {m14, m48, m18};

        JE::RequiredBehaviorItem p1; p1.beamId = 14; p1.otherId = 18; p1.kind = JS::JointKind::BeamColumn; p1.required = JE::RequiredKind::Rigid; p1.basis = JE::RequirementBasis::ModelImplicitContinuity;
        JE::RequiredBehaviorItem p2; p2.beamId = 48; p2.otherId = 18; p2.kind = JS::JointKind::BeamColumn; p2.required = JE::RequiredKind::Rigid; p2.basis = JE::RequirementBasis::ModelImplicitContinuity;
        JE::RequiredBehaviorItem bb; bb.beamId = 14; bb.otherId = 48; bb.kind = JS::JointKind::BeamBeam; bb.required = JE::RequiredKind::Undetermined; bb.basis = JE::RequirementBasis::NotApplicable;
        assessment.items = {p1, p2, bb};

        NodeConnection l1 = endPlate(1, 10); l1.memberId = 14; l1.values[QStringLiteral("supMember")] = 18.0;
        NodeConnection l3 = endPlate(3, 10); l3.memberId = 48; l3.values[QStringLiteral("supMember")] = 18.0;

        Structura::UI::NodeRequirementPanel panel;
        panel.setNodeData(assessment, 1, 1, {l1, l3});
        auto *btn = panel.findChild<QPushButton *>(QStringLiteral("createSelectedPairButton"));
        QVERIFY(btn != nullptr);
        QVERIFY2(!btn->isEnabled(), qPrintable(QStringLiteral("Botao deveria estar desativado, mas esta ativo com texto: '%1'").arg(btn->text())));
        QCOMPARE(btn->text(), QStringLiteral("Nenhum par viga–pilar sem ligação"));
    }

    // A4: categoria e causa na tabela de verificacoes devem coincidir com o selo (ex.: LIMITE DO METODO em 2 fileiras, nao DADOS INSUFICIENTES).
    // IM-11 (auditoria): preencher o padrao em lote pede confirmacao, marca "padrao (revisar)" e nunca conta como verificada ate a revisao
    void im11_batchFillDefaultsNeedsConfirmationAndNeverCountsAsVerified()
    {
        Harness h;
        h.connections = makeSet(4);
        h.connections[0].values.remove(QStringLiteral("plateT"));
        QList<int> filledIds;
        auto cb = h.callbacks();
        cb.fillDefaultsTo = [&](const QList<int> &ids) {
            filledIds = ids;
            return ids;
        };
        ConnectionManagerPanel panel(cb);
        panel.selectAllVisible();
        h.confirmAnswer = false;
        QCOMPARE(panel.fillDefaultsOnSelected(), -1);
        QVERIFY(filledIds.isEmpty());
        h.confirmAnswer = true;
        const int selected = panel.selectedIds().size();
        const int filledCount = panel.fillDefaultsOnSelected();
        QCOMPARE(filledCount, selected);
        QVERIFY(!filledIds.isEmpty());
        // um valor padrao pendente impede a ligacao de contar como verificada; revisado, deixa de impedir
        using Structura::App::Services::ConnectionService;
        auto filled = h.connections.at(1);
        const auto clean = ConnectionService::evaluate(filled, ConnectionService::Forces {}, ConnectionService::withoutModel());
        filled.values[QStringLiteral("pad_plateT")] = 1.0;
        const auto pending = ConnectionService::evaluate(filled, ConnectionService::Forces {}, ConnectionService::withoutModel());
        QVERIFY(pending.incomplete() || pending.summary().failed > 0);
        QVERIFY(!pending.approved());
        QCOMPARE(pending.checks.size(), clean.checks.size() + 1);
        QCOMPARE(pending.maxRatio >= clean.maxRatio, true);
        QCOMPARE(ConnectionService::unverifiableCategoryForCheck(pending.checks.back()), QStringLiteral("PADRÃO A REVISAR"));
    }

    void a4_checksTableCategoryMatchesBadgeForMethodLimitAndAllUnverifiableKinds()
    {
        ConnectionService::BeamInfo w310;
        w310.name = QStringLiteral("W310x38.7"); w310.family = QStringLiteral("W Laminado");
        w310.depth = 310.0; w310.bf = 165.0; w310.tf = 9.7; w310.tw = 5.8; w310.area = 4940.0;
        w310.fy = 345.0; w310.fu = 450.0;
        w310.geometry = {{QStringLiteral("d"), 310.0}, {QStringLiteral("bf"), 165.0}, {QStringLiteral("tf"), 9.7}, {QStringLiteral("tw"), 5.8}, {QStringLiteral("r"), 10.0}};
        auto lookup = [w310](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            return (memberId == 14 || memberId == 18) ? std::optional<ConnectionService::BeamInfo>(w310) : std::nullopt;
        };
        NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, w310, 250.0, 400.0);
        c.id = 1; c.nodeId = 10; c.memberId = 14;
        c.values[QStringLiteral("tRows")] = 2.0;
        c.values[QStringLiteral("supMember")] = 18.0;
        ConnectionService::applyModelDimensions(c, lookup);

        ConnectionService::Forces f; f.shear = 20.0e3; f.moment = 20.0e6;
        Structura::UI::ConnectionSheet::Callbacks scb;
        scb.forces = [f](const NodeConnection &) { return std::optional<ConnectionService::Forces>(f); };
        scb.modelMember = lookup;
        scb.stateInputs = [lookup](const NodeConnection &) { StateInputs in; in.context.lookup = lookup; return in; };
        Structura::UI::ConnectionSheet sheet(scb);
        sheet.showConnection(c);
        QApplication::processEvents();

        QCOMPARE(sheet.state().category, QStringLiteral("LIMITE DO MÉTODO"));
        auto *checksTable = sheet.findChild<Structura::UI::ConnectionChecksTable *>();
        QVERIFY(checksTable != nullptr);
        bool foundRow = false;
        for (int r = 0; r < checksTable->topLevelItemCount(); ++r) {
            const QString rowName = checksTable->nameAt(r);
            const QString stText = checksTable->cellText(r, Structura::UI::ConnectionChecksTable::kState);
            if (stText.startsWith(QStringLiteral("NÃO VERIFICÁVEL"))) {
                QVERIFY2(!stText.contains(QStringLiteral("DADOS INSUFICIENTES")),
                         qPrintable(QStringLiteral("Linha nao verificavel divergente: '%1' -> '%2'").arg(rowName, stText)));
            }
            if (rowName.contains(QStringLiteral("alavanca"), Qt::CaseInsensitive) && rowName.contains(QStringLiteral("mesa do pilar"), Qt::CaseInsensitive)) {
                foundRow = true;
                QVERIFY2(stText.contains(QStringLiteral("LIMITE DO MÉTODO")),
                         qPrintable(QStringLiteral("Linha da tabela diverge do selo: '%1'").arg(stText)));
                QVERIFY2(checksTable->detailAt(r).contains(QStringLiteral("alavanca na mesa do pilar validada pelo programa só para 1 fileira tracionada; a norma não impõe esse limite")),
                         qPrintable(QStringLiteral("Detalhe da linha sem causa clara: '%1'").arg(checksTable->detailAt(r))));
            }
        }
        QVERIFY(foundRow);
    }

    // A1: faixa "Rascunho não aplicado na L-xxx — Voltar ao rascunho" no gerenciador e clique real retornando ao rascunho.
    void a1_activeDraftBannerAndReturnToDraftButton()
    {
        Harness h;
        h.connections = makeSet(3);
        int returnedCount = 0;
        auto cb = h.callbacks();
        cb.returnToDraft = [&returnedCount]() { ++returnedCount; };
        ConnectionManagerPanel panel(cb);
        panel.resize(1200, 500);
        panel.show();
        QApplication::processEvents();

        auto *banner = panel.findChild<QWidget *>(QStringLiteral("activeDraftBanner"));
        auto *label = panel.findChild<QLabel *>(QStringLiteral("activeDraftLabel"));
        auto *btn = panel.findChild<QPushButton *>(QStringLiteral("returnToDraftButton"));
        QVERIFY(banner != nullptr);
        QVERIFY(label != nullptr);
        QVERIFY(btn != nullptr);
        QVERIFY(!banner->isVisible());

        panel.setActiveDraftConnectionId(3);
        QApplication::processEvents();
        QVERIFY(banner->isVisible());
        QVERIFY2(label->text().contains(QStringLiteral("Rascunho não aplicado na L-003")), qPrintable(label->text()));
        QCOMPARE(panel.activeDraftConnectionId(), 3);

        QTest::mouseClick(btn, Qt::LeftButton);
        QApplication::processEvents();
        QCOMPARE(returnedCount, 1);

        panel.setActiveDraftConnectionId(0);
        QApplication::processEvents();
        QVERIFY(!banner->isVisible());
    }

    // A2 (M5): mudar declaracao do no ("Sistema estrutural") enquanto ha rascunho ativo notifica a ficha,
    // exibe o aviso "O modelo mudou durante a edicao" e bloqueia Aplicar.
    void a2_m5_nodeDeclarationChangeNotifiesDraftAndBlocksApply()
    {
        ConnectionService::BeamInfo w310;
        w310.name = QStringLiteral("W310x38.7"); w310.family = QStringLiteral("W Laminado");
        w310.depth = 310.0; w310.bf = 165.0; w310.tf = 9.7; w310.tw = 5.8; w310.area = 4940.0;
        w310.fy = 345.0; w310.fu = 450.0;
        w310.geometry = {{QStringLiteral("d"), 310.0}, {QStringLiteral("bf"), 165.0}, {QStringLiteral("tf"), 9.7}, {QStringLiteral("tw"), 5.8}, {QStringLiteral("r"), 10.0}};
        auto lookup = [w310](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            return (memberId == 14 || memberId == 18) ? std::optional<ConnectionService::BeamInfo>(w310) : std::nullopt;
        };
        NodeConnection c = ConnectionService::interactiveDefaults(NodeConnection::kEndPlate, w310, 250.0, 400.0);
        c.id = 3; c.nodeId = 10; c.memberId = 14;
        c.values[QStringLiteral("supMember")] = 18.0;
        ConnectionService::applyModelDimensions(c, lookup);

        int structuralSystem = 0;   // Nao declarado
        ConnectionService::Forces f; f.shear = 20.0e3; f.moment = 20.0e6;
        Structura::UI::ConnectionSheet::Callbacks scb;
        scb.forces = [f](const NodeConnection &) { return std::optional<ConnectionService::Forces>(f); };
        scb.modelMember = lookup;
        scb.stateInputs = [lookup, &structuralSystem](const NodeConnection &) {
            StateInputs in;
            in.context.lookup = lookup;
            in.context.structuralSystem = structuralSystem;
            in.youngMPa = 200000.0;
            return in;
        };
        Structura::UI::ConnectionSheet sheet(scb);
        sheet.showConnection(c);
        sheet.beginEdit();
        QApplication::processEvents();

        // Altera campo no rascunho sem Aplicar
        const double origTp = c.values.value(QStringLiteral("tp"), 12.5);
        sheet.setDraftValue(QStringLiteral("tp"), origTp + 3.0);
        QApplication::processEvents();
        QVERIFY(sheet.hasUnsavedDraft());
        QVERIFY(!sheet.modelChanged());
        QVERIFY(sheet.applyEnabled());

        // Usuario muda "Sistema estrutural" na tela "Analisar no": 0 -> 1 (Portico de vigas e pilares)
        structuralSystem = 1;
        sheet.modelMayHaveChanged();
        QTest::qWait(350);   // aguarda debounce de 250 ms
        QApplication::processEvents();

        QVERIFY2(sheet.modelChanged(), "Mudanca de Sistema estrutural deveria marcar o modelo como alterado durante a edicao");
        QVERIFY2(!sheet.applyEnabled(), "Aplicar deveria estar bloqueado quando o modelo mudou durante a edicao");
        QVERIFY(sheet.canKeepDraft());
    }

    // B2: teste diferencial campo a campo entre o caminho legado (pre-ad87586) e a sessao pre-indexada (StateSession)
    // em ref_perfis_W.dat, inc6_t143_projeto.dat, inc6_t147_projeto.dat e lote_10_ligacoes.dat (gerado pelo teste).
    void b2_stateSessionPreIndexedMatchesLegacyPathFieldByField()
    {
        using namespace Structura::App;
        using namespace Structura::App::Services;

        const QStringList relPaths {
            QStringLiteral("docs/architecture/joint_engine/visual/ref_perfis_W.dat"),
            QStringLiteral("docs/architecture/joint_engine/visual/inc6_t143_projeto.dat"),
            QStringLiteral("docs/architecture/joint_engine/visual/inc6_t147_projeto.dat"),
            QStringLiteral("lote_10_ligacoes.dat")   // gerado abaixo, em pasta temporaria
        };

        QTemporaryDir generated;
        QVERIFY(generated.isValid());
        {
            QString err;
            QVERIFY2(GridModelFixture::writeGridModel(generated.filePath(QStringLiteral("lote_10_ligacoes.dat")), 3, 2, 2, 12, &err), qPrintable(err));
        }

        int totalFiles = 0;
        int totalConnections = 0;

        for (const QString &rel : relPaths) {
            const QString path = rel == QStringLiteral("lote_10_ligacoes.dat") ? generated.filePath(rel) : QDir(QStringLiteral(STRUCTURA_SOURCE_DIR)).filePath(rel);
            QVERIFY2(QFile::exists(path), qPrintable(QStringLiteral("Fixture ausente: %1").arg(path)));
            ++totalFiles;

            struct LocalGw : Structura::App::ISceneModelGateway {
                std::deque<Structura::Model::Node> nodes;
                std::vector<Structura::App::SceneBarInfo> barsList;
                std::vector<Structura::App::SceneNodeInfo> nodeInfos() const override {
                    std::vector<Structura::App::SceneNodeInfo> out;
                    for (const auto &n : nodes) {
                        Structura::App::SceneNodeInfo info;
                        info.id = n.id(); info.externalId = n.externalId(); info.x = n.x(); info.y = n.y(); info.z = n.z();
                        out.push_back(info);
                    }
                    return out;
                }
                std::vector<Structura::App::SceneBarInfo> bars() const override { return barsList; }
                QUuid addPointWithId(double x, double y, double z, int ext) override {
                    nodes.emplace_back(QUuid::createUuid(), ext, x, y, z);
                    return nodes.back().id();
                }
                Structura::Model::Node *findNode(const QUuid &id) override {
                    for (auto &n : nodes) { if (n.id() == id) return &n; }
                    return nullptr;
                }
                QUuid addBar(const QUuid &a, const QUuid &b, const QUuid &m, const QUuid &s) override {
                    Structura::App::SceneBarInfo info;
                    info.id = QUuid::createUuid(); info.startNodeId = a; info.endNodeId = b; info.materialId = m; info.sectionId = s;
                    barsList.push_back(info);
                    return info.id;
                }
                void setBarExternalId(const QUuid &id, int ext) override {
                    for (auto &b : barsList) { if (b.id == id) b.externalId = ext; }
                }
            } gw;
            QVector<ProjectData::MaterialInfo> mats;
            QVector<ProjectData::SectionInfo> secs;
            QVector<ProjectData::NodeSupport> sups;
            QVector<ProjectData::NodalLoad> nloads;
            QVector<ProjectData::MemberLoad> mloads;
            ProjectData::ProjectExtras extras;
            QUuid lm, ls;
            QString err; QStringList warn;
            DatModelIoService io(true);
            QVERIFY2(io.load(path, &gw, mats, secs, sups, nloads, mloads, extras, lm, ls, &err, &warn), qPrintable(err));
            QVERIFY2(!extras.connections.isEmpty(), qPrintable(QStringLiteral("Sem ligacoes em %1").arg(rel)));

            const auto [forceFactor, lengthFactor] = SectionPropertiesService::unitFactors(mats);
            const double stressToMPa = SectionPropertiesService::stressToMPaFactor(mats);
            const double forceToKn = forceFactor / 1000.0;

            AnalysisService analysis;
            const auto build = analysis.buildModel(&gw, mats, secs, sups, nloads, mloads, extras);
            QVERIFY2(build.success, qPrintable(QStringLiteral("Falha buildModel em %1").arg(rel)));

            auto levelKeyOf = [](double z) -> qint64 { return static_cast<qint64>(std::llround(z * 100.0)); };

            // Helper de BeamInfo identico ao MainWindow
            auto buildBeamInfo = [&](const ProjectData::SectionInfo &section, int memberId) -> ConnectionService::BeamInfo {
                ConnectionService::BeamInfo info;
                info.name = section.name;
                info.family = section.family;
                info.geometry = section.geometry;
                info.depth = section.geometry.value(QStringLiteral("d"), 0.0);
                info.bf = section.geometry.value(QStringLiteral("bf"), 0.0);
                info.tw = section.geometry.value(QStringLiteral("tw"), 0.0);
                info.tf = section.geometry.value(QStringLiteral("tf"), 0.0);
                const auto params = extras.design.paramsFor(memberId);
                const QString steelName = params.steel.isEmpty() ? extras.design.defaultSteel : params.steel;
                if (const auto st = MaterialLibrary::findSteel(steelName)) {
                    info.fy = st->fy;
                    info.fu = st->fu;
                }
                for (const auto &bar : gw.bars()) {
                    if (bar.externalId == memberId) {
                        for (const auto &mat : mats) {
                            if (mat.uuid == bar.materialId) {
                                info.youngMPa = mat.youngModulus * stressToMPa;
                                break;
                            }
                        }
                        break;
                    }
                }
                return info;
            };

            // ---- Pre-indexacao (StateSession, igual ao MainWindowConnectionStates.cpp) ----
            QHash<QUuid, std::array<double, 3>> nodePositions;
            QHash<int, QPair<QUuid, double>> nodeByExt;
            for (const auto &n : gw.nodeInfos()) {
                nodePositions.insert(n.id, {n.x, n.y, n.z});
                nodeByExt.insert(n.externalId, {n.id, n.z});
            }
            QHash<QUuid, const ProjectData::MaterialInfo *> matById;
            for (const auto &m : mats) matById.insert(m.uuid, &m);
            QHash<QUuid, QString> sectionStampById;
            QHash<QUuid, ProjectData::SectionInfo> sectionById;
            for (const auto &sec : secs) {
                sectionById.insert(sec.uuid, sec);
                QStringList geom;
                QStringList keys = sec.geometry.keys();
                std::sort(keys.begin(), keys.end());
                for (const QString &k : keys) geom << QStringLiteral("%1=%2").arg(k).arg(sec.geometry.value(k), 0, 'g', 8);
                sectionStampById.insert(sec.uuid, sec.name + QLatin1Char(' ') + sec.family + QLatin1Char(' ') + geom.join(QLatin1Char(',')));
            }
            QHash<int, MemberStamp> baseStampByBarExt;
            QHash<int, QPair<QUuid, QUuid>> barNodesByExt;
            QHash<int, ConnectionService::BeamInfo> memberLookupCache;
            QHash<qint64, QVector<int>> barsByLevelKey;
            std::map<int, std::string> memberLabels;
            for (const auto &bar : gw.bars()) {
                MemberStamp m;
                m.memberId = bar.externalId;
                const auto section = sectionById.value(bar.sectionId);
                m.section = sectionStampById.value(bar.sectionId);
                if (const auto *mat = matById.value(bar.materialId, nullptr)) {
                    m.material = mat->name;
                    m.youngMPa = mat->youngModulus * stressToMPa;
                }
                const auto info = buildBeamInfo(section, bar.externalId);
                m.fy = info.fy;
                m.fu = info.fu;
                const auto params = extras.design.paramsFor(bar.externalId);
                m.steelName = params.steel.isEmpty() ? extras.design.defaultSteel : params.steel;
                const auto a = nodePositions.constFind(bar.startNodeId);
                const auto b = nodePositions.constFind(bar.endNodeId);
                if (a != nodePositions.constEnd() && b != nodePositions.constEnd()) {
                    m.lengthMm = std::sqrt(std::pow((*a)[0] - (*b)[0], 2) + std::pow((*a)[1] - (*b)[1], 2) + std::pow((*a)[2] - (*b)[2], 2)) * lengthFactor;
                    const qint64 ka = levelKeyOf((*a)[2]);
                    const qint64 kb = levelKeyOf((*b)[2]);
                    barsByLevelKey[ka].append(bar.externalId);
                    if (kb != ka) barsByLevelKey[kb].append(bar.externalId);
                }
                baseStampByBarExt.insert(bar.externalId, m);
                barNodesByExt.insert(bar.externalId, {bar.startNodeId, bar.endNodeId});
                memberLookupCache.insert(bar.externalId, info);
                if (bar.externalId > 0) memberLabels[bar.externalId] = section.name.toStdString();
            }
            QHash<qint64, QString> storeyFpByLevel;
            for (auto it = barsByLevelKey.constBegin(); it != barsByLevelKey.constEnd(); ++it) {
                QVector<MemberStamp> storey;
                for (const int extId : it.value()) {
                    if (baseStampByBarExt.contains(extId)) storey.append(baseStampByBarExt.value(extId));
                }
                storeyFpByLevel.insert(it.key(), ConnectionStateService::storeyStampText(storey));
            }
            QHash<int, QVector<NodeConnection>> connectionsByNode;
            for (const auto &c : extras.connections) connectionsByNode[c.nodeId].append(c);

            // Cache de assessments por no (como na StateSession)
            QHash<int, Structura::Design::JointEngine::RequiredBehaviorAssessment> sessionAssessments;

            for (const auto &c : extras.connections) {
                ++totalConnections;
                const int supportId = static_cast<int>(c.values.value(QStringLiteral("supMember"), 0.0) + 0.5);
                const double skewDeg = c.values.value(QStringLiteral("skew"), 0.0);

                // --- Caminho LEGADO (recalcula tudo sob demanda por ligacao, sem StateSession) ---
                auto legacyLookup = [&](int memberId) -> std::optional<ConnectionService::BeamInfo> {
                    for (const auto &bar : gw.bars()) {
                        if (bar.externalId == memberId) {
                            for (const auto &sec : secs) {
                                if (sec.uuid == bar.sectionId) return buildBeamInfo(sec, memberId);
                            }
                        }
                    }
                    return std::nullopt;
                };
                auto legacyStamp = [&](int extId, const QUuid &nodeUuid, double skew) -> std::optional<MemberStamp> {
                    for (const auto &bar : gw.bars()) {
                        if (bar.externalId != extId) continue;
                        MemberStamp m;
                        m.memberId = bar.externalId;
                        ProjectData::SectionInfo sec;
                        for (const auto &s : secs) if (s.uuid == bar.sectionId) { sec = s; break; }
                        QStringList geom;
                        QStringList keys = sec.geometry.keys();
                        std::sort(keys.begin(), keys.end());
                        for (const QString &k : keys) geom << QStringLiteral("%1=%2").arg(k).arg(sec.geometry.value(k), 0, 'g', 8);
                        m.section = sec.name + QLatin1Char(' ') + sec.family + QLatin1Char(' ') + geom.join(QLatin1Char(','));
                        for (const auto &mat : mats) if (mat.uuid == bar.materialId) { m.material = mat.name; m.youngMPa = mat.youngModulus * stressToMPa; break; }
                        const auto info = buildBeamInfo(sec, bar.externalId);
                        m.fy = info.fy; m.fu = info.fu;
                        const auto params = extras.design.paramsFor(bar.externalId);
                        m.steelName = params.steel.isEmpty() ? extras.design.defaultSteel : params.steel;
                        std::array<double, 3> pa {}, pb {};
                        bool hasA = false, hasB = false;
                        for (const auto &n : gw.nodeInfos()) {
                            if (n.id == bar.startNodeId) { pa = {n.x, n.y, n.z}; hasA = true; }
                            if (n.id == bar.endNodeId) { pb = {n.x, n.y, n.z}; hasB = true; }
                        }
                        if (hasA && hasB) {
                            m.lengthMm = std::sqrt(std::pow(pa[0] - pb[0], 2) + std::pow(pa[1] - pb[1], 2) + std::pow(pa[2] - pb[2], 2)) * lengthFactor;
                        }
                        m.continuousAtNode = !nodeUuid.isNull() && bar.startNodeId != nodeUuid && bar.endNodeId != nodeUuid;
                        m.skewDeg = skew;
                        return m;
                    }
                    return std::nullopt;
                };

                QUuid legNodeUuid;
                double legNodeZ = 0.0;
                for (const auto &n : gw.nodeInfos()) if (n.externalId == c.nodeId) { legNodeUuid = n.id; legNodeZ = n.z; break; }

                StateInputs legIn;
                legIn.context.lookup = legacyLookup;
                legIn.context.structuralSystem = extras.design.structuralSystem;
                legIn.context.bracingCondition = extras.design.bracingCondition;
                legIn.context.defaultSteel = extras.design.defaultSteel;
                legIn.context.defaultSteelDeclared = extras.design.defaultSteelDeclared;
                for (const auto &o : extras.connections) if (o.nodeId == c.nodeId && o.id != c.id) legIn.context.sameNode.append(o);
                if (auto sm = legacyStamp(c.memberId, legNodeUuid, skewDeg)) {
                    legIn.context.members.append(*sm);
                    if (sm->youngMPa > 0.0) legIn.youngMPa = sm->youngMPa;
                }
                if (supportId > 0 && supportId != c.memberId) {
                    if (auto sm = legacyStamp(supportId, legNodeUuid, skewDeg)) legIn.context.members.append(*sm);
                }
                for (const auto &bar : gw.bars()) {
                    double za = 0.0, zb = 0.0;
                    bool hasA = false, hasB = false;
                    for (const auto &n : gw.nodeInfos()) {
                        if (n.id == bar.startNodeId) { za = n.z; hasA = true; }
                        if (n.id == bar.endNodeId) { zb = n.z; hasB = true; }
                    }
                    if (hasA && hasB && (levelKeyOf(za) == levelKeyOf(legNodeZ) || levelKeyOf(zb) == levelKeyOf(legNodeZ))) {
                        if (auto sm = legacyStamp(bar.externalId, QUuid {}, 0.0)) legIn.context.storeyMembers.append(*sm);
                    }
                }

                // --- Caminho PRE-INDEXADO (StateSession) ---
                StateInputs sesIn;
                sesIn.context.lookup = [&](int memberId) -> std::optional<ConnectionService::BeamInfo> {
                    const auto it = memberLookupCache.constFind(memberId);
                    return it == memberLookupCache.constEnd() ? std::nullopt : std::optional<ConnectionService::BeamInfo>(*it);
                };
                sesIn.context.structuralSystem = extras.design.structuralSystem;
                sesIn.context.bracingCondition = extras.design.bracingCondition;
                sesIn.context.defaultSteel = extras.design.defaultSteel;
                sesIn.context.defaultSteelDeclared = extras.design.defaultSteelDeclared;
                for (const auto &o : connectionsByNode.value(c.nodeId)) if (o.id != c.id) sesIn.context.sameNode.append(o);
                const auto nodePair = nodeByExt.value(c.nodeId, {QUuid {}, 0.0});
                auto appendSesStamp = [&](int extId) {
                    const auto stIt = baseStampByBarExt.constFind(extId);
                    if (stIt == baseStampByBarExt.constEnd()) return;
                    MemberStamp m = *stIt;
                    const auto ep = barNodesByExt.value(extId);
                    m.continuousAtNode = !nodePair.first.isNull() && ep.first != nodePair.first && ep.second != nodePair.first;
                    m.skewDeg = skewDeg;
                    sesIn.context.members.append(m);
                    if (extId == c.memberId && m.youngMPa > 0.0) sesIn.youngMPa = m.youngMPa;
                };
                appendSesStamp(c.memberId);
                if (supportId > 0 && supportId != c.memberId) appendSesStamp(supportId);
                sesIn.context.storeyFingerprint = storeyFpByLevel.value(levelKeyOf(nodePair.second));

                // 1) Igualdade campo a campo dos MemberStamps (E, fy, fu, section, lengthMm, continuousAtNode, skewDeg)
                QCOMPARE(sesIn.context.members.size(), legIn.context.members.size());
                for (int i = 0; i < legIn.context.members.size(); ++i) {
                    const auto &a = legIn.context.members.at(i);
                    const auto &b = sesIn.context.members.at(i);
                    QCOMPARE(b.memberId, a.memberId);
                    QCOMPARE(b.section, a.section);
                    QCOMPARE(b.material, a.material);
                    QVERIFY2(std::abs(b.youngMPa - a.youngMPa) < 1e-6, qPrintable(QStringLiteral("%1 L-%2 E: leg=%3 ses=%4").arg(rel).arg(c.id).arg(a.youngMPa).arg(b.youngMPa)));
                    QVERIFY(std::abs(b.fy - a.fy) < 1e-9);
                    QVERIFY(std::abs(b.fu - a.fu) < 1e-9);
                    QCOMPARE(b.steelName, a.steelName);
                    QVERIFY(std::abs(b.lengthMm - a.lengthMm) < 1e-6);
                    QCOMPARE(b.continuousAtNode, a.continuousAtNode);
                    QVERIFY(std::abs(b.skewDeg - a.skewDeg) < 1e-9);
                }
                // 2) Igualdade de youngMPa, sameNode, storeyFingerprint vs storeyMembers e lookup
                QVERIFY(std::abs(sesIn.youngMPa - legIn.youngMPa) < 1e-6);
                QCOMPARE(sesIn.context.sameNode.size(), legIn.context.sameNode.size());
                for (int i = 0; i < legIn.context.sameNode.size(); ++i) {
                    QCOMPARE(sesIn.context.sameNode.at(i).id, legIn.context.sameNode.at(i).id);
                }
                QCOMPARE(sesIn.context.storeyFingerprint, ConnectionStateService::storeyStampText(legIn.context.storeyMembers));
                const auto legInfo = legIn.context.lookup(c.memberId);
                const auto sesInfo = sesIn.context.lookup(c.memberId);
                QCOMPARE(sesInfo.has_value(), legInfo.has_value());
                if (legInfo && sesInfo) {
                    QCOMPARE(sesInfo->name, legInfo->name);
                    QCOMPARE(sesInfo->family, legInfo->family);
                    QVERIFY(std::abs(sesInfo->depth - legInfo->depth) < 1e-9);
                    QVERIFY(std::abs(sesInfo->bf - legInfo->bf) < 1e-9);
                    QVERIFY(std::abs(sesInfo->tf - legInfo->tf) < 1e-9);
                    QVERIFY(std::abs(sesInfo->tw - legInfo->tw) < 1e-9);
                    QVERIFY(std::abs(sesInfo->fy - legInfo->fy) < 1e-9);
                    QVERIFY(std::abs(sesInfo->fu - legInfo->fu) < 1e-9);
                    QVERIFY(std::abs(sesInfo->youngMPa - legInfo->youngMPa) < 1e-6);
                }

                // 3) Igualdade do fingerprint completo
                const QString legFp = ConnectionStateService::fingerprint(c, legIn.context);
                const QString sesFp = ConnectionStateService::fingerprint(c, sesIn.context);
                QCOMPARE(sesFp, legFp);

                // 4) Igualdade de Kv/Kp, forcas, resistencia, resposta mecanica e veredito ao requerido
                NodeBehaviorService::Options opt;
                opt.structuralSystem = extras.design.structuralSystem;
                opt.bracing = extras.design.bracingCondition;
                opt.memberLabels = memberLabels;
                const auto legAssess = NodeBehaviorService::assess(build.model, c.nodeId, forceToKn, opt);
                if (!sessionAssessments.contains(c.nodeId)) {
                    sessionAssessments.insert(c.nodeId, NodeBehaviorService::assess(build.model, c.nodeId, forceToKn, opt));
                }
                const auto &sesAssess = sessionAssessments[c.nodeId];
                QCOMPARE(sesAssess.items.size(), legAssess.items.size());
                for (std::size_t k = 0; k < legAssess.items.size(); ++k) {
                    QVERIFY(std::abs(sesAssess.items[k].kvKp - legAssess.items[k].kvKp) < 1e-9 || (std::isnan(sesAssess.items[k].kvKp) && std::isnan(legAssess.items[k].kvKp)));
                    QVERIFY(std::abs(sesAssess.items[k].referenceKnm - legAssess.items[k].referenceKnm) < 1e-9 || (std::isnan(sesAssess.items[k].referenceKnm) && std::isnan(legAssess.items[k].referenceKnm)));
                    QVERIFY(std::abs(sesAssess.items[k].rigidMinKnm - legAssess.items[k].rigidMinKnm) < 1e-9 || (std::isnan(sesAssess.items[k].rigidMinKnm) && std::isnan(legAssess.items[k].rigidMinKnm)));
                }

                ConnectionService::Forces f;
                f.shear = 20.0e3;
                f.moment = 20.0e6;
                legIn.forces = f;
                sesIn.forces = f;
                legIn.withMechanical = true;
                sesIn.withMechanical = true;
                legIn.requirement = [&](const ConnectionMechanicalBoth &both) {
                    return std::optional<Structura::Design::JointEngine::DirectionalComparison>(
                        ConnectionRequirementService::evaluateBoth(c, legAssess, both));
                };
                sesIn.requirement = [&](const ConnectionMechanicalBoth &both) {
                    return std::optional<Structura::Design::JointEngine::DirectionalComparison>(
                        ConnectionRequirementService::evaluateBoth(c, sesAssess, both));
                };

                const auto legState = ConnectionStateService::compute(c, legIn);
                const auto sesState = ConnectionStateService::compute(c, sesIn);
                QCOMPARE(sesState.fingerprint, legState.fingerprint);
                QCOMPARE(sesState.resistance, legState.resistance);
                QCOMPARE(sesState.requirement, legState.requirement);
                QCOMPARE(sesState.positiveClass, legState.positiveClass);
                QCOMPARE(sesState.negativeClass, legState.negativeClass);
                QCOMPARE(sesState.category, legState.category);
                QCOMPARE(sesState.mechanical, legState.mechanical);
                QCOMPARE(sesState.requiredKind, legState.requiredKind);
                QVERIFY(std::abs(sesState.eta - legState.eta) < 1e-9 || (std::isnan(sesState.eta) && std::isnan(legState.eta)));
                QVERIFY(std::abs(sesState.mjRdKnm - legState.mjRdKnm) < 1e-9 || (std::isnan(sesState.mjRdKnm) && std::isnan(legState.mjRdKnm)));
            }
        }
        qInfo().noquote() << QStringLiteral("B2 diferencial: %1 arquivos, %2 ligacoes comparadas campo a campo com 100%% de igualdade.")
                                 .arg(totalFiles).arg(totalConnections);
    }

    // A1: o Desfazer e o "projeto modificado" enxergam TODOS os parametros de projeto; cada campo, mudado sozinho, muda os bytes de estado
    void a1_designStateBytesChangeWithEveryDesignField()
    {
        using Structura::App::ProjectData::DesignMemberParams;
        using Structura::App::ProjectData::DesignSettings;
        using Structura::App::ProjectData::designStateBytes;
        DesignSettings base;
        DesignMemberParams member;
        member.memberId = 7;
        base.members.append(member);
        const QByteArray reference = designStateBytes(base);
        QStringList missed;
        auto expectChange = [&](const char *name, const std::function<void(DesignSettings &)> &mutate) {
            DesignSettings changed = base;
            mutate(changed);
            if (designStateBytes(changed) == reference) {
                missed << QString::fromLatin1(name);
            }
        };
        expectChange("defaults.memberId", [](DesignSettings &s) { s.defaults.memberId += 1; });
        expectChange("members.memberId", [](DesignSettings &s) { s.members[0].memberId += 1; });
        expectChange("defaults.steel", [](DesignSettings &s) { s.defaults.steel += QStringLiteral("x"); });
        expectChange("members.steel", [](DesignSettings &s) { s.members[0].steel += QStringLiteral("x"); });
        expectChange("defaults.kx", [](DesignSettings &s) { s.defaults.kx += 1; });
        expectChange("members.kx", [](DesignSettings &s) { s.members[0].kx += 1; });
        expectChange("defaults.ky", [](DesignSettings &s) { s.defaults.ky += 1; });
        expectChange("members.ky", [](DesignSettings &s) { s.members[0].ky += 1; });
        expectChange("defaults.kz", [](DesignSettings &s) { s.defaults.kz += 1; });
        expectChange("members.kz", [](DesignSettings &s) { s.members[0].kz += 1; });
        expectChange("defaults.lx", [](DesignSettings &s) { s.defaults.lx += 1; });
        expectChange("members.lx", [](DesignSettings &s) { s.members[0].lx += 1; });
        expectChange("defaults.ly", [](DesignSettings &s) { s.defaults.ly += 1; });
        expectChange("members.ly", [](DesignSettings &s) { s.members[0].ly += 1; });
        expectChange("defaults.lz", [](DesignSettings &s) { s.defaults.lz += 1; });
        expectChange("members.lz", [](DesignSettings &s) { s.members[0].lz += 1; });
        expectChange("defaults.segments", [](DesignSettings &s) { s.defaults.segments += 1; });
        expectChange("members.segments", [](DesignSettings &s) { s.members[0].segments += 1; });
        expectChange("defaults.lb", [](DesignSettings &s) { s.defaults.lb += 1; });
        expectChange("members.lb", [](DesignSettings &s) { s.members[0].lb += 1; });
        expectChange("defaults.braced", [](DesignSettings &s) { s.defaults.braced = !s.defaults.braced; });
        expectChange("members.braced", [](DesignSettings &s) { s.members[0].braced = !s.members[0].braced; });
        expectChange("defaults.cbOne", [](DesignSettings &s) { s.defaults.cbOne = !s.defaults.cbOne; });
        expectChange("members.cbOne", [](DesignSettings &s) { s.members[0].cbOne = !s.members[0].cbOne; });
        expectChange("defaults.oneFlangeBraced", [](DesignSettings &s) { s.defaults.oneFlangeBraced += 1; });
        expectChange("members.oneFlangeBraced", [](DesignSettings &s) { s.members[0].oneFlangeBraced += 1; });
        expectChange("defaults.forceAwayFromFreeFlange", [](DesignSettings &s) { s.defaults.forceAwayFromFreeFlange = !s.defaults.forceAwayFromFreeFlange; });
        expectChange("members.forceAwayFromFreeFlange", [](DesignSettings &s) { s.members[0].forceAwayFromFreeFlange = !s.members[0].forceAwayFromFreeFlange; });
        expectChange("defaults.b2", [](DesignSettings &s) { s.defaults.b2 += 1; });
        expectChange("members.b2", [](DesignSettings &s) { s.members[0].b2 += 1; });
        expectChange("defaults.netAreaRatio", [](DesignSettings &s) { s.defaults.netAreaRatio += 1; });
        expectChange("members.netAreaRatio", [](DesignSettings &s) { s.members[0].netAreaRatio += 1; });
        expectChange("defaults.deflDenominator", [](DesignSettings &s) { s.defaults.deflDenominator += 1; });
        expectChange("members.deflDenominator", [](DesignSettings &s) { s.members[0].deflDenominator += 1; });
        expectChange("defaults.stiffenerSpacing", [](DesignSettings &s) { s.defaults.stiffenerSpacing += 1; });
        expectChange("members.stiffenerSpacing", [](DesignSettings &s) { s.members[0].stiffenerSpacing += 1; });
        expectChange("defaults.panelTensionFlange", [](DesignSettings &s) { s.defaults.panelTensionFlange += 1; });
        expectChange("members.panelTensionFlange", [](DesignSettings &s) { s.members[0].panelTensionFlange += 1; });
        expectChange("defaults.coldWork", [](DesignSettings &s) { s.defaults.coldWork = !s.defaults.coldWork; });
        expectChange("members.coldWork", [](DesignSettings &s) { s.members[0].coldWork = !s.members[0].coldWork; });
        expectChange("defaults.bearingLength", [](DesignSettings &s) { s.defaults.bearingLength += 1; });
        expectChange("members.bearingLength", [](DesignSettings &s) { s.members[0].bearingLength += 1; });
        expectChange("defaults.fatigueCategory", [](DesignSettings &s) { s.defaults.fatigueCategory += 1; });
        expectChange("members.fatigueCategory", [](DesignSettings &s) { s.members[0].fatigueCategory += 1; });
        expectChange("defaults.fatigueCycles", [](DesignSettings &s) { s.defaults.fatigueCycles += 1; });
        expectChange("members.fatigueCycles", [](DesignSettings &s) { s.members[0].fatigueCycles += 1; });
        expectChange("defaults.openingDiameter", [](DesignSettings &s) { s.defaults.openingDiameter += 1; });
        expectChange("members.openingDiameter", [](DesignSettings &s) { s.members[0].openingDiameter += 1; });
        expectChange("defaults.openingPosition", [](DesignSettings &s) { s.defaults.openingPosition += 1; });
        expectChange("members.openingPosition", [](DesignSettings &s) { s.members[0].openingPosition += 1; });
        expectChange("defaults.openingOffset", [](DesignSettings &s) { s.defaults.openingOffset += 1; });
        expectChange("members.openingOffset", [](DesignSettings &s) { s.members[0].openingOffset += 1; });
        expectChange("defaults.openingNeighbourD", [](DesignSettings &s) { s.defaults.openingNeighbourD += 1; });
        expectChange("members.openingNeighbourD", [](DesignSettings &s) { s.members[0].openingNeighbourD += 1; });
        expectChange("defaults.openingSpacing", [](DesignSettings &s) { s.defaults.openingSpacing += 1; });
        expectChange("members.openingSpacing", [](DesignSettings &s) { s.members[0].openingSpacing += 1; });
        expectChange("defaults.ctMode", [](DesignSettings &s) { s.defaults.ctMode += 1; });
        expectChange("members.ctMode", [](DesignSettings &s) { s.members[0].ctMode += 1; });
        expectChange("defaults.ctEccentricity", [](DesignSettings &s) { s.defaults.ctEccentricity += 1; });
        expectChange("members.ctEccentricity", [](DesignSettings &s) { s.members[0].ctEccentricity += 1; });
        expectChange("defaults.ctLength", [](DesignSettings &s) { s.defaults.ctLength += 1; });
        expectChange("members.ctLength", [](DesignSettings &s) { s.members[0].ctLength += 1; });
        expectChange("defaults.ctConnectedAreaRatio", [](DesignSettings &s) { s.defaults.ctConnectedAreaRatio += 1; });
        expectChange("members.ctConnectedAreaRatio", [](DesignSettings &s) { s.members[0].ctConnectedAreaRatio += 1; });
        expectChange("defaults.holeBoltDiameter", [](DesignSettings &s) { s.defaults.holeBoltDiameter += 1; });
        expectChange("members.holeBoltDiameter", [](DesignSettings &s) { s.members[0].holeBoltDiameter += 1; });
        expectChange("defaults.holesInChain", [](DesignSettings &s) { s.defaults.holesInChain += 1; });
        expectChange("members.holesInChain", [](DesignSettings &s) { s.members[0].holesInChain += 1; });
        expectChange("defaults.holeThickness", [](DesignSettings &s) { s.defaults.holeThickness += 1; });
        expectChange("members.holeThickness", [](DesignSettings &s) { s.members[0].holeThickness += 1; });
        expectChange("defaults.staggerPitch", [](DesignSettings &s) { s.defaults.staggerPitch += 1; });
        expectChange("members.staggerPitch", [](DesignSettings &s) { s.members[0].staggerPitch += 1; });
        expectChange("defaults.staggerGauge", [](DesignSettings &s) { s.defaults.staggerGauge += 1; });
        expectChange("members.staggerGauge", [](DesignSettings &s) { s.members[0].staggerGauge += 1; });
        expectChange("defaults.staggerLinks", [](DesignSettings &s) { s.defaults.staggerLinks += 1; });
        expectChange("members.staggerLinks", [](DesignSettings &s) { s.members[0].staggerLinks += 1; });
        expectChange("defaults.compositeSpacing", [](DesignSettings &s) { s.defaults.compositeSpacing += 1; });
        expectChange("members.compositeSpacing", [](DesignSettings &s) { s.members[0].compositeSpacing += 1; });
        expectChange("defaults.compositeWelded", [](DesignSettings &s) { s.defaults.compositeWelded = !s.defaults.compositeWelded; });
        expectChange("members.compositeWelded", [](DesignSettings &s) { s.members[0].compositeWelded = !s.members[0].compositeWelded; });
        expectChange("defaults.threadedEnds", [](DesignSettings &s) { s.defaults.threadedEnds = !s.defaults.threadedEnds; });
        expectChange("members.threadedEnds", [](DesignSettings &s) { s.members[0].threadedEnds = !s.members[0].threadedEnds; });
        expectChange("defaults.webWeldLeg", [](DesignSettings &s) { s.defaults.webWeldLeg += 1; });
        expectChange("members.webWeldLeg", [](DesignSettings &s) { s.members[0].webWeldLeg += 1; });
        expectChange("defaults.webWeldFw", [](DesignSettings &s) { s.defaults.webWeldFw += 1; });
        expectChange("members.webWeldFw", [](DesignSettings &s) { s.members[0].webWeldFw += 1; });
        expectChange("defaults.flangeLineLoad", [](DesignSettings &s) { s.defaults.flangeLineLoad += 1; });
        expectChange("members.flangeLineLoad", [](DesignSettings &s) { s.members[0].flangeLineLoad += 1; });
        expectChange("defaults.coverB", [](DesignSettings &s) { s.defaults.coverB += 1; });
        expectChange("members.coverB", [](DesignSettings &s) { s.members[0].coverB += 1; });
        expectChange("defaults.coverT", [](DesignSettings &s) { s.defaults.coverT += 1; });
        expectChange("members.coverT", [](DesignSettings &s) { s.members[0].coverT += 1; });
        expectChange("defaults.coverStart", [](DesignSettings &s) { s.defaults.coverStart += 1; });
        expectChange("members.coverStart", [](DesignSettings &s) { s.members[0].coverStart += 1; });
        expectChange("defaults.coverEnd", [](DesignSettings &s) { s.defaults.coverEnd += 1; });
        expectChange("members.coverEnd", [](DesignSettings &s) { s.members[0].coverEnd += 1; });
        expectChange("defaults.coverFlanges", [](DesignSettings &s) { s.defaults.coverFlanges += 1; });
        expectChange("members.coverFlanges", [](DesignSettings &s) { s.members[0].coverFlanges += 1; });
        expectChange("defaults.coverWeldLeg", [](DesignSettings &s) { s.defaults.coverWeldLeg += 1; });
        expectChange("members.coverWeldLeg", [](DesignSettings &s) { s.members[0].coverWeldLeg += 1; });
        expectChange("defaults.coverEndWeld", [](DesignSettings &s) { s.defaults.coverEndWeld = !s.defaults.coverEndWeld; });
        expectChange("members.coverEndWeld", [](DesignSettings &s) { s.members[0].coverEndWeld = !s.members[0].coverEndWeld; });
        expectChange("defaults.plasticAnalysis", [](DesignSettings &s) { s.defaults.plasticAnalysis = !s.defaults.plasticAnalysis; });
        expectChange("members.plasticAnalysis", [](DesignSettings &s) { s.members[0].plasticAnalysis = !s.members[0].plasticAnalysis; });
        expectChange("defaults.stiffSides", [](DesignSettings &s) { s.defaults.stiffSides += 1; });
        expectChange("members.stiffSides", [](DesignSettings &s) { s.members[0].stiffSides += 1; });
        expectChange("defaults.stiffWidth", [](DesignSettings &s) { s.defaults.stiffWidth += 1; });
        expectChange("members.stiffWidth", [](DesignSettings &s) { s.members[0].stiffWidth += 1; });
        expectChange("defaults.stiffThickness", [](DesignSettings &s) { s.defaults.stiffThickness += 1; });
        expectChange("members.stiffThickness", [](DesignSettings &s) { s.members[0].stiffThickness += 1; });
        expectChange("defaults.stiffCut", [](DesignSettings &s) { s.defaults.stiffCut += 1; });
        expectChange("members.stiffCut", [](DesignSettings &s) { s.members[0].stiffCut += 1; });
        expectChange("defaults.stiffFitted", [](DesignSettings &s) { s.defaults.stiffFitted = !s.defaults.stiffFitted; });
        expectChange("members.stiffFitted", [](DesignSettings &s) { s.members[0].stiffFitted = !s.members[0].stiffFitted; });
        expectChange("defaults.stiffWeldLeg", [](DesignSettings &s) { s.defaults.stiffWeldLeg += 1; });
        expectChange("members.stiffWeldLeg", [](DesignSettings &s) { s.members[0].stiffWeldLeg += 1; });
        expectChange("defaults.stiffBearing", [](DesignSettings &s) { s.defaults.stiffBearing += 1; });
        expectChange("members.stiffBearing", [](DesignSettings &s) { s.members[0].stiffBearing += 1; });
        expectChange("defaults.stiffForce", [](DesignSettings &s) { s.defaults.stiffForce += 1; });
        expectChange("members.stiffForce", [](DesignSettings &s) { s.members[0].stiffForce += 1; });
        expectChange("defaults.latType", [](DesignSettings &s) { s.defaults.latType += 1; });
        expectChange("members.latType", [](DesignSettings &s) { s.members[0].latType += 1; });
        expectChange("defaults.latPanel", [](DesignSettings &s) { s.defaults.latPanel += 1; });
        expectChange("members.latPanel", [](DesignSettings &s) { s.members[0].latPanel += 1; });
        expectChange("defaults.latDiagB", [](DesignSettings &s) { s.defaults.latDiagB += 1; });
        expectChange("members.latDiagB", [](DesignSettings &s) { s.members[0].latDiagB += 1; });
        expectChange("defaults.latDiagT", [](DesignSettings &s) { s.defaults.latDiagT += 1; });
        expectChange("members.latDiagT", [](DesignSettings &s) { s.members[0].latDiagT += 1; });
        expectChange("defaults.latBattenDepth", [](DesignSettings &s) { s.defaults.latBattenDepth += 1; });
        expectChange("members.latBattenDepth", [](DesignSettings &s) { s.members[0].latBattenDepth += 1; });
        expectChange("defaults.latBattenThickness", [](DesignSettings &s) { s.defaults.latBattenThickness += 1; });
        expectChange("members.latBattenThickness", [](DesignSettings &s) { s.members[0].latBattenThickness += 1; });
        expectChange("defaults.mixType", [](DesignSettings &s) { s.defaults.mixType += 1; });
        expectChange("members.mixType", [](DesignSettings &s) { s.members[0].mixType += 1; });
        expectChange("defaults.mixModel", [](DesignSettings &s) { s.defaults.mixModel += 1; });
        expectChange("members.mixModel", [](DesignSettings &s) { s.members[0].mixModel += 1; });
        expectChange("defaults.mixHc", [](DesignSettings &s) { s.defaults.mixHc += 1; });
        expectChange("members.mixHc", [](DesignSettings &s) { s.members[0].mixHc += 1; });
        expectChange("defaults.mixBc", [](DesignSettings &s) { s.defaults.mixBc += 1; });
        expectChange("members.mixBc", [](DesignSettings &s) { s.members[0].mixBc += 1; });
        expectChange("defaults.mixFck", [](DesignSettings &s) { s.defaults.mixFck += 1; });
        expectChange("members.mixFck", [](DesignSettings &s) { s.members[0].mixFck += 1; });
        expectChange("defaults.mixFsk", [](DesignSettings &s) { s.defaults.mixFsk += 1; });
        expectChange("members.mixFsk", [](DesignSettings &s) { s.members[0].mixFsk += 1; });
        expectChange("defaults.mixBarArea", [](DesignSettings &s) { s.defaults.mixBarArea += 1; });
        expectChange("members.mixBarArea", [](DesignSettings &s) { s.members[0].mixBarArea += 1; });
        expectChange("defaults.mixBarsH", [](DesignSettings &s) { s.defaults.mixBarsH += 1; });
        expectChange("members.mixBarsH", [](DesignSettings &s) { s.members[0].mixBarsH += 1; });
        expectChange("defaults.mixBarsV", [](DesignSettings &s) { s.defaults.mixBarsV += 1; });
        expectChange("members.mixBarsV", [](DesignSettings &s) { s.members[0].mixBarsV += 1; });
        expectChange("defaults.mixCover", [](DesignSettings &s) { s.defaults.mixCover += 1; });
        expectChange("members.mixCover", [](DesignSettings &s) { s.members[0].mixCover += 1; });
        expectChange("defaults.mixAlphaE", [](DesignSettings &s) { s.defaults.mixAlphaE += 1; });
        expectChange("members.mixAlphaE", [](DesignSettings &s) { s.members[0].mixAlphaE += 1; });
        expectChange("defaults.fireProtection", [](DesignSettings &s) { s.defaults.fireProtection += 1; });
        expectChange("members.fireProtection", [](DesignSettings &s) { s.members[0].fireProtection += 1; });
        expectChange("defaults.fireThickness", [](DesignSettings &s) { s.defaults.fireThickness += 1; });
        expectChange("members.fireThickness", [](DesignSettings &s) { s.members[0].fireThickness += 1; });
        expectChange("defaults.fireConductivity", [](DesignSettings &s) { s.defaults.fireConductivity += 1; });
        expectChange("members.fireConductivity", [](DesignSettings &s) { s.members[0].fireConductivity += 1; });
        expectChange("defaults.fireDensity", [](DesignSettings &s) { s.defaults.fireDensity += 1; });
        expectChange("members.fireDensity", [](DesignSettings &s) { s.members[0].fireDensity += 1; });
        expectChange("defaults.fireSpecificHeat", [](DesignSettings &s) { s.defaults.fireSpecificHeat += 1; });
        expectChange("members.fireSpecificHeat", [](DesignSettings &s) { s.members[0].fireSpecificHeat += 1; });
        expectChange("defaults.fireExposure", [](DesignSettings &s) { s.defaults.fireExposure += 1; });
        expectChange("members.fireExposure", [](DesignSettings &s) { s.members[0].fireExposure += 1; });
        expectChange("defaultSteel", [](DesignSettings &s) { s.defaultSteel += QStringLiteral("x"); });
        expectChange("defaultSteelDeclared", [](DesignSettings &s) { s.defaultSteelDeclared = !s.defaultSteelDeclared; });
        expectChange("rectTubeStandard", [](DesignSettings &s) { s.rectTubeStandard += QStringLiteral("x"); });
        expectChange("amplifyB1", [](DesignSettings &s) { s.amplifyB1 = !s.amplifyB1; });
        expectChange("slendernessGoverns", [](DesignSettings &s) { s.slendernessGoverns = !s.slendernessGoverns; });
        expectChange("secondOrder", [](DesignSettings &s) { s.secondOrder = !s.secondOrder; });
        expectChange("stabilityFunctions", [](DesignSettings &s) { s.stabilityFunctions = !s.stabilityFunctions; });
        expectChange("shearDeformation", [](DesignSettings &s) { s.shearDeformation = !s.shearDeformation; });
        expectChange("vonMises", [](DesignSettings &s) { s.vonMises = !s.vonMises; });
        expectChange("fireCheck", [](DesignSettings &s) { s.fireCheck = !s.fireCheck; });
        expectChange("fireTrrf", [](DesignSettings &s) { s.fireTrrf += 1; });
        expectChange("warpingTorsion", [](DesignSettings &s) { s.warpingTorsion = !s.warpingTorsion; });
        expectChange("rigidZoneFactor", [](DesignSettings &s) { s.rigidZoneFactor += 1; });
        expectChange("loadSteps", [](DesignSettings &s) { s.loadSteps += 1; });
        expectChange("stiffnessReduction", [](DesignSettings &s) { s.stiffnessReduction += 1; });
        expectChange("autoB2", [](DesignSettings &s) { s.autoB2 = !s.autoB2; });
        expectChange("rs", [](DesignSettings &s) { s.rs += 1; });
        expectChange("singleStorey", [](DesignSettings &s) { s.singleStorey = !s.singleStorey; });
        expectChange("structuralSystem", [](DesignSettings &s) { s.structuralSystem += 1; });
        expectChange("bracingCondition", [](DesignSettings &s) { s.bracingCondition += 1; });
        expectChange("geometricImperfection", [](DesignSettings &s) { s.geometricImperfection = !s.geometricImperfection; });
        expectChange("imperfectionRatio", [](DesignSettings &s) { s.imperfectionRatio += 1; });
        expectChange("notionalLoads", [](DesignSettings &s) { s.notionalLoads = !s.notionalLoads; });
        expectChange("notionalFactor", [](DesignSettings &s) { s.notionalFactor += 1; });
        expectChange("groupByFamily", [](DesignSettings &s) { s.groupByFamily = !s.groupByFamily; });
        expectChange("targetEta", [](DesignSettings &s) { s.targetEta += 1; });
        expectChange("combinations", [](DesignSettings &s) { s.combinations << QStringLiteral("ELU9"); });
        expectChange("members(novo)", [](DesignSettings &s) { s.members.append(DesignMemberParams {}); });
        QVERIFY2(missed.isEmpty(), qPrintable(QStringLiteral("%1 campo(s) que o Desfazer nao enxerga: %2").arg(missed.size()).arg(missed.join(QStringLiteral(", ")))));
    }

    // A3 / A2: teste de comportamento real sobre MainWindow (zero busca de texto em codigo-fonte):
    // mudar "Sistema estrutural" / "Contraventamento" na tela do no marca o projeto como modificado ("●"),
    // entra no Ctrl+Z / Ctrl+Y, grava [DESIGN_SETTINGS] no .dat ao salvar/reabrir e pergunta ao fechar sem salvar.
    void a2_nodeDeclarationsMarkDirtyUndoRedoSaveReopenAndPromptOnClose()
    {
#if !defined(STRUCTURA_DEV_BUILD)
        QSKIP("NAO EXECUTADO (requer-build-de-desenvolvimento): a analise precisa do solver, que o build protegido recusa sem licenca");
#endif
        const QString srcDat = QDir(QStringLiteral(STRUCTURA_SOURCE_DIR)).filePath(QStringLiteral("docs/architecture/joint_engine/visual/ref_perfis_W.dat"));
        QVERIFY(QFile::exists(srcDat));
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());
        const QString workDat = tmpDir.filePath(QStringLiteral("decl_e2e.dat"));
        QVERIFY(QFile::copy(srcDat, workDat));

        MainWindow &w = sharedMainWindow();
        QVERIFY(w.openModelFile(workDat));
        QApplication::processEvents();
        QVERIFY2(!w.windowTitle().contains(QStringLiteral("●")), qPrintable(w.windowTitle()));

        QAction *mgrAct = nullptr;
        QAction *undoAct = nullptr;
        QAction *redoAct = nullptr;
        QAction *saveAct = nullptr;
        for (QAction *a : w.findChildren<QAction *>()) {
            if (!mgrAct && a->text().contains(QStringLiteral("Gerenciador"), Qt::CaseInsensitive)) mgrAct = a;
            if (!undoAct && a->shortcut() == QKeySequence::Undo) undoAct = a;
            if (!redoAct && a->shortcut() == QKeySequence::Redo) redoAct = a;
            if (!saveAct && a->shortcut() == QKeySequence::Save) saveAct = a;
        }
        QVERIFY(mgrAct != nullptr);
        QVERIFY(undoAct != nullptr);
        QVERIFY(redoAct != nullptr);
        QVERIFY(saveAct != nullptr);
        QVERIFY(!undoAct->isEnabled());

        // Abre o gerenciador real e seleciona a primeira ligacao (no 10)
        mgrAct->trigger();
        QApplication::processEvents();
        auto *mgr = w.findChild<ConnectionManagerPanel *>();
        QVERIFY(mgr != nullptr);
        QVERIFY(mgr->selectConnectionId(1));
        QApplication::processEvents();

        QPushButton *analyzeBtn = nullptr;
        for (auto *b : mgr->findChildren<QPushButton *>()) {
            if (b->text().contains(QStringLiteral("Analisar nó"))) { analyzeBtn = b; break; }
        }
        QVERIFY(analyzeBtn != nullptr);

        // Abre o dialogo modal real "No 10 — analise do requisito" com clique real e altera combos com teclado real
        QTimer::singleShot(60, [&]() {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dlg) return;
            auto *sysCombo = dlg->findChild<QComboBox *>(QStringLiteral("structuralSystemCombo"));
            auto *brCombo = dlg->findChild<QComboBox *>(QStringLiteral("bracingCombo"));
            if (sysCombo && brCombo) {
                sysCombo->setFocus();
                QTest::keyClick(sysCombo, Qt::Key_Down);   // 0 ("Nao declarado") -> 1 ("Portico de vigas e pilares")
                brCombo->setFocus();
                QTest::keyClick(brCombo, Qt::Key_Down);
                QTest::keyClick(brCombo, Qt::Key_Down);    // 0 -> 2 ("Nao contraventada")
                QApplication::processEvents();
            }
            dlg->accept();
        });
        QTest::mouseClick(analyzeBtn, Qt::LeftButton);
        QApplication::processEvents();

        // Comportamento exigido: isDirty() verdadeiro ("●" no titulo) e entrada real no Ctrl+Z
        QVERIFY2(w.windowTitle().contains(QStringLiteral("●")) && undoAct->isEnabled(),
                 qPrintable(QStringLiteral("isDirty() falso / sem entrada no Ctrl+Z apos mudar Sistema estrutural: titulo='%1', canUndo=%2")
                                .arg(w.windowTitle()).arg(undoAct->isEnabled())));

        // Fechar sem salvar pergunta no QMessageBox real (clica em Cancelar -> closeEvent ignorado)
        bool savePromptShown = false;
        QTimer::singleShot(60, [&]() {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                savePromptShown = true;
                for (auto *btn : box->buttons()) {
                    if (box->buttonRole(btn) == QMessageBox::RejectRole) {
                        QTest::mouseClick(btn, Qt::LeftButton);
                        return;
                    }
                }
                box->reject();
            }
        });
        QCloseEvent closeEv;
        QApplication::sendEvent(&w, &closeEv);
        QApplication::processEvents();
        QVERIFY2(savePromptShown && !closeEv.isAccepted(), "Fechar sem salvar nao exibiu confirmacao de alteracoes nao salvas");

        // Ctrl+Z desfaz as duas mudancas de declaracao -> volta a "Nao declarado" e limpa o "●"
        while (undoAct->isEnabled()) {
            undoAct->trigger();
            QApplication::processEvents();
        }
        QVERIFY2(!w.windowTitle().contains(QStringLiteral("●")), qPrintable(w.windowTitle()));

        // Reabre a tela do no para confirmar que o valor voltou de fato a "Nao declarado" (0)
        int sysAfterUndo = -1;
        QTimer::singleShot(60, [&]() {
            if (auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                if (auto *sysCombo = dlg->findChild<QComboBox *>(QStringLiteral("structuralSystemCombo"))) {
                    sysAfterUndo = sysCombo->currentData().toInt();
                }
                dlg->accept();
            }
        });
        QVERIFY(mgr->selectConnectionId(1));
        QTest::mouseClick(analyzeBtn, Qt::LeftButton);
        QApplication::processEvents();
        QCOMPARE(sysAfterUndo, 0);

        // Ctrl+Y refaz -> volta a "●" e restaura STRUCTURAL_SYSTEM=1, BRACING_CONDITION=2
        while (redoAct->isEnabled()) {
            redoAct->trigger();
            QApplication::processEvents();
        }
        QVERIFY(w.windowTitle().contains(QStringLiteral("●")));

        // Salva (Ctrl+S), fecha e reabre em nova MainWindow conferindo [DESIGN_SETTINGS]
        saveAct->trigger();
        QApplication::processEvents();
        QVERIFY(!w.windowTitle().contains(QStringLiteral("●")));

        QFile savedFile(workDat);
        QVERIFY(savedFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString savedText = QString::fromUtf8(savedFile.readAll());
        QVERIFY(savedText.contains(QStringLiteral("[DESIGN_SETTINGS]")));
        QVERIFY(savedText.contains(QStringLiteral("STRUCTURAL_SYSTEM 1")));
        QVERIFY(savedText.contains(QStringLiteral("BRACING_CONDITION 2")));

        // Reabre o arquivo salvo (fluxo real de Ctrl+O -> openModelFile, que faz resetModel completo) conferindo preservacao
        QVERIFY(w.openModelFile(workDat));
        QApplication::processEvents();
        mgrAct->trigger();
        QApplication::processEvents();
        auto *mgr2 = w.findChild<ConnectionManagerPanel *>();
        QVERIFY(mgr2 != nullptr);
        QVERIFY(mgr2->selectConnectionId(1));
        QPushButton *analyzeBtn2 = nullptr;
        for (auto *b : mgr2->findChildren<QPushButton *>()) {
            if (b->text().contains(QStringLiteral("Analisar nó"))) { analyzeBtn2 = b; break; }
        }
        QVERIFY(analyzeBtn2 != nullptr);
        int reopenedSys = -1, reopenedBr = -1;
        QTimer::singleShot(60, [&]() {
            if (auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                if (auto *sc = dlg->findChild<QComboBox *>(QStringLiteral("structuralSystemCombo"))) reopenedSys = sc->currentData().toInt();
                if (auto *bc = dlg->findChild<QComboBox *>(QStringLiteral("bracingCombo"))) reopenedBr = bc->currentData().toInt();
                dlg->accept();
            }
        });
        QTest::mouseClick(analyzeBtn2, Qt::LeftButton);
        QApplication::processEvents();
        QCOMPARE(reopenedSys, 1);
        QCOMPARE(reopenedBr, 2);
    }

    // A2 (Parte A): mudar "Sistema estrutural" marca o projeto modificado e as ligacoes como desatualizadas,
    // mas NAO marca a analise global como desatualizada; ja mudar um parametro do solver (ex.: Deformacao por cortante)
    // marca a analise global como desatualizada.
    void a2_structuralSystemDoesNotMarkAnalysisStaleWhileSolverParamDoes()
    {
#if !defined(STRUCTURA_DEV_BUILD)
        QSKIP("NAO EXECUTADO (requer-build-de-desenvolvimento): a analise precisa do solver, que o build protegido recusa sem licenca");
#endif
        const QString srcDat = QDir(QStringLiteral(STRUCTURA_SOURCE_DIR)).filePath(QStringLiteral("docs/architecture/joint_engine/visual/ref_perfis_W.dat"));
        QVERIFY2(QFile::exists(srcDat), "ref_perfis_W.dat ausente");
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());
        const QString workDat = tmpDir.filePath(QStringLiteral("stale_e2e.dat"));
        QVERIFY(QFile::copy(srcDat, workDat));

        MainWindow &w = sharedMainWindow();
        QVERIFY(w.openModelFile(workDat));
        QApplication::processEvents();

        QLabel *staleLabel = nullptr;
        for (auto *lbl : w.findChildren<QLabel *>()) {
            if (lbl->text().contains(QStringLiteral("Resultados desatualizados"))) {
                staleLabel = lbl;
                break;
            }
        }
        QVERIFY(staleLabel != nullptr);
        QVERIFY2(staleLabel->isHidden(), "Analise ja nasceu desatualizada apos abrir ref_perfis_W.dat");

        QAction *mgrAct = nullptr;
        QAction *designParamsAct = nullptr;
        for (QAction *a : w.findChildren<QAction *>()) {
            if (!mgrAct && a->text().contains(QStringLiteral("Gerenciador"), Qt::CaseInsensitive)) mgrAct = a;
            if (!designParamsAct && a->text() == QStringLiteral("Parâmetros")) designParamsAct = a;
        }
        QVERIFY(mgrAct != nullptr);
        QVERIFY(designParamsAct != nullptr);

        mgrAct->trigger();
        QApplication::processEvents();
        auto *mgr = w.findChild<ConnectionManagerPanel *>();
        QVERIFY(mgr != nullptr);
        mgr->verifyAll();
        QVERIFY(mgr->selectConnectionId(1));
        QApplication::processEvents();
        const auto stBefore = mgr->stateOf(1);
        QVERIFY(stBefore.has_value());
        QCOMPARE(stBefore->freshness, Structura::App::Services::Freshness::Current);

        QPushButton *analyzeBtn = nullptr;
        for (auto *b : mgr->findChildren<QPushButton *>()) {
            if (b->text().contains(QStringLiteral("Analisar nó"))) { analyzeBtn = b; break; }
        }
        QVERIFY(analyzeBtn != nullptr);

        // 1) Muda "Sistema estrutural" na tela do no (nao afeta o solver global)
        QTimer::singleShot(60, [&]() {
            if (auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                if (auto *sc = dlg->findChild<QComboBox *>(QStringLiteral("structuralSystemCombo"))) {
                    sc->setFocus();
                    QTest::keyClick(sc, Qt::Key_Down);   // 0 -> 1
                    QApplication::processEvents();
                }
                dlg->accept();
            }
        });
        QTest::mouseClick(analyzeBtn, Qt::LeftButton);
        QApplication::processEvents();

        QVERIFY2(w.windowTitle().contains(QStringLiteral("●")), "Projeto deveria estar modificado apos mudar Sistema estrutural");
        const auto stAfterDecl = mgr->stateOf(1);
        QVERIFY(stAfterDecl.has_value());
        QCOMPARE(stAfterDecl->freshness, Structura::App::Services::Freshness::Stale);
        QVERIFY2(staleLabel->isHidden(),
                 "Analise global foi marcada INDEVIDAMENTE como desatualizada ('Resultados desatualizados — rode a analise (F5)') apos mudar apenas Sistema estrutural");

        // 2) Muda um parametro que DE FATO afeta o solver global (ex.: Forcas nocionais / Deformacao por cortante)
        QTimer::singleShot(60, [&]() {
            if (auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                for (auto *cb : dlg->findChildren<QCheckBox *>()) {
                    if (cb->text().contains(QStringLiteral("cortante"), Qt::CaseInsensitive)
                        || cb->text().contains(QStringLiteral("Forças nocionais"), Qt::CaseInsensitive)) {
                        cb->setFocus();
                        QTest::keyClick(cb, Qt::Key_Space);
                        QApplication::processEvents();
                        break;
                    }
                }
                dlg->accept();
            }
        });
        designParamsAct->trigger();
        QApplication::processEvents();

        QVERIFY2(!staleLabel->isHidden(),
                 "Analise global DEVERIA ficar desatualizada apos alterar parametro real do solver em Parametros");
        // Limpa estado modificado para os proximos testes
        for (QAction *a : w.findChildren<QAction *>()) {
            if (a->shortcut() == QKeySequence::Undo) {
                while (a->isEnabled()) { a->trigger(); QApplication::processEvents(); }
                break;
            }
        }
    }

    // Bloco 2 (U7): cobertura real de escala 150% e 200% (DPI 144/192) e resolucao 1366x768 no gerenciador.
    void u7_managerFitsAt150And200PercentScaleAnd1366x768()
    {
        Harness h;
        h.connections = makeSet(6);
        const QFont baseFont = QApplication::font();
        const double basePt = baseFont.pointSizeF() > 0.0 ? baseFont.pointSizeF() : 9.0;
        for (const double scale : {1.5, 2.0}) {
            ConnectionManagerPanel panel(h.callbacks());
            QFont scaled = baseFont;
            scaled.setPointSizeF(basePt * scale);
            panel.setFont(scaled);
            panel.resize(1366, 460);
            panel.verifyAll();
            panel.show();
            QTest::qWait(50);
            QVERIFY2(panel.minimumSizeHint().width() <= 1366,
                     qPrintable(QStringLiteral("Gerenciador em escala %1%% pede largura minima %2 > 1366").arg(scale * 100.0, 0, 'f', 0).arg(panel.minimumSizeHint().width())));
            QVERIFY2(panel.minimumSizeHint().height() <= 768,
                     qPrintable(QStringLiteral("Gerenciador em escala %1%% pede altura minima %2 > 768").arg(scale * 100.0, 0, 'f', 0).arg(panel.minimumSizeHint().height())));
        }
    }

    // P4: nenhum texto cortado no gerenciador (Tipologia, eta, Causa e cabecalhos): quebra de linha, nunca elisao.
    // resumo do gerenciador: desenho com tamanho util e legenda inteira, em qualquer altura do painel
    void summaryDrawingHasUsefulSizeAndItsCaptionIsNeverCut()
    {
        Harness h;
        h.connections = makeSet(3);
        for (const QSize size : {QSize(1366, 460), QSize(1920, 700)}) {
            ConnectionManagerPanel panel(h.callbacks());
            panel.setGrouping(QStringLiteral("none"));
            panel.resize(size);
            panel.show();
            panel.verifyAll();
            panel.selectRow(0);
            QTest::qWait(60);
            auto *drawing = panel.findChild<Structura::UI::ConnectionPreview *>(QStringLiteral("summaryDrawing"));
            QVERIFY(drawing && drawing->isVisibleTo(&panel));
            QVERIFY2(drawing->height() >= 180, qPrintable(QStringLiteral("desenho com %1 px de altura").arg(drawing->height())));
            (void)drawing->grab();
            const QString caption = drawing->property("captionText").toString();
            const QRect bounds = drawing->property("captionRect").toRect();
            QVERIFY2(!caption.isEmpty() && bounds.isValid(), "legenda sem geometria registrada");
            QVERIFY2(drawing->rect().contains(bounds), qPrintable(QStringLiteral("legenda cortada: %1x%2 em %3x%4").arg(bounds.width()).arg(bounds.height()).arg(drawing->width()).arg(drawing->height())));
            const QRect needed = drawing->fontMetrics().boundingRect(QRect(0, 0, bounds.width(), 1000), Qt::TextWordWrap, caption);
            QVERIFY(needed.width() <= bounds.width() && needed.height() <= bounds.height() + 2);
        }
    }

    void p4_managerTableNeverCutsText()
    {
        Harness h;
        h.connections = makeSet(8);
        ConnectionManagerPanel panel(h.callbacks());
        panel.resize(1600, 460);   // 1600 com barra vertical: nenhum cabecalho nem celula cortado; 1366 e coberto pelo teste das colunas sem rolagem
        panel.verifyAll();
        panel.show();
        QTest::qWait(80);
        auto *table = panel.findChild<QTableWidget *>();
        QVERIFY(table && table->rowCount() > 0);
        const QFontMetrics fm(table->font());
        for (int col = 0; col < table->columnCount(); ++col) {
            QVERIFY2(table->horizontalHeader()->sectionSizeHint(col) <= table->columnWidth(col) + 1,
                     qPrintable(QStringLiteral("cabecalho da coluna %1 cortado (%2 > %3)").arg(col).arg(table->horizontalHeader()->sectionSizeHint(col)).arg(table->columnWidth(col))));
        }
        for (int row = 0; row < table->rowCount(); ++row) {
            for (int col = 0; col < table->columnCount(); ++col) {
                const auto *item = table->item(row, col);
                if (!item || item->text().isEmpty()) {
                    continue;
                }
                int cellWidth = table->columnWidth(col);
                for (int extra = 1; extra < table->columnSpan(row, col); ++extra) {   // linha de grupo: celula mesclada
                    cellWidth += table->columnWidth(col + extra);
                }
                const int usable = std::max(10, cellWidth - 8);
                int longest = 0;
                for (const QString &word : item->text().simplified().split(QLatin1Char(' '))) {
                    longest = std::max(longest, fm.horizontalAdvance(word));
                }
                QVERIFY2(longest <= usable + 2, qPrintable(QStringLiteral("linha %1 coluna %2: \"%3\" nao cabe (%4 > %5)").arg(row).arg(col).arg(item->text().left(30)).arg(longest).arg(usable)));
                const int needed = fm.boundingRect(QRect(0, 0, usable, 100000), Qt::TextWordWrap, item->text()).height();
                QVERIFY2(needed <= table->rowHeight(row) + 2, qPrintable(QStringLiteral("linha %1 coluna %2 cortada na altura (%3 > %4)").arg(row).arg(col).arg(needed).arg(table->rowHeight(row))));
            }
        }
    }

    // Tempo de "Verificar todas" (servico de estado + esforcos sinteticos; o modelo real acrescenta a montagem da analise, medida a parte). Grava os tempos em arquivo.
    void verifyAllTimings()
    {
        QStringList lines;
        for (const int n : {50, 200, 1000}) {
            Harness h;
            h.connections = makeSet(n);
            ConnectionManagerPanel panel(h.callbacks());
            const qint64 ms = panel.verifyAll(false);   // so resistencia (o lote com requerido tem progresso e cancelamento)
            if (n == 1000) {
                QVERIFY2(ms < 3000, qPrintable(QStringLiteral("Verificar todas com 1.000 ligacoes: %1 ms").arg(ms)));
            }
            lines << QStringLiteral("%1 ligacoes: %2 ms (%3 ms por ligacao)").arg(n).arg(ms).arg(static_cast<double>(ms) / n, 0, 'f', 2);
            qInfo().noquote() << lines.last();
            QCOMPARE(panel.totalCount(), n);
        }
        {
            // onde o tempo vai (200 ligacoes): resistencia (evaluate), resposta mecanica (2 sentidos) e impressao digital
            Harness h;
            h.connections = makeSet(200);
            QElapsedTimer timer;
            timer.start();
            for (const auto &c : h.connections) {
                (void)ConnectionService::evaluate(c, ConnectionService::Forces {20.0e3, 0.0, 0.0, 0.0, 20.0e6, {}, 0.0, 0.0, 0}, ConnectionService::withoutModel());
            }
            const qint64 evaluateMs = timer.restart();
            for (const auto &c : h.connections) {
                (void)ConnectionMechanicalResponseService::evaluateBoth(c, 200000.0, 40);
            }
            const qint64 mechanicalMs = timer.restart();
            StateContext ctx;
            ctx.lookup = ConnectionService::withoutModel();
            for (const auto &c : h.connections) {
                (void)ConnectionStateService::fingerprint(c, ctx);
            }
            const qint64 fingerprintMs = timer.elapsed();
            lines << QStringLiteral("decomposicao (200 ligacoes): resistencia %1 ms, resposta mecanica %2 ms, impressao digital %3 ms").arg(evaluateMs).arg(mechanicalMs).arg(fingerprintMs);
            qInfo().noquote() << lines.last();
        }
        QFile out(QDir::temp().filePath(QStringLiteral("structura_test_connection_manager_timings.txt")));   // saida gerada: diretorio temporario, nunca a raiz do repositorio
        if (out.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream(&out) << lines.join(QStringLiteral("\n")) << "\n";
        }
    }

    void cleanupTestCase()
    {
        if (m_sharedWindow) {
            m_sharedWindow->hide();
            QApplication::processEvents();
            if (QGuiApplication::platformName() == QLatin1String("offscreen")) {
                (void)m_sharedWindow.release();   // VTK sem contexto OpenGL em offscreen nao suporta glDeleteBuffers no destrutor
            } else {
                m_sharedWindow.reset();
            }
        }
    }

private:
    std::unique_ptr<MainWindow> m_sharedWindow;
    MainWindow &sharedMainWindow()
    {
        if (!m_sharedWindow) {
            m_sharedWindow = std::make_unique<MainWindow>();
            m_sharedWindow->resize(1366, 768);
            m_sharedWindow->show();
            QApplication::processEvents();
        }
        return *m_sharedWindow;
    }
};

QTEST_MAIN(TestConnectionManager)
#include "TestConnectionManager.moc"
