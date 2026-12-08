// Agrupamento das ligacoes por METODO (decisao do dono): seletor de tipologias e gerenciador. So interface e texto: nenhum calculo.
#include "app/services/ConnectionService.h"
#include "app/services/TypologyCapabilityService.h"
#include "ui/ConnectionManagerPanel.h"
#include "ui/TypologySelectionDialog.h"

#include <QLabel>
#include <QMap>
#include <QSet>
#include <QTableWidget>
#include <QtTest/QtTest>

using Structura::App::ProjectData::NodeConnection;
using Structura::App::Services::ConnectionService;
using Structura::App::Services::TypologyCapabilityService;
using Structura::UI::ConnectionManagerPanel;
using Structura::UI::TypologySelectionDialog;

namespace {

const QString kMechanicalTitle = QStringLiteral("Modelo mecânico completo (resistência, rigidez e curva M–θ)");
const QString kAnalyticalTitle = QStringLiteral("Verificação analítica (NBR e normas de referência)");
const QString kNumericalTitle = QStringLiteral("Análise numérica (CBFEM)");
const QString kBaseNote = QStringLiteral("rigidez inicial apenas (sem tração)");

struct SelectorGroups {
    QStringList titles;                     ///< cabecalhos, na ordem
    QMap<QString, QSet<int>> typesByTitle;
};

SelectorGroups readSelector(const TypologySelectionDialog &dlg)
{
    SelectorGroups out;
    for (int r = 0; r < dlg.table()->rowCount(); ++r) {
        const auto *item = dlg.table()->item(r, 0);
        if (!(item->flags() & Qt::ItemIsSelectable)) {
            out.titles << item->text();
        } else if (!out.titles.isEmpty()) {
            out.typesByTitle[out.titles.last()].insert(item->data(Qt::UserRole).toInt());
        }
    }
    return out;
}

/// Restaura os registros de liberacao mesmo se a verificacao falhar no meio.
struct FlagsGuard {
    std::map<std::string, bool> mechanical {TypologyCapabilityService::mechanicalFamilyFlags()};
    std::map<std::string, bool> numerical {TypologyCapabilityService::numericalFamilyFlags()};
    ~FlagsGuard()
    {
        TypologyCapabilityService::mechanicalFamilyFlags() = mechanical;
        TypologyCapabilityService::numericalFamilyFlags() = numerical;
    }
};

NodeConnection connectionOf(int type, int id)
{
    ConnectionService::BeamInfo beam;
    beam.family = QStringLiteral("W Laminado");
    beam.depth = 310.0;
    beam.bf = 165.0;
    beam.tf = 9.7;
    beam.tw = 5.8;
    NodeConnection c = ConnectionService::makeDefault(type, beam, 250.0, 400.0);
    c.id = id;
    c.nodeId = 10 + id;
    c.memberId = 100 + id;
    return c;
}

ConnectionManagerPanel::Callbacks callbacksFor(const QVector<NodeConnection> &connections)
{
    ConnectionManagerPanel::Callbacks cb;
    cb.connections = [connections]() { return connections; };
    return cb;
}

int rowOfConnection(ConnectionManagerPanel &panel, int connectionId)
{
    for (int row = 0; row < panel.tableRowCount(); ++row) {
        if (!panel.isGroupRow(row) && panel.cellText(row, 1) == QString::number(10 + connectionId)) {
            return row;
        }
    }
    return -1;
}

const QSet<int> kMechanicalToday {4, 7, 135, 144, 145, 146, 147, 172, 173};

} // namespace

class TestConnectionMethodGroups final : public QObject
{
    Q_OBJECT

private slots:
    void selectorGroupsByMethodAndHidesTheEmptyNumericalGroup()
    {
        TypologySelectionDialog dlg;
        const SelectorGroups g = readSelector(dlg);
        QCOMPARE(g.titles, (QStringList {kMechanicalTitle, kAnalyticalTitle}));
        QCOMPARE(g.typesByTitle.value(kMechanicalTitle), kMechanicalToday);
        const int total = static_cast<int>(TypologyCapabilityService::list().size());
        QCOMPARE(g.typesByTitle.value(kAnalyticalTitle).size(), total - kMechanicalToday.size());
    }

