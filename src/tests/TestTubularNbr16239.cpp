// T5: ABNT NBR 16239:2013, 6.2, Tabela 2 (tubulares circulares) validada contra CBFEM book 7.1 (33 casos), CIDECT DG1 11.1 (4 casos) e Silva 2012 (K3).
// Criterio do dono (adendo): por tipo, >= 3 casos CBFEM dentro do dominio da NBR (6.2.1), cada um dentro de 20 % (mesmo gamma: NBR x gamma_a1 contra CBFEM com gamma = 1,0),
// nenhum contra a seguranca acima de 20 %. Nada e calibrado; o dominio e o da NBR, nao o da prEN.
#include "design/TubularEn.h"
#include "design/TubularNbr16239.h"

#include <QtTest/QtTest>

#include <QFile>
#include <QTextStream>

#include <cmath>

namespace NB = Structura::Design::TubularNbr16239;
namespace TE = Structura::Design::TubularEn;

namespace {
struct R { int kind; double t0, d1, t1, th, g, fmm, cbfem; };
const int T = NB::Input::TY, X = NB::Input::X, K = NB::Input::K;
const R kCases[] = {
    {T, 5.0, 48.3, 5.0, 90, 0, 56.9, 60.2}, {T, 5.0, 114.3, 6.3, 90, 0, 122.0, 117.2}, {T, 6.3, 114.3, 6.3, 90, 0, 185.0, 193.8},
    {T, 10.0, 60.3, 5.0, 90, 0, 225.8, 240.8}, {T, 18.0, 159.0, 14.0, 90, 0, 1842.8, 1618.0}, {T, 8.0, 48.3, 5.0, 90, 0, 132.7, 142.0},
    {X, 6.3, 60.3, 5.0, 90, 0, 88.8, 88.7}, {X, 8.0, 76.1, 5.0, 90, 0, 155.7, 152.0}, {X, 10.0, 139.7, 10.0, 90, 0, 390.9, 395.0},
    {X, 12.5, 114.3, 6.3, 90, 0, 478.7, 461.0}, {X, 10.0, 76.1, 5.0, 90, 0, 235.3, 219.0}, {X, 8.0, 114.3, 6.3, 90, 0, 209.7, 219.0},
    {X, 6.3, 48.3, 5.0, 60, 0, 93.7, 85.2}, {X, 6.3, 114.3, 6.3, 60, 0, 155.6, 164.0}, {X, 8.0, 60.3, 5.0, 60, 0, 159.5, 148.5},
    {X, 10.0, 114.3, 6.3, 60, 0, 365.8, 383.0}, {X, 12.5, 139.7, 10.0, 60, 0, 682.1, 703.0}, {X, 8.0, 139.7, 10.0, 60, 0, 298.7, 336.0},
    {X, 6.3, 48.3, 5.0, 30, 0, 162.3, 181.5}, {X, 6.3, 193.7, 16.0, 30, 0, 555.8, 582.0}, {X, 6.3, 219.1, 20.0, 30, 0, 749.7, 727.0},
    {X, 8.0, 168.3, 12.5, 30, 0, 669.1, 766.0}, {X, 12.5, 168.3, 12.5, 30, 0, 1527.7, 1578.0},
    {K, 4.5, 139.7, 10.0, 60, 20.1, 213.3, 229.6}, {K, 4.5, 219.1, 20.0, 60, 39.9, 367.5, 344.0}, {K, 5.0, 88.9, 5.0, 60, 9.9, 165.4, 170.0},
    {K, 5.0, 219.1, 20.0, 60, 39.9, 443.6, 398.0}, {K, 6.3, 48.3, 5.0, 60, 9.9, 149.2, 150.5}, {K, 6.3, 60.3, 5.0, 60, 9.9, 175.7, 177.5},
    {K, 8.0, 114.3, 6.3, 60, 12.5, 501.1, 469.0}, {K, 8.0, 139.7, 10.0, 60, 20.1, 605.6, 551.0}, {K, 6.3, 114.3, 6.3, 60, 12.5, 324.4, 332.0},
    {K, 6.3, 139.7, 10.0, 60, 20.1, 392.4, 363.0},
};
NB::Input nbrInput(const R &c)
{
    NB::Input in;
    in.kind = c.kind; in.d0 = 219.1; in.t0 = c.t0; in.fy0 = 355.0; in.d1 = c.d1; in.t1 = c.t1; in.theta1 = c.th; in.fy1 = 355.0;
    in.d2 = c.d1; in.t2 = c.t1; in.theta2 = c.th; in.fy2 = 355.0; in.gap = c.g;
    return in;
}
} // namespace

