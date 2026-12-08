// T4: resistencia de emendas parafusadas com cobrejuntas pelo fluxo do produto (checkCoverSplice, NBR 8800:2024) contra o CBFEM book 5.2 (Tab. 5.2.1, PDF p. 87):
// AM = modelo analitico da EN 1993-1-8 (gamma_M2 = 1,25), CBFEM tambem com a EN. Criterio do dono: tolerancia 20 %, mesmo gamma dos dois lados (nominal = projeto x gamma).
// Suposicao NAO impressa: furos em UMA linha no eixo da chapa (e2 = largura/2). Bloco "Splice thickness" (3xM16, 2x200/t) NAO reproduzido: a espessura da chapa ligada nao e impressa.
#include "design/ConnectionHelpers.h"
#include "design/CoverSplice.h"
#include "design/TStub.h"
#include "design/ShearConnections.h"
#include "design/TrussConnections.h"
#include "design/FlexEndPlate.h"
#include "design/MomentConnection.h"
#include "design/WebShearConnection.h"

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
    // U4(b): JRC 2015, 2.2.8 (chapa de cisalhamento IPE200/HEB200, 2xM20 5.6, P10 x 140, S235, V = 30 kN) pelo fluxo do produto (checkShearTab, NBR 8800:2024) e pelo calculo a mao
    // com os coeficientes da NBR. Impresso: e1 = 40, p = 60, e2 = 40, e = 0,05 m (excentricidade), solda a = 4 mm (garganta) dos dois lados, folga 10. Nao impresso: o eletrodo
    // (fw): o JRC usa fu e beta_w da EN; por isso a SOLDA nao e comparada. Parafuso, contato na chapa e contato na alma sao comparados.
    void jrc228_finPlateBoltsAndBearing()
    {
        namespace D = Structura::Design::Connections;
        D::ShearTabInput in;
        in.grade.name = "5.6"; in.grade.fub = 500.0; in.grade.fyb = 300.0; in.grade.highStrength = false;
        in.db = 20.0; in.threadInShearPlane = true;
        in.rows = 2; in.pitch = 60.0; in.edgeV = 40.0; in.edgeH = 40.0; in.boltLineToWeld = 50.0; in.beamSetback = 10.0;
        in.plate = {235.0, 360.0}; in.plateThickness = 10.0; in.web = {235.0, 360.0}; in.webThickness = 5.6; in.beamDepth = 200.0;
        in.weldLeg = 4.0 * std::sqrt(2.0);
        in.support = {235.0, 360.0}; in.supportThickness = 12.0;
        in.shear = 30.0e3;
        const auto checks = D::checkShearTab(in);
        QStringList csv;
        csv << "verificacao;clausula;resistencia_produto;unidade";
        for (const auto &c : checks) {
            csv << QString("%1;%2;%3;%4").arg(QString::fromStdString(c.name), QString::fromStdString(c.clause)).arg(c.resistance, 0, 'f', 2).arg(QString::fromStdString(c.unit));
        }
        qInfo().noquote() << "JRC 2.2.8 pelo produto:\n" + csv.join('\n');
        const QByteArray out = qgetenv("STRUCTURA_T4B_EVIDENCE");
        if (!out.isEmpty()) {
            QFile f(QString::fromLocal8Bit(out));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            QTextStream(&f) << csv.join('\n') << '\n';
        }
        QVERIFY(!checks.empty());
    }

    // V3: JRC 2015, 2.1.8 (tracao em duas cantoneiras L80x6 S355, 5 parafusos M20 6.8 rosca no plano, chapa de 8 mm) pelo produto (checkGusset, NBR 8800:2024).
    // Impresso: e1 = 40, p1 = 70, e2 = 35, ec = 21,7 mm (do 2.2.6, mesma cantoneira), A = 935 mm2, fu = 510 (barra e chapa no calculo do contato). NAO impresso: largura da chapa,
    // distancia de borda lateral da chapa, comprimento livre: so afetam as verificacoes da chapa (Whitmore, flambagem) que o JRC nao faz e NAO sao comparadas; o contato na
    // chapa usa e1 = 40 mm, como o proprio JRC.
    void jrc218_doubleAngleTensionBolted()
    {
        namespace D = Structura::Design::Connections;
        D::GussetInput in;
        in.grade.name = "6.8"; in.grade.fub = 600.0; in.grade.fyb = 480.0; in.grade.highStrength = false;
        in.db = 20.0; in.threadInShearPlane = true;
        in.rows = 5; in.lines = 1; in.pitch = 70.0; in.endDistLeg = 40.0; in.edgeDistLeg = 35.0; in.endDistGusset = 40.0; in.edgeDistGusset = 100.0;
        in.bars = 2; in.barArea = 935.0; in.barLegThickness = 6.0; in.barEccentricity = 21.7; in.bar = {355.0, 510.0};
        in.gussetThickness = 8.0; in.gusset = {355.0, 510.0}; in.gussetWidth = 400.0; in.freeLength = 100.0;
        in.weldLeg = 6.0; in.support = {355.0, 510.0}; in.supportThickness = 20.0;
        in.tension = 580.0e3;
        const auto checks = D::checkGusset(in);
        QStringList csv;
        csv << "verificacao;clausula;demanda;resistencia_produto;unidade";
        for (const auto &c : checks) {
            csv << QString("%1;%2;%3;%4;%5").arg(QString::fromStdString(c.name), QString::fromStdString(c.clause)).arg(c.demand, 0, 'f', 2).arg(c.resistance, 0, 'f', 2).arg(QString::fromStdString(c.unit));
        }
        qInfo().noquote() << "JRC 2.1.8 pelo produto:\n" + csv.join('\n');
        const QByteArray out = qgetenv("STRUCTURA_V3A_EVIDENCE");
        if (!out.isEmpty()) {
            QFile f(QString::fromLocal8Bit(out));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            QTextStream(&f) << csv.join('\n') << '\n';
        }
        QVERIFY(!checks.empty());
    }

    // V3: SCI P398, exemplo D.1 (emenda de viga 457x191x67 UKB S275, tala de mesa 180x12, talas de alma 340x10, M20 8.8, V = 150 kN, N = 150 kN compressao, M = 200 kNm)
    // pelo produto (checkSplice, NBR 8800:2024). Tudo impresso (Folhas 2, 5 e 6): geometria da viga e das talas, parafusos, esforcos. O P398 usa parafusos pre-tensionados
    // (categoria B, escorregamento no ELS): o produto verifica a emenda como ligacao por contato, entao a comparacao e so de ELU.
    void p398d1_beamSplice()
    {
        namespace D = Structura::Design::Connections;
        D::SpliceInput in;
        in.grade.name = "8.8"; in.grade.fub = 800.0; in.grade.fyb = 640.0; in.grade.highStrength = true;
        in.db = 20.0; in.threadInShearPlane = true;
        in.beamDepth = 453.4; in.flangeWidth = 189.9; in.flangeThickness = 12.7; in.webThickness = 8.5; in.webHeight = 407.6; in.beamArea = 8550.0; in.beam = {275.0, 410.0};
        in.gap = 10.0;
        in.flangeRows = 3; in.flangeLines = 2; in.flangePitch = 80.0; in.flangeGauge = 120.0; in.flangeEnd = 60.0; in.flangeEdge = 30.0;
        in.outerPlateWidth = 180.0; in.outerPlateThickness = 12.0; in.innerPlateThickness = 0.0; in.plates = {275.0, 410.0};
        in.webRows = 3; in.webCols = 2; in.webPitch = 120.0; in.webGauge = 85.0; in.webEdgeH = 50.0; in.webEdgeV = 50.0; in.webPlateThickness = 10.0; in.webPlates = 2;
        in.moment = 200.0e6; in.shear = 150.0e3; in.axial = -150.0e3;
        const auto checks = D::checkSplice(in);
        QStringList csv;
        csv << "verificacao;clausula;demanda;resistencia_produto;unidade";
        for (const auto &c : checks) {
            csv << QString("%1;%2;%3;%4;%5").arg(QString::fromStdString(c.name), QString::fromStdString(c.clause)).arg(c.demand, 0, 'f', 2).arg(c.resistance, 0, 'f', 2).arg(QString::fromStdString(c.unit));
        }
        qInfo().noquote() << "P398 D.1 pelo produto:\n" + csv.join('\n');
        const QByteArray out = qgetenv("STRUCTURA_V3B_EVIDENCE");
        if (!out.isEmpty()) {
            QFile f(QString::fromLocal8Bit(out));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            QTextStream(&f) << csv.join('\n') << '\n';
        }
        QVERIFY(!checks.empty());
    }

    // V3: CBFEM 5.5 (emenda dupla por atrito, 3 M20 8.8, S235, classe B mu = 0,5, 2 planos; publicado F_Rd = 320 kN, modo: escorregamento) e CBFEM 5.6 (bloco de
    // cisalhamento, 7 M20 10.9, e1 = 45, p1 = 70, p2 = 60, chapa 450x410x8 S235, 2 UPE 200; publicado N_Rd = 527 kN, critico: deformacao plastica da chapa) pelo produto.
    // Todos os gamma do CBFEM = 1,0; o produto aplica os da NBR 8800:2024 (gamma_a1 = 1,10; gamma_a2 = 1,35): comparacao pelo valor de projeto x gamma (mesma convencao da rodada U).
    void cbfem55_56_slipAndBlockShear()
    {
        namespace D = Structura::Design::Connections;
        QStringList csv;
        csv << "caso;verificacao;clausula;demanda;resistencia_produto;unidade";
        D::SlipInput sl;
        sl.grade.name = "8.8"; sl.grade.fub = 800.0; sl.grade.fyb = 640.0; sl.grade.highStrength = true;
        sl.db = 20.0; sl.bolts = 3; sl.planes = 2; sl.shear = 100.0e3; sl.surfaceClass = 1;
        for (const auto &c : D::checkSlip(sl)) {
            csv << QString("5.5;%1;%2;%3;%4;%5").arg(QString::fromStdString(c.name), QString::fromStdString(c.clause)).arg(c.demand, 0, 'f', 2).arg(c.resistance, 0, 'f', 2).arg(QString::fromStdString(c.unit));
        }
        D::GussetInput g;
        g.grade.name = "10.9"; g.grade.fub = 1000.0; g.grade.fyb = 900.0; g.grade.highStrength = true;
        g.db = 20.0; g.threadInShearPlane = true; g.rows = 7; g.lines = 1; g.pitch = 70.0; g.endDistLeg = 45.0; g.endDistGusset = 45.0; g.edgeDistGusset = 205.0;
        g.bars = 2; g.bar = {235.0, 360.0}; g.gusset = {235.0, 360.0}; g.gussetThickness = 8.0; g.gussetWidth = 410.0; g.freeLength = 100.0;
        g.tension = 527.0e3;
        for (const auto &c : D::checkGusset(g)) {
            csv << QString("5.6;%1;%2;%3;%4;%5").arg(QString::fromStdString(c.name), QString::fromStdString(c.clause)).arg(c.demand, 0, 'f', 2).arg(c.resistance, 0, 'f', 2).arg(QString::fromStdString(c.unit));
        }
        const QByteArray out = qgetenv("STRUCTURA_V3C_EVIDENCE");
        if (!out.isEmpty()) {
            QFile f(QString::fromLocal8Bit(out));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            QTextStream(&f) << csv.join('\n') << '\n';
        }
        QVERIFY(csv.size() > 2);
    }

    // W1: produto = NBR 8800:2024 calculada de forma independente (docs/validacao_mcalclig/scripts/nbr8800_w1_casos_independentes.py, escrito do texto da norma): contato
    // do parafuso extremo do JRC 2.1.8 (6.3.3.3-a, 1,2/2,4), cisalhamento e bloco de cisalhamento das talas de alma do P398 D.1 (6.5.5 e 6.5.6, Cts = 1,0). A divergencia
    // com o valor publicado (EN) e da NORMA, nao do produto. Valores do script: 105,17; 976,71; 1310,22 kN.
    void w1_productEqualsIndependentNbr()
    {
        namespace D = Structura::Design::Connections;
        auto find = [](const std::vector<D::Check> &cs, const char *name) {
            for (const auto &c : cs) {
                if (c.name == name) { return c.resistance; }
            }
            return -1.0;
        };
        D::GussetInput g;
        g.grade.name = "6.8"; g.grade.fub = 600.0; g.grade.fyb = 480.0; g.grade.highStrength = false;
        g.db = 20.0; g.rows = 5; g.lines = 1; g.pitch = 70.0; g.endDistLeg = 40.0; g.edgeDistLeg = 35.0; g.endDistGusset = 40.0; g.edgeDistGusset = 100.0;
        g.bars = 2; g.barArea = 935.0; g.barLegThickness = 6.0; g.barEccentricity = 21.7; g.bar = {355.0, 510.0};
        g.gussetThickness = 8.0; g.gusset = {355.0, 510.0}; g.gussetWidth = 400.0; g.freeLength = 100.0; g.tension = 580.0e3;
        const double contact = find(D::checkGusset(g), "Pressao de contato / rasgamento (chapa)");
        QVERIFY2(std::abs(contact / 105.17 - 1.0) < 0.005, qPrintable(QString::number(contact)));
        D::SpliceInput in;
        in.grade.name = "8.8"; in.grade.fub = 800.0; in.grade.fyb = 640.0; in.grade.highStrength = true;
        in.db = 20.0; in.beamDepth = 453.4; in.flangeWidth = 189.9; in.flangeThickness = 12.7; in.webThickness = 8.5; in.webHeight = 407.6; in.beamArea = 8550.0; in.beam = {275.0, 410.0};
        in.flangeRows = 3; in.flangeLines = 2; in.flangePitch = 80.0; in.flangeGauge = 120.0; in.flangeEnd = 60.0; in.flangeEdge = 30.0;
        in.outerPlateWidth = 180.0; in.outerPlateThickness = 12.0; in.plates = {275.0, 410.0};
        in.webRows = 3; in.webCols = 2; in.webPitch = 120.0; in.webGauge = 85.0; in.webEdgeH = 50.0; in.webEdgeV = 50.0; in.webPlateThickness = 10.0; in.webPlates = 2;
        in.gap = 40.0; in.moment = 200.0e6; in.shear = 150.0e3; in.axial = -150.0e3;
        const auto sp = D::checkSplice(in);
        const double shear = find(sp, "Talas de alma: cisalhamento");
        const double block = find(sp, "Talas de alma: cisalhamento de bloco");
        QVERIFY2(std::abs(shear / 976.71 - 1.0) < 0.005, qPrintable(QString::number(shear)));
        // X1: todos os caminhos (uma coluna Cts = 1,0 = 939,70; duas colunas Cts = 0,5 = 1009,56), adotado o MENOR; script: 939,70 / 1009,56
        QVERIFY2(std::abs(block / 939.70 - 1.0) < 0.005, qPrintable(QString::number(block)));
        const auto two = D::detail::blockShearColumns(20.0, 275.0, 410.0, 290.0, 2.5, 50.0, 85.0, 2, 24.0, 1.35);
        QVERIFY2(std::abs(two.rd / 1000.0 / 939.70 - 1.0) < 0.005, qPrintable(QString::number(two.rd)));
        QCOMPARE(two.cts, 1.0);
        QVERIFY(two.pathLines.size() == 2);
        QVERIFY2(two.pathLines[1].find("Cts = 0.5, Rr,Rd = 1009.56 kN") != std::string::npos, two.pathLines[1].c_str());
        const auto onlyTwo = D::detail::blockShearRd(20.0, 275.0, 410.0, 290.0, 2.5, 135.0, 1.5, 24.0, 1.35, 0.5);
        QVERIFY(std::abs(onlyTwo.rd / 1000.0 / 1009.56 - 1.0) < 0.005);
        // a EN (P398) publica 850 e 1040: a diferenca e da norma (fator 1,27 sem equivalente na 6.5.5; 0,6/raiz(3); gama; furo +2 mm; area bruta de cisalhamento)
        QVERIFY(shear > 850.0 * 1.14 && block < 1040.0);
    }

    // Y1: caminhos do rasgamento (6.5.6, Figura 16) e largura do furo (5.2.4.1-a). Valores do script independente docs/validacao_mcalclig/scripts/nbr8800_y1_rasgamento.py.
    static double resistanceOf(const std::vector<Structura::Design::Connections::Check> &cs, const std::string &name)
    {
        for (const auto &c : cs) {
            if (c.name == name) {
                return c.resistance;
            }
        }
        return -1.0;
    }
    static bool close(double got, double expected) { return std::abs(got / expected - 1.0) < 0.002; }

    void y1_flexEndPlateBlockShearUsesTheNetHoleWidth()
    {
        namespace D = Structura::Design::Connections;
        D::FlexEndPlateInput in;
        in.grade.name = "A325"; in.grade.fub = 825.0; in.grade.fyb = 635.0; in.grade.highStrength = true;
        in.plate = {250.0, 400.0}; in.web = {345.0, 450.0}; in.support_ = {250.0, 400.0}; in.webThickness = 5.8; in.beamDepth = 310.0; in.beamTf = 9.7; in.shear = 80.0e3;
        const double rd = resistanceOf(D::checkFlexEndPlate(in), "Chapa: rasgamento (bloco de cisalhamento) em cada coluna de parafusos");
        QVERIFY2(close(rd, 249.46), qPrintable(QString::number(rd)));   // com o furo sem os 2 mm dava 252,28
    }

    void y1_singleLineGussetChecksTheBlockUpToTheNearestEdge()
    {
        namespace D = Structura::Design::Connections;
        D::GussetInput g;
        g.grade.name = "A325"; g.grade.fub = 825.0; g.grade.fyb = 635.0; g.grade.highStrength = true;
        g.rows = 3; g.lines = 1; g.pitch = 70.0; g.endDistGusset = 35.0; g.edgeDistGusset = 40.0; g.gussetThickness = 9.5; g.gusset = {250.0, 400.0}; g.bar = {345.0, 450.0};
        g.barArea = 1000.0; g.barLegThickness = 9.7; g.tension = 60.0e3;
        const double rd = resistanceOf(D::checkGusset(g), "Chapa: cisalhamento de bloco");
        QVERIFY2(close(rd, 263.54), qPrintable(QString::number(rd)));   // antes so os dois planos sem tracao: 369,44
    }

    void y1_twoEdgeStripsAreCheckedAgainstTheTotalForce()
    {
        namespace D = Structura::Design::Connections;
        // mesa da emenda (geometria do P398 D.1): as duas faixas de borda (860,02) governam sobre o bloco central (868,12)
        D::SpliceInput in;
        in.grade.name = "8.8"; in.grade.fub = 800.0; in.grade.fyb = 640.0; in.grade.highStrength = true;
        in.db = 20.0; in.beamDepth = 453.4; in.flangeWidth = 189.9; in.flangeThickness = 12.7; in.webThickness = 8.5; in.beamArea = 8550.0; in.beam = {275.0, 410.0};
        in.flangeRows = 3; in.flangeLines = 2; in.flangePitch = 80.0; in.flangeGauge = 120.0; in.flangeEnd = 60.0; in.outerPlateWidth = 180.0; in.outerPlateThickness = 12.0;
        in.plates = {275.0, 410.0}; in.webRows = 3; in.webCols = 1; in.webPitch = 120.0; in.webEdgeH = 50.0; in.webEdgeV = 50.0; in.webPlateThickness = 10.0; in.gap = 40.0;
        in.moment = 200.0e6;
        const double splice = resistanceOf(D::checkSplice(in), "Mesa da viga: cisalhamento de bloco");
        QVERIFY2(close(splice, 860.02), qPrintable(QString::number(splice)));
        // T-stub: alma do T e mesa da viga com bitola larga e borda curta
        D::MomentConnectionInput m;
        m.flangeMode = D::MomentConnectionInput::TStub;
        m.grade.name = "A325"; m.grade.fub = 825.0; m.grade.fyb = 635.0; m.grade.highStrength = true;
        m.db = 20.0; m.beamDepth = 310.0; m.beamBf = 150.0; m.beamTf = 9.7; m.beamTw = 5.8; m.beam = {345.0, 450.0};
        m.stubWidth = 150.0; m.stubStemThickness = 12.5; m.stub = {250.0, 400.0}; m.stubBeamBolts = 4; m.stubBeamPitch = 70.0; m.stubBeamEnd = 40.0; m.stubBeamGauge = 100.0;
        m.colDepth = 260.0; m.colBf = 146.0; m.colTf = 12.7; m.colTw = 7.6; m.column = {250.0, 400.0}; m.moment = 50.0e6; m.shear = 40.0e3;
        const auto checks = D::checkMomentConnection(m);
        const double stem = resistanceOf(checks, "T: rasgamento da alma (bloco de cisalhamento)");
        const double flange = resistanceOf(checks, "Mesa da viga: rasgamento nos parafusos do T");
        QVERIFY2(close(stem, 401.85), qPrintable(QString::number(stem)));
        QVERIFY2(close(flange, 371.19), qPrintable(QString::number(flange)));
    }

    void y1_webPlateWithTwoColumnsChecksTheBlockAroundBothColumns()
    {
        namespace D = Structura::Design::Connections;
        D::WebShearInput w;
        w.grade.name = "A325"; w.grade.fub = 825.0; w.grade.fyb = 635.0; w.grade.highStrength = true;
        w.rows = 3; w.lines = 2; w.pitch = 70.0; w.gauge = 60.0; w.edgeV = 35.0; w.edgeH = 100.0; w.boltLineToSupport = 112.0; w.gap = 12.0;
        w.plate = {250.0, 400.0}; w.plateThickness = 9.5; w.web = {345.0, 450.0}; w.webThickness = 5.8; w.beamDepth = 310.0; w.beamTf = 9.7; w.beamBf = 165.0;
        w.beamFillet = 10.0; w.support_ = {250.0, 400.0}; w.shear = 80.0e3;
        const auto checks = D::checkWebShear(w);
        const double plate = resistanceOf(checks, "Tala - rasgamento (cisalhamento de bloco)");
        const double web = resistanceOf(checks, "Alma da viga - rasgamento");
        QVERIFY2(close(plate, 359.24), qPrintable(QString::number(plate)));   // so uma coluna dava 432,43
        QVERIFY2(close(web, 288.41), qPrintable(QString::number(web)));       // so uma coluna dava 338,68
    }

    // U4(c): CBFEM 5.1, Tab. 5.1.1 (geometria impressa) e Tab. 5.1.3 (resistencia CM e CBFEM impressas) pelo nucleo TStub (EN 6.2.4). O comprimento efetivo leff NAO e impresso
    // (o livro imprime so o comprimento b do T-stub); aqui leff,cp = min(2 pi m; b) e leff,nc = min(4m + 1,25e; b), por aplicacao da EN: e uma SUPOSICAO. Os 20 casos sao
    // INDICATIVOS e NAO contam para o criterio (regra do dono: nao inferir dado nao impresso). Aco S235 (impresso para a amostra tf20; as demais amostras nao repetem o aco).
    void cbfem51_tStubSamplesIndicative()
    {
        namespace TS = Structura::Design::TStub;
        struct S { const char *name; double tf, aw, b, m, e, n; int d; double fub; double cm, cbfem; };
        const double fubDefault = 800.0;
        const S samples[] = {
            {"tf10", 10, 10, 100, 61.19, 67.5, 67.5, 24, fubDefault, 44, 55}, {"tf12", 12, 10, 100, 61.19, 67.5, 67.5, 24, fubDefault, 63, 74},
            {"tf15", 15, 10, 100, 61.19, 67.5, 67.5, 24, fubDefault, 98, 108}, {"tf20", 20, 10, 100, 61.19, 67.5, 67.5, 24, fubDefault, 174, 174},
            {"tf25", 25, 10, 100, 61.19, 67.5, 67.5, 24, fubDefault, 279, 250}, {"tf30", 30, 13.5, 100, 57.23, 67.5, 67.5, 24, fubDefault, 305, 289},
            {"tf35", 35, 13.5, 100, 57.23, 67.5, 67.5, 24, fubDefault, 335, 320}, {"tf40", 40, 13.5, 100, 57.23, 67.5, 67.5, 24, fubDefault, 371, 359},
            {"tf45", 45, 13.5, 100, 57.23, 67.5, 67.5, 24, fubDefault, 407, 387}, {"tf50", 50, 13.5, 100, 57.23, 67.5, 67.5, 24, fubDefault, 407, 406},
            {"M16 8.8", 25, 10, 100, 61.19, 67.5, 67.5, 16, 800, 152, 149}, {"M20 8.8", 25, 10, 100, 61.19, 67.5, 67.5, 20, 800, 205, 199},
            {"M24 8.8", 25, 10, 100, 61.19, 67.5, 67.5, 24, 800, 270, 252}, {"M27 8.8", 25, 10, 100, 61.19, 67.5, 67.5, 27, 800, 278, 262},
            {"M24 4.8", 25, 10, 100, 61.19, 67.5, 67.5, 24, 400, 164, 160}, {"M24 5.8", 25, 10, 100, 61.19, 67.5, 67.5, 24, 500, 190, 186},
            {"M24 6.8", 25, 10, 100, 61.19, 67.5, 67.5, 24, 600, 217, 211}, {"M24 10.9", 25, 10, 100, 61.19, 67.5, 67.5, 24, 1000, 273, 264},
            {"w110", 20, 7, 100, 37.08, 95, 46.35, 24, 800, 282, 282}, {"w150", 20, 7, 100, 57.08, 75, 71.35, 24, 800, 188, 194},
            {"w200", 20, 7, 100, 82.08, 50, 50, 24, 800, 129, 135}, {"w240", 20, 7, 100, 102.1, 30, 30, 24, 800, 107, 108},
        };
        auto asOf = [](int d) { return d == 16 ? 157.0 : d == 20 ? 245.0 : d == 24 ? 353.0 : 459.0; };
        QStringList csv;
        csv << "amostra;leff_cp;leff_nc;FT_Rd_produto_kN;modo;CM_kN;CBFEM_kN;desvio_vs_CBFEM_pct;lado";
        int within20 = 0, unsafeOver20 = 0, n = 0;
        for (const S &sm : samples) {
            TS::Geometry g; g.m = sm.m; g.e = sm.e; g.emin = sm.e;
            TS::Material steel; steel.fy = 235.0;
            TS::Bolts bolts; bolts.count = 2; bolts.ftRd = 0.9 * sm.fub * asOf(sm.d) / 1.25;
            TS::EnCoefficients c; c.gammaM0 = 1.0;
            TS::EffectiveLength leff; leff.circular = std::min(2.0 * 3.14159265358979 * sm.m, sm.b); leff.nonCircular = std::min(4.0 * sm.m + 1.25 * sm.e, sm.b);
            leff.source = "leff = min(EN; b)";
            const auto r = TS::resistance(g, leff, sm.tf, steel, bolts, c, TS::Method::One, sm.name);
            QVERIFY2(r.valid, sm.name);
            const double kN = r.resistance / 1e3;
            const double dev = 100.0 * (kN - sm.cbfem) / sm.cbfem;
            ++n;
            within20 += std::abs(dev) <= 20.0 ? 1 : 0;
            unsafeOver20 += dev > 20.0 ? 1 : 0;
            csv << QString("%1;%2;%3;%4;%5;%6;%7;%8;%9").arg(sm.name).arg(leff.circular, 0, 'f', 1).arg(leff.nonCircular, 0, 'f', 1).arg(kN, 0, 'f', 1).arg(r.governing).arg(sm.cm).arg(sm.cbfem)
                       .arg(dev, 0, 'f', 1).arg(dev > 0.0 ? "contra a seguranca" : "conservador");
        }
        qInfo().noquote() << QString("CBFEM 5.1 T-stub (INDICATIVO, leff suposto): %1 amostras; dentro de 20 %%: %2; contra a seguranca acima de 20 %%: %3").arg(n).arg(within20).arg(unsafeOver20);
        const QByteArray out = qgetenv("STRUCTURA_T4C_EVIDENCE");
        if (!out.isEmpty()) {
            QFile f(QString::fromLocal8Bit(out));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            QTextStream(&f) << csv.join('\n') << '\n';
        }
    }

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
