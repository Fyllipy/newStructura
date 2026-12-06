// Incremento 5, Frente A: resposta mecânica nos DOIS sentidos do momento. Comparação independente: o sentido negativo é recomputado aqui montando JointComponents::ModelInput
// à mão (fileiras de parafusos abaixo da mesa inferior atuando como tracionadas) e chamando computeStiffness/computeResistance diretamente; a identidade de espelho
// (positivo de A = negativo do espelho de A) prova que o negativo não é o sinal trocado da curva positiva. Não é validação experimental.
#include "app/services/BaseStiffnessService.h"
#include "app/services/ConnectionMechanicalResponseService.h"
#include "app/services/ConnectionRequirementService.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"
#include "app/services/JointComponentService.h"
#include "design/EndPlateConnection.h"
#include "design/JointComponents.h"
#include "design/jointengine/RealVsRequired.h"

#include <QtTest/QtTest>

#include <cmath>
#include <cstring>
#include <limits>

namespace AS = Structura::App::Services;
namespace JE = Structura::Design::JointEngine;
namespace JS = Structura::Design::JointClass;
namespace JC = Structura::Design::JointComponents;
namespace D = Structura::Design::Connections;
using NC = Structura::App::ProjectData::NodeConnection;
using Dir = JS::Direction;
using JE::ComparisonOutcome;

namespace {

constexpr double kE = 200000.0;
constexpr double kPi = 3.14159265358979323846;

AS::ConnectionService::BeamInfo beam()
{
    AS::ConnectionService::BeamInfo b;
    b.fy = 250.0;   // aco e espessuras EXPLICITOS (antes presumidos pelo programa: 250/400 e 6/10)
    b.fu = 400.0;
    b.tw = 6.0;
    b.tf = 10.0;
    b.name = "IPE300";
    b.family = "W Laminado";
    b.geometry = {{"d", 300.0}, {"bf", 150.0}, {"tw", 7.1}, {"tf", 10.7}};
    b.depth = 300.0;
    b.bf = 150.0;
    b.tw = 7.1;
    b.tf = 10.7;
    return b;
}

void setColumn(NC &c, double d, double bf, double tf, double tw, double r)
{
    c.values["supD"] = d;
    c.values["supBf"] = bf;
    c.values["supTf"] = tf;
    c.values["supTw"] = tw;
    c.values["supR"] = r;
    c.values["supFy"] = 250.0;
    c.values["supFu"] = 400.0;
    c.values["supConfirmed"] = 1.0;
}

NC endPlate(int tRows, int sRows)
{
    NC c = AS::ConnectionService::makeDefault(NC::kEndPlate, beam(), 250.0, 400.0);
    c.id = 1;
    c.nodeId = 4;
    c.memberId = 5;
    setColumn(c, 260, 146, 12.7, 7.6, 10);
    c.values["tRows"] = tRows;
    c.values["sRows"] = sRows;
    return c;
}

/// Caso em que as fileiras limitam de forma diferente em cada sentido (pilar esbelto, chapa 16 mm, 3 fileiras acima e 1 abaixo).
NC slenderColumnCase()
{
    NC c = endPlate(3, 1);
    setColumn(c, 152, 160, 9, 6, 15);
    c.values["plateT"] = 16.0;
    return c;
}

bool sameBits(double a, double b) { return std::memcmp(&a, &b, sizeof(double)) == 0; }

/// Monta o ModelInput do SENTIDO NEGATIVO diretamente dos dados da ligação (fileiras abaixo da mesa inferior = tracionadas), sem passar pelo serviço sob teste.
JC::ModelInput negativeInput(const NC &c)
{
    D::EndPlateInput in = AS::ConnectionService::endPlateInput(c);
    const int above = std::max(1, in.tensionRows);
    const int below = std::max(1, in.shearRows);
    JC::ModelInput mi;
    mi.youngModulus = kE;
    mi.kind = JC::ModelInput::ExtendedEndPlate;
    mi.beamDepth = in.beamDepth;
    mi.beamBf = in.flangeWidth;
    mi.beamTf = in.flangeThickness;
    mi.beamTw = in.webThickness;
    mi.beamFy = in.beam.fy;
    mi.colDepth = in.colDepth;
    mi.colBf = in.colFlangeWidth;
    mi.colTf = in.colFlangeThickness;
    mi.colTw = in.colWebThickness;
    mi.colRadius = in.colRadius;
    mi.colFy = in.column.fy;
    mi.plateWidth = in.plateWidth;
    mi.plateThickness = in.plateThickness;
    mi.plateFy = in.plate.fy;
    mi.weldLeg = in.weldFlangeLeg;
    mi.flangeThroat = in.weldFlangeLeg / std::sqrt(2.0);
    mi.gauge = in.gauge;
    mi.tensionRows = below;                                                       // sentido negativo: as fileiras abaixo tracionam
    mi.firstRow = in.firstRow;
    mi.pitch = in.pitch;
    mi.edgeVertical = in.edgeVertical;
    mi.plateBelowFlange = in.firstRow + (above - 1) * in.pitch + in.edgeVertical;   // lado comprimido = a extensao acima
    mi.boltDiameter = in.db;
    const double ab = kPi * in.db * in.db / 4.0;
    mi.boltStressArea = 0.78 * ab;
    mi.boltTensionResistance = 0.75 * ab * in.grade.fub / in.gammaA2;
    mi.beta = in.beamOnBothSides ? 0.0 : 1.0;
    mi.webStiffened = in.continuityPlates;
    mi.doublerThickness = in.doublerThickness;
    mi.gammaYield = in.gammaA1;
    return mi;
}

JE::RequiredBehaviorItem itemWithRef(double referenceKnm, JE::RequiredKind required, double kvKp = 0.5)
{
    JE::RequiredBehaviorItem i;
    i.beamId = 5;
    i.otherId = 7;
    i.kind = JS::JointKind::BeamColumn;
    i.required = required;
    i.basis = JE::RequirementBasis::ModelSpring;
    i.status = JE::ValidityStatus::ValidWithCaveats;
    i.systemConsistency = JE::SystemConsistency::Consistent;
    i.limitsAvailable = true;
    i.limits = JS::limitsFor(referenceKnm, 1.0, 1.0);
    i.referenceKnm = referenceKnm;
    i.storey.status = JS::StoreyStatus::Ok;
    i.storey.ratio = kvKp;
    i.kvKp = kvKp;
    if (required == JE::RequiredKind::SemiRigid) {
        i.springKnm = 10000.0;
    }
    return i;
}

JE::ConnectionRequirementComparison withOutcome(ComparisonOutcome o)
{
    JE::ConnectionRequirementComparison c;
    c.outcome = o;
    return c;
}

} // namespace

class TestMechanicalDirections : public QObject
{
    Q_OBJECT
private slots:
    // ------------------------------------------------------------------------------------------------------------- simetria e assimetria
    void symmetryIsDemonstratedByTheConfigurationAndBothDirectionsAreCalculated()
    {
        const auto b = AS::ConnectionMechanicalResponseService::evaluateBoth(endPlate(2, 2), kE, 40);
        QVERIFY(b.positive.available && b.negative.available);
        QVERIFY(b.symmetryDemonstrated);
        QVERIFY(sameBits(b.positive.initialStiffnessKnm, b.negative.initialStiffnessKnm));
        QVERIFY(sameBits(b.positive.resistanceKnm, b.negative.resistanceKnm));
        QCOMPARE(b.positive.response.curves[0].points, b.negative.response.curves[0].points);
        QVERIFY(b.note.find("DEMONSTRADA") != std::string::npos);
        QVERIFY(b.negative.hypotheses.back().find("DEMONSTRADA") != std::string::npos);
        for (const int n : {1, 3}) {
            QVERIFY(AS::ConnectionMechanicalResponseService::evaluateBoth(endPlate(n, n), kE, 40).symmetryDemonstrated);
        }
    }

