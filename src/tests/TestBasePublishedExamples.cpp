// Fase 10 / Frente G2: bases de pilar contra exemplos PUBLICADOS no dominio COM tracao nos chumbadores (codigo DESLIGADO no produto).
// Fontes: Oliveira (UFMG, 2015), exemplo 3, item 6.4, Tabelas 6.9 e 6.10 (PDF p. 211-212); SCI P398 (2013), Exemplo E.1; JRC 2015, 2.3.7.
// Nada aqui e calibrado: onde o publicado nao fecha, o teste registra o erro (docs/validacao_mcalclig/REFERENCIAS_PUBLICADAS.md).
// Variavel STRUCTURA_BASES_EVIDENCE = caminho de um CSV com todas as linhas (caso, grandeza, publicado, programa, erro %).
#include "design/JointComponents.h"

#include <QFile>
#include <QTextStream>
#include <QtTest/QtTest>

#include <cmath>
#include <vector>

namespace JC = Structura::Design::JointComponents;

namespace {

// situacao: "validado" (erro <= 5 % sem premissa extra), "diverge (documentado)" (o programa NAO reproduz o publicado; nao conta como validacao nem como aprovado) ou "nao avaliado"
struct Row {
    QString source, item, quantity;
    double published, program;
    QString status;
};
std::vector<Row> g_rows;
double pct(double program, double published) { return 100.0 * (program - published) / published; }
void add(const QString &s, const QString &i, const QString &q, double published, double program)
{
    const double e = std::abs(pct(program, published));
    g_rows.push_back({s, i, q, published, program, e <= 5.0 ? QStringLiteral("validado") : QStringLiteral("diverge (documentado)")});
}
void addUnevaluated(const QString &s, const QString &i, const QString &q, double published, const QString &why)
{
    g_rows.push_back({s, i, q + QStringLiteral(" [") + why + QStringLiteral("]"), published, 0.0, QStringLiteral("não avaliado")});
}

struct OliveiraCase {
    double tp, ftKn, fcKn, mKnm, sKnmRad;
    int mode;   // 2, 12, 3 (1-2 = 12)
};
const OliveiraCase kOliveira[] = {
    {15.875, 229.6, 302.1, 44.5, 1.38e5, 2}, {19.05, 253.1, 377.9, 49.1, 1.41e5, 2}, {22.225, 280.9, 460.4, 54.5, 1.44e5, 2},
    {25.40, 307.6, 549.6, 59.6, 1.24e5, 12}, {28.575, 317.2, 617.0, 61.5, 1.25e5, 3}, {31.75, 317.2, 617.0, 61.5, 1.25e5, 3},
};

// Geometria da Figura 6.13 (PDF p. 210), lida na figura: W150x29,8 (d 157, bf 153, tf 9,3); placa 340 x 280 mm; SEIS chumbadores Ø1" (furo Ø27), TRES POR LADO,
// em 3 fileiras a 50/140/230 mm (cotas 50-90-90-50) e a 240 mm entre lados (50-240-50); solda 6 mm; fy da placa 250 MPa; fck = fgk = 30 MPa.
constexpr double kD = 157.0, kBf = 153.0, kTf = 9.3, kPlateB = 280.0, kGaugeX = 240.0, kGaugeY = 90.0, kEdge = 50.0, kLeg = 6.0, kFy = 250.0, kFub = 380.0;
constexpr int kAnchorsPerSide = 3;
constexpr double kPi = 3.14159265358979323846;
// Area resistente a tracao do chumbador de 1" (rosca UNC 8 fios/pol): 0,606 pol2 = 391 mm2 (tabela de roscas UNC, AISC Manual; confere com ASME B1.1,
// pi/4 (d - 0,9743 p)^2 = 390,8 mm2). NAO e a area bruta (506,7 mm2). Valor de tabela, nao conferido em texto da pasta normas/.
const double kAnchorStressArea = 0.606 * 25.4 * 25.4;

struct OliveiraResult {
    double ft, fc, m, s;
    int mode;
    bool prying;
    double leff, mm, sumFt;
};

// Sem nenhuma inferencia a partir do publicado: Ft,Rd = 0,9 fub As / gammaM2 (EN Tabela 3.4, gammaM2 = 1,25), As = area resistente do 1", 3 chumbadores por lado,
// Lb pela EN (8 d + graute + placa + arruela + meia porca), fjd = 0,85 fck / 1,5. `rowsForPrying` = nb da condicao Lb* = 8,8 m3 As nb / (Sleff tp3) (Tabela 6.2, AC2).
OliveiraResult oliveira(const OliveiraCase &c, double rowsForPrying, double ec)
{
    const double m = 0.5 * kGaugeX - 0.5 * kD - 0.8 * kLeg;
    const double leff = JC::baseAnchorRowEffectiveLength(m, kEdge, kEdge, kGaugeY, kPlateB);
    const double lb = JC::anchorElongationLength(25.4, 50.0, c.tp, 4.0, 22.2);
    const double ftBolt = 0.9 * kFub * kAnchorStressArea / 1.25;
    const auto t = JC::baseTensionTStubResistance(leff, c.tp, kFy, m, kEdge, ftBolt, kAnchorsPerSide, lb, kAnchorStressArea, 1.0, rowsForPrying);
    const double fjd = 0.85 * 30.0 / 1.5;
    const auto cc = JC::baseCompressionTStubResistance(fjd, c.tp, kFy, kTf, kBf, kPlateB, 1.0);
    const double zT = 0.5 * kGaugeX, zC = 0.5 * (kD - kTf);
    const auto mj = JC::baseMomentResistanceTensionCompression(t.resistance, cc.resistance, zT, zC, 0.0, 1.0);
    const double k15 = JC::k15BasePlateBending(leff, c.tp, m, t.prying), k16 = JC::k16AnchorTension(kAnchorsPerSide * kAnchorStressArea, lb, t.prying);
    JC::BaseStiffnessInput in;
    in.kTensionLeft = in.kTensionRight = 1.0 / (1.0 / k15 + 1.0 / k16);
    in.kCompressionLeft = in.kCompressionRight = JC::k13ConcreteCompression(ec, kTf + 2.0 * 1.25 * c.tp, std::min(kBf + 2.0 * 1.25 * c.tp, kPlateB), 210000.0);
    in.zTensionLeft = in.zTensionRight = zT;
    in.zCompressionLeft = in.zCompressionRight = zC;
    in.moment = 1.0e6;
    const auto s = JC::baseRotationalStiffness(in);
    return {t.resistance / 1e3, cc.resistance / 1e3, mj.moment / 1e6, s.stiffness / 1e6, t.mode, t.prying, leff, m, 3.0 * ftBolt / 1e3};
}

} // namespace

