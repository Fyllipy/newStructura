// F7: o metal-base de um filete e verificado PECA POR PECA (NBR 8800:2024, 6.2.5.1: AMB = comprimento da solda x espessura da peca; Tabela 9: o metal-base deve atender
// a 6.5), com a espessura e o aco de cada peca. A peca que recebe filete nas DUAS faces tem os dois filetes cisalhando a MESMA secao t x L, que se divide; a peca
// cujos filetes ficam em linhas distintas de uma face nao divide. Pela direcao da forca: paralela a solda = cisalhamento da peca (6.5.5); normal = tracao (6.5.3).
// Exemplo manual (alma de 8 mm, fy = 250 MPa, dois filetes de 150 mm): 0,6 x 8 x 250 / 1,10 x 150 = 163,6 kN no total (e nao 327 kN).
#include "design/Connections.h"
#include "design/FlexEndPlate.h"
#include "design/TrussNodeConnection.h"

#include <QtTest/QtTest>

#include <algorithm>

namespace D = Structura::Design::Connections;

namespace {

const D::Check *findCheck(const std::vector<D::Check> &checks, const std::string &prefix)
{
    for (const auto &c : checks) {
        if (c.name.rfind(prefix, 0) == 0) {
            return &c;
        }
    }
    return nullptr;
}

double fMin(double fy, double fu) { return std::min(fy / 1.10, fu / 1.35); }

} // namespace

class TestWeldBaseMetalShared : public QObject
{
    Q_OBJECT
private slots:
    void aPieceWithFilletsOnBothFacesSharesItsSection()
    {
        D::WeldInput w;
        w.leg = 6.0;
        w.length = 300.0;          // dois filetes de 150 mm, um em cada face da alma
        w.plateThickness = 8.0;
        w.force = 100000.0;
        w.pieces = {{"alma", 8.0, 250.0, 400.0, 2}, {"chapa", 12.0, 250.0, 400.0, 1}};
        const auto checks = D::checkFilletWeld(w);
        const auto *web = findCheck(checks, "Metal-base (cisalhamento) [alma]");
        const auto *plate = findCheck(checks, "Metal-base (cisalhamento) [chapa]");
        QVERIFY(web && plate);
        QVERIFY2(std::abs(web->resistance - 0.6 * 8.0 * fMin(250.0, 400.0) * 150.0 / 1000.0) < 1e-6, qPrintable(QString::number(web->resistance)));   // 163,6 kN
        QVERIFY2(std::abs(plate->resistance - 0.6 * 12.0 * fMin(250.0, 400.0) * 300.0 / 1000.0) < 1e-6, qPrintable(QString::number(plate->resistance)));   // linhas distintas: nao divide
    }

    void eachPieceUsesItsOwnSteel()
    {
        D::WeldInput w;
        w.length = 200.0;
        w.force = 50000.0;
        w.pieces = {{"a", 10.0, 250.0, 400.0, 1}, {"b", 10.0, 345.0, 450.0, 1}};
        const auto checks = D::checkFilletWeld(w);
        QVERIFY(std::abs(findCheck(checks, "Metal-base (cisalhamento) [a]")->resistance - 0.6 * 10.0 * 200.0 * fMin(250.0, 400.0) / 1000.0) < 1e-6);
        QVERIFY(std::abs(findCheck(checks, "Metal-base (cisalhamento) [b]")->resistance - 0.6 * 10.0 * 200.0 * fMin(345.0, 450.0) / 1000.0) < 1e-6);
    }

    void aForceNormalToTheWeldIsTensionOfThePiece()
    {
        D::WeldInput w;
        w.length = 300.0;
        w.angleDeg = 90.0;
        w.useAngleFactor = false;
        w.force = 200000.0;
        w.pieces = {{"mesa da viga", 12.5, 250.0, 400.0, 2}};
        const auto checks = D::checkFilletWeld(w);
        QVERIFY(!findCheck(checks, "Metal-base (cisalhamento)"));
        const auto *t = findCheck(checks, "Metal-base (tracao) [mesa da viga]");
        QVERIFY(t);
        QCOMPARE(t->clause, std::string("6.5.3"));
        QVERIFY2(std::abs(t->resistance - 12.5 * 150.0 * fMin(250.0, 400.0) / 1000.0) < 1e-6, qPrintable(QString::number(t->resistance)));   // Ag = tf x (L/2), sem 0,6
        w.angleDeg = 0.0;
        QVERIFY(!findCheck(D::checkFilletWeld(w), "Metal-base (tracao)"));   // paralela: so cisalhamento
    }

    void flexEndPlateWebSharesButThePlateDoesNot()
    {
        D::FlexEndPlateInput in;
        in.grade = D::boltGrades()[2];
        in.plate = {250.0, 400.0};
        in.web = {250.0, 400.0};
        in.support_ = {250.0, 400.0};
        in.webThickness = 8.0;
        in.plateThickness = 9.5;
        in.shear = 50000.0;
        const double hp = D::flexEndPlateHeight(in);
        const auto checks = D::checkFlexEndPlate(in);
        const auto *web = findCheck(checks, "Metal-base (cisalhamento) [alma da viga]");
        const auto *plate = findCheck(checks, "Metal-base (cisalhamento) [chapa]");
        QVERIFY(web && plate);
        QVERIFY(std::abs(web->resistance - 0.6 * 8.0 * hp * fMin(250.0, 400.0) / 1000.0) < 1e-6);
        QVERIFY(std::abs(plate->resistance - 0.6 * 9.5 * 2.0 * hp * fMin(250.0, 400.0) / 1000.0) < 1e-6);
    }