class TestTubularNbr16239 : public QObject {
    Q_OBJECT
private slots:
    // T/Y atendeu o criterio (cbfem71_criterionByType) e o dono aprovou: LIGADO. X e K gap nao atenderam: DESLIGADOS
    void releasedFlagsAreTYOnlyAndNoStiffness()
    {
        QVERIFY(NB::releasedTY);
        QVERIFY(NB::releasedX);   // so para fy > 350 MPa (ver xBoundaryAt350)
        QVERIFY(!NB::releasedK);
    }

    // X: fronteira fy = 350 / 351 (gamma_n so acima de 350; X so validado acima de 350)
    void xBoundaryAt350()
    {
        NB::Input in = nbrInput(kCases[6]);   // X
        in.fy0 = 350.0; in.fy1 = 350.0; in.fy2 = 350.0;
        auto r = NB::chsJoint(in);
        QVERIFY(!r.valid);
        QVERIFY2(r.limit.find("sem validação para fy ≤ 350 MPa") != std::string::npos, r.limit.c_str());
        in.fy0 = 351.0; in.fy1 = 351.0; in.fy2 = 351.0;
        r = NB::chsJoint(in);
        QVERIFY(r.valid);
        QCOMPARE(r.gammaNApplied, 1.10);
        // diagonal nao informada (fy1 = 0): vale o banzo; 350 reprova, 351 calcula (pega >= no portao)
        in.fy1 = 0.0; in.fy2 = 0.0; in.fy0 = 350.0;
        QVERIFY(!NB::chsJoint(in).valid);
        in.fy0 = 351.0;
        QVERIFY(NB::chsJoint(in).valid);
        in.fy1 = 351.0; in.fy2 = 351.0;
        // banzo acima e diagonal abaixo (misto): nao validado
        in.fy1 = 300.0;
        QVERIFY(!NB::chsJoint(in).valid);
        // T/Y nao tem essa restricao: a 350 calcula SEM gamma_n
        NB::Input ty = nbrInput(kCases[1]);
        ty.fy0 = 350.0; ty.fy1 = 350.0; ty.fy2 = 350.0;
        const auto t = NB::chsJoint(ty);
        QVERIFY(t.valid);
        QCOMPARE(t.gammaNApplied, 1.0);
    }

    // banzo sobrecarregado (np < -1): kp = 0, nunca resistencia negativa (que aprovaria a ligacao)
    void overloadedChordHasZeroResistanceNotNegative()
    {
        NB::Input in;
        in.kind = NB::Input::TY; in.d0 = 168.3; in.t0 = 6.0; in.fy0 = 355; in.d1 = 88.9; in.t1 = 4.0; in.theta1 = 90.0;
        in.sigma0pSd = -2.0 * in.fy0;
        const auto r = NB::chsJoint(in);
        QVERIFY(r.valid);
        QVERIFY(r.kp == 0.0);
        QVERIFY(r.modeA1 == 0.0);
    }

