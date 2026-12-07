// Rodada P / O4: ligacoes CHS pela EN 1993-1-8:2005, 7.4 (Tabelas 7.1 e 7.2), codigo DESLIGADO do usuario, contra exemplo RESOLVIDO publicado.
// Fonte do caso: CIDECT Design Guide 1 (2a ed., 2008), cap. 11.1 (truss uniplanar), Tabela 11.5 e texto das juntas 2 e 3 (PDF p. 91-93).
// Nada e calibrado: o teste registra publicado, produto, erro e lado. A EN usa kp (Tabela 7.2) onde o CIDECT usa Qf = (1-|n|)^C1: a diferenca e documentada.
#include "design/TubularEn.h"
#include "design/TubularNbr16239.h"

#include <QFile>
#include <QTextStream>
#include <QtTest/QtTest>

#include <array>
#include <cmath>

namespace TE = Structura::Design::TubularEn;

namespace {
struct Case {
    const char *name;
    double n;            ///< n do CIDECT (compressao negativa): |n| e a razao sigma_p/fy0
    double gapOverT0;
    double published;    ///< N1*/(A1 fy1), Tabela 11.5
};
constexpr double kA1Fy1 = 525.5e3;   // N, texto do guia (A1 fy1 = 525,5 kN, diagonal 139,7 x 4,5, fy1 = 275)

TE::ChsJointResult run(double n, double gOverT0)
{
    TE::ChsJointInput in;
    in.kind = TE::ChsJointInput::KGap;
    in.d0 = 219.1; in.t0 = 7.1; in.fy0 = 355.0;
    in.d1 = 139.7; in.t1 = 4.5; in.theta1 = std::atan(2.4 / 3.0) * 180.0 / 3.14159265358979323846;
    in.d2 = 88.9;  in.t2 = 3.6; in.theta2 = in.theta1;
    in.gap = gOverT0 * in.t0;
    in.sigmaP = n < 0.0 ? -n * in.fy0 : 0.0;
    in.gammaM5 = 1.0;
    return TE::chsJoint(in);
}
} // namespace

class TestTubularPublishedExamples : public QObject {
    Q_OBJECT
private slots:
    void releasedFlagIsOffByDefault() { QVERIFY(!TE::releasedToUser); }

    void table71GateRejectsOutOfRange()
    {
        TE::ChsJointInput in;
        in.kind = TE::ChsJointInput::TY;
        in.d0 = 100; in.t0 = 12.5; in.fy0 = 355;   // d0/t0 = 8 < 10
        in.d1 = 50; in.t1 = 4; in.theta1 = 60;
        const auto r = TE::chsJoint(in);
        QVERIFY(!r.valid);
        QVERIFY(r.limit.find("LIMITE DO M") == 0);
        in.t0 = 5; in.d1 = 15;                      // beta = 0,15
        QVERIFY(!TE::chsJoint(in).valid);
        in.d1 = 50; in.kind = TE::ChsJointInput::KGap; in.d2 = 40; in.t2 = 4; in.theta2 = 60; in.gap = 5;   // g < t1 + t2
        QVERIFY(!TE::chsJoint(in).valid);
    }

    void cidectExample11_1_kGapJoints()
    {
        const Case cases[] = {
            {"Junta 2, g = 12,8 t0, n = -0,52, diagonal 1", -0.52, 12.8, 0.76},
            {"Junta 3, g = 12,8 t0, n = -0,68, diagonal 1", -0.68, 12.8, 0.68},
            {"Junta 2 modificada, g = 3,0 t0, n = -0,59, diagonal 1", -0.59, 3.0, 0.84},
            {"Junta 2 modificada, acao K isolada, g = 3,0 t0, n = -0,24, diagonal 1", -0.24, 3.0, 0.97},
        };
        QStringList lines;
        for (const Case &c : cases) {
            const auto r = run(c.n, c.gapOverT0);
            QVERIFY(r.valid);
            const double program = r.n1Rd / kA1Fy1;
            const double err = 100.0 * (program - c.published) / c.published;
            const char *side = err > 0.0 ? "contra a seguranca" : "conservador";
            lines << QString("%1: publicado %2; produto %3 (kg %4, kp %5; N1,Rd = %6 kN); erro %7 %; %8")
                         .arg(c.name).arg(c.published, 0, 'f', 2).arg(program, 0, 'f', 3).arg(r.kg, 0, 'f', 3).arg(r.kp, 0, 'f', 3)
                         .arg(r.n1Rd / 1e3, 0, 'f', 1).arg(err, 0, 'f', 1).arg(side);
            // regressao do que foi observado (NAO e validacao): a EN usa kp e nao Qf
            QVERIFY2(std::abs(err) < 25.0, qPrintable(lines.last()));
        }
        // evidencia: STRUCTURA_TUBULAR_EVIDENCE = caminho do arquivo de saida
        const QByteArray out = qgetenv("STRUCTURA_TUBULAR_EVIDENCE");
        if (!out.isEmpty()) {
            QFile f(QString::fromLocal8Bit(out));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            QTextStream(&f) << lines.join('\n') << '\n';
        }
        qInfo().noquote() << lines.join('\n');
    }


