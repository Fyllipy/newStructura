// Regressao dos defeitos funcionais F1-F6 da auditoria de UI/UX do modulo de ligacoes
// (docs/architecture/joint_engine/ux_audit/RELATORIO_AUDITORIA_UI_UX.md, secao 6). Um grupo de slots por defeito.
#include "app/services/ConnectionService.h"
#include "ui/NodeConnectionsDialog.h"
#include "ui/PendingConnectionRequest.h"

#include <QApplication>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QtTest>

#include <memory>

using namespace Structura::App::Services;
using Structura::App::ProjectData::NodeConnection;
using Structura::UI::NodeConnectionsDialog;
using Structura::UI::PendingConnectionRequest;

namespace {

ConnectionService::BeamInfo ipe300()
{
    ConnectionService::BeamInfo b;
    b.name = "IPE300";
    b.family = "W Laminado";
    b.geometry = {{"d", 300.0}, {"bf", 150.0}, {"tw", 7.1}, {"tf", 10.7}};
    b.depth = 300.0;
    b.bf = 150.0;
    b.tw = 7.1;
    b.tf = 10.7;
    return b;
}

ConnectionService::Forces someForces()
{
    ConnectionService::Forces f;
    f.shear = 20.0e3;
    f.moment = 20.0e6;
    return f;
}

/// Dialogo com callbacks minimos: `create` devolve a ligacao pedida (id 1; o dialogo renumera), `forces` devolve esforcos fixos.
std::unique_ptr<NodeConnectionsDialog> openDialog(const QVector<NodeConnection> &initial, std::function<NodeConnection(int)> create = {})
{
    NodeConnectionsDialog::Callbacks cb;
    cb.forces = [](const NodeConnection &, const QVector<NodeConnection> &) { return std::optional<ConnectionService::Forces>(someForces()); };
    cb.create = std::move(create);
    auto dlg = std::make_unique<NodeConnectionsDialog>(initial, cb);
    dlg->resize(1400, 900);
    dlg->show();
    QApplication::processEvents();
    return dlg;
}

bool anyLabelContains(QWidget *w, const QString &text)
{
    for (auto *l : w->findChildren<QLabel *>()) {
        if (l->text().contains(text)) {
            return true;
        }
    }
    return false;
}

} // namespace

class TestConnectionUiDefects : public QObject
{
    Q_OBJECT
private slots:
    // ------------------------------------------------------------------------------------------------------- F4
    // A chapa de cisalhamento e o tipo 0. O gatilho `type > 0` a tratava como "nenhum pedido" e abria o configurador vazio.
    void f4_shearTabRequestIsAValidPendingRequest()
    {
        const PendingConnectionRequest none;
        QVERIFY(!none.startsNewConnection());
        const auto shearTab = PendingConnectionRequest::make(10, 14, 18, NodeConnection::kShearTab);
        QCOMPARE(shearTab.type, 0);
        QVERIFY(shearTab.startsNewConnection());
        const auto endPlate = PendingConnectionRequest::make(10, 14, 18, NodeConnection::kEndPlate);
        QVERIFY(endPlate.startsNewConnection());
    }

    void f4_startingAShearTabCreatesAConnectionWithItsForm()
    {
        auto create = [](int type) {
            NodeConnection c = ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
            c.id = 1;
            c.nodeId = 10;
            c.memberId = 14;
            return c;
        };
        auto dlg = openDialog({}, create);
        dlg->startNewConnection(NodeConnection::kShearTab);
        QApplication::processEvents();
        QCOMPARE(dlg->connections().size(), 1);
        QCOMPARE(dlg->connections().first().type, NodeConnection::kShearTab);
        QVERIFY(anyLabelContains(dlg.get(), ConnectionService::typeName(NodeConnection::kShearTab)));
        QVERIFY(!dlg->findChildren<QDoubleSpinBox *>().isEmpty());   // o formulario existe (antes: configurador vazio)
    }
};

QTEST_MAIN(TestConnectionUiDefects)
#include "TestConnectionUiDefects.moc"