    void defaultGeometryIsAsymmetricAndTheNegativeIsNotTheSignFlippedPositive()
    {
        const auto b = AS::ConnectionMechanicalResponseService::evaluateBoth(endPlate(2, 1), kE, 40);   // padrão do cadastro: 2 fileiras acima, 1 abaixo
        QVERIFY(b.positive.available && b.negative.available);
        QVERIFY(!b.symmetryDemonstrated);
        QVERIFY(b.note.find("ASSIMÉTRICOS") != std::string::npos);
        QVERIFY(b.positive.initialStiffnessKnm > b.negative.initialStiffnessKnm * 1.05);   // mais fileiras tracionadas: mais rígida
        QVERIFY(b.positive.resistanceKnm > b.negative.resistanceKnm * 1.05);
        QCOMPARE(b.positive.rows.size(), std::size_t(2));
        QCOMPARE(b.negative.rows.size(), std::size_t(1));
        QVERIFY(b.positive.participants.find("mesa superior") != std::string::npos && b.positive.participants.find("2 fileira") != std::string::npos);
        QVERIFY(b.negative.participants.find("mesa inferior") != std::string::npos && b.negative.participants.find("1 fileira") != std::string::npos);
        QCOMPARE(b.positive.direction, Dir::Positive);
        QCOMPARE(b.negative.direction, Dir::Negative);
    }

    void rowsParticipatingInEachDirectionFollowTheRealBoltRows()
    {
        const auto b = AS::ConnectionMechanicalResponseService::evaluateBoth(endPlate(1, 3), kE, 40);
        QCOMPARE(b.positive.rows.size(), std::size_t(1));
        QCOMPARE(b.negative.rows.size(), std::size_t(3));
        QVERIFY(b.negative.initialStiffnessKnm > b.positive.initialStiffnessKnm);
        QVERIFY(b.negative.resistanceKnm > b.positive.resistanceKnm);
        QVERIFY(b.negative.components.size() > b.positive.components.size());
    }

    // ------------------------------------------------------------------------------------------------------------- independência dos cálculos
    void mirrorIdentityPositiveOfAEqualsNegativeOfTheMirror()
    {
        for (const auto &ab : {std::make_pair(3, 1), std::make_pair(1, 3), std::make_pair(2, 1), std::make_pair(1, 2), std::make_pair(3, 2)}) {
            const auto a = AS::ConnectionMechanicalResponseService::evaluateBoth(endPlate(ab.first, ab.second), kE, 40);
            const auto m = AS::ConnectionMechanicalResponseService::evaluateBoth(endPlate(ab.second, ab.first), kE, 40);
            QVERIFY(a.positive.available && m.negative.available);
            QVERIFY2(sameBits(a.positive.initialStiffnessKnm, m.negative.initialStiffnessKnm), "Sj,ini: positivo de A != negativo do espelho");
            QVERIFY2(sameBits(a.positive.resistanceKnm, m.negative.resistanceKnm), "Mj,Rd: positivo de A != negativo do espelho");
            QCOMPARE(a.positive.response.curves[0].points, m.negative.response.curves[0].points);
            QCOMPARE(a.positive.components.size(), m.negative.components.size());
            QVERIFY(sameBits(a.negative.initialStiffnessKnm, m.positive.initialStiffnessKnm));
            QVERIFY(sameBits(a.negative.resistanceKnm, m.positive.resistanceKnm));
        }
    }

    // DE-7: cada componente com resistencia propria no metodo mostra o seu F,Rd (antes a coluna ficava toda em "—")
    void everyComponentWithItsOwnResistanceReportsIt()
    {
        const auto r = AS::ConnectionMechanicalResponseService::evaluate(endPlate(2, 1), kE, 40, Dir::Positive);
        QVERIFY2(r.available, r.message.c_str());
        int rowChecks = 0;
        for (const auto &c : r.components) {
            const QString symbol = QString::fromStdString(c.symbol);
            if (symbol == QStringLiteral("k4") || symbol == QStringLiteral("k5") || symbol == QStringLiteral("k10") || (symbol == QStringLiteral("k3") && !c.rigid)) {
                QVERIFY2(c.resistanceKn > 0.0, qPrintable(symbol + QStringLiteral(" sem F,Rd na fileira %1").arg(c.row)));
            }
        }
        for (const auto &row : r.rows) {
            double flange = -1.0, plate = -1.0, bolts = -1.0;
            for (const auto &c : r.components) {
                if (c.row == row.row) {
                    if (c.symbol == "k4") flange = c.resistanceKn;
                    if (c.symbol == "k5") plate = c.resistanceKn;
                    if (c.symbol == "k10") bolts = c.resistanceKn;
                }
            }
            // a fileira isolada e o menor dos componentes: nenhum F,Rd mostrado pode ficar abaixo dela; os T-stubs nao passam do par de parafusos
            QVERIFY(flange >= row.individualKn - 1e-6 && plate >= row.individualKn - 1e-6);
            QVERIFY(flange <= bolts + 1e-6 && plate <= bolts + 1e-6);
            ++rowChecks;
        }
        QVERIFY(rowChecks > 0);
    }

    // Fase 10: coeficientes isolados do exemplo publicado JRC 2.3.7 (base engastada: HE 200 B, placa 30 mm, 4 chumbadores M22, C25/30)
    void baseComponentCoefficientsMatchTheJrcExample()
    {
        const double lb = JC::anchorElongationLength(22.0, 30.0, 30.0, 4.0, 19.0);   // 8 d + graute + placa + arruela + porca/2
        QVERIFY2(std::abs(lb - (176.0 + 30.0 + 30.0 + 4.0 + 9.5)) < 1e-9, qPrintable(QString::number(lb)));
        // o exemplo adota Lb = 219,5 mm (soma propria, sem a arruela e com a altura efetiva do chumbador)
        QVERIFY(std::abs(JC::k16AnchorTension(303.0, 219.5, false) - 2.8) < 0.05);
        QVERIFY(std::abs(JC::k16AnchorTension(303.0, 219.5, true) - 1.6 * 303.0 / 219.5) < 1e-9);
        QVERIFY(std::abs(JC::k15BasePlateBending(210.0, 30.0, 53.2, false) - 16.0) < 0.05);
        QVERIFY(std::abs(JC::k15BasePlateBending(210.0, 30.0, 53.2, true) - 2.0 * JC::k15BasePlateBending(210.0, 30.0, 53.2, false)) < 1e-9);
        QVERIFY(std::abs(JC::k13ConcreteCompression(31000.0, 90.0, 200.0, 210000.0) - 15.5) < 0.05);
        QVERIFY(!JC::anchorPryingDevelops(219.5, 53.2, 303.0, 210.0, 30.0));   // limite 70,8 mm: sem alavanca, como no exemplo
        QVERIFY(JC::anchorPryingDevelops(60.0, 53.2, 303.0, 210.0, 30.0));
    }

    // Montagem da Tabela 6.12 contra o Sj,ini publicado no mesmo exemplo (37902 kN.m/rad; N = 500 kN de compressao, e = 220,4 mm). Tolerancia analitica: 5%.
    void baseAssemblyReproducesTheJrcRotationalStiffness()
    {
        JC::BaseStiffnessInput in;
        const double kb = JC::k16AnchorTension(303.0, 219.5, false), kp = JC::k15BasePlateBending(210.0, 30.0, 53.2, false);
        in.kTensionLeft = in.kTensionRight = 1.0 / (1.0 / kb + 1.0 / kp);
        in.kCompressionLeft = in.kCompressionRight = JC::k13ConcreteCompression(31000.0, 90.0, 200.0, 210000.0);
        in.zTensionLeft = in.zTensionRight = 160.0;
        in.zCompressionLeft = in.zCompressionRight = 92.5;
        in.axial = -500.0e3;
        in.moment = 110.2e6;
        const auto positive = JC::baseRotationalStiffness(in);
        QVERIFY(positive.ok);
        QCOMPARE(positive.leftSide, 'T');
        QCOMPARE(positive.rightSide, 'C');
        QVERIFY(std::abs(positive.eccentricity + 220.4) < 0.1);   // compressao e negativa na EN
        QVERIFY(std::abs(positive.leverArm - 252.5) < 1e-9);
        const double sj = positive.stiffness / 1.0e6;
        QVERIFY2(std::abs(sj - 37902.0) / 37902.0 < 0.05, qPrintable(QString::number(sj)));
        // base simetrica: o momento no outro sentido da a mesma rigidez
        in.moment = -in.moment;
        const auto negative = JC::baseRotationalStiffness(in);
        QVERIFY(negative.ok);
        QCOMPARE(negative.leftSide, 'C');
        QCOMPARE(negative.rightSide, 'T');
        QVERIFY(std::abs(negative.stiffness - positive.stiffness) < 1e-6 * positive.stiffness);
        // sem forca normal: e infinito, o fator e/(e+ek) vale 1
        in.axial = 0.0;
        in.moment = 110.2e6;
        const auto pure = JC::baseRotationalStiffness(in);
        QVERIFY(pure.ok);
        const double expected = 210000.0 * 252.5 * 252.5 / (1.0 / in.kTensionLeft + 1.0 / in.kCompressionRight);
        QVERIFY(std::abs(pure.stiffness - expected) < 1e-6 * expected);
        // excentricidade pequena: os dois lados comprimidos
        in.axial = -500.0e3;
        in.moment = 10.0e6;
        const auto both = JC::baseRotationalStiffness(in);
        QVERIFY(both.ok && both.leftSide == 'C' && both.rightSide == 'C');
        QVERIFY(std::abs(both.leverArm - 185.0) < 1e-9);
    }