class TestBasePublishedExamples : public QObject {
    Q_OBJECT
private slots:
    // VALIDACAO: Tabelas 6.9 e 6.10 do Oliveira, sem inferencia. Chumbadores: 3 por lado, As = 391 mm2, gammaM2 = 1,25; alavanca com nb = 3 (numero de chumbadores do T-stub)
    void oliveiraResistanceAndFailureModesAreValidatedWithoutInference()
    {
        const double sumFt = 3.0 * 0.9 * kFub * kAnchorStressArea / 1.25;
        add(QStringLiteral("Oliveira 2015, 6.4"), QStringLiteral("modo 3"), QStringLiteral("SFt,Rd por lado (kN), 3 x 0,9 fub As / 1,25"), 317.2, sumFt / 1e3);
        QVERIFY2(std::abs(pct(sumFt / 1e3, 317.2)) < 5.0, qPrintable(QString::number(sumFt)));
        for (const auto &c : kOliveira) {
            const auto r = oliveira(c, 3.0, 30000.0);
            const QString id = QStringLiteral("t=%1").arg(c.tp);
            add(QStringLiteral("Oliveira 2015, 6.4"), id, QStringLiteral("FT,Rd (kN)"), c.ftKn, r.ft);
            add(QStringLiteral("Oliveira 2015, 6.4"), id, QStringLiteral("FC,Rd (kN)"), c.fcKn, r.fc);
            add(QStringLiteral("Oliveira 2015, 6.4"), id, QStringLiteral("Mj,Rd (kN.m)"), c.mKnm, r.m);
            QVERIFY(std::abs(r.mm - 36.7) < 1e-9);
            QVERIFY2(std::abs(r.leff - 140.0) < 1e-9, qPrintable(QString::number(r.leff)));
            QCOMPARE(r.mode, c.mode);
            QVERIFY2(std::abs(pct(r.ft, c.ftKn)) < 5.0, qPrintable(id + QString::number(r.ft)));
            QVERIFY2(std::abs(pct(r.m, c.mKnm)) < 5.0, qPrintable(id + QString::number(r.m)));
        }
        // FC,Rd com fjd = 0,85 fck / 1,5 = 17 MPa (valor de calculo, nao inferido): t ate 25,40 dentro de 0,5 %; t = 28,58 dentro de 5 %
        for (int i = 0; i < 5; ++i)
            QVERIFY2(std::abs(pct(oliveira(kOliveira[i], 3.0, 30000.0).fc, kOliveira[i].fcKn)) < 5.0, qPrintable(QString::number(i)));
    }