    void trussGussetToChordFilletsSplitShearAndTensionPerPiece()
    {
        D::TrussNodeInput in;
        in.chordMode = D::TrussNodeInput::FilletWeld;
        in.fourSides = false;
        in.gussetThickness = 8.0;
        in.gussetWidth = 150.0;
        in.chordThickness = 12.0;
        in.chordWeldLeg = 10.0;
        in.gusset = {250.0, 400.0};
        in.chord = {250.0, 400.0};
        in.bars[0].on = true;
        in.bars[0].force = 50000.0;
        const auto checks = D::checkTrussNode(in);
        const double total = 2.0 * 150.0 + 8.0, share = (150.0 + 8.0) / total, f = fMin(250.0, 400.0);
        const auto *gv = findCheck(checks, "Solda gousset - banzo: metal-base cisalhamento (6.5.5) [chapa de no]");
        const auto *gt = findCheck(checks, "Solda gousset - banzo: metal-base tracao (6.5.3) [chapa de no]");
        const auto *cv = findCheck(checks, "Solda gousset - banzo: metal-base cisalhamento (6.5.5) [banzo]");
        const auto *ct = findCheck(checks, "Solda gousset - banzo: metal-base tracao (6.5.3) [banzo]");
        QVERIFY(gv && gt && cv && ct);
        QVERIFY2(std::abs(gv->resistance - 0.6 * 8.0 * f * share) < 1e-6, qPrintable(QString::number(gv->resistance)));   // a chapa divide
        QVERIFY(std::abs(gt->resistance - 8.0 * f * share) < 1e-6);
        QVERIFY2(std::abs(cv->resistance - 0.6 * 12.0 * f) < 1e-6, qPrintable(QString::number(cv->resistance)));          // o banzo nao divide
        QVERIFY(std::abs(ct->resistance - 12.0 * f) < 1e-6);
    }

    void trussBarsOnBothFacesOfTheGussetShareItsThickness()
    {
        D::TrussNodeInput in;
        in.barMode = D::TrussNodeInput::Welded;
        in.chordMode = D::TrussNodeInput::ButtWeld;
        in.gussetThickness = 8.0;
        in.gusset = {250.0, 400.0};
        auto &b = in.bars[0];
        b.on = true;
        b.force = 20000.0;
        b.bars = 2;               // par de cantoneiras, chapa de no entre elas
        b.steel = {250.0, 400.0};
        b.legThickness = 12.0;
        b.weldLeg = 10.0;
        b.lengthHeel = 100.0;
        b.lengthToe = 100.0;
        const auto *heel = findCheck(D::checkTrussNode(in), "Solda barra - chapa: filete do calcanhar");
        QVERIFY(heel);
        // cada cantoneira tem a sua perna (12 mm), mas as duas dividem a chapa de 8 mm: 4 mm por peca
        const double expected = 0.6 * 4.0 * 250.0 / 1.10 * 100.0 / 1000.0;
        QVERIFY2(std::abs(heel->resistance - expected) < 1e-6, qPrintable(QString("%1 esperado %2").arg(heel->resistance).arg(expected)));
    }

    // P8(a) (Fase 3B): filete barra-chapa inclui ruptura 6.5.5 com fu/ga2 quando fu/ga2 < fy/ga1 (nao muda A36/MR250 nem A572 Gr.50).
    void p8_trussBarFilletUsesRuptureFuWhenLowerThanYield()
    {
        D::TrussNodeInput in;
        in.barMode = D::TrussNodeInput::Welded;
        in.chordMode = D::TrussNodeInput::ButtWeld;
        in.gussetThickness = 8.0;
        in.gusset = {460.0, 500.0};   // fu/ga2 = 370.37 < fy/ga1 = 418.18: ruptura governa!
        auto &b = in.bars[0];
        b.on = true;
        b.force = 20000.0;
        b.bars = 1;
        b.steel = {460.0, 500.0};
        b.legThickness = 12.0;
        b.weldLeg = 14.0;   // solda grande para que o metal-base da chapa governe
        b.lengthHeel = 100.0;
        b.lengthToe = 100.0;
        const auto *heel = findCheck(D::checkTrussNode(in), "Solda barra - chapa: filete do calcanhar");
        QVERIFY(heel != nullptr);
        const double expectedRupture = 0.6 * 8.0 * 500.0 / 1.35 * 100.0 / 1000.0;
        QVERIFY2(std::abs(heel->resistance - expectedRupture) < 1e-4,
                 qPrintable(QStringLiteral("Esperada ruptura 6.5.5 = %1 kN; obtido %2 kN").arg(expectedRupture).arg(heel->resistance)));
    }

    // P7(b) (Fase 3B): modo Direct marca "banzo nao verificado" como NAO VERIFICAVEL (nunca aprova sem verificar o banzo).
    void p7_directModeMarksChordAsUnverifiable()
    {
        D::TrussNodeInput in;
        in.barMode = D::TrussNodeInput::Welded;
        in.chordMode = D::TrussNodeInput::Direct;
        auto &b = in.bars[0];
        b.on = true;
        b.force = 20000.0;
        b.steel = {250.0, 400.0};
        b.legThickness = 8.0;
        b.weldLeg = 5.0;
        b.lengthHeel = 80.0;
        b.lengthToe = 80.0;
        const auto checks = D::checkTrussNode(in);
        bool found = false;
        for (const auto &c : checks) {
            if (c.status == D::CheckStatus::Unverifiable && c.reason.find("banzo") != std::string::npos) {
                found = true;
                break;
            }
        }
        QVERIFY2(found, "Modo Direct deve registrar verificacao NAO VERIFICAVEL 'banzo nao verificado'");
        QCOMPARE(D::summarize(checks).status, D::Summary::Incomplete);
    }
};

QTEST_APPLESS_MAIN(TestWeldBaseMetalShared)
#include "TestWeldBaseMetalShared.moc"