    void selectorHasNoStiffnessColumn()
    {
        TypologySelectionDialog dlg;
        QCOMPARE(dlg.table()->columnCount(), 2);
        QCOMPARE(dlg.table()->horizontalHeaderItem(0)->text(), QStringLiteral("Tipologia"));
        QCOMPARE(dlg.table()->horizontalHeaderItem(1)->text(), QStringLiteral("Resistência"));
    }

    void releasingAFamilyMovesItsTypologiesToTheMechanicalGroup()
    {
        const FlagsGuard guard;
        TypologyCapabilityService::mechanicalFamilyFlags()["cisalhamento"] = true;
        TypologySelectionDialog dlg;
        const SelectorGroups g = readSelector(dlg);
        QVERIFY(g.typesByTitle.value(kMechanicalTitle).contains(101));
        QVERIFY(!g.typesByTitle.value(kAnalyticalTitle).contains(101));
        QVERIFY(g.typesByTitle.value(kAnalyticalTitle).contains(121));   // outra familia: nao muda
    }

    // decisao do dono (G0): a analise numerica e um bloco COMPLEMENTAR da ficha; a tipologia continua no grupo 2.
    // O grupo 3 fica reservado a ligacoes que so existam numericamente (nenhuma hoje).
    void releasingTheNumericalBlockNeverMovesATypologyOutOfItsGroup()
    {
        const FlagsGuard guard;
        for (const auto &flag : TypologyCapabilityService::numericalFamilyFlags()) {
            QVERIFY2(!flag.second, flag.first.c_str());   // nenhuma liberada de fabrica
        }
        for (auto &flag : TypologyCapabilityService::numericalFamilyFlags()) {
            flag.second = true;
        }
        TypologySelectionDialog dlg;
        const SelectorGroups g = readSelector(dlg);
        QCOMPARE(g.titles, (QStringList {kMechanicalTitle, kAnalyticalTitle}));
        QVERIFY(g.typesByTitle.value(kAnalyticalTitle).contains(143));
        QVERIFY(g.typesByTitle.value(kAnalyticalTitle).contains(121));
        QVERIFY(g.typesByTitle.value(kMechanicalTitle).contains(7));
    }

    void descriptionSaysExactlyWhatEachTypologyDelivers()
    {
        TypologySelectionDialog dlg;
        auto delivers = [&dlg](int type) {
            const bool selected = dlg.selectTypology(type);
            const auto *label = dlg.findChild<QLabel *>(QStringLiteral("typologyDelivers"));
            return selected && label && !label->isHidden() ? label->text() : QString();
        };
        for (const int base : {4, 172, 173}) {
            const QString text = delivers(base);
            QVERIFY2(text.contains(kBaseNote), qPrintable(QStringLiteral("%1: %2").arg(base).arg(text)));
            QVERIFY2(text.contains(QStringLiteral("sem curva M–θ")), qPrintable(text));
            QVERIFY2(text.contains(QStringLiteral("A resistência com tração nos chumbadores continua não liberada")), qPrintable(text));
        }
        const QString full = delivers(NodeConnection::kEndPlate);
        QVERIFY2(full.contains(QStringLiteral("curva M–θ")) && full.contains(QStringLiteral("classificação")), qPrintable(full));
        QVERIFY2(!full.contains(kBaseNote), qPrintable(full));
        const QString analytical = delivers(101);
        QVERIFY2(analytical.contains(QStringLiteral("resistência")) && analytical.contains(QStringLiteral("Não entrega rigidez, curva M–θ nem classificação")), qPrintable(analytical));
    }

    void managerGroupsByMethodByDefault()
    {
        const QVector<NodeConnection> connections {connectionOf(NodeConnection::kShearTab, 1), connectionOf(NodeConnection::kEndPlate, 2)};
        ConnectionManagerPanel panel(callbacksFor(connections));
        QCOMPARE(panel.tableRowCount(), 4);
        QVERIFY(panel.isGroupRow(0));
        QVERIFY2(panel.cellText(0, 0).contains(kMechanicalTitle), qPrintable(panel.cellText(0, 0)));
        QCOMPARE(panel.cellText(1, 1), QStringLiteral("12"));   // a rigida (id 2) no primeiro grupo
        QVERIFY(panel.isGroupRow(2));
        QVERIFY2(panel.cellText(2, 0).contains(kAnalyticalTitle), qPrintable(panel.cellText(2, 0)));
        QCOMPARE(panel.cellText(3, 1), QStringLiteral("11"));
    }