    // Portao das bases (docs/validacao_bases): conta pela EN, com as funcoes do programa, contra quatro modelos MEF (CalculiX, com a solda) na geometria que o programa monta.
    // So (c) fica dentro de 20 %: sem tracao nos chumbadores (a) e (d) saem mais de 20 % abaixo e o caso com alavanca (b) mais de 20 % acima. Por isso as bases continuam sem rigidez.
    void baseStiffnessAgainstTheMefCasesKeepsTheGateClosed()
    {
        struct Case {
            double d, bf, tf, tp, ly, concrete, area, lb, m, ex, gauge, zt, axial, moment, mefKnm;
        };
        const auto stiffness = [](const Case &c) {
            const double leff = JC::baseAnchorRowEffectiveLength(c.m, c.ex, c.ex, c.gauge, c.ly);   // Tabela 6.6 (nos quatro casos a borda lateral e = ex)
            const bool prying = JC::anchorPryingDevelops(c.lb, c.m, c.area, leff, c.tp);
            const double spread = 1.25 * c.tp;
            JC::BaseStiffnessInput in;
            in.kTensionLeft = in.kTensionRight = 1.0 / (1.0 / JC::k16AnchorTension(c.area, c.lb, prying) + 1.0 / JC::k15BasePlateBending(leff, c.tp, c.m, prying));
            in.kCompressionLeft = in.kCompressionRight = JC::k13ConcreteCompression(c.concrete, c.tf + 2.0 * spread, std::min(c.bf + 2.0 * spread, c.ly), 210000.0);
            in.zTensionLeft = in.zTensionRight = c.zt;
            in.zCompressionLeft = in.zCompressionRight = 0.5 * c.d - 0.5 * c.tf;
            in.axial = c.axial;
            in.moment = c.moment;
            const auto r = JC::baseRotationalStiffness(in);
            return r.ok ? r.stiffness / 1.0e6 : -1.0;
        };
        const double as25 = 0.75 * std::acos(-1.0) * 25.0 * 25.0 / 4.0, as32 = 0.75 * std::acos(-1.0) * 32.0 * 32.0 / 4.0;
        const double lb25 = JC::anchorElongationLength(25.0, 50.0, 25.0, 8.0, 25.0);
        const double lbB = JC::anchorElongationLength(32.0, 50.0, 12.5, 9.5, 32.0);
        const double lbC = JC::anchorElongationLength(32.0, 30.0, 37.5, 9.5, 32.0);
        const Case a {310, 165, 9.7, 25.0, 200, 30000, as25, lb25, 50 - 0.8 * 6, 50, 100, 205, -500e3, 30e6, 163924};
        const Case b {258, 146, 9.1, 12.5, 260, 30000, as32, lbB, 65 - 0.8 * 6, 65, 130, 194, -50e3, 40e6, 10529};
        const Case c {200, 200, 15.0, 37.5, 260, 27000, as32, lbC, 65 - 0.8 * 6, 65, 130, 165, -300e3, 80e6, 42161};
        const Case d {250, 170, 12.0, 31.5, 200, 26000, as25, JC::anchorElongationLength(25.0, 30.0, 31.5, 8.0, 25.0), 50 - 0.8 * 6, 50, 100, 175, -900e3, 60e6, 103980};
        const auto error = [&](const Case &x) { return (stiffness(x) - x.mefKnm) / x.mefKnm; };
        qInfo() << "Sj EN (a, b, c, d):" << stiffness(a) << stiffness(b) << stiffness(c) << stiffness(d);
        QVERIFY2(std::abs(error(c)) <= 0.20, qPrintable(QString::number(error(c))));
        QVERIFY2(error(a) < -0.20 && error(d) < -0.20, "o dominio sem tracao passou a fechar: rever o portao das bases");
        QVERIFY2(error(b) > 0.20, "o caso com alavanca passou a fechar: rever o portao das bases");
        // (a) e (d), sem tracao: a funcao do programa devolve o mesmo valor que a montagem completa
        const auto own = [](double depth, double bf, double tf, double tp, double length, double width, double ec, double n, double m) {
            JC::BaseCompressionInput in {depth, bf, tf, tp, length, width, ec, 210000.0, n, m};
            return JC::baseStiffnessWithoutAnchorTension(in).stiffness / 1.0e6;
        };
        QVERIFY(std::abs(own(310, 165, 9.7, 25.0, 600, 200, 30000, -500e3, 30e6) - stiffness(a)) < 1e-6);
        QVERIFY(std::abs(own(250, 170, 12.0, 31.5, 600, 200, 26000, -900e3, 60e6) - stiffness(d)) < 1e-6);
        NC base;
        base.type = NC::kBasePlate;
        QVERIFY(!Structura::App::Services::JointComponentService::isSupported(base));
    }

    // Geometria das bases no programa (nao so no teste) e dominio "sem tracao nos chumbadores" (Tabela 6.12, linha compressao/compressao)
    void baseGeometryAndNoTensionDomainAreComputedByTheProgram()
    {
        const auto near = [](double a, double b) { return std::abs(a - b) <= 1e-9 * std::abs(b); };
        // Tabela 6.6, fileira fora da mesa: menor entre 2 pi mx, pi mx + w, pi mx + 2 e, 4 mx + 1,25 ex, e + 2 mx + 0,625 ex, 0,5 bp, 0,5 w + 2 mx + 0,625 ex
        QVERIFY(near(JC::baseAnchorRowEffectiveLength(45.2, 50.0, 50.0, 100.0, 200.0), 100.0));          // 0,5 bp
        QVERIFY(near(JC::baseAnchorRowEffectiveLength(45.2, 50.0, 200.0, 300.0, 700.0), 4.0 * 45.2 + 1.25 * 50.0));
        QVERIFY(near(JC::baseAnchorRowEffectiveLength(45.2, 80.0, 30.0, 300.0, 700.0), 30.0 + 2.0 * 45.2 + 0.625 * 80.0));   // usa e lateral, nao ex
        // caso (a) do MEF: d 310, bf 165, tf 9,7, tp 25, placa 520 x 200, Ec 30000, N -500 kN, M 30 kN.m (e = 60 mm <= zC)
        JC::BaseCompressionInput in;
        in.columnDepth = 310.0;
        in.flangeWidth = 165.0;
        in.flangeThickness = 9.7;
        in.plateThickness = 25.0;
        in.plateLength = 520.0;
        in.plateWidth = 200.0;
        in.concreteModulus = 30000.0;
        in.steelModulus = 210000.0;
        in.axial = -500e3;
        in.moment = 30e6;
        const auto a = JC::baseStiffnessWithoutAnchorTension(in);
        QCOMPARE(a.status, JC::BaseStatus::Ok);
        const double c = 1.25 * 25.0, beff = 9.7 + 2.0 * c, leff = 200.0, k13 = 30000.0 * std::sqrt(beff * leff) / (1.275 * 210000.0), z = 310.0 - 9.7;
        QVERIFY(near(a.beff, beff) && near(a.leff, leff) && near(a.k13, k13) && near(a.leverArm, z));
        QVERIFY(near(a.stiffness, 210000.0 * z * z / (2.0 / k13)));
        // balanco da placa alem da mesa menor que c: beff fica limitado pela borda (6.2.5(6))
        auto shortPlate = in;
        shortPlate.plateLength = 330.0;   // 10 mm alem de cada mesa
        QVERIFY(near(JC::baseStiffnessWithoutAnchorTension(shortPlate).beff, 9.7 + c + 10.0));
        // guarda: qualquer lado tracionado fica fora do dominio e nao devolve rigidez
        for (const auto &load : {std::pair<double, double> {-50e3, 40e6}, {0.0, 30e6}, {20e3, 1e6}, {-500e3, 80e6}, {-500e3, -80e6}}) {
            auto t = in;
            t.axial = load.first;
            t.moment = load.second;
            const auto r = JC::baseStiffnessWithoutAnchorTension(t);
            QCOMPARE(r.status, JC::BaseStatus::AnchorTension);
            QCOMPARE(r.stiffness, 0.0);
        }
        // dado ausente: sem valor presumido
        auto noEc = in;
        noEc.concreteModulus = 0.0;
        const auto missing = JC::baseStiffnessWithoutAnchorTension(noEc);
        QCOMPARE(missing.status, JC::BaseStatus::MissingData);
        QCOMPARE(missing.stiffness, 0.0);
        QVERIFY(!missing.missing.empty());
    }

