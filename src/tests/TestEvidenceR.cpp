// Rodada R / R4: CBFEM book 5.1 (T-stub S235, tf 20, tw 20, bf 300, b 100, 2xM24 8.8, w 165): FT,Rd publicado 174 kN (CM = CBFEM) pelo nucleo TStub.
// Tambem registra que a rigidez do CM (Tab. 5.1.2: 484 727 kN/m) e 4,13 vezes a do CBFEM (117 240 kN/m): evidencia contra validar rigidez de T-stub.
#include "design/TStub.h"

#include <QtTest/QtTest>

namespace TS = Structura::Design::TStub;

class TestEvidenceR : public QObject {
    Q_OBJECT
private slots:
    void cbfem51_tStubResistance174kN()
    {
        TS::Geometry g; g.m = 61.19; g.e = 67.5; g.emin = 67.5;
        TS::Material steel; steel.fy = 235.0;
        TS::Bolts bolts; bolts.count = 2; bolts.ftRd = 0.9 * 800.0 * 353.0 / 1.25;
        TS::EnCoefficients c; c.gammaM0 = 1.0;
        // leff: o comprimento do T-stub e b = 100 mm (Tab. 5.1.1); a Tabela 6.4 daria 2 pi m = 384 e 4m+1,25e = 329 > b: limitado a b
        const double b = 100.0;
        TS::EffectiveLength leff; leff.circular = b; leff.nonCircular = b; leff.source = "leff = b = 100 mm";
        const auto r = TS::resistance(g, leff, 20.0, steel, bolts, c, TS::Method::One, "CBFEM 5.1 tf20");
        QVERIFY(r.valid);
        const double kN = r.resistance / 1e3;
        qInfo().noquote() << QString("T-stub CBFEM 5.1: produto FT,Rd = %1 kN (modo %2; f1 %3, f2 %4, f3 %5) contra 174 kN publicado (CM = CBFEM)")
                                 .arg(kN, 0, 'f', 1).arg(r.governing).arg(r.f1 / 1e3, 0, 'f', 1).arg(r.f2 / 1e3, 0, 'f', 1).arg(r.f3 / 1e3, 0, 'f', 1);
        QVERIFY2(std::abs(kN - 174.0) / 174.0 < 0.15, "FT,Rd do produto difere mais de 15 % do publicado");
        // evidencia de rigidez: razao CM/CBFEM impressa
        QVERIFY(std::abs(484727.0 / 117240.0 - 4.13) < 0.01);
    }
};
QTEST_APPLESS_MAIN(TestEvidenceR)
#include "TestEvidenceR.moc"
