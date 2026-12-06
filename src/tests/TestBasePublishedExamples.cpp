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

struct Row {
    QString source, item, quantity;
    double published, program;
};
std::vector<Row> g_rows;
double pct(double program, double published) { return 100.0 * (program - published) / published; }
void add(const QString &s, const QString &i, const QString &q, double published, double program) { g_rows.push_back({s, i, q, published, program}); }

struct OliveiraCase {
    double tp, ftKn, fcKn, mKnm, sKnmRad;
    int mode;   // 2, 12, 3 (1-2 = 12)
};
const OliveiraCase kOliveira[] = {
    {15.875, 229.6, 302.1, 44.5, 1.38e5, 2}, {19.05, 253.1, 377.9, 49.1, 1.41e5, 2}, {22.225, 280.9, 460.4, 54.5, 1.44e5, 2},
    {25.40, 307.6, 549.6, 59.6, 1.24e5, 12}, {28.575, 317.2, 617.0, 61.5, 1.25e5, 3}, {31.75, 317.2, 617.0, 61.5, 1.25e5, 3},
};

// Geometria da Figura 6.13 (W150x29,8: d 157, bf 153, tf 9,3; placa 340 x 280; chumbadores a 240 x 180; solda 6 mm). Premissas declaradas em REFERENCIAS_PUBLICADAS.md.
constexpr double kD = 157.0, kBf = 153.0, kTf = 9.3, kPlateL = 340.0, kPlateB = 280.0, kGaugeX = 240.0, kGaugeY = 180.0, kEdge = 50.0, kLeg = 6.0, kFy = 250.0;
constexpr double kPi = 3.14159265358979323846;

struct OliveiraResult {
    double ft, fc, m, s;
    int mode;
    bool prying;
    double leff, mm;
};

// fjd e a resistencia de calculo do concreto sob a placa; as premissas de Ft,Rd e Lb entram como parametros
OliveiraResult oliveira(const OliveiraCase &c, double ftPerAnchor, double stressArea, double lbWithout8d, double ec)
{
    const double m = 0.5 * kGaugeX - 0.5 * kD - 0.8 * kLeg;
    const double leff = JC::baseAnchorRowEffectiveLength(m, kEdge, kEdge, kGaugeY, kPlateB);
    const double lb = lbWithout8d >= 0.0 ? lbWithout8d + c.tp : JC::anchorElongationLength(25.4, 50.0, c.tp, 4.0, 22.2);
    const auto t = JC::baseTensionTStubResistance(leff, c.tp, kFy, m, kEdge, ftPerAnchor, 2, lb, stressArea, 1.0);
    const auto cc = JC::baseCompressionTStubResistance(17.0, c.tp, kFy, kTf, kBf, kPlateB, 1.0);
    const double zT = 0.5 * kGaugeX, zC = 0.5 * (kD - kTf);
    const auto mj = JC::baseMomentResistanceTensionCompression(t.resistance, cc.resistance, zT, zC, 0.0, 1.0);
    // Sj,ini, N = 0: Tabela 6.12 com e infinito
    const double k15 = JC::k15BasePlateBending(leff, c.tp, m, t.prying), k16 = JC::k16AnchorTension(stressArea, lb, t.prying);
    JC::BaseStiffnessInput in;
    in.kTensionLeft = in.kTensionRight = 1.0 / (1.0 / k15 + 1.0 / k16);
    in.kCompressionLeft = in.kCompressionRight = JC::k13ConcreteCompression(ec, kTf + 2.0 * 1.25 * c.tp, std::min(kBf + 2.0 * 1.25 * c.tp, kPlateB), 210000.0);
    in.zTensionLeft = in.zTensionRight = zT;
    in.zCompressionLeft = in.zCompressionRight = zC;
    in.moment = 1.0e6;
    const auto s = JC::baseRotationalStiffness(in);
    return {t.resistance / 1e3, cc.resistance / 1e3, mj.moment / 1e6, s.stiffness / 1e6, t.mode, t.prying, leff, m};
}

} // namespace