    void previousAndNextFollowTheDisplayedMethodOrder()
    {
        const QVector<NodeConnection> connections {connectionOf(NodeConnection::kShearTab, 1), connectionOf(NodeConnection::kEndPlate, 2)};
        ConnectionManagerPanel panel(callbacksFor(connections));
        QCOMPARE(panel.neighbourOf(2, 1), 1);    // a rigida aparece primeiro (grupo do modelo mecanico)
        QCOMPARE(panel.neighbourOf(1, -1), 2);
        QCOMPARE(panel.neighbourOf(1, 1), 0);
    }

    // a linha de grupo e uma celula mesclada: o titulo longo nao pode alargar a coluna ID nem esticar a altura da linha
    void groupTitleRowDoesNotDistortColumnsOrRowHeight()
    {
        QVector<NodeConnection> connections;
        for (int i = 1; i <= 8; ++i) {
            connections << connectionOf(i % 2 ? NodeConnection::kShearTab : NodeConnection::kEndPlate, i);
        }
        for (const int width : {1366, 1600}) {
            ConnectionManagerPanel flat(callbacksFor(connections));
            flat.setGrouping(QStringLiteral("none"));
            ConnectionManagerPanel grouped(callbacksFor(connections));
            for (auto *panel : {&flat, &grouped}) {
                panel->resize(width, 460);
                panel->show();
            }
            QTest::qWait(80);
            for (const bool verified : {false, true}) {
                if (verified) {
                    flat.verifyAll();
                    grouped.verifyAll();
                    QTest::qWait(80);
                }
                auto *a = flat.findChild<QTableWidget *>();
                auto *b = grouped.findChild<QTableWidget *>();
                const QByteArray where = QStringLiteral("%1 px, verificado=%2: ID %3 contra %4, linha de grupo %5").arg(width).arg(verified)
                                             .arg(b->columnWidth(0)).arg(a->columnWidth(0)).arg(b->rowHeight(0)).toUtf8();
                QVERIFY2(b->columnWidth(0) == a->columnWidth(0), where.constData());
                QVERIFY2(b->rowHeight(0) <= 2 * b->fontMetrics().height() + 12, where.constData());
            }
        }
    }

    void managerHidesMechanicalCellsOnAnalyticalRows()
    {
        const QVector<NodeConnection> connections {connectionOf(NodeConnection::kShearTab, 1), connectionOf(NodeConnection::kEndPlate, 2)};
        ConnectionManagerPanel panel(callbacksFor(connections));
        panel.verifyAll();
        const int analytical = rowOfConnection(panel, 1);
        const int mechanical = rowOfConnection(panel, 2);
        QVERIFY(analytical >= 0 && mechanical >= 0);
        QCOMPARE(panel.cellText(analytical, 6), QString());
        QCOMPARE(panel.cellText(analytical, 7), QString());
        QVERIFY(!panel.cellText(mechanical, 6).isEmpty());
        QVERIFY(!panel.cellText(mechanical, 7).isEmpty());
    }

    void managerDescriptionSaysWhatTheSelectedConnectionDelivers()
    {
        const QVector<NodeConnection> connections {connectionOf(NodeConnection::kShearTab, 1), connectionOf(NodeConnection::kBasePlate, 2)};
        ConnectionManagerPanel panel(callbacksFor(connections));
        auto *label = panel.findChild<QLabel *>(QStringLiteral("summaryDelivers"));
        QVERIFY(label);
        panel.selectRow(rowOfConnection(panel, 1));
        QVERIFY2(label->text().contains(QStringLiteral("Não entrega rigidez, curva M–θ nem classificação")), qPrintable(label->text()));
        panel.selectRow(rowOfConnection(panel, 2));
        QVERIFY2(label->text().contains(kBaseNote), qPrintable(label->text()));
    }
};

QTEST_MAIN(TestConnectionMethodGroups)
#include "TestConnectionMethodGroups.moc"