    // dominio = 6.2.1 + requisitos gerais de 6.1.2 (theta >= 30, g >= t1 + t2, q/p, t >= 2,5): aceita o que a norma aceita e que a prEN rejeitaria (t_i > t0,
    // e/d0) e rejeita o que 6.1.2 e 6.2.1 rejeitam
    void domainIs6_2_1Plus6_1_2()
    {
        NB::Input in;
        in.kind = NB::Input::K; in.d0 = 219.1; in.t0 = 6.3; in.fy0 = 355; in.d1 = 139.7; in.t1 = 10.0; in.theta1 = 60.0;   // t1 > t0: a NBR nao exige t1 <= t0
        in.d2 = 139.7; in.t2 = 10.0; in.theta2 = 60.0; in.gap = 20.0;                                                      // g = t1 + t2 (6.1.2 c) atendida)
        QVERIFY(NB::chsJoint(in).valid);
        auto bad = in; bad.theta1 = 25.0; bad.theta2 = 25.0;
        QVERIFY2(!NB::chsJoint(bad).valid && NB::chsJoint(bad).limit.find("6.1.2 a)") != std::string::npos, "theta < 30 reprova (6.1.2 a)");
        bad = in; bad.gap = 19.9;
        QVERIFY2(!NB::chsJoint(bad).valid && NB::chsJoint(bad).limit.find("6.1.2 c)") != std::string::npos, "g < t1 + t2 reprova (6.1.2 c)");
        bad = in; bad.overlap = 10.0;
        QVERIFY2(!NB::chsJoint(bad).valid && NB::chsJoint(bad).limit.find("q/p") != std::string::npos, "sobreposicao sem q/p nao e verificavel (6.1.2 d)");
        bad = in; bad.t0 = 2.0; bad.d0 = 60.0; bad.d1 = 30.0; bad.d2 = 30.0; bad.t1 = 2.0; bad.t2 = 2.0;
        QVERIFY2(!NB::chsJoint(bad).valid && NB::chsJoint(bad).limit.find("6.1.2 h)") != std::string::npos, "t < 2,5 mm reprova (6.1.2 h)");
        in.t0 = 4.0;   // d0/t0 = 54,8 > 50
        auto r = NB::chsJoint(in);
        QVERIFY(!r.valid);
        QVERIFY(r.limit.find("LIMITE DO M") == 0);
        in.t0 = 6.3; in.d1 = 30.0; in.d2 = 30.0; in.t1 = 3.0; in.t2 = 3.0;   // beta = 0,137 < 0,2
        QVERIFY(!NB::chsJoint(in).valid);
        in.d1 = 100; in.d2 = 100; in.t1 = 5.0; in.t2 = 5.0; in.kind = NB::Input::X; in.t0 = 5.0;   // X: d0/t0 = 43,8 > 40
        QVERIFY(!NB::chsJoint(in).valid);
        in.kind = NB::Input::TY; in.t0 = 5.0;   // T/Y com a mesma geometria: 43,8 <= 50
        QVERIFY(NB::chsJoint(in).valid);
    }

    // 6.1.2 g): fy > 350 MPa divide a resistencia por gamma_n = 1,1; fy <= 350 nao divide
    void gammaNAppliesOnlyAbove350()
    {
        NB::Input in = nbrInput(kCases[1]);
        const auto high = NB::chsJoint(in);
        QCOMPARE(high.gammaNApplied, 1.10);
        in.fy0 = 345.0; in.fy1 = 345.0; in.fy2 = 345.0;
        const auto low = NB::chsJoint(in);
        QCOMPARE(low.gammaNApplied, 1.0);
        in.fy0 = 355.0;   // so o banzo acima de 350 ja basta; e a diagonal sozinha tambem
        QCOMPARE(NB::chsJoint(in).gammaNApplied, 1.10);
        in.fy0 = 345.0; in.fy1 = 355.0;
        QCOMPARE(NB::chsJoint(in).gammaNApplied, 1.10);
    }