    // DIVERGENCIA DOCUMENTADA: o pareamento nb da condicao de alavanca decide o modo; com nb = 1 ou 1,5 (T-stub lido como "uma fileira") t = 19,05 e 22,23 divergem
    void documentedDivergence_leverConditionPairingDecidesTheMode()
    {
        for (const double nb : {1.0, 1.5}) {
            const auto r19 = oliveira(kOliveira[1], nb, 30000.0);
            const auto r22 = oliveira(kOliveira[2], nb, 30000.0);
            add(QStringLiteral("Oliveira 2015, 6.4"), QStringLiteral("t=19.05, nb=%1").arg(nb), QStringLiteral("FT,Rd (kN)"), 253.1, r19.ft);
            add(QStringLiteral("Oliveira 2015, 6.4"), QStringLiteral("t=22.225, nb=%1").arg(nb), QStringLiteral("FT,Rd (kN)"), 280.9, r22.ft);
            QVERIFY(pct(r19.ft, 253.1) < -30.0 && pct(r22.ft, 280.9) < -15.0);
        }
    }

    // DIVERGENCIA DOCUMENTADA: concreto sob a mesa para as chapas mais grossas
    void documentedDivergence_concreteBearingForThickPlates()
    {
        const auto r = oliveira(kOliveira[5], 3.0, 30000.0);
        QVERIFY(pct(r.fc, 617.0) > 10.0);   // o autor aplica um limite que o texto nao descreve
    }

    // DIVERGENCIA DOCUMENTADA: Sj,ini do Oliveira e DESCARTADO como evidencia. A Figura 6.14 mostra que o valor publicado (~1,4e5 kN.m/rad) e a inclinacao das curvas do
    // proprio autor (M = 30 kN.m em ~0,0003 rad), isto e, o metodo dele, fora da EN; a EN completa dá de 16 a 18 % do valor publicado.
    void documentedDivergence_oliveiraRotationalStiffnessIsDiscardedAsEvidence()
    {
        for (const auto &c : kOliveira) {
            const auto r = oliveira(c, 3.0, 30000.0);
            add(QStringLiteral("Oliveira 2015, 6.4 (descartado)"), QStringLiteral("t=%1").arg(c.tp), QStringLiteral("Sj,ini (kN.m/rad)"), c.sKnmRad, r.s);
            QVERIFY2(r.s > 0.0, "Sj,ini nao calculada");
            QVERIFY2(r.s < 0.5 * c.sKnmRad, "a EN completa passou de 50 % do publicado: rever a analise");
        }
    }

    // SCI P398, Exemplo E.1: T-stub comprimido (concreto) e tracionado, Mj,Rd da Tabela 6.7 nas duas situacoes
    void p398ExampleE1()
    {
        const auto fc = JC::baseCompressionTStubResistance(17.0, 50.0, 255.0, 18.7, 307.4, 600.0, 1.0);
        add(QStringLiteral("SCI P398 E.1"), QStringLiteral("concreto"), QStringLiteral("Fc,pl,Rd (kN)"), 2193.0, fc.resistance / 1e3);
        QVERIFY(std::abs(pct(fc.resistance / 1e3, 2193.0)) < 0.5);
        // 4 chumbadores M24 8.8 por fileira (Ft,Rd = 203 kN cada), leff = 300, m = 60, e = 75; sem alavanca (Lb grande)
        const auto ft = JC::baseTensionTStubResistance(300.0, 50.0, 255.0, 60.0, 75.0, 203.0e3, 4, 1.0e5, 353.0, 1.0);
        add(QStringLiteral("SCI P398 E.1"), QStringLiteral("tracao"), QStringLiteral("FT,Rd (kN)"), 812.0, ft.resistance / 1e3);
        QCOMPARE(ft.mode, 3);
        QVERIFY(std::abs(pct(ft.resistance / 1e3, 812.0)) < 0.5);
        // o exemplo nao publica Mj,Rd: as razoes publicadas sao NL,T / FT,Rd = 799/812 e NR,T / Fc,pl,Rd = 2144/2193.
        // Pela Tabela 6.7 (zT = 225, zC = 148): situacao 1 (N = -2000, M = 350) e situacao 2 (N = -350, M = 350).
        const double fcRd = fc.resistance;
        const auto s1 = JC::baseMomentResistanceTensionCompression(ft.resistance, fcRd, 225.0, 148.0, -2000e3, 350e6);
        const auto s2 = JC::baseMomentResistanceTensionCompression(ft.resistance, fcRd, 225.0, 148.0, -350e3, 350e6);
        QVERIFY(s1.ok && s2.ok);
        add(QStringLiteral("SCI P398 E.1"), QStringLiteral("situacao 1"), QStringLiteral("MEd / Mj,Rd (publicado: 2144/2193)"), 2144.0 / 2193.0, 350e6 / s1.moment);
        add(QStringLiteral("SCI P398 E.1"), QStringLiteral("situacao 2"), QStringLiteral("MEd / Mj,Rd (publicado: 799/812)"), 799.0 / 812.0, 350e6 / s2.moment);
        QVERIFY(std::abs(pct(350e6 / s1.moment, 2144.0 / 2193.0)) < 1.0);
        QVERIFY(std::abs(pct(350e6 / s2.moment, 799.0 / 812.0)) < 1.0);
    }

