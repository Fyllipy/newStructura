// Testes do esqueleto de UI do CBFEM, fora da tela (QT_QPA_PLATFORM=offscreen): leitura do result.json/.vtu, widget M-phi e pagina de Verificacao.
#include "CbfemMomentRotationWidget.h"
#include "CbfemResult.h"
#include "CbfemVerificationPage.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

using namespace Structura::Cbfem;

namespace {

QJsonObject point(double moment, double rotation) { return QJsonObject {{"moment", moment}, {"rotation", rotation}}; }

QJsonObject rigidityObject(bool classification)
{
    QJsonObject r {{"mjRd", 100.0e6}, {"sjIni", 1.0e11}, {"phiCd", 0.002}, {"secantTwoThirds", 1.0e11}, {"med", 90.0e6}, {"medReached", true}, {"aboveTwoThirds", true}, {"phiEd", 0.0015}, {"secantEd", 6.0e10},
                   {"indicative", true}};
    r["points"] = QJsonArray {point(0.0, 0.0), point(40.0e6, 4.0e-4), point(66.7e6, 6.67e-4), point(80.0e6, 1.0e-3), point(100.0e6, 2.0e-3)};
    if (classification) {
        r["classification"] = QJsonObject {{"valid", true}, {"indicative", true}, {"class", "semiRigid"}, {"stiffnessUsed", 1.0e11}, {"pinnedLimit", 5.0e10}, {"rigidLimit", 2.5e12},
                                           {"rule", "NBR 8800:2024, 6.1.2.1"}, {"notes", QJsonArray {"PROVISORIO: eta da Tab. 5.2"}}};
    }
    return r;
}

QJsonObject resultObject(bool withRigidity = true)
{
    QJsonObject c {{"id", "ELU-3"}, {"status", "ok"}, {"utilization", 0.87}, {"loadFactorAtLimit", 1.15}, {"governing", QJsonObject {{"component", "plate:mesa"}}}, {"equilibriumError", 1e-6}};
    c["bolts"] = QJsonArray {QJsonObject {{"group", "p"}, {"position", 0}, {"force", 46900.0}, {"ratio", 0.71}}};
    if (withRigidity) {
        c["rigidity"] = rigidityObject(true);
    }
    QJsonObject root {{"schema", "structura.cbfem.result"}, {"version", 2}, {"status", "ok"}, {"indicative", true}, {"utilization", 0.87}, {"loadFactorAtLimit", 1.15},
                      {"governing", QJsonObject {{"component", "plate:mesa"}}}, {"governingCase", "ELU-3"}, {"engine", QJsonObject {{"core", "0.9"}, {"inputHash", "x"}}},
                      {"variant", QJsonObject {{"thicknessRule", "lobatto5"}, {"strainMeasure", "equivalentPlasticNonlocalMean"}, {"strainLimit", 0.05}}}};
    root["assumptions"] = QJsonArray {"PROVISORIO: criterio de 5 %"};
    root["warnings"] = QJsonArray {};
    root["unverifiable"] = QJsonArray {};
    root["welds"] = QJsonArray {QJsonObject {{"id", "c"}, {"maxEquivalentPlasticStrain", 0.021}}};
    root["cases"] = QJsonArray {c};
    return root;
}

QByteArray vtuBytes()
{
    QByteArray xml = "<?xml version=\"1.0\"?>\n<VTKFile type=\"UnstructuredGrid\" version=\"1.0\" byte_order=\"LittleEndian\">\n<UnstructuredGrid>\n"
                     "<Piece NumberOfPoints=\"4\" NumberOfCells=\"1\">\n<PointData>\n<DataArray type=\"Float32\" Name=\"sigma_eq\" format=\"appended\" offset=\"0\"/>\n"
                     "<DataArray type=\"Float32\" Name=\"eps_pl\" format=\"appended\" offset=\"20\"/>\n</PointData>\n<CellData>\n<DataArray type=\"Int32\" Name=\"placa\" format=\"appended\" offset=\"40\"/>\n"
                     "</CellData>\n</Piece>\n</UnstructuredGrid>\n<AppendedData encoding=\"raw\">\n_";
    xml.append(QByteArray("<\0\1<DataArray&&\xff\xfe", 17));   // binario com caracteres que quebrariam o XML
    xml.append("\n</AppendedData>\n</VTKFile>\n");
    return xml;
}

} // namespace