    // EN 1993-1-8:2005, Tabelas 6.11 e 6.12: cada componente das bases e cada linha da montagem contra a conta manual (N, mm)
    void baseComponentsMatchTheHandCalculationOfTablesSixElevenAndTwelve()
    {
        const auto near = [](double a, double b) { return std::abs(a - b) <= 1e-6 * std::abs(b); };
        // k13 = Ec raiz(beff leff) / (1,275 E): 30000 x raiz(40 x 250) = 3.000.000; / (1,275 x 210000 = 267750) = 11,2044818
        QVERIFY(near(JC::k13ConcreteCompression(30000.0, 40.0, 250.0, 210000.0), 3000000.0 / 267750.0));
        // k15 = 0,85 (com alavanca) ou 0,425 (sem) x leff (tp/m)^3: 200 x (20/40)^3 = 25
        QVERIFY(near(JC::k15BasePlateBending(200.0, 20.0, 40.0, true), 21.25));
        QVERIFY(near(JC::k15BasePlateBending(200.0, 20.0, 40.0, false), 10.625));
        // k16 = 1,6 (com alavanca) ou 2,0 (sem) x As/Lb: 561/330 = 1,7
        QVERIFY(near(JC::k16AnchorTension(561.0, 330.0, true), 2.72));
        QVERIFY(near(JC::k16AnchorTension(561.0, 330.0, false), 3.4));
        // Lb = 8 d + graute + placa + arruela + meia porca: 192 + 30 + 20 + 4 + 9,5
        QVERIFY(near(JC::anchorElongationLength(24.0, 30.0, 20.0, 4.0, 19.0), 255.5));
        // alavanca se Lb <= 8,8 m^3 As / (leff tp^3) = 8,8 x 64000 x 561 / (200 x 8000) = 197,472 mm
        QVERIFY(JC::anchorPryingDevelops(197.4, 40.0, 561.0, 200.0, 20.0));
        QVERIFY(!JC::anchorPryingDevelops(197.5, 40.0, 561.0, 200.0, 20.0));
        // montagem: kT = 2, kC = 10, zT = 200, zC = 150, E = 210000
        JC::BaseStiffnessInput in;
        in.kTensionLeft = in.kTensionRight = 2.0;
        in.kCompressionLeft = in.kCompressionRight = 10.0;
        in.zTensionLeft = in.zTensionRight = 200.0;
        in.zCompressionLeft = in.zCompressionRight = 150.0;
        struct Row {
            double axial, moment;
            char left, right;
            double z, flexibility, ek, factor;
        };
        const double ek = (150.0 * 10.0 - 200.0 * 2.0) / 12.0;   // (zC kC - zT kT) / (kC + kT) = 91,667
        const Row rows[] = {
            {0.0, 40.0e6, 'T', 'C', 350.0, 0.6, ek, 1.0},                          // N = 0
            {-100.0e3, 40.0e6, 'T', 'C', 350.0, 0.6, ek, -400.0 / (-400.0 + ek)},  // esquerda tracionada, direita comprimida
            {100.0e3, 40.0e6, 'T', 'C', 350.0, 0.6, ek, 400.0 / (400.0 + ek)},     // tracao com e > zT
            {-100.0e3, -40.0e6, 'C', 'T', 350.0, 0.6, -ek, 400.0 / (400.0 - ek)},  // momento no sentido oposto
            {500.0e3, 10.0e6, 'T', 'T', 400.0, 1.0, 0.0, 1.0},                     // os dois lados tracionados
            {-500.0e3, 10.0e6, 'C', 'C', 300.0, 0.2, 0.0, 1.0},                    // os dois lados comprimidos
        };
        for (const Row &row : rows) {
            in.axial = row.axial;
            in.moment = row.moment;
            in.mu = 1.0;
            const auto r = JC::baseRotationalStiffness(in);
            const QString id = QStringLiteral("N = %1, M = %2").arg(row.axial).arg(row.moment);
            QVERIFY2(r.ok && r.leftSide == row.left && r.rightSide == row.right, qPrintable(id));
            QVERIFY2(near(r.leverArm, row.z), qPrintable(id));
            QVERIFY2(std::abs(r.ek - row.ek) < 1e-9, qPrintable(id));
            const double expected = 210000.0 * row.z * row.z / row.flexibility * row.factor;
            QVERIFY2(near(r.stiffness, expected), qPrintable(id + QStringLiteral(": %1 x %2").arg(r.stiffness).arg(expected)));
            in.mu = 1.5;
            QVERIFY2(near(JC::baseRotationalStiffness(in).stiffness, expected / 1.5), qPrintable(id));
        }
    }

    void negativeEqualsAnIndependentRecomputationFromTheComponentMethod()
    {
        for (const NC &c : {endPlate(2, 1), endPlate(1, 3), slenderColumnCase()}) {
            const JC::ModelInput mi = negativeInput(c);
            const JC::StiffnessResult st = JC::computeStiffness(mi);
            const JC::Resistance rs = JC::computeResistance(mi);
            QVERIFY(st.ok && rs.ok);
            const auto r = AS::ConnectionMechanicalResponseService::evaluate(c, kE, 40, Dir::Negative);
            QVERIFY2(r.available, r.message.c_str());
            QVERIFY(sameBits(r.initialStiffnessKnm, st.initialStiffnessKnm()));
            QVERIFY(sameBits(r.resistanceKnm, rs.momentResistanceKnm()));
            QCOMPARE(r.rows.size(), st.rows.size());
            const auto curve = JC::momentRotationCurve(st.initialStiffnessKnm(), rs.momentResistanceKnm(), JC::kPsiWeldedAndEndPlate, 40);
            QCOMPARE(r.response.curves[0].points.size(), curve.size());
            for (std::size_t i = 0; i < curve.size(); ++i) {
                QVERIFY(sameBits(r.response.curves[0].points[i].first, curve[i].theta) && sameBits(r.response.curves[0].points[i].second, curve[i].moment));
            }
        }
    }

    void governingRowMechanismAndResistanceChangeBetweenDirections()
    {
        const auto b = AS::ConnectionMechanicalResponseService::evaluateBoth(slenderColumnCase(), kE, 40);
        QVERIFY(b.positive.available && b.negative.available);
        QVERIFY(b.positive.initialStiffnessKnm > b.negative.initialStiffnessKnm * 1.05);   // rigidezes diferentes
        QVERIFY(b.positive.resistanceKnm > b.negative.resistanceKnm * 1.3);                // resistências diferentes
        // a fileira inferior do sentido positivo é limitada pelo painel de alma (distribuição 6.2.7.2); no sentido negativo há uma só fileira, sem limitação
        bool positiveLimited = false, negativeLimited = false;
        for (const auto &row : b.positive.rows) {
            positiveLimited = positiveLimited || !row.limitedBy.empty();
        }
        for (const auto &row : b.negative.rows) {
            negativeLimited = negativeLimited || !row.limitedBy.empty();
        }
        QVERIFY(positiveLimited);
        QVERIFY(!negativeLimited);
        // Limite honesto: o componente de teto (menor entre painel, alma comprimida e mesa comprimida) coincidiu nos dois sentidos em todas as 972 geometrias amostradas
        // (varredura de perfis de pilar, espessuras de chapa e fileiras); o que muda entre os sentidos é a limitação por fileira, Sj,ini e Mj,Rd.
    }