    // Q3: Silva (UERJ, 2012), cap. 4, K3 (Van der Vegte): CHS-K 406,4x16 / 195,1x16, theta = 45, g/d0 = 0,33, e = 0, fy0 = 355 (Tabela 9, PDF p. 90-93).
    // O trabalho imprime N1,Rd pela EN 1993-1-8 = 1474,55 kN (eq. 41) e pelo CIDECT 2a ed. = 1749,51 kN; MEF: 2030 kN (3 % d0) e pico 2137,6 kN.
    void silva2012_k3_enCalculation()
    {
        TE::ChsJointInput in;
        in.kind = TE::ChsJointInput::KGap;
        in.d0 = 406.4; in.t0 = 16.0; in.fy0 = 355.0;
        in.d1 = 195.1; in.t1 = 16.0; in.theta1 = 45.0;
        in.d2 = 195.1; in.t2 = 16.0; in.theta2 = 45.0;
        in.gap = 0.33 * in.d0;
        in.gammaM5 = 1.0;
        const auto r = TE::chsJoint(in);
        QVERIFY(r.valid);
        const double enPublished = 1474.55, cidect = 1749.51, fem = 2030.0;
        const double program = r.n1Rd / 1e3;
        qInfo().noquote() << QString("Silva K3: EN publicado %1 kN; produto %2 kN (%3 %); CIDECT publicado %4 kN (produto %5 %); MEF 3%d0 %6 kN (produto %7 %)")
                                 .arg(enPublished).arg(program, 0, 'f', 1).arg(100.0 * (program - enPublished) / enPublished, 0, 'f', 1)
                                 .arg(cidect).arg(100.0 * (program - cidect) / cidect, 0, 'f', 1).arg(fem).arg(100.0 * (program - fem) / fem, 0, 'f', 1);
        QVERIFY(std::abs(program - enPublished) / enPublished < 0.01);   // implementacao contra a EN impressa: < 1 %
        QVERIFY(program < cidect && program < fem);                       // EN abaixo do CIDECT e do MEF (lado conservador)
    }

