// Rodada P / O4: ligacoes CHS pela EN 1993-1-8:2005, 7.4 (Tabelas 7.1 e 7.2), codigo DESLIGADO do usuario, contra exemplo RESOLVIDO publicado.
// Fonte do caso: CIDECT Design Guide 1 (2a ed., 2008), cap. 11.1 (truss uniplanar), Tabela 11.5 e texto das juntas 2 e 3 (PDF p. 91-93).
// Nada e calibrado: o teste registra publicado, produto, erro e lado. A EN usa kp (Tabela 7.2) onde o CIDECT usa Qf = (1-|n|)^C1: a diferenca e documentada.
#include "design/TubularEn.h"

#include <QFile>
#include <QTextStream>
#include <QtTest/QtTest>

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

    void goldenOfDisabledModels()
    {
        QStringList lines;
        for (const Case c : {Case{"J2", -0.52, 12.8, 0}, Case{"J3", -0.68, 12.8, 0}, Case{"J2mod", -0.59, 3.0, 0}, Case{"J2modK", -0.24, 3.0, 0}}) {
            const auto r = run(c.n, c.gapOverT0);
            lines << QString("CHS K-gap %1: N1,Rd %2 N; N2,Rd %3 N; punch1 %4 N; kg %5; kp %6")
                         .arg(c.name).arg(r.n1Rd, 0, 'f', 0).arg(r.n2Rd, 0, 'f', 0).arg(r.punching1, 0, 'f', 0).arg(r.kg, 0, 'f', 4).arg(r.kp, 0, 'f', 4);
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