    void negativeNbrLevelUsesTheSwappedZonesToo()
    {
        const NC c = endPlate(2, 1);
        const NC mirror = endPlate(1, 2);
        const auto neg = AS::JointComponentService::evaluate(c, kE, Dir::Negative);
        const auto pos = AS::JointComponentService::evaluate(mirror, kE, Dir::Positive);
        QVERIFY(neg.supported && pos.supported);
        QVERIFY(sameBits(neg.momentResistanceNbrKnm, pos.momentResistanceNbrKnm));
        QCOMPARE(neg.nbrBelowCurve, pos.nbrBelowCurve);
    }

    // ------------------------------------------------------------------------------------------------------------- regressão do sentido positivo
    void positiveDirectionIsBitIdenticalToTheIncrement3Response()
    {
        for (const NC &c : {endPlate(2, 1), endPlate(3, 2), slenderColumnCase()}) {
            const auto old = AS::ConnectionMechanicalResponseService::evaluate(c, kE, 40);
            const auto both = AS::ConnectionMechanicalResponseService::evaluateBoth(c, kE, 40);
            QVERIFY(old.available && both.positive.available);
            QVERIFY(sameBits(old.initialStiffnessKnm, both.positive.initialStiffnessKnm));
            QVERIFY(sameBits(old.resistanceKnm, both.positive.resistanceKnm));
            QCOMPARE(old.response.curves[0].points, both.positive.response.curves[0].points);
            QCOMPARE(old.analysisFingerprint, both.positive.analysisFingerprint);   // AFP do sentido positivo preservado
            QCOMPARE(old.configurationFingerprint, both.positive.configurationFingerprint);
            QCOMPARE(old.memory, both.positive.memory);
            const auto legacy = AS::JointComponentService::evaluate(c, kE);   // serviço legado inalterado: sem dados no sentido inverso
            QVERIFY(!legacy.behavior.negative.hasData());
            QVERIFY(sameBits(legacy.stiffness.initialStiffnessKnm(), old.initialStiffnessKnm));
        }
    }

    // ------------------------------------------------------------------------------------------------------------- fingerprints e proveniência
    void fingerprintsAreIndependentPerDirection()
    {
        const auto b = AS::ConnectionMechanicalResponseService::evaluateBoth(endPlate(2, 2), kE, 40);   // até a ligação simétrica tem AFP distinto por sentido
        QCOMPARE(b.positive.configurationFingerprint, b.negative.configurationFingerprint);   // a configuração é uma só
        QVERIFY(b.positive.analysisFingerprint != b.negative.analysisFingerprint);            // a análise é uma por sentido
        QVERIFY(b.positive.response.provenance.parameters.count("direction") == 0);
        QVERIFY(b.negative.response.provenance.parameters.count("direction") == 1);
        const auto again = AS::ConnectionMechanicalResponseService::evaluateBoth(endPlate(2, 2), kE, 40);
        QCOMPARE(b.negative.analysisFingerprint, again.negative.analysisFingerprint);   // reprodutível
        const auto changed = AS::ConnectionMechanicalResponseService::evaluateBoth(endPlate(2, 1), kE, 40);
        QVERIFY(changed.negative.analysisFingerprint != b.negative.analysisFingerprint);
        QVERIFY(changed.positive.configurationFingerprint != b.positive.configurationFingerprint);
        QVERIFY(b.negative.response.consistent() && b.positive.response.consistent());
        const auto neg = AS::JointComponentService::evaluate(endPlate(2, 2), kE, Dir::Negative);
        const auto pos = AS::JointComponentService::evaluate(endPlate(2, 2), kE, Dir::Positive);
        QVERIFY(neg.fingerprint != pos.fingerprint);
    }

    void eachDirectionKeepsItsOwnHypothesesAndLimitations()
    {
        const auto b = AS::ConnectionMechanicalResponseService::evaluateBoth(endPlate(2, 1), kE, 40);
        auto has = [](const std::vector<std::string> &v, const char *text) {
            for (const auto &s : v) {
                if (s.find(text) != std::string::npos) {
                    return true;
                }
            }
            return false;
        };
        QVERIFY(has(b.positive.hypotheses, "sentido POSITIVO"));
        QVERIFY(has(b.negative.hypotheses, "sentido NEGATIVO"));
        QVERIFY(has(b.negative.limitations, "Sentido negativo"));
        QVERIFY(!has(b.positive.limitations, "Sentido negativo"));
        QVERIFY(!has(b.positive.limitations, "sentido inverso") && !has(b.negative.limitations, "sentido inverso"));   // o aviso legado de "não calculado" saiu
        QVERIFY(!QString::fromStdString(b.positive.message).contains("Sentido inverso"));
    }

    // ------------------------------------------------------------------------------------------------------------- sentidos não suportados e dados insuficientes
    void unsupportedTypologiesHaveNoNumbersInEitherDirection()
    {
        for (const int type : {NC::kShearTab, NC::kDoubleAngle, NC::kGusset, NC::kBasePlate, NC::kSplice, NC::kTubular}) {   // 143 (perfis T) = so resistencia desde o Incremento 6: ver TestBeamSplice
            NC c = AS::ConnectionService::makeDefault(type, beam(), 250.0, 400.0);
            c.nodeId = 4;
            c.memberId = 5;
            setColumn(c, 260, 146, 12.7, 7.6, 10);
            const auto b = AS::ConnectionMechanicalResponseService::evaluateBoth(c, kE, 40);
            for (const auto *r : {&b.positive, &b.negative}) {
                QVERIFY2(!r->available && !r->partial, std::to_string(type).c_str());
                QVERIFY(r->response.curves.empty() && !r->response.initialStiffness && r->response.resistances.empty());
                QVERIFY(r->response.consistent());
                QVERIFY(!r->message.empty());
            }
            QVERIFY(!b.symmetryDemonstrated);
        }
    }

    void insufficientDataGivesNoNumbersInBothDirections()
    {
        for (const double e : {0.0, -5.0, std::numeric_limits<double>::quiet_NaN()}) {
            const auto b = AS::ConnectionMechanicalResponseService::evaluateBoth(endPlate(2, 1), e, 40);
            for (const auto *r : {&b.positive, &b.negative}) {
                QVERIFY(!r->available);
                QCOMPARE(r->status, JE::ValidityStatus::InsufficientData);
                QVERIFY(r->response.curves.empty());
            }
            QVERIFY(b.negative.directionLabel.find("negativo") != std::string::npos);   // o sentido fica identificado mesmo sem resultado
        }
        NC noColumn = AS::ConnectionService::makeDefault(NC::kEndPlate, beam(), 250.0, 400.0);   // pilar não informado
        noColumn.nodeId = 4;
        noColumn.memberId = 5;
        const auto b = AS::ConnectionMechanicalResponseService::evaluateBoth(noColumn, kE, 40);
        QVERIFY(!b.positive.available && !b.negative.available);
        QVERIFY(b.note.empty());
    }

    void weldedFlangesAreSymmetricByTheirOwnData()
    {
        NC c = AS::ConnectionService::makeDefault(144, beam(), 250.0, 400.0);
        c.nodeId = 4;
        c.memberId = 5;
        setColumn(c, 260, 146, 12.7, 7.6, 10);
        const auto b = AS::ConnectionMechanicalResponseService::evaluateBoth(c, kE, 40);
        QVERIFY2(b.positive.available && b.negative.available, b.negative.message.c_str());
        QVERIFY(b.symmetryDemonstrated);
        QVERIFY(sameBits(b.positive.initialStiffnessKnm, b.negative.initialStiffnessKnm));
        QVERIFY(sameBits(b.positive.resistanceKnm, b.negative.resistanceKnm));
        QVERIFY(b.positive.analysisFingerprint != b.negative.analysisFingerprint);
    }

