// C3 (Proposta C): gerenciador de ligacoes (somente leitura): estados do C0, filtros, "ir para", lote "Usar as dimensoes do modelo" e tempo de "Verificar todas"
// com 50, 200 e 1.000 ligacoes. Tambem confere o layout nas resolucoes 1600x900 e 1366x768.
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"
#include "ui/ConnectionManagerPanel.h"

#include <QApplication>
#include <QClipboard>
#include <QElapsedTimer>
#include <QFile>
#include <QFontMetrics>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QTemporaryDir>
#include <QTableWidget>
#include <QTextStream>
#include <QtTest/QtTest>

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
    int lastSheetId {0};
    bool lastSheetEdit {false};
    int selectedNode {0};
    QPair<int, int> lastProgress {0, 0};
    int cancelAfter {0};
    QList<int> appliedTo;
    int copyCount {0};
    int createCount {0};
    QVector<NodeConnection> deleted;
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
            connections.append(deleted.takeLast());   // mesmo id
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
            QVERIFY(!panel.cellText(row, 7).isEmpty());   // coluna "Ao requerido" separada
            QVERIFY(!panel.cellText(row, 6).isEmpty());   // resposta mecanica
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

    void filtersByStateAndByTypologyMatchTheData()
    {
        Harness h;
        h.connections = makeSet(40);
        ConnectionManagerPanel panel(h.callbacks());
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
        QFile out(QStringLiteral("connection_batch_timings.txt"));
        if (out.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream(&out) << lines.join(QChar(10)) << QChar(10);
        }
        QVERIFY2(verifyMs < 2000, "o lote de resistencia de 1.000 ligacoes deve ficar abaixo de 2 s");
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

    void a1_summaryPanelFollowsTheSelectionAndShowsTheCause()
    {
        Harness h;
        h.connections = makeSet(8);
        ConnectionManagerPanel panel(h.callbacks());
        panel.verifyAll();
        QVERIFY(!panel.summaryCanOpenSheet());
        panel.selectRow(0);
        QVERIFY2(panel.summaryTitle().contains(QStringLiteral("Ligação %1").arg(h.connections.first().id)), qPrintable(panel.summaryTitle()));
        QVERIFY(!panel.summaryState().isEmpty());
        // ajuste 3: bloco "Estado" como no mockup 01
        const QString block = panel.summaryStateBlock();
        for (const QString &label : {QStringLiteral("Resistência:"), QStringLiteral("Resposta mecânica:"), QStringLiteral("Classificação:"), QStringLiteral("Ao requerido:")}) {
            QVERIFY2(block.contains(label), qPrintable(block));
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
        QVERIFY(many.preferredHeight() > few.preferredHeight());
        QVERIFY(few.preferredHeight() > 150);
    }

    // P4: nenhum texto cortado no gerenciador (Tipologia, eta, Causa e cabecalhos): quebra de linha, nunca elisao.
    void p4_managerTableNeverCutsText()
    {
        Harness h;
        h.connections = makeSet(8);
        ConnectionManagerPanel panel(h.callbacks());
        panel.resize(1600, 460);   // largura folgada: o teste e de texto cortado; 1366 e coberto pelo teste das colunas sem rolagem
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
                const int usable = std::max(10, table->columnWidth(col) - 8);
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
        QFile out(QStringLiteral("connection_manager_timings.txt"));
        if (out.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream(&out) << lines.join(QStringLiteral("\n")) << "\n";
        }
    }
};

QTEST_MAIN(TestConnectionManager)
#include "TestConnectionManager.moc"