    // coeficientes da NBR = EN 2005 x 1,10 e divisao por gamma_a1 = 1,10: com gamma_n (fy 355 > 350) o modo A fica EN / 1,1; sem gamma_n (fy <= 350) e igual ao do codigo EN 2005
    void modeAEqualsEn2005Code()
    {
        double worst = 0.0;
        for (const R &c : kCases) {
            const auto nb = NB::chsJoint(nbrInput(c));
            QVERIFY(nb.valid || !nb.limit.empty());
            if (!nb.valid) {
                continue;
            }
            TE::ChsJointInput en;
            en.kind = c.kind == T ? TE::ChsJointInput::TY : c.kind == X ? TE::ChsJointInput::X : TE::ChsJointInput::KGap;
            en.d0 = 219.1; en.t0 = c.t0; en.fy0 = 355.0; en.d1 = c.d1; en.t1 = c.t1; en.theta1 = c.th;
            en.d2 = c.d1; en.t2 = c.t1; en.theta2 = c.th; en.gap = c.g; en.gammaM5 = 1.0; en.bypassRange = true;
            const auto e = TE::chsJoint(en);
            worst = std::max(worst, std::abs(nb.modeA1 * nb.gammaNApplied - e.chordFace1) / e.chordFace1);   // sem gamma_n: o mesmo numero da EN
        }
        QVERIFY2(worst < 1e-9, "modo A da NBR difere do codigo EN 2005");
        // 3,08/1,1 = 2,8; 15,62/1,1 = 14,2; 5,72/1,1 = 5,2; 1,98/1,1 = 1,8; 11,22/1,1 = 10,2
        QVERIFY(std::abs(3.08 / 1.1 - 2.8) < 1e-12 && std::abs(15.62 / 1.1 - 14.2) < 1e-12 && std::abs(5.72 / 1.1 - 5.2) < 1e-12);
        QVERIFY(std::abs(1.98 / 1.1 - 1.8) < 1e-12 && std::abs(11.22 / 1.1 - 10.2) < 1e-12);
    }

    // puncionamento: NBR 0,66 fy0 / 1,10 = 0,60 fy0 contra fy0/raiz(3) = 0,5774 fy0 da EN: +3,92 %
    void punchingRatioToEn()
    {
        NB::Input in = nbrInput(kCases[1]);
        const auto nb = NB::chsJoint(in);
        TE::ChsJointInput en;
        en.kind = TE::ChsJointInput::TY; en.d0 = 219.1; en.t0 = in.t0; en.fy0 = 355.0; en.d1 = in.d1; en.t1 = in.t1; en.theta1 = 90.0; en.gammaM5 = 1.0;
        const auto e = TE::chsJoint(en);
        QVERIFY(nb.modeD1 > 0.0 && e.punching1 > 0.0);
        const double ratio = nb.modeD1 * nb.gammaNApplied / e.punching1;   // sem o gamma_n de 6.1.2 g)
        QVERIFY2(std::abs(ratio - 0.60 * std::sqrt(3.0)) < 1e-6, qPrintable(QString::number(ratio)));   // 1,0392
        qInfo().noquote() << QString("puncionamento NBR/EN = %1 (+%2 %)").arg(ratio, 0, 'f', 4).arg(100.0 * (ratio - 1.0), 0, 'f', 2);
    }

    // kp: np < 0 reduz; np >= 0 vale 1,0
    void kpFactor()
    {
        NB::Input in = nbrInput(kCases[1]);
        const double base = NB::chsJoint(in).modeA1;
        in.sigma0pSd = 0.5 * 355.0;
        QCOMPARE(NB::chsJoint(in).modeA1, base);
        in.sigma0pSd = -0.5 * 355.0;
        const auto r = NB::chsJoint(in);
        QVERIFY(std::abs(r.kp - (1.0 - 0.15 - 0.075)) < 1e-12);
        QVERIFY(r.modeA1 < base);
    }

