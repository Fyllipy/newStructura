// T4: resistencia de emendas parafusadas com cobrejuntas pelo fluxo do produto (checkCoverSplice, NBR 8800:2024) contra o CBFEM book 5.2 (Tab. 5.2.1, PDF p. 87):
// AM = modelo analitico da EN 1993-1-8 (gamma_M2 = 1,25), CBFEM tambem com a EN. Criterio do dono: tolerancia 20 %, mesmo gamma dos dois lados (nominal = projeto x gamma).
// Suposicao NAO impressa: furos em UMA linha no eixo da chapa (e2 = largura/2). Bloco "Splice thickness" (3xM16, 2x200/t) NAO reproduzido: a espessura da chapa ligada nao e impressa.
#include "design/CoverSplice.h"

#include <QtTest/QtTest>

#include <QFile>
#include <QTextStream>

#include <algorithm>
#include <cmath>

namespace C = Structura::Design::Connections;

namespace {
struct Case {
    const char *name;
    double fub, fyb;       // grau do parafuso
    double db;
    double memberT, width, coverT, pitch, e1;
    int rows;
    double am, cbfem;
    const char *amComp;
};

struct Out { double nMaxKn; std::string governing; bool unverifiable; };

Out productResistance(const Case &c)
{
    C::CoverSpliceInput in;
    in.shape = C::CoverSpliceInput::FlatBar;
    in.grade.name = "teste"; in.grade.fub = c.fub; in.grade.fyb = c.fyb; in.grade.highStrength = false;
    in.db = c.db; in.threadInShearPlane = true;
    in.area = c.width * c.memberT; in.thickness = c.memberT; in.width = c.width;
    in.bar = {235.0, 360.0};
    in.covers = 2; in.coverThickness = c.coverT; in.coverWidth = c.width; in.cover = {235.0, 360.0};
    in.rows = c.rows; in.lines = 1; in.pitch = c.pitch; in.gauge = 0.0; in.endDistance = c.e1; in.edgeDistance = c.width / 2.0; in.gap = 10.0;
    in.axial = 100000.0;
    const auto checks = C::checkCoverSplice(in);
    Out o {0.0, "", false};
    std::string governingName;
    double worst = 0.0;
    for (const auto &k : checks) {
        if (k.rangeRule || k.minimumRule) {
            if (!k.ok()) {
                o.governing += "[disposicao construtiva reprovada: " + k.name + "] ";   // nao escala com a carga; so registrada
            }
            continue;
        }
        const double r = k.ratio();
        if (r >= C::kUnverifiableRatio * 0.99) {
            o.unverifiable = true;
            continue;
        }
        if (r > worst) {
            worst = r;
            governingName = k.name;
        }
    }
    o.governing = governingName + (o.governing.empty() ? "" : " " + o.governing);
    o.nMaxKn = worst > 0.0 ? 100.0 / worst : 0.0;
    return o;
}
} // namespace

class TestEvidenceT : public QObject {
    Q_OBJECT
private slots:
    void cbfem52_spliceInShear()
    {
        const Case cases[] = {
            {"4.8",  400, 320, 20, 10, 150, 6, 70, 50, 2, 157, 152, "Bolt in shear"},
            {"5.8",  500, 400, 20, 10, 150, 6, 70, 50, 2, 196, 188, "Bolt in shear"},
            {"6.8",  600, 480, 20, 10, 150, 6, 70, 50, 2, 218, 214, "Bearing"},
            {"8.8",  800, 640, 20, 10, 150, 6, 70, 50, 2, 218, 218, "Bearing"},
            {"10.9", 1000, 900, 20, 10, 150, 6, 70, 50, 2, 218, 218, "Bearing"},
            {"M16 8.8", 800, 640, 16, 10, 120, 6, 55, 40, 2, 171, 170, "Bearing"},
            {"M20 8.8", 800, 640, 20, 10, 120, 6, 70, 50, 2, 218, 219, "Bearing"},
            {"M24 8.8", 800, 640, 24, 10, 120, 6, 80, 60, 2, 244, 241, "Splice in tension"},
            {"M27 8.8", 800, 640, 27, 10, 120, 6, 90, 70, 2, 233, 236, "Splice in tension"},
            {"M30 8.8", 800, 640, 30, 10, 120, 6, 100, 75, 2, 226, 231, "Splice in tension"},
            {"p40 e25", 800, 640, 16, 6, 200, 3, 40, 25, 3, 98, 98, "Bearing"},
            {"p55 e40", 800, 640, 16, 6, 200, 3, 55, 40, 3, 156, 155, "Bearing"},
            {"p70 e55", 800, 640, 16, 6, 200, 3, 70, 55, 3, 207, 206, "Bearing"},
        };
        QStringList csv;
        csv << "caso;AM_EN_kN;CBFEM_kN;componente_AM;produto_NBR_kN;governante_produto;produto_x_gammaA2_kN;CBFEM_x_1,25_kN;desvio_projeto_vs_CBFEM_pct;desvio_nominal_pct;lado";
        int within20 = 0, unsafe20 = 0, n = 0;
        for (const Case &c : cases) {
            const Out o = productResistance(c);
            QVERIFY2(o.nMaxKn > 0.0, c.name);
            ++n;
            const double nominalProduct = o.nMaxKn * 1.35;
            const double nominalCbfem = c.cbfem * 1.25;
            const double devDesign = 100.0 * (o.nMaxKn - c.cbfem) / c.cbfem;
            const double devNominal = 100.0 * (nominalProduct - nominalCbfem) / nominalCbfem;
            within20 += std::abs(devNominal) <= 20.0 ? 1 : 0;
            unsafe20 += devNominal > 20.0 ? 1 : 0;
            csv << QString("%1;%2;%3;%4;%5;%6;%7;%8;%9;%10;%11").arg(c.name).arg(c.am).arg(c.cbfem).arg(c.amComp).arg(o.nMaxKn, 0, 'f', 1)
                       .arg(QString::fromStdString(o.governing)).arg(nominalProduct, 0, 'f', 1).arg(nominalCbfem, 0, 'f', 1).arg(devDesign, 0, 'f', 1).arg(devNominal, 0, 'f', 1)
                       .arg(devNominal > 0.0 ? "contra a seguranca" : "conservador");
        }
        qInfo().noquote() << QString("CBFEM 5.2: %1 casos; nominal dentro de 20 %%: %2; contra a seguranca acima de 20 %%: %3").arg(n).arg(within20).arg(unsafe20);
        const QByteArray out = qgetenv("STRUCTURA_T4_EVIDENCE");
        if (!out.isEmpty()) {
            QFile f(QString::fromLocal8Bit(out));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            QTextStream(&f) << csv.join('\n') << '\n';
        }
    }
};

QTEST_APPLESS_MAIN(TestEvidenceT)
#include "TestEvidenceT.moc"
