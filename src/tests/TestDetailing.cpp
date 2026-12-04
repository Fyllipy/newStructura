// Detalhamento para fabricacao (IM-20): contagem de parafusos, furos, cordoes e pecas por tipologia (0, 1, 152, 7, 147).
#include <QtTest/QtTest>

#include "app/services/ConnectionCatalog.h"
#include "app/services/ConnectionService.h"
#include "app/services/DstvExporter.h"
#include "app/services/FabricationModel.h"

using namespace Structura::App::Services;
using NC = Structura::App::ProjectData::NodeConnection;

namespace {

ConnectionService::BeamInfo beam()
{
    ConnectionService::BeamInfo b;
    b.name = "W 310 x 38,7";
    b.family = "W Laminado";
    b.depth = 310.0;
    b.bf = 165.0;
    b.tf = 9.7;
    b.tw = 5.8;
    b.geometry = {{"d", 310.0}, {"bf", 165.0}, {"tw", 5.8}, {"tf", 9.7}, {"r", 10.0}};
    b.area = 4900.0;
    b.fy = 345.0;
    b.fu = 450.0;
    return b;
}

NC make(int type)
{
    NC c = ConnectionService::makeDefault(type, beam(), 250.0, 400.0);
    c.id = 1;
    if (type == NC::kShearTab || type == NC::kDoubleAngle || type == 152) {
        c.values["rows"] = 3.0;
        c.values["pitch"] = 70.0;
        c.values["edgeV"] = 35.0;
        c.values["db"] = 20.0;
    }
    return c;
}

int boltsOnAxis(const FabAssembly &f, int axis)
{
    int n = 0;
    for (const auto &b : f.bolts) {
        n += b.axis == axis ? b.quantity : 0;
    }
    return n;
}

QVector<FabPart> platesOnAxis(const FabAssembly &f, int axis)
{
    QVector<FabPart> out;
    for (const auto &p : f.plateInstances) {
        if (p.thicknessAxis == axis) {
            out.append(p);
        }
    }
    return out;
}

int boLines(const FabPart &p)
{
    const QString nc1 = DstvExporter::plateToNc1(p, "X", "A36", {});
    return nc1.count(QRegularExpression(QStringLiteral("\n  v [0-9.]+ [0-9.]+ 22\.00")));
}

int beads(const FabAssembly &f)
{
    int n = 0;
    for (const auto &w : f.welds) {
        n += w.quantity;
    }
    return n;
}

double weldLength(const FabAssembly &f)
{
    double s = 0.0;
    for (const auto &w : f.welds) {
        s += w.totalLength;
    }
    return s;
}

} // namespace

class TestDetailing : public QObject
{
    Q_OBJECT
private slots:
    void c1_doubleAngleHasTheSupportBolts_data()
    {
        QTest::addColumn<int>("type");
        QTest::newRow("cantoneira dupla (1)") << static_cast<int>(NC::kDoubleAngle);
        QTest::newRow("apelido 152") << 152;
    }

    void c1_doubleAngleHasTheSupportBolts()
    {
        QFETCH(int, type);
        const NC c = make(type);
        const auto fab = FabricationModel::fromConnection(c);
        QCOMPARE(boltsOnAxis(fab, 0), 6);   // 2 abas x 3 parafusos no apoio
        const auto support = platesOnAxis(fab, 0);
        QCOMPARE(support.size(), 2);
        const double gs = c.values.value("gaugeSupport"), se = c.values.value("supEdge");
        for (const auto &p : support) {
            QCOMPARE(p.holes.size(), size_t(3));
            QCOMPARE(boLines(p), 3);
            QVERIFY(std::abs(p.height - (gs + se)) < 1e-9);   // a aba vai do dorso da cantoneira ate a borda
            for (const auto &h : p.holes) {
                // linha de furos a gaugeSupport do dorso (e a supEdge da borda livre), nos dois lados
                QVERIFY2(std::abs(h.b - gs) < 1e-9 || std::abs(h.b - se) < 1e-9, qPrintable(QString::number(h.b)));
            }
        }
    }

    void c2_doubleAngleWebBoltsAreNotDuplicated_data() { c1_doubleAngleHasTheSupportBolts_data(); }

    void c2_doubleAngleWebBoltsAreNotDuplicated()
    {
        QFETCH(int, type);
        const auto fab = FabricationModel::fromConnection(make(type));
        QCOMPARE(boltsOnAxis(fab, 2), 3);   // um parafuso por fileira atravessa as duas cantoneiras e a alma
        const auto web = platesOnAxis(fab, 2);
        QCOMPARE(web.size(), 2);
        for (const auto &p : web) {
            QCOMPARE(p.holes.size(), size_t(3));
            QCOMPARE(boLines(p), 3);
        }
        int bolts = 0;
        for (const auto &b : fab.bolts) {
            bolts += b.quantity;
            for (std::size_t i = 0; i < b.positions.size(); ++i) {
                for (std::size_t j = i + 1; j < b.positions.size(); ++j) {
                    QVERIFY2(b.positions[i] != b.positions[j], "dois parafusos na mesma posicao");
                }
            }
        }
        QCOMPARE(bolts, 9);          // 3 na alma + 6 no apoio
        QCOMPARE(fab.plateCount(), 4);
    }

    void c3_shearTabHasWeldOnBothFaces()
    {
        const auto fab = FabricationModel::fromConnection(make(NC::kShearTab));
        const double H = 2 * 70.0 + 2 * 35.0;
        QCOMPARE(beads(fab), 2);
        QVERIFY(std::abs(weldLength(fab) - 2.0 * H) < 1e-9);
        const auto bom = FabricationModel::bom({make(NC::kShearTab)});
        QCOMPARE(bom.welds.size(), 1);
        QCOMPARE(bom.welds.first().beads, 2);
        QVERIFY(std::abs(bom.welds.first().totalLength - 2.0 * H) < 1e-9);
        int bolts = 0;
        for (const auto &b : fab.bolts) {
            bolts += b.quantity;
        }
        QCOMPARE(bolts, 3);
        QCOMPARE(fab.plateCount(), 1);
        QCOMPARE(fab.plateInstances.first().holes.size(), size_t(3));
    }
};

QTEST_MAIN(TestDetailing)
#include "TestDetailing.moc"