class TestBasePublishedExamples : public QObject {
    Q_OBJECT
private slots:
    // Tabelas 6.9 e 6.10 do Oliveira: resistencia (FT,Rd, FC,Rd, Mj,Rd) e modo de falha
    void oliveiraResistanceAndFailureModes()
    {
        const double as = kPi * 25.4 * 25.4 / 4.0;
        // Ft,Rd por chumbador INFERIDO do modo 3 publicado (317,2 kN / 2). O texto diz Ø25 e fu = 380 MPa; com 0,9 fu As / 1,25 sai menos (ver o teste de sensibilidade)
        const double ftInferred = 158.6e3;
        for (const auto &c : kOliveira) {
            const auto r = oliveira(c, ftInferred, as, -1.0, 30000.0);
            const QString id = QStringLiteral("t=%1").arg(c.tp);
            add(QStringLiteral("Oliveira 2015, 6.4"), id, QStringLiteral("FT,Rd (kN)"), c.ftKn, r.ft);
            add(QStringLiteral("Oliveira 2015, 6.4"), id, QStringLiteral("FC,Rd (kN)"), c.fcKn, r.fc);
            add(QStringLiteral("Oliveira 2015, 6.4"), id, QStringLiteral("Mj,Rd (kN.m)"), c.mKnm, r.m);
            add(QStringLiteral("Oliveira 2015, 6.4"), id, QStringLiteral("Sj,ini (kN.m/rad)"), c.sKnmRad, r.s);
            // geometria publicada que o codigo tem de reproduzir: m = 36,7 mm e leff = 140 mm (as duas confirmadas pelo modo 1-2 de t = 25,40: 307,6 kN)
            QVERIFY(std::abs(r.mm - 36.7) < 1e-9);
            QVERIFY2(std::abs(r.leff - 140.0) < 1e-9, qPrintable(QString::number(r.leff)));
        }
        // modo 1-2 (sem alavanca) em t = 25,40: 2 Mpl/m, com leff = 140 e m = 36,7: reproduz 307,6 kN
        const auto r25 = oliveira(kOliveira[3], ftInferred, as, -1.0, 30000.0);
        QVERIFY2(std::abs(pct(r25.ft, 307.6)) < 0.5, qPrintable(QString::number(r25.ft)));
        // modo 3 em t = 28,575 e 31,75: soma dos chumbadores; Mj,Rd = FT z com z = 120 + 73,85 = 193,85 mm
        for (int i : {4, 5}) {
            const auto r = oliveira(kOliveira[i], ftInferred, as, -1.0, 30000.0);
            QCOMPARE(r.mode, 3);
            QVERIFY(std::abs(pct(r.m, 61.5)) < 1.0);
        }
        // modo 2 em t = 22,225: (2 Mpl + n SFt) / (m + n), n = 45,875 -- reproduz 280,9 kN com Lb pequeno o bastante para haver alavanca
        const auto r22 = oliveira(kOliveira[2], ftInferred, as, 60.0, 30000.0);
        QCOMPARE(r22.mode, 2);
        QVERIFY2(std::abs(pct(r22.ft, 280.9)) < 0.5, qPrintable(QString::number(r22.ft)));
        // FC,Rd com fjd = 17 MPa (inferido dos quatro primeiros valores publicados): reproduz t = 15,875 a 25,40
        for (int i = 0; i < 4; ++i)
            QVERIFY2(std::abs(pct(oliveira(kOliveira[i], ftInferred, as, -1.0, 30000.0).fc, kOliveira[i].fcKn)) < 0.5, qPrintable(QString::number(i)));
    }

    // O publicado NAO fecha com os dados do texto: Ft,Rd por chumbador
    void oliveiraAnchorStrengthDoesNotCloseWithTheStatedData()
    {
        const double as = kPi * 25.4 * 25.4 / 4.0;
        const double enFt = 0.9 * 380.0 * as / 1.25;   // EN 3.6.1: k2 fub As / gammaM2 (1,25)
        add(QStringLiteral("Oliveira 2015, 6.4"), QStringLiteral("modo 3"), QStringLiteral("SFt,Rd por EN com gammaM2 = 1,25 (kN)"), 317.2, 2.0 * enFt / 1e3);
        QVERIFY(pct(2.0 * enFt / 1e3, 317.2) < -5.0);   // diferenca de mais de 5 %: o dado publicado nao e reproduzido com os dados do texto
        // com gammaM2 = 1,10 a diferenca cai a menos de 1 %, mas esse coeficiente nao esta no texto (hipotese)
        QVERIFY(std::abs(pct(2.0 * 0.9 * 380.0 * as / 1.10 / 1e3, 317.2)) < 1.0);
    }

    // Sj,ini publicado: o programa pela EN 6.3.4 / Tabela 6.11 fica 84 a 90 % abaixo; o publicado equivale ao teto da EN (k15 e k16 infinitos), isto e, sem flexibilidade da placa e dos chumbadores
    void oliveiraRotationalStiffnessIsNotReproducedByTheEnMethod()
    {
        const double as = kPi * 25.4 * 25.4 / 4.0;
        for (const auto &c : kOliveira) {
            const auto r = oliveira(c, 158.6e3, as, -1.0, 30000.0);
            QVERIFY2(r.s > 0.0, "Sj,ini nao calculada");
            // limite superior pela EN: so o concreto (k13) e o braco z; qualquer k15 e k16 finitos reduzem
            const double z = 0.5 * kGaugeX + 0.5 * (kD - kTf);
            const double k13 = JC::k13ConcreteCompression(30000.0, kTf + 2.0 * 1.25 * c.tp, std::min(kBf + 2.0 * 1.25 * c.tp, kPlateB), 210000.0);
            const double upper = 210000.0 * z * z / (1.0 / k13) / 1e6;   // kN.m/rad, ZERO de flexibilidade na tracao
            add(QStringLiteral("Oliveira 2015, 6.4"), QStringLiteral("t=%1").arg(c.tp), QStringLiteral("limite superior EN (so k13), kN.m/rad"), c.sKnmRad, upper);
            QVERIFY(r.s < upper);
            // o publicado esta na altura do teto (de 0,98 a 1,6 vezes), isto e, como se a placa e os chumbadores nao tivessem flexibilidade; a EN completa da 16 a 18 % do teto
            QVERIFY2(c.sKnmRad > 0.95 * upper, "o publicado caiu abaixo de 95 % do teto da EN: rever a analise");
            QVERIFY2(r.s < 0.25 * upper, "a rigidez completa da EN passou de 25 % do teto: rever a analise");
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
    void cleanupTestCase()
    {
        const QByteArray path = qgetenv("STRUCTURA_BASES_EVIDENCE");
        if (path.isEmpty())
            return;
        QFile f(QString::fromLocal8Bit(path));
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
            return;
        QTextStream out(&f);
        out.setEncoding(QStringConverter::Utf8);
        out << "fonte;caso;grandeza;publicado;programa;erro_pct\n";
        for (const auto &r : g_rows)
            out << r.source << ';' << r.item << ';' << r.quantity << ';' << QString::number(r.published, 'f', 3) << ';' << QString::number(r.program, 'f', 3) << ';'
                << QString::number(pct(r.program, r.published), 'f', 2) << '\n';
    }
};

QTEST_MAIN(TestBasePublishedExamples)
#include "TestBasePublishedExamples.moc"