class TestCbfemUi : public QObject
{
    Q_OBJECT
private slots:
    void parsesResult()
    {
        const ResultData r = parseResult(resultObject());
        QVERIFY(r.valid);
        QCOMPARE(r.status, QStringLiteral("ok"));
        QVERIFY(r.indicative);
        QCOMPARE(r.strainMeasure, QStringLiteral("equivalentPlasticNonlocalMean"));
        QVERIFY(r.utilization.has_value());
        QCOMPARE(*r.utilization, 0.87);
        QCOMPARE(r.cases.size(), std::size_t(1));
        QCOMPARE(r.cases[0].bolts.size(), std::size_t(1));
        QCOMPARE(r.cases[0].bolts[0].ratio, 0.71);
        QVERIFY(r.cases[0].rigidity.has_value());
        const RigidityData &g = *r.cases[0].rigidity;
        QCOMPARE(g.mjRd, 100.0e6);
        QCOMPARE(g.points.size(), std::size_t(5));
        QVERIFY(g.hasClassification);
        QCOMPARE(g.className, QStringLiteral("semiRigid"));
        QVERIFY(g.phiEd.has_value());
        QVERIFY(!g.globalStiffness.has_value());   // ausente fica ausente, nao zero
        QCOMPARE(g.notes.size(), 1);
    }
    void absentStaysAbsent()
    {
        QJsonObject root = resultObject(false);
        root.remove("utilization");
        const ResultData r = parseResult(root);
        QVERIFY(r.valid);
        QVERIFY(!r.utilization.has_value());
        QVERIFY(!r.cases[0].rigidity.has_value());
    }
    void rejectsWrongSchemaAndVersion()
    {
        QJsonObject wrong = resultObject();
        wrong["schema"] = "outro";
        QVERIFY(!parseResult(wrong).valid);
        QVERIFY(parseResult(wrong).error.contains("esquema"));
        QJsonObject old = resultObject();
        old["version"] = 1;
        QVERIFY(!parseResult(old).valid);
        QVERIFY(parseResult(old).error.contains("versao"));
    }
    void missingFileIsReported()
    {
        const ResultData r = readResultFile(QStringLiteral("C:/nao/existe/result.json"));
        QVERIFY(!r.valid);
        QVERIFY(r.error.contains("ausente"));
        QTemporaryDir dir;
        QFile bad(dir.filePath("result.json"));
        QVERIFY(bad.open(QIODevice::WriteOnly));
        bad.write("{ nao e json");
        bad.close();
        QVERIFY(readResultFile(dir.filePath("result.json")).error.contains("JSON invalido"));
    }
    void readsVtuHeaderIgnoringBinaryData()
    {
        QTemporaryDir dir;
        QFile f(dir.filePath("a.vtu"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(vtuBytes());
        f.close();
        const VtuSummary s = readVtuSummary(dir.filePath("a.vtu"));
        QVERIFY2(s.valid, qPrintable(s.error));
        QCOMPARE(s.points, 4);
        QCOMPARE(s.cells, 1);
        QCOMPARE(s.pointArrays, QStringList({"sigma_eq", "eps_pl"}));
        QCOMPARE(s.cellArrays, QStringList({"placa"}));
        QVERIFY(!readVtuSummary(dir.filePath("nao.vtu")).valid);
    }
    void momentRotationWidgetDrawsTheCurve()
    {
        CbfemMomentRotationWidget w;
        w.resize(520, 320);
        w.setRigidity(*parseResult(resultObject()).cases[0].rigidity);
        const QImage image = w.grab().toImage();
        QVERIFY(w.showsCurve());
        QCOMPARE(image.size(), QSize(520, 320));
        QCOMPARE(image.pixelColor(2, 2), CbfemMomentRotationWidget::backgroundColor());   // fundo #f2f5fa
        QVERIFY(w.plotRect().contains(w.curveEndPixel()));
        QVERIFY(w.plotRect().contains(w.designPointPixel()));
        // o fim da curva esta em Mj,Rd: acima do ponto de MEd e a direita dele
        QVERIFY(w.curveEndPixel().y() < w.designPointPixel().y());
        QVERIFY(w.curveEndPixel().x() > w.designPointPixel().x());
        // a cor da curva (#0d7fb9) aparece perto do fim, com tolerancia de antialiasing
        auto near = [&](QPointF at, QColor target) {
            for (int dy = -3; dy <= 3; ++dy) {
                for (int dx = -3; dx <= 3; ++dx) {
                    const QColor c = image.pixelColor(int(at.x()) + dx, int(at.y()) + dy);
                    if (std::abs(c.red() - target.red()) < 40 && std::abs(c.green() - target.green()) < 40 && std::abs(c.blue() - target.blue()) < 40) {
                        return true;
                    }
                }
            }
            return false;
        };
        QVERIFY(near(w.curveEndPixel(), CbfemMomentRotationWidget::curveColor()));
        bool mj = false, med = false, indicative = false;
        for (const auto &t : w.drawnTexts()) {
            mj = mj || t.text.contains("Mj,Rd = 100 kN");
            med = med || t.text.contains("MEd = 90 kN");
            indicative = indicative || t.text.startsWith("INDICATIVO");
            QVERIFY2(w.rect().adjusted(-1, -1, 1, 1).contains(t.rect.toAlignedRect().topLeft()), qPrintable(t.text));
        }
        QVERIFY(mj);
        QVERIFY(med);
        QVERIFY(indicative);
        // determinismo da captura
        QCOMPARE(w.grab().toImage(), image);
    }
    void momentRotationWidgetWithoutCurveSaysWhy()
    {
        CbfemMomentRotationWidget w;
        w.resize(520, 320);
        w.setRigidity(std::nullopt, QStringLiteral("sem momento"));
        (void)w.grab();
        QVERIFY(!w.showsCurve());
        QVERIFY(w.drawnTexts().size() == 1 && w.drawnTexts()[0].text.startsWith(QStringLiteral("⊘")) && w.drawnTexts()[0].text.contains("sem momento"));
    }
    void verificationPageShowsTheContract()
    {
        CbfemVerificationPage page;
        page.resize(700, 700);
        VtuSummary vtu;
        vtu.valid = true;
        vtu.points = 4;
        vtu.cells = 1;
        vtu.pointArrays = {"sigma_eq"};
        page.setData(parseResult(resultObject()), vtu);
        QVERIFY(page.statusBadge().contains("INDICATIVO"));
        QVERIFY(page.table()->rowCount() >= 4);
        QCOMPARE(page.table()->item(0, 1)->text(), QStringLiteral("87,0 %"));
        QCOMPARE(page.table()->item(0, 1)->foreground().color(), QColor("#d4ac0d"));   // 0,87: amarelo (0,7 a 0,9)
        QVERIFY(page.vtuLine().contains("4 pontos"));
        QVERIFY(page.assumptionsText().contains("lobatto5"));
        QVERIFY(page.curve()->showsCurve());
        (void)page.grab();
    }
    void verificationPageShowsAbsenceNotZero()
    {
        CbfemVerificationPage page;
        QJsonObject root = resultObject(false);
        root.remove("utilization");
        root.remove("governingCase");
        page.setData(parseResult(root), VtuSummary {});
        QCOMPARE(page.table()->item(0, 1)->text(), CbfemVerificationPage::absent());
        QVERIFY(page.vtuLine().contains(QStringLiteral("⊘")));
        QVERIFY(!page.curve()->showsCurve());
    }
    void verificationPageLoadsAFolder()
    {
        QTemporaryDir dir;
        QFile f(dir.filePath("result.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(resultObject()).toJson());
        f.close();
        QFile v(dir.filePath("campos.vtu"));
        QVERIFY(v.open(QIODevice::WriteOnly));
        v.write(vtuBytes());
        v.close();
        CbfemVerificationPage page;
        QVERIFY(page.loadFolder(dir.path()));
        QVERIFY(page.vtuLine().contains("4 pontos"));
        CbfemVerificationPage empty;
        QTemporaryDir none;
        QVERIFY(!empty.loadFolder(none.path()));
        QVERIFY(empty.statusBadge().contains(QStringLiteral("⊘")));
    }
};

QTEST_MAIN(TestCbfemUi)
#include "TestCbfemUi.moc"