    // JRC 2015, 2.3.7: FT,1-2 e FT,3 do T-stub com dois chumbadores M22 (a base tem tracao); Sj,ini ja esta em TestMechanicalDirections
    void jrcExample237Tension()
    {
        const double ftBolt = 0.9 * 470.0 * 303.0 / 1.25;   // Bt,Rd
        const auto t = JC::baseTensionTStubResistance(210.0, 30.0, 235.0, 53.2, 80.0, ftBolt, 2, 219.5, 303.0, 1.0);
        QCOMPARE(t.mode, 3);
        add(QStringLiteral("JRC 2015, 2.3.7"), QStringLiteral("FT,3,Rd"), QStringLiteral("FT,Rd (kN)"), 205.1, t.resistance / 1e3);
        QVERIFY(std::abs(pct(t.resistance / 1e3, 205.1)) < 0.5);
        const auto t12 = JC::baseTensionTStubResistance(210.0, 30.0, 235.0, 53.2, 80.0, 1.0e9, 2, 219.5, 303.0, 1.0);   // chumbador "infinito": governa o modo 1-2
        QCOMPARE(t12.mode, 12);
        add(QStringLiteral("JRC 2015, 2.3.7"), QStringLiteral("FT,1-2,Rd"), QStringLiteral("FT,Rd (kN)"), 417.4, t12.resistance / 1e3);
        QVERIFY(std::abs(pct(t12.resistance / 1e3, 417.4)) < 0.5);
    }

    // guarda: fora dos trechos da Tabela 6.7 implementados nao ha resultado
    void momentResistanceOutsideTheImplementedRowsReturnsNothing()
    {
        QVERIFY(!JC::baseMomentResistanceTensionCompression(100e3, 100e3, 100.0, 50.0, -100e3, 1e6).ok);   // e = -10 mm, dentro de (-zC, 0): ambos comprimidos
        QVERIFY(!JC::baseMomentResistanceTensionCompression(0.0, 100e3, 100.0, 50.0, 0.0, 1e6).ok);
        QVERIFY(JC::baseMomentResistanceTensionCompression(100e3, 80e3, 100.0, 50.0, 0.0, 1e6).ok);
    }

    void cleanup() {}
    // casos publicados que o programa nao reproduz por falta de dado ou de modelo (nao entram como validacao nem como divergencia)
    void unevaluatedPublishedCases()
    {
        addUnevaluated(QStringLiteral("CBFEM book 10.3 (ensaio Bajer 2014)"), QStringLiteral("HEB 240"), QStringLiteral("Sj,ini medido (MNm/rad)"), 10.0, QStringLiteral("posicao dos chumbadores nao definida no texto"));
        addUnevaluated(QStringLiteral("CBFEM book 10.3"), QStringLiteral("SHS 150x16"), QStringLiteral("Sj,ini CM (MNm/rad)"), 29.0, QStringLiteral("perfil tubular: o codigo das bases e de perfil I"));
        addUnevaluated(QStringLiteral("CBFEM book 10.2"), QStringLiteral("IPE 330 / HEB 200"), QStringLiteral("Sj,ini CM (MNm/rad)"), 40.2, QStringLiteral("geometria da chapa so na figura"));
        QVERIFY(true);
    }

    void cleanupTestCase()
    {
        int validated = 0, diverges = 0, unevaluated = 0;
        for (const auto &r : g_rows) {
            validated += r.status == QStringLiteral("validado");
            diverges += r.status == QStringLiteral("diverge (documentado)");
            unevaluated += r.status == QStringLiteral("não avaliado");
        }
        qInfo() << "Linhas de evidencia: validado" << validated << "| diverge (documentado)" << diverges << "| nao avaliado" << unevaluated;
        const QByteArray path = qgetenv("STRUCTURA_BASES_EVIDENCE");
        if (path.isEmpty())
            return;
        QFile f(QString::fromLocal8Bit(path));
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
            return;
        QTextStream out(&f);
        out.setEncoding(QStringConverter::Utf8);
        out << "fonte;caso;grandeza;publicado;programa;erro_pct;situacao\n";
        for (const auto &r : g_rows)
            out << r.source << ';' << r.item << ';' << r.quantity << ';' << QString::number(r.published, 'f', 3) << ';'
                << (r.status == QStringLiteral("não avaliado") ? QString() : QString::number(r.program, 'f', 3)) << ';'
                << (r.status == QStringLiteral("não avaliado") ? QString() : QString::number(pct(r.program, r.published), 'f', 2)) << ';' << r.status << '\n';
    }
};

QTEST_MAIN(TestBasePublishedExamples)
#include "TestBasePublishedExamples.moc"
