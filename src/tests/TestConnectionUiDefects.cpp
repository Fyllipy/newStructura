// Regressao dos defeitos funcionais F1-F6 da auditoria de UI/UX do modulo de ligacoes
// (docs/architecture/joint_engine/ux_audit/RELATORIO_AUDITORIA_UI_UX.md, secao 6). Um grupo de slots por defeito.
#include "app/services/ConnectionService.h"
#include "ui/NodeConnectionsDialog.h"
#include "ui/PendingConnectionRequest.h"

#include <QApplication>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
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

    // ------------------------------------------------------------------------------------------------------- F2
    // Substituir a unica ligacao do dialogo por outra tipologia deixava cabecalho e formulario da anterior e gravava seus valores na nova
    // (a linha selecionada nao muda, entao selectRow() nao era disparado). O resultado precisa ser o mesmo de criar a nova do zero.
    void f2_replacingTheOnlyConnectionEqualsCreatingItFromScratch()
    {
        auto makeCreate = [](int type) {
            return [type](int) {
                NodeConnection c = ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
                c.id = 1;
                c.nodeId = 10;
                c.memberId = 14;
                return c;
            };
        };
        // referencia: criar a ligacao do tipo B em um dialogo vazio
        auto fresh = openDialog({}, makeCreate(NodeConnection::kEndPlate));
        fresh->startNewConnection(NodeConnection::kEndPlate);
        QApplication::processEvents();
        QCOMPARE(fresh->connections().size(), 1);
        const NodeConnection expected = fresh->connections().first();

        // substituicao: ja existe uma chapa de cisalhamento no mesmo no/viga; o usuario escolhe a chapa de extremidade e confirma "Substituir?"
        NodeConnection old = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        old.id = 7;
        old.nodeId = 10;
        old.memberId = 14;
        auto replaced = openDialog({old}, makeCreate(NodeConnection::kEndPlate));
        QTimer answerYes;
        answerYes.setInterval(20);
        connect(&answerYes, &QTimer::timeout, &answerYes, []() {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                if (auto *yes = box->button(QMessageBox::Yes)) {
                    yes->click();
                }
            }
        });
        answerYes.start();
        replaced->startNewConnection(NodeConnection::kEndPlate);
        answerYes.stop();
        QApplication::processEvents();

        QCOMPARE(replaced->connections().size(), 1);
        const NodeConnection got = replaced->connections().first();
        QCOMPARE(got.type, NodeConnection::kEndPlate);
        QVERIFY(anyLabelContains(replaced.get(), ConnectionService::typeName(NodeConnection::kEndPlate)));
        QVERIFY(!anyLabelContains(replaced.get(), ConnectionService::typeName(NodeConnection::kShearTab)));
        // nenhum valor da tipologia anterior foi gravado na nova: mesmas chaves e mesmos valores da criacao do zero
        QCOMPARE(got.values.keys(), expected.values.keys());
        for (auto it = expected.values.constBegin(); it != expected.values.constEnd(); ++it) {
            QVERIFY2(qFuzzyCompare(1.0 + got.values.value(it.key()), 1.0 + it.value()), qPrintable(it.key()));
        }
    }

    // o mesmo vale quando a ligacao substituida nao e a unica: a nova ocupa a ultima linha
    void f2_replacingOneOfSeveralKeepsTheOthersUntouched()
    {
        auto create = [](int type) {
            NodeConnection c = ConnectionService::makeDefault(type, ipe300(), 250.0, 400.0);
            c.id = 1;
            c.nodeId = 10;
            c.memberId = 14;
            return c;
        };
        NodeConnection a = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        a.id = 1;
        a.nodeId = 10;
        a.memberId = 14;
        NodeConnection b = ConnectionService::makeDefault(NodeConnection::kShearTab, ipe300(), 250.0, 400.0);
        b.id = 2;
        b.nodeId = 11;
        b.memberId = 15;
        b.values["plateT"] = 12.5;   // valor reconhecivel
        auto dlg = openDialog({a, b}, create);
        QTimer answerYes;
        answerYes.setInterval(20);
        connect(&answerYes, &QTimer::timeout, &answerYes, []() {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                if (auto *yes = box->button(QMessageBox::Yes)) {
                    yes->click();
                }
            }
        });
        answerYes.start();
        dlg->startNewConnection(NodeConnection::kEndPlate);   // substitui a do no 10 / viga 14
        answerYes.stop();
        QApplication::processEvents();
        QCOMPARE(dlg->connections().size(), 2);
        bool foundB = false;
        for (const auto &c : dlg->connections()) {
            if (c.nodeId == 11) {
                foundB = true;
                QCOMPARE(c.type, NodeConnection::kShearTab);
                QCOMPARE(c.values.value("plateT"), 12.5);
            } else {
                QCOMPARE(c.type, NodeConnection::kEndPlate);
            }
        }
        QVERIFY(foundB);
    }
};

QTEST_MAIN(TestConnectionUiDefects)
#include "TestConnectionUiDefects.moc"