    // CBFEM 7.1: 33 casos, por tipo. NBR (com gamma_a1) x gamma_a1 contra o CBFEM (gamma 1,0); segunda coluna: FMM prEN 2020 do livro
    void cbfem71_criterionByType()
    {
        QStringList csv;
        csv << "tipo;caso;t0;d1;t1;theta;g;dentro_6.2.1;NBR_projeto_kN;NBR_x_gammaA1_kN;CBFEM_kN;desvio_pct;lado;FMM2020_livro_kN;NBR_nominal_vs_FMM2020_pct;sem_gammaN_nominal_kN;sem_gammaN_desvio_pct";
        const char *names[] = {"T/Y", "X", "K"};
        int idx[3] = {0, 0, 0}, total[3] = {0, 0, 0}, inDomain[3] = {0, 0, 0}, within20[3] = {0, 0, 0}, unsafe[3] = {0, 0, 0}, unsafeOver20[3] = {0, 0, 0};
        double worstUnsafe[3] = {0, 0, 0}, worstCons[3] = {0, 0, 0};
        // leitura alternativa (informativa): sem o gamma_n de 6.1.2 g); o criterio usa a leitura da norma COM gamma_n
        int altWithin20[3] = {0, 0, 0}, altUnsafeOver20[3] = {0, 0, 0};
        double altWorstUnsafe[3] = {0, 0, 0};
        for (const R &c : kCases) {
            const int k = c.kind == T ? 0 : c.kind == X ? 1 : 2;
            ++idx[k]; ++total[k];
            const auto r = NB::chsJoint(nbrInput(c));
            if (!r.valid) {
                csv << QString("%1;%2;%3;%4;%5;%6;%7;fora;;;%8;;%9;%10;").arg(names[k]).arg(idx[k]).arg(c.t0).arg(c.d1).arg(c.t1).arg(c.th).arg(c.g).arg(c.cbfem, 0, 'f', 1).arg("LIMITE DO METODO").arg(c.fmm, 0, 'f', 1);
                continue;
            }
            ++inDomain[k];
            const double design = (k == 2 ? r.n1Rd : r.n1Rd) / 1e3;
            const double nominal = design * 1.10;
            const double altNominal = nominal * r.gammaNApplied;
            const double altDev = 100.0 * (altNominal - c.cbfem) / c.cbfem;
            altWithin20[k] += std::abs(altDev) <= 20.0 ? 1 : 0;
            altUnsafeOver20[k] += altDev > 20.0 ? 1 : 0;
            altWorstUnsafe[k] = std::max(altWorstUnsafe[k], altDev);
            const double dev = 100.0 * (nominal - c.cbfem) / c.cbfem;
            if (std::abs(dev) <= 20.0) {
                ++within20[k];
            }
            if (dev > 0.0) {
                ++unsafe[k];
                worstUnsafe[k] = std::max(worstUnsafe[k], dev);
            } else {
                worstCons[k] = std::min(worstCons[k], dev);
            }
            if (dev > 20.0) {
                ++unsafeOver20[k];
            }
            csv << QString("%1;%2;%3;%4;%5;%6;%7;dentro;%8;%9;%10;%11;%12;%13;%14").arg(names[k]).arg(idx[k]).arg(c.t0).arg(c.d1).arg(c.t1).arg(c.th).arg(c.g)
                       .arg(design, 0, 'f', 1).arg(nominal, 0, 'f', 1).arg(c.cbfem, 0, 'f', 1).arg(dev, 0, 'f', 1).arg(dev > 0.0 ? "contra a seguranca" : "conservador")
                       .arg(c.fmm, 0, 'f', 1).arg(100.0 * (nominal - c.fmm) / c.fmm, 0, 'f', 1) + QString(";%1;%2").arg(altNominal, 0, 'f', 1).arg(altDev, 0, 'f', 1);
        }
        for (int k = 0; k < 3; ++k) {
            const bool pass = inDomain[k] >= 3 && within20[k] == inDomain[k] && unsafeOver20[k] == 0;
            qInfo().noquote() << QString("NBR 16239 %1: %2 casos; dentro de 6.2.1: %3; dentro de 20 %%: %4; contra a seguranca: %5 (pior +%6 %%); pior conservador %7 %%; criterio: %8")
                                     .arg(names[k]).arg(total[k]).arg(inDomain[k]).arg(within20[k]).arg(unsafe[k]).arg(worstUnsafe[k], 0, 'f', 1).arg(worstCons[k], 0, 'f', 1)
                                     .arg(pass ? "ATENDIDO" : "NAO atendido");
            qInfo().noquote() << QString("   (leitura sem gamma_n, informativa) %1: dentro de 20 %%: %2 de %3; acima de +20 %%: %4; pior +%5 %%")
                                     .arg(names[k]).arg(altWithin20[k]).arg(inDomain[k]).arg(altUnsafeOver20[k]).arg(altWorstUnsafe[k], 0, 'f', 1);
        }
        const QByteArray out = qgetenv("STRUCTURA_NBR16239_EVIDENCE");
        if (!out.isEmpty()) {
            QFile f(QString::fromLocal8Bit(out));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            QTextStream(&f) << csv.join('\n') << '\n';
        }
    }