    // ------------------------------------------------------------------------------------------------------------- classificação e comparação por sentido
    void eachDirectionIsClassifiedWithItsOwnStiffness()
    {
        const auto b = AS::ConnectionMechanicalResponseService::evaluateBoth(slenderColumnCase(), kE, 40);
        QVERIFY(b.positive.available && b.negative.available);
        const double sp = b.positive.initialStiffnessKnm, sn = b.negative.initialStiffnessKnm;
        const double ref = 0.5 * (sp + sn) / 25.0;   // limite rígido a meio caminho: o sentido positivo (maior) é rígido pela rigidez; o negativo (menor) é semirrígido
        JE::RequiredBehaviorAssessment assessment;
        assessment.items = {itemWithRef(ref, JE::RequiredKind::Rigid)};
        NC c = slenderColumnCase();
        c.values["supMember"] = 7.0;
        c.values["supType"] = 1.0;
        const auto d = AS::ConnectionRequirementService::evaluateBoth(c, assessment, b);
        QCOMPARE(d.positive.real.finalClass, JS::StiffnessClass::Rigid);
        QCOMPARE(d.negative.real.finalClass, JS::StiffnessClass::SemiRigid);
        QVERIFY(std::abs(d.positive.real.stiffnessKnm - sp) <= 1e-6 * sp);
        QVERIFY(std::abs(d.negative.real.stiffnessKnm - sn) <= 1e-6 * sn);
        QCOMPARE(d.positive.outcome, ComparisonOutcome::Meets);
        QCOMPARE(d.negative.outcome, ComparisonOutcome::DoesNotMeet);
        QCOMPARE(d.overall, ComparisonOutcome::DoesNotMeet);   // global conservador: um sentido não atende
        QVERIFY(d.summary.find("sentido negativo") != std::string::npos);
        QVERIFY(d.positive.directionLabel.find("positivo") != std::string::npos && d.negative.directionLabel.find("negativo") != std::string::npos);
        QVERIFY(d.rule.find("não define") != std::string::npos);   // a limitação normativa é explicada
        QVERIFY(d.rule.find("Não há média") != std::string::npos);
        QVERIFY(std::abs(d.negative.real.stiffnessKnm - 0.5 * (sp + sn)) > 1.0);   // nenhuma média: cada sentido usa a sua rigidez
    }

    void globalRuleTableOverAllSixteenCombinations()
    {
        using O = ComparisonOutcome;
        const O all[] = {O::Meets, O::DoesNotMeet, O::Indeterminate, O::NotApplicable};
        for (const O p : all) {
            for (const O n : all) {
                const auto d = JE::combineDirections(withOutcome(p), withOutcome(n));
                O expected = O::Indeterminate;
                if (p == O::DoesNotMeet || n == O::DoesNotMeet) {
                    expected = O::DoesNotMeet;
                } else if (p == O::NotApplicable && n == O::NotApplicable) {
                    expected = O::NotApplicable;
                } else if (p == O::Meets && n == O::Meets) {
                    expected = O::Meets;
                }
                QVERIFY2(d.overall == expected, (JE::comparisonOutcomeName(p) + " x " + JE::comparisonOutcomeName(n)).c_str());
            }
        }
    }

    void unavailableDirectionPreventsGlobalMeeting()
    {
        const auto b = AS::ConnectionMechanicalResponseService::evaluateBoth(endPlate(2, 2), kE, 40);
        AS::ConnectionMechanicalBoth partial = b;
        partial.negative = AS::ConnectionMechanicalResult();   // sentido negativo indisponível (sem resposta)
        partial.negative.direction = Dir::Negative;
        partial.negative.directionLabel = "negativo (mesa inferior tracionada)";
        partial.negative.message = "sem modelo";
        JE::RequiredBehaviorAssessment assessment;
        assessment.items = {itemWithRef(700.0, JE::RequiredKind::Rigid)};   // positivo da ligação 2x2 (S ~ 23683) é rígido => atende
        NC c = endPlate(2, 2);
        c.values["supMember"] = 7.0;
        const auto d = AS::ConnectionRequirementService::evaluateBoth(c, assessment, partial);
        QCOMPARE(d.positive.outcome, ComparisonOutcome::Meets);
        QCOMPARE(d.negative.outcome, ComparisonOutcome::Indeterminate);
        QCOMPARE(d.overall, ComparisonOutcome::Indeterminate);   // não se declara atendimento global com um sentido indisponível
        QVERIFY(d.summary.find("Não se declara atendimento global") != std::string::npos);
        QVERIFY(!d.negative.real.available);
        const QString mem = QString::fromStdString(d.memory());
        QVERIFY(mem.contains("RESULTADO GLOBAL") && mem.contains("sentido negativo") && mem.contains("sentido positivo"));
    }

    void bothDirectionsMeetingGivesGlobalMeeting()
    {
        const auto b = AS::ConnectionMechanicalResponseService::evaluateBoth(endPlate(2, 2), kE, 40);   // simétrica: S ~ 23683
        JE::RequiredBehaviorAssessment assessment;
        assessment.items = {itemWithRef(700.0, JE::RequiredKind::Rigid)};
        NC c = endPlate(2, 2);
        c.values["supMember"] = 7.0;
        const auto d = AS::ConnectionRequirementService::evaluateBoth(c, assessment, b);
        QCOMPARE(d.positive.outcome, ComparisonOutcome::Meets);
        QCOMPARE(d.negative.outcome, ComparisonOutcome::Meets);
        QCOMPARE(d.overall, ComparisonOutcome::Meets);
        QVERIFY(d.summary.find("dois sentidos") != std::string::npos);
    }

    // ---- Frente D: rigidez inicial das bases, so sem tracao nos chumbadores ----------------------------------------------------------------------------------
    // Ec pela NBR 6118:2023, 8.2.8 (valores conferidos a mao na pagina da norma): fck 25 granito: Eci = 1,0 x 5600 x raiz(25) = 28000; alphaI = 0,8 + 0,2 x 25/80 = 0,8625;
    // Ecs = 24150 MPa. Basalto (1,2): Eci = 33600, Ecs = 28980. fck 60 (> 50): Eci = 21,5e3 x 1,0 x (6 + 1,25)^(1/3) = 41612; alphaI = 0,95; Ecs = 39531.
    void d1_concreteModulusFollowsNbr6118WithTheDeclaredAggregate()
    {
        const auto granite = JC::concreteModulusNbr6118(25.0, JC::aggregateAlphaE(1));
        QVERIFY(granite.ok);
        QVERIFY(std::abs(granite.eci - 28000.0) < 1e-6);
        QVERIFY(std::abs(granite.alphaI - 0.8625) < 1e-12);
        QVERIFY(std::abs(granite.ecs - 24150.0) < 1e-6);
        QVERIFY(std::abs(JC::concreteModulusNbr6118(25.0, JC::aggregateAlphaE(2)).ecs - 28980.0) < 1e-6);   // basalto/diabasio
        QCOMPARE(JC::aggregateAlphaE(3), 0.9);   // calcario
        QCOMPARE(JC::aggregateAlphaE(4), 0.7);   // arenito
        const auto high = JC::concreteModulusNbr6118(60.0, 1.0);
        QVERIFY(std::abs(high.eci - 41611.92388674882) < 1e-6);
        QVERIFY(std::abs(high.ecs - 39531.32769241138) < 1e-6);
        // nada presumido: agregado nao informado (0) ou fora da lista nao da alphaE nem Ec
        QCOMPARE(JC::aggregateAlphaE(0), 0.0);
        QCOMPARE(JC::aggregateAlphaE(9), 0.0);
        QVERIFY(!JC::concreteModulusNbr6118(25.0, JC::aggregateAlphaE(0)).ok);
        QVERIFY(!JC::concreteModulusNbr6118(0.0, 1.0).ok);
    }

