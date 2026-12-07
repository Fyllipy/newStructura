// Rodada Q / Q1: evidencia das tipologias liberadas. (a) Leissmann 2017 e Goncalves 2014: fora do dominio do modelo do produto (fileira interna a mesa
// tracionada). (b) CBFEM book 10.2 (IPE330/HEB200): componentes que o produto calcula (Avc, Vwp,Rd) contra o CM impresso. Nada e calibrado.
#include "design/JointComponents.h"
#include "design/ShearConnections.h"

#include <QtTest/QtTest>

#include <cmath>

namespace JC = Structura::Design::JointComponents;
namespace CN = Structura::Design::Connections;

namespace {
JC::ModelInput cbfem102(int rows)
{
    JC::ModelInput m;
    m.kind = JC::ModelInput::ExtendedEndPlate;
    m.youngModulus = 210000.0;
    m.beamDepth = 330.0; m.beamBf = 160.0; m.beamTf = 11.5; m.beamTw = 7.5; m.beamFy = 235.0;
    m.colDepth = 200.0; m.colBf = 200.0; m.colTf = 15.0; m.colTw = 9.0; m.colRadius = 18.0; m.colFy = 235.0; m.colArea = 7808.0;
    m.plateWidth = 200.0; m.plateThickness = 15.0; m.plateFy = 235.0;
    m.flangeThroat = 8.0; m.weldLeg = 8.0 * std::sqrt(2.0);
    m.gauge = 100.0; m.tensionRows = rows; m.firstRow = 41.0; m.pitch = 75.0; m.edgeVertical = 50.0;
    m.boltDiameter = 24.0; m.boltStressArea = 353.0;
    m.webStiffened = true;
    m.gammaYield = 1.0;   // o livro usa gamma_M0 = 1,0 (EN)
    return m;
}
} // namespace

class TestEvidenceQ1 : public QObject {
    Q_OBJECT
private slots:
    // O modelo do produto (deriveExtensionRows) so tem fileiras NA EXTENSAO da chapa (acima da mesa tracionada): todas com h > d - tf/2.
    // Leissmann (fileira 2 abaixo da mesa), Goncalves (linhas 2 a 4) e CBFEM 10.2 (linhas 2 a 5) exigem fileira interna (Tabela 6.6, alfa da Fig. 6.11).
    void productRowsAreAllInTheExtension()
    {
        const auto rows = JC::deriveExtensionRows(cbfem102(5));
        QVERIFY(!rows.empty());
        for (const auto &r : rows) {
            QVERIFY2(r.h > 330.0 - 11.5 / 2.0, "fileira interna a mesa tracionada nao existe no modelo derivado");
        }
    }

    // CM do livro (10.2): Vwp,Rd = 0,9 fy Avc / (raiz 3 gamma) com Avc = 2483 mm2 e gamma_M0 = 1,0 => 303,2 kN; Mj,Rd 107 kNm = (Vwp,Rd + Vwp,add,Rd) z, z = 318,5 mm.
    void cbfem102PanelShearAndMissingVwpAdd()
    {
        const auto res = JC::computeResistance(cbfem102(1));
        QVERIFY(res.ok);
        const double vwp = 0.9 * 235.0 * 2483.0 / std::sqrt(3.0);
        QVERIFY(std::abs(res.panelShear - vwp) / vwp < 0.002);   // produto = formula 6.7
        const double mplFc = 0.25 * 200.0 * 15.0 * 15.0 * 235.0;
        const double add = 4.0 * mplFc / 318.5;                  // EN 6.2.6.1(4), eq. 6.8: o produto NAO aplica (alma enrijecida)
        const double mjBook = (vwp + add) * 318.5 / 1e6;
        const double mjProduct = vwp * 318.5 / 1e6;
        qInfo().noquote() << QString("10.2: Vwp,Rd produto %1 kN; Vwp,add (eq. 6.8) %2 kN; Mj,Rd por painel com add %3 kNm (livro CM 107), sem add %4 kNm")
                                 .arg(res.panelShear / 1e3, 0, 'f', 1).arg(add / 1e3, 0, 'f', 1).arg(mjBook, 0, 'f', 1).arg(mjProduct, 0, 'f', 1);
        QVERIFY(std::abs(mjBook - 107.0) / 107.0 < 0.01);
        QVERIFY(mjProduct < mjBook);   // omissao conservadora (a EN diz "pode ser aumentada")
    }

    // Q2(b): Manual Gerdau (NBR 8800:2008), LCPP, p. 33: W 360 x 51,0 sem recorte, cantoneiras L 76x76x6,4x230, 3 parafusos 3/4" A325N por cantoneira: Vd,max = 329 kN
    // (p. 22 e 33). Reproduzido a mao: 2,4 d tw fu Np / 1,35 = 329,1 kN (apoio na alma da viga, tw = 7,2; fu = 450). O produto aplica a excentricidade V.a aos
    // parafusos (nao ha excentricidade na formula do manual), logo o teste registra o valor do produto e o item que governa, sem afirmar igualdade.
    void gerdauLcpp_w360x51_noNotch()
    {
        CN::DoubleAngleInput in;
        in.grade = CN::BoltGrade{"A325", 635.0, 825.0, true};
        in.db = 19.05; in.threadInShearPlane = true; in.rows = 3; in.pitch = 75.0; in.edgeV = 40.0;
        in.gaugeWeb = 45.0; in.gaugeSupport = 45.0; in.webEndDistance = 45.0; in.supportEdgeDistance = 31.0;
        in.angle = {250.0, 400.0}; in.angleThickness = 6.35;
        in.web = {345.0, 450.0}; in.webThickness = 7.2;
        in.support = {345.0, 450.0}; in.supportThickness = 15.6;
        in.beamDepth = 355.0;
        in.shear = 100e3;
        const auto checks = CN::checkDoubleAngle(in);
        // so os estados-limite de forca (as regras de disposicao tem razao independente de V e sao listadas a parte)
        double worst = 0.0;
        QString governs, layout;
        for (const auto &c : checks) {
            if (c.rangeRule || c.minimumRule) {
                if (c.demand > 0.0 && c.resistance > 0.0 && ((c.rangeLower || c.minimumRule) ? c.demand < c.resistance : c.demand > c.resistance)) {
                    layout += QString::fromStdString(c.name) + "; ";
                }
                continue;
            }
            if (c.status != CN::CheckStatus::Evaluated || c.resistance <= 0.0) continue;
            const double ratio = c.demand / c.resistance;
            if (ratio > worst) { worst = ratio; governs = QString::fromStdString(c.name); }
        }
        QVERIFY(worst > 0.0);
        const double vmax = in.shear / worst / 1e3;
        qInfo().noquote() << QString("LCPP W360x51 sem recorte: manual 329 kN; produto Vmax %1 kN (%2 %); governa: %3; disposicao: %4")
                                 .arg(vmax, 0, 'f', 1).arg(100.0 * (vmax - 329.0) / 329.0, 0, 'f', 1).arg(governs).arg(layout.isEmpty() ? QString("ok") : layout);
        const double webBearing = 2.4 * 19.05 * 7.2 * 450.0 * 3.0 / 1.35 / 1e3;   // formula impressa do manual (2008 = 2024, deformacao limitante)
        QVERIFY(std::abs(webBearing - 329.0) / 329.0 < 0.002);
    }
};

QTEST_APPLESS_MAIN(TestEvidenceQ1)
#include "TestEvidenceQ1.moc"