    // R1: CBFEM book cap. 7.1 (Tabelas 7.1.3 a 7.1.8, PDF p. 128-137): FMM da prEN 1993-1-8:2020 (eq. 7.1.1 a 7.1.5), 6 T/Y, 17 X com resultado impresso (o exemplo 16 da
    // Tabela 7.1.5 nao tem linha na Tabela 7.1.6: as linhas 16 e 17 impressas sao os exemplos 17 e 18) e 10 K gap. Colunas: FMM do livro e CBFEM.
    void cbfem71_fmm2020_implementationAndMethod()
    {
        struct R { int kind; double t0, d1, t1, th, g, fmm, cbfem; };
        const int T = TE::ChsJointInput::TY, X = TE::ChsJointInput::X, K = TE::ChsJointInput::KGap;
        const R cases[] = {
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
        QStringList csv;
        csv << "tipo;caso;t0;d1;t1;theta;g;FMM_livro_kN;CBFEM_kN;FMM2020_produto_kN;impl_pct;EN2005_produto_kN;metodo_FMM_vs_CBFEM_pct;lado;fora_Tabela_7.1.2";
        double worstImpl = 0.0, worstMethod = 0.0;
        int idx[3] = {0, 0, 0}, within[3] = {0, 0, 0}, against[3] = {0, 0, 0}, outside[3] = {0, 0, 0}, total[3] = {0, 0, 0};
        const char *names[] = {"T/Y", "X", "K"};
        for (const R &c : cases) {
            const int k = c.kind == T ? 0 : c.kind == X ? 1 : 2;
            ++idx[k]; ++total[k];
            TE::Fmm2020Input in;
            in.kind = c.kind; in.d0 = 219.1; in.t0 = c.t0; in.fy0 = 355.0; in.d1 = c.d1; in.t1 = c.t1; in.theta1 = c.th; in.fy1 = 355.0;
            in.d2 = c.d1; in.t2 = c.t1; in.theta2 = c.th; in.fy2 = 355.0; in.gap = c.g; in.bypassRange = true;
            const auto r = TE::chsFmm2020(in);
            QVERIFY(r.valid);
            const double impl = 100.0 * (r.nRd / 1e3 - c.fmm) / c.fmm;
            const double method = 100.0 * (c.fmm - c.cbfem) / c.cbfem;   // FMM contra CBFEM: > 0 = FMM acima do MEF = contra a seguranca
            worstImpl = std::max(worstImpl, std::abs(impl));
            worstMethod = std::max(worstMethod, std::abs(method));
            if (std::abs(method) <= 20.0) ++within[k];
            if (method > 0.0) ++against[k];
            if (!r.limit.empty()) ++outside[k];
            TE::ChsJointInput old;
            old.kind = c.kind; old.d0 = 219.1; old.t0 = c.t0; old.fy0 = 355.0; old.d1 = c.d1; old.t1 = c.t1; old.theta1 = c.th;
            old.d2 = c.d1; old.t2 = c.t1; old.theta2 = c.th; old.gap = c.g; old.gammaM5 = 1.0; old.bypassRange = true;
            const auto o = TE::chsJoint(old);
            csv << QString("%1;%2;%3;%4;%5;%6;%7;%8;%9;%10;%11;%12;%13;%14;%15").arg(names[k]).arg(idx[k]).arg(c.t0).arg(c.d1).arg(c.t1).arg(c.th).arg(c.g)
                       .arg(c.fmm, 0, 'f', 1).arg(c.cbfem, 0, 'f', 1).arg(r.nRd / 1e3, 0, 'f', 1).arg(impl, 0, 'f', 2).arg(o.n1Rd / 1e3, 0, 'f', 1).arg(method, 0, 'f', 1)
                       .arg(method > 0.0 ? "contra a seguranca" : "conservador").arg(r.limit.empty() ? "dentro" : "fora");
        }
        QVERIFY2(worstImpl < 0.5, "implementacao x FMM impresso: pior desvio acima de 0,5 %");
        QVERIFY(worstMethod < 14.0);   // o livro diz < 14 % (FMM x CBFEM)
        for (int k = 0; k < 3; ++k) {
            qInfo().noquote() << QString("FMM2020 %1: %2 casos; |FMM-CBFEM| <= 20 %%: %3; FMM acima do CBFEM (contra a seguranca): %4; fora da Tabela 7.1.2: %5")
                                     .arg(names[k]).arg(total[k]).arg(within[k]).arg(against[k]).arg(outside[k]);
        }
        qInfo().noquote() << QString("pior implementacao %1 %; pior metodo %2 %").arg(worstImpl, 0, 'f', 2).arg(worstMethod, 0, 'f', 1);
        const QByteArray out = qgetenv("STRUCTURA_FMM_EVIDENCE");
        if (!out.isEmpty()) {
            QFile f(QString::fromLocal8Bit(out));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            QTextStream(&f) << csv.join('\n') << '\n';
        }
    }

    void fmmRangeGateRejectsTiGreaterThanT0()
    {
        TE::Fmm2020Input in;
        in.kind = TE::ChsJointInput::X;
        in.d0 = 219.1; in.t0 = 6.3; in.fy0 = 355; in.d1 = 193.7; in.t1 = 16.0; in.theta1 = 30; in.fy1 = 355;
        const auto r = TE::chsFmm2020(in);
        QVERIFY(!r.valid);
        QVERIFY(r.limit.find("t_i > t0") != std::string::npos);
        in.bypassRange = true;
        QVERIFY(TE::chsFmm2020(in).valid);
    }

    void goldenOfDisabledModels()
    {
        QStringList lines;
        for (const Case c : {Case{"J2", -0.52, 12.8, 0}, Case{"J3", -0.68, 12.8, 0}, Case{"J2mod", -0.59, 3.0, 0}, Case{"J2modK", -0.24, 3.0, 0}}) {
            const auto r = run(c.n, c.gapOverT0);
            lines << QString("CHS K-gap %1: N1,Rd %2 N; N2,Rd %3 N; punch1 %4 N; kg %5; kp %6")
                         .arg(c.name).arg(r.n1Rd, 0, 'f', 0).arg(r.n2Rd, 0, 'f', 0).arg(r.punching1, 0, 'f', 0).arg(r.kg, 0, 'f', 4).arg(r.kp, 0, 'f', 4);
        }
        {
            TE::ChsJointInput k3;
            k3.kind = TE::ChsJointInput::KGap;
            k3.d0 = 406.4; k3.t0 = 16.0; k3.fy0 = 355.0; k3.d1 = 195.1; k3.t1 = 16.0; k3.theta1 = 45.0; k3.d2 = 195.1; k3.t2 = 16.0; k3.theta2 = 45.0;
            k3.gap = 0.33 * k3.d0; k3.gammaM5 = 1.0;
            const auto r = TE::chsJoint(k3);
            lines << QString("CHS K-gap Silva K3: N1,Rd %1 N; N2,Rd %2 N; punch1 %3 N; kg %4; kp %5").arg(r.n1Rd, 0, 'f', 0).arg(r.n2Rd, 0, 'f', 0).arg(r.punching1, 0, 'f', 0).arg(r.kg, 0, 'f', 4).arg(r.kp, 0, 'f', 4);
        }
        for (const auto &c : {std::array<double, 6>{0, 5.0, 48.3, 5.0, 90, 0}, std::array<double, 6>{1, 6.3, 60.3, 5.0, 90, 0}, std::array<double, 6>{2, 4.5, 139.7, 10.0, 60, 20.1}}) {
            TE::Fmm2020Input f;
            f.kind = c[0] == 0 ? TE::ChsJointInput::TY : c[0] == 1 ? TE::ChsJointInput::X : TE::ChsJointInput::KGap;
            f.d0 = 219.1; f.t0 = c[1]; f.fy0 = 355.0; f.d1 = c[2]; f.t1 = c[3]; f.theta1 = c[4]; f.fy1 = 355.0; f.d2 = c[2]; f.t2 = c[3]; f.theta2 = c[4]; f.fy2 = 355.0; f.gap = c[5]; f.bypassRange = true;
            const auto r = TE::chsFmm2020(f);
            lines << QString("CHS FMM2020 kind %1 t0 %2 d1 %3: plastificacao %4 N; puncionamento %5 N; NRd %6 N").arg(int(c[0])).arg(c[1]).arg(c[2]).arg(r.plastification, 0, 'f', 0).arg(r.punching, 0, 'f', 0).arg(r.nRd, 0, 'f', 0);
        }
        for (const auto &c : {std::array<double, 6>{0, 5.0, 114.3, 6.3, 90, 0}, std::array<double, 6>{1, 6.3, 60.3, 5.0, 90, 0}, std::array<double, 6>{2, 4.5, 139.7, 10.0, 60, 20.1}}) {
            namespace NB = Structura::Design::TubularNbr16239;
            NB::Input f;
            f.kind = c[0] == 0 ? NB::Input::TY : c[0] == 1 ? NB::Input::X : NB::Input::K;
            f.d0 = 219.1; f.t0 = c[1]; f.fy0 = 355.0; f.d1 = c[2]; f.t1 = c[3]; f.theta1 = c[4]; f.d2 = c[2]; f.t2 = c[3]; f.theta2 = c[4]; f.gap = c[5];
            const auto r = NB::chsJoint(f);
            lines << QString("CHS NBR16239 kind %1 t0 %2 d1 %3: modo A %4 N; modo D %5 N; N1,Rd %6 N").arg(int(c[0])).arg(c[1]).arg(c[2]).arg(r.modeA1, 0, 'f', 0).arg(r.modeD1, 0, 'f', 0).arg(r.n1Rd, 0, 'f', 0);
        }
        const QString text = lines.join("\r\n") + "\r\n";
        QFile golden(QStringLiteral(STRUCTURA_SOURCE_DIR "/src/tests/golden/modelos_desligados.txt"));
        if (!qgetenv("STRUCTURA_GOLDEN_MODELOS_OUT").isEmpty()) {
            QVERIFY(golden.open(QIODevice::WriteOnly));
            golden.write(text.toUtf8());
            return;
        }
        QVERIFY2(golden.open(QIODevice::ReadOnly), "golden modelos_desligados.txt ausente");
        QCOMPARE(QString::fromUtf8(golden.readAll()), text);
    }
};

QTEST_APPLESS_MAIN(TestTubularPublishedExamples)
#include "TestTubularPublishedExamples.moc"