    // Classificacao de base, EN 1993-1-8, 5.2.2.5(2). E = 210000, Ic = 1e8 mm4, Ac = 5000 mm2, fy = 345: i = 141,42 mm; lambda1 = pi raiz(E/fy) = 77,52.
    // Lc 4000: lambda0 = 0,365 <= 0,5 (5.2a: sem exigencia). Lc 8000: lambda0 = 0,730 -> 5.2b: 7 (2 x 0,730 - 1) E I/L = 8446 kN.m/rad. Lc 60000: lambda0 = 5,47 >= 3,93 -> 5.2c:
    // 48 E I/L = 16800. Nao contraventada (5.2d): 30 E I/L (4000: 157500; 8000: 78750).
    void d3_columnBaseClassificationFollowsEn5225()
    {
        JC::ColumnBaseClassInput in;
        in.sjIni = 1.0e9;
        in.columnLength = 4000.0;
        in.inertia = 1.0e8;
        in.area = 5000.0;
        in.fy = 345.0;
        in.steelModulus = 210000.0;
        in.bracing = 1;
        auto r = JC::classifyColumnBase(in);
        QVERIFY(r.clause == "5.2a" && r.kind == JC::ColumnBaseClass::Rigid && r.required == 0.0);
        QVERIFY(std::abs(r.lambda0 - 0.3649) < 1e-3);
        in.columnLength = 8000.0;
        in.sjIni = 8.5e9;   // > 8446 kN.m/rad
        r = JC::classifyColumnBase(in);
        QVERIFY(r.clause == "5.2b" && std::abs(r.required / 1e6 - 8446.4566) < 1e-3);
        QVERIFY(r.kind == JC::ColumnBaseClass::Rigid);
        in.sjIni = 8.4e9;   // < 8446
        QVERIFY(JC::classifyColumnBase(in).kind == JC::ColumnBaseClass::NotRigid);
        in.columnLength = 60000.0;
        r = JC::classifyColumnBase(in);
        QVERIFY(r.clause == "5.2c" && std::abs(r.required / 1e6 - 16800.0) < 1e-6);
        in.bracing = 2;   // nao contraventada: "caso contrario" 30 E I/L, sem lambda0
        in.columnLength = 4000.0;
        r = JC::classifyColumnBase(in);
        QVERIFY(r.clause == "5.2d" && std::abs(r.required / 1e6 - 157500.0) < 1e-6);
        QVERIFY(r.kind == JC::ColumnBaseClass::NotRigid);   // Sj,ini = 1e9 N.mm/rad = 1000 kN.m/rad < 157500
        // contraventamento nao declarado (ou dado do pilar ausente): nada de classificacao conclusiva
        in.bracing = 0;
        r = JC::classifyColumnBase(in);
        QVERIFY(r.kind == JC::ColumnBaseClass::Undetermined && !r.missing.empty());
        in.bracing = 1;
        in.inertia = 0.0;
        QVERIFY(JC::classifyColumnBase(in).kind == JC::ColumnBaseClass::Undetermined);
    }

    NC baseWith(int agg, double ecUser)
    {
        AS::ConnectionService::BeamInfo col;
        col.fy = 345.0;
        col.fu = 450.0;
        col.name = "W 310 x 38.7";
        col.family = "W Laminado";
        col.depth = 310.0;
        col.bf = 165.0;
        col.tw = 5.8;
        col.tf = 9.7;
        NC c = AS::ConnectionService::makeDefault(NC::kBasePlate, col, 250.0, 400.0);
        c.values["concAgg"] = agg;
        c.values["concEc"] = ecUser;
        return c;
    }
    static AS::ConnectionService::Forces compressionOnly(double nKn, double mKnm)
    {
        AS::ConnectionService::Forces f;
        AS::ConnectionService::ForceCase fc;
        fc.name = "C1";
        fc.axial = -nKn * 1000.0;   // + tracao
        fc.moment = mKnm * 1e6;
        fc.momentMajor = mKnm * 1e6;   // Mx; My = 0: flexao uniaxial no eixo forte
        fc.momentMinor = 0.0;
        f.cases = {fc};
        f.axial = fc.axial;
        f.moment = fc.moment;
        return f;
    }
    static AS::BaseColumnData columnOf(double lengthMm)
    {
        return AS::BaseStiffnessService::columnFromModel(lengthMm, 4.94e-3, 8.581e-5, 1.0e-6, 345.0);   // W 310 x 38.7: modelo em SI (m2, m4)
    }

    // O servico: Sj,ini so com Ec derivado do agregado declarado, E sem tracao em NENHUMA combinacao; o que falta ou tem tracao e indeterminado (⁇), nunca um numero.
    void d1_baseStiffnessServiceGivesSjIniOnlyWithoutAnchorTension()
    {
        const auto compression = compressionOnly(500.0, 20.0);   // e = 40 mm << (d - tf)/2: sem tracao
        // sem agregado e sem Ec: dados ausentes (nada presumido)
        auto none = AS::BaseStiffnessService::evaluate(baseWith(0, 0.0), compression, columnOf(4000.0), 1, kE);
        QVERIFY(none.applicable && !none.available);
        QVERIFY2(none.reason.find("agregado") != std::string::npos && none.reason.find("⁇") != std::string::npos, none.reason.c_str());
        // agregado declarado: Sj,ini calculada, igual a funcao de projeto com o Ecs da NBR 6118
        auto granite = AS::BaseStiffnessService::evaluate(baseWith(1, 0.0), compression, columnOf(4000.0), 1, kE);
        QVERIFY2(granite.available, granite.reason.c_str());
        QVERIFY(std::abs(granite.concreteModulusMPa - 24150.0) < 1e-6);
        QVERIFY(granite.sjIniKnm > 0.0);
        // Ec informado pelo usuario substitui o derivado; a rigidez (k13) e proporcional a Ec
        const auto edited = AS::BaseStiffnessService::evaluate(baseWith(0, 48300.0), compression, columnOf(4000.0), 1, kE);
        QVERIFY2(edited.available, edited.reason.c_str());
        QVERIFY(std::abs(edited.sjIniKnm / granite.sjIniKnm - 2.0) < 1e-9);
        // GUARDA: qualquer combinacao que possa tracionar os chumbadores -> indeterminado, mesmo que as outras estejam sem tracao
        AS::ConnectionService::Forces mixed = compression;
        AS::ConnectionService::ForceCase tension;
        tension.name = "C2";
        tension.axial = 100.0e3;   // tracao
        tension.moment = 5.0e6;
        mixed.cases.append(tension);
        auto guarded = AS::BaseStiffnessService::evaluate(baseWith(1, 0.0), mixed, columnOf(4000.0), 1, kE);
        QVERIFY(!guarded.available && guarded.sjIniKnm == 0.0);
        QVERIFY2(guarded.reason.find("⁇") != std::string::npos && guarded.reason.find("C2") != std::string::npos, guarded.reason.c_str());
        // compressao com excentricidade grande (e = M/N >= (d - tf)/2 = 150 mm) tambem traciona um lado
        auto eccentric = AS::BaseStiffnessService::evaluate(baseWith(1, 0.0), compressionOnly(100.0, 30.0), columnOf(4000.0), 1, kE);   // e = 300 mm
        QVERIFY(!eccentric.available);
        // sem esforcos: nao ha como confirmar o dominio
        auto noForces = AS::BaseStiffnessService::evaluate(baseWith(1, 0.0), std::nullopt, columnOf(4000.0), 1, kE);
        QVERIFY(!noForces.available && noForces.reason.find("⁇") != std::string::npos);
        // a declaracao do metodo e dos desvios fica na memoria do calculo, com o texto exato pedido
        const std::string text = "método simplificado da EN 1993-1-8; rigidez calculada menor que a do MEF em cerca de 22 % a 25 % neste domínio; o requerido pode ser comparado de forma conservadora ou não conservadora dentro dessa faixa";
        QCOMPARE(AS::BaseStiffnessResult::declaration(), text);
        bool inLines = false;
        for (const std::string &line : granite.lines) {
            inLines = inLines || line.find(text) != std::string::npos;
        }
        QVERIFY(inLines);
        // outras tipologias nao sao base
        QVERIFY(!AS::BaseStiffnessService::evaluate(endPlate(2, 2), compression, columnOf(4000.0), 1, kE).applicable);
    }