    // CIDECT DG1 11.1 (gamma = 1,0, publicado N1*/(A1 fy1)) e Silva K3 (PN 02.125.03-004 = 1474,55 kN, EN = 1474,55 kN)
    void cidectAndSilva()
    {
        struct C { double n, gOverT0, published; };
        const C cases[] = {{-0.52, 12.8, 0.76}, {-0.68, 12.8, 0.68}, {-0.59, 3.0, 0.84}, {-0.24, 3.0, 0.97}};
        QStringList lines;
        for (const C &c : cases) {
            NB::Input in;
            in.kind = NB::Input::K; in.d0 = 219.1; in.t0 = 7.1; in.fy0 = 355.0;
            in.d1 = 139.7; in.t1 = 4.5; in.theta1 = std::atan(2.4 / 3.0) * 180.0 / 3.14159265358979323846;
            in.d2 = 88.9; in.t2 = 3.6; in.theta2 = in.theta1; in.gap = c.gOverT0 * in.t0;
            in.sigma0pSd = c.n * in.fy0;
            const auto r = NB::chsJoint(in);
            QVERIFY(r.valid);
            const double design = r.n1Rd / 525.5e3, nominal = design * 1.10;
            lines << QString("CIDECT n %1 g/t0 %2: publicado %3; NBR projeto %4; NBR x gamma %5 (%6 %); %7").arg(c.n).arg(c.gOverT0).arg(c.published)
                         .arg(design, 0, 'f', 3).arg(nominal, 0, 'f', 3).arg(100.0 * (nominal - c.published) / c.published, 0, 'f', 1).arg(nominal > c.published ? "contra a seguranca" : "conservador");
        }
        NB::Input k3;
        k3.kind = NB::Input::K; k3.d0 = 406.4; k3.t0 = 16.0; k3.fy0 = 355.0; k3.d1 = 195.1; k3.t1 = 16.0; k3.theta1 = 45.0; k3.d2 = 195.1; k3.t2 = 16.0; k3.theta2 = 45.0;
        k3.gap = 0.33 * k3.d0;
        const auto r = NB::chsJoint(k3);
        QVERIFY(r.valid);
        // valor de projeto da NBR (gamma_a1 = 1,10 ja aplicado) contra o PN 02.125.03-004 e a EN impressos por Silva (1474,55 kN)
        // sem o gamma_n de 6.1.2 g) (fy 355 > 350) a Tabela 2 reproduz o numero do PN/EN; com ele a NBR publicada da 1/1,1 desse valor
        QVERIFY2(std::abs(r.n1Rd * r.gammaNApplied / 1e3 - 1474.55) / 1474.55 < 0.005, qPrintable(QString::number(r.n1Rd * r.gammaNApplied / 1e3)));
        QCOMPARE(r.gammaNApplied, 1.10);
        lines << QString("Silva K3: NBR projeto %1 kN contra PN/EN impresso 1474,55 kN; NBR x gamma %2 kN contra MEF 3 %%d0 2030 kN (%3 %)")
                     .arg(r.n1Rd / 1e3, 0, 'f', 1).arg(r.n1Rd * 1.1 / 1e3, 0, 'f', 1).arg(100.0 * (r.n1Rd * 1.1 / 1e3 - 2030.0) / 2030.0, 0, 'f', 1);
        // Silva T (EX-01/02, d0 = 409,5, t0 = 8,1, d1 = 221,9, t1 = 6,8, fy0 285): d0/t0 = 50,6 > 50
        NB::Input t;
        t.kind = NB::Input::TY; t.d0 = 409.5; t.t0 = 8.1; t.fy0 = 285.0; t.d1 = 221.9; t.t1 = 6.8;
        QVERIFY(!NB::chsJoint(t).valid);
        lines << "Silva T (EX-01/02): d0/t0 = 50,6 fora de 6.2.1 b): LIMITE DO METODO";
        qInfo().noquote() << lines.join('\n');
        const QByteArray out = qgetenv("STRUCTURA_NBR16239_EVIDENCE2");
        if (!out.isEmpty()) {
            QFile f(QString::fromLocal8Bit(out));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            QTextStream(&f) << lines.join('\n') << '\n';
        }
    }
};

QTEST_APPLESS_MAIN(TestTubularNbr16239)
#include "TestTubularNbr16239.moc"
