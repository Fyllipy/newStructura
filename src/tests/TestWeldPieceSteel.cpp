// F8: no filete barra - chapa de no do no de trelica, o metal-base de cada peca usa o ACO DA PROPRIA PECA (NBR 8800:2024, 6.2.5.1 e Tabela 9 -> 6.5):
// a aba da barra com o aco da barra; a chapa de no com o aco da chapa. Antes, a chapa era verificada com o aco da barra.
#include "design/TrussNodeConnection.h"

#include <QtTest/QtTest>

namespace D = Structura::Design::Connections;

namespace {

double heelResistance(double barFy, double gussetFy)
{
    D::TrussNodeInput in;
    in.barMode = D::TrussNodeInput::Welded;
    in.chordMode = D::TrussNodeInput::ButtWeld;
    in.gussetThickness = 8.0;
    in.gusset = {gussetFy, 450.0};
    auto &b = in.bars[0];
    b.on = true;
    b.force = 20000.0;
    b.bars = 1;
    b.steel = {barFy, 450.0};
    b.legThickness = 12.0;
    b.weldLeg = 10.0;           // o metal da solda (1524 N/mm) nao governa
    b.lengthHeel = 100.0;
    b.lengthToe = 100.0;
    for (const auto &c : D::checkTrussNode(in)) {
        if (c.name.rfind("Solda barra - chapa: filete do calcanhar", 0) == 0) {
            return c.resistance;
        }
    }
    return -1.0;
}

} // namespace

class TestWeldPieceSteel : public QObject
{
    Q_OBJECT
private slots:
    void theGussetUsesItsOwnSteelNotTheBarSteel()
    {
        // barra 345, chapa 250: governa a chapa de 8 mm com fy = 250 (e nao 8 mm com o fy da barra)
        const double a = heelResistance(345.0, 250.0);
        QVERIFY2(std::abs(a - 0.6 * 8.0 * 250.0 / 1.10 * 100.0 / 1000.0) < 1e-6, qPrintable(QString::number(a)));
    }
    void theBarLegUsesItsOwnSteelNotTheGussetSteel()
    {
        // barra 250 (aba de 12 mm), chapa 345 (8 mm): chapa = 0,6 x 8 x 345/1,10 = 1505 N/mm; aba = 0,6 x 12 x 250/1,10 = 1636 N/mm -> governa a chapa com o fy da chapa
        const double a = heelResistance(250.0, 345.0);
        QVERIFY2(std::abs(a - 0.6 * 8.0 * 345.0 / 1.10 * 100.0 / 1000.0) < 1e-6, qPrintable(QString::number(a)));
    }
};

QTEST_APPLESS_MAIN(TestWeldPieceSteel)
#include "TestWeldPieceSteel.moc"