    // Classificacao dentro do servico: so com pilar do modelo e contraventamento declarado; "nao declarado" mostra so o Sj,ini e o requerido fica ⁇
    void d3_baseClassificationNeedsModelColumnAndDeclaredBracing()
    {
        const auto forces = compressionOnly(500.0, 20.0);
        const auto undeclared = AS::BaseStiffnessService::evaluate(baseWith(1, 0.0), forces, columnOf(4000.0), 0, kE);
        QVERIFY(undeclared.available);   // o Sj,ini aparece mesmo sem contraventamento
        QVERIFY(undeclared.classKind == JC::ColumnBaseClass::Undetermined);
        QVERIFY2(undeclared.classification.find("⁇") != std::string::npos && undeclared.classification.find("contraventamento") != std::string::npos, undeclared.classification.c_str());
        const auto noColumn = AS::BaseStiffnessService::evaluate(baseWith(1, 0.0), forces, AS::BaseColumnData {}, 1, kE);
        QVERIFY(noColumn.available && noColumn.classKind == JC::ColumnBaseClass::Undetermined);
        const auto braced = AS::BaseStiffnessService::evaluate(baseWith(1, 0.0), forces, columnOf(4000.0), 1, kE);
        QVERIFY2(braced.classKind == JC::ColumnBaseClass::Rigid, braced.classification.c_str());   // lambda0 = 0,40 <= 0,5: 5.2a
        QVERIFY(braced.classification.find("5.2a") != std::string::npos);
        const auto unbraced = AS::BaseStiffnessService::evaluate(baseWith(1, 0.0), forces, columnOf(4000.0), 2, kE);
        QVERIFY(unbraced.classification.find("5.2d") != std::string::npos);
        QVERIFY(std::abs(unbraced.requiredKnm - 30.0 * kE * 8.581e7 / 4000.0 / 1e6) < 1e-6);   // 30 E I / L = 128715 kN.m/rad
        // conversao do modelo (SI) para mm: A = 4,94e-3 m2 = 4940 mm2; I = 8,581e-5 m4 = 8,581e7 mm4 (a maior das duas inercias)
        const auto col = columnOf(4000.0);
        QVERIFY(std::abs(col.areaMm2 - 4940.0) < 1e-6 && std::abs(col.inertiaMm4 - 8.581e7) < 1e-3);
        QVERIFY(AS::BaseStiffnessService::columnFromModel(4000.0, 0.0, 0.0, 0.0, 345.0).inertiaMm4 == 0.0);   // ausente = 0 (nunca presumido)
    }

    // 1.1: plano de flexao do pilar. A EN 5.2.2.5 pede a inercia do pilar NO PLANO da ligacao; o modelo da Mx (eixo de Iz) e My por combinacao. Sem o eixo forte em Mx
    // ou com flexao fora do eixo forte (|My| > 5 % |Mx|) a classificacao fica ⁇ com a razao "plano de flexao do pilar nao determinado"; o Sj,ini continua aparecendo.
    void d3_classificationNeedsTheBendingPlaneOfTheColumn()
    {
        const NC base = baseWith(1, 0.0);
        const std::string reason = "plano de flexão do pilar não determinado";
        // pilar girado 90 graus (Iz < Iy): o eixo de Mx e o fraco
        const auto rotated = AS::BaseStiffnessService::columnFromModel(4000.0, 4.94e-3, 1.0e-6, 8.581e-5, 345.0);
        QVERIFY(!rotated.strongAxisInPlane);
        auto r = AS::BaseStiffnessService::evaluate(base, compressionOnly(500.0, 20.0), rotated, 1, kE);
        QVERIFY(r.available && r.classKind == JC::ColumnBaseClass::Undetermined);
        QVERIFY2(r.classification.find(reason) != std::string::npos, r.classification.c_str());
        // flexao biaxial: My = 20 % de Mx
        auto biaxial = compressionOnly(500.0, 20.0);
        biaxial.cases[0].momentMinor = 0.2 * biaxial.cases[0].momentMajor;
        r = AS::BaseStiffnessService::evaluate(base, biaxial, columnOf(4000.0), 1, kE);
        QVERIFY(r.available && r.classKind == JC::ColumnBaseClass::Undetermined);
        QVERIFY2(r.classification.find(reason) != std::string::npos && r.classification.find("My") != std::string::npos, r.classification.c_str());
        // momentos por eixo nao informados pelo modelo
        auto unknown = compressionOnly(500.0, 20.0);
        unknown.cases[0].momentMajor = -1.0;
        unknown.cases[0].momentMinor = -1.0;
        r = AS::BaseStiffnessService::evaluate(base, unknown, columnOf(4000.0), 1, kE);
        QVERIFY(r.available && r.classKind == JC::ColumnBaseClass::Undetermined);
        QVERIFY2(r.classification.find(reason) != std::string::npos, r.classification.c_str());
        // dentro da tolerancia (My = 5 % de Mx) e eixo forte: classifica (5.2a, lambda0 = 0,40)
        auto nearUniaxial = compressionOnly(500.0, 20.0);
        nearUniaxial.cases[0].momentMinor = 0.05 * nearUniaxial.cases[0].momentMajor;
        r = AS::BaseStiffnessService::evaluate(base, nearUniaxial, columnOf(4000.0), 1, kE);
        QVERIFY2(r.classKind == JC::ColumnBaseClass::Rigid, r.classification.c_str());
        // o criterio fica escrito na memoria do calculo (ficha e memorial)
        bool documented = false;
        for (const std::string &line : r.lines) {
            documented = documented || line.find("Plano de flexão do pilar") != std::string::npos;
        }
        QVERIFY(documented);
    }

    // No estado da ligacao: base so rigidez (nenhuma curva), com a declaracao; com tracao, ⁇; as demais tipologias nao mudam
    void d1_connectionStateOfABaseIsStiffnessOnlyOrIndeterminate()
    {
        AS::StateInputs in;
        in.youngMPa = kE;
        in.withMechanical = true;
        in.forces = compressionOnly(500.0, 20.0);
        in.baseColumn = columnOf(4000.0);
        in.context.bracingCondition = 1;
        const NC base = baseWith(1, 0.0);
        const auto st = AS::ConnectionStateService::compute(base, in);
        QCOMPARE(st.mechanical, AS::MechanicalStatus::StiffnessOnly);
        QVERIFY(st.sjIniKnm > 0.0 && st.mjRdKnm == 0.0);   // sem Mj,Rd e sem curva
        QVERIFY(AS::ConnectionStateService::mechanicalText(st).contains(QStringLiteral("só rigidez")));
        QCOMPARE(AS::ConnectionStateService::stiffnessMethodNote(st).toStdString(), AS::BaseStiffnessResult::declaration());
        QVERIFY(st.mechanicalNote.contains(QStringLiteral("5.2.2.5(2)")));
        // tracao: indeterminado, sem numero
        AS::ConnectionService::ForceCase tension;
        tension.name = "T";
        tension.axial = 200.0e3;
        in.forces->cases.append(tension);
        const auto tens = AS::ConnectionStateService::compute(base, in);
        QCOMPARE(tens.mechanical, AS::MechanicalStatus::Unavailable);
        QVERIFY(tens.sjIniKnm == 0.0 && !tens.baseStiffnessDeclaration);
        QCOMPARE(AS::ConnectionStateService::mechanicalText(tens), QStringLiteral("⁇ indeterminado"));
        // sem contraventamento declarado: Sj,ini aparece e o requerido fica ⁇
        in.forces = compressionOnly(500.0, 20.0);
        in.context.bracingCondition = 0;
        const auto undeclared = AS::ConnectionStateService::compute(base, in);
        QCOMPARE(undeclared.mechanical, AS::MechanicalStatus::StiffnessOnly);
        QCOMPARE(undeclared.requirement, AS::RequirementStatus::Indeterminate);
        // arquivo antigo (sem os campos novos): a resistencia nao muda; so o Sj,ini fica ⁇ por dados ausentes
        NC old = baseWith(1, 0.0);
        old.values.remove(QStringLiteral("concAgg"));
        old.values.remove(QStringLiteral("concEc"));
        const auto withKeys = AS::ConnectionService::evaluate(baseWith(0, 0.0), *in.forces, AS::ConnectionService::withoutModel());
        const auto withoutKeys = AS::ConnectionService::evaluate(old, *in.forces, AS::ConnectionService::withoutModel());
        QCOMPARE(withoutKeys.checks.size(), withKeys.checks.size());
        QCOMPARE(withoutKeys.maxRatio, withKeys.maxRatio);
        const auto oldState = AS::ConnectionStateService::compute(old, in);
        QCOMPARE(oldState.mechanical, AS::MechanicalStatus::Unavailable);
        QVERIFY(oldState.mechanicalNote.contains(QStringLiteral("agregado")));
    }
};

QTEST_MAIN(TestMechanicalDirections)
#include "TestMechanicalDirections.moc"
