// Testes do cbfem_app fora da tela (QT_QPA_PLATFORM=offscreen), Adendo 10, 2.2 e Adendo 10-B: argumentos, direito de uso (somente leitura),
// selo, rigidez e CSV, falhas com codigo, HostRunner com Job Object (cancelar, tempo limite, token so por stdin) e captura de imagem com tolerancia.
#include <memory>
#include "AppArgs.h"
#include "CbfemIcons.h"
#include "CbfemLauncher.h"
#include "CbfemMainWindow.h"
#include "FieldMapView.h"
#include "HostRunner.h"
#include "LicenseGate.h"
#include "ModelPage.h"
#include "PlateDxf.h"
#include "ReportPage.h"

#include <QSpinBox>
#include <QStandardPaths>
#include <QCheckBox>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QTextDocument>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

using namespace Structura::Cbfem;

namespace {

const char *const kToken = "SYNTHETIC-TOKEN-0123456789-NAO-E-CHAVE-REAL";

QByteArray tokenJson()
{
    return QJsonDocument(QJsonObject {{"token", kToken}, {"publicKey", "00ff"}, {"fingerprint", "11ee"}}).toJson(QJsonDocument::Compact);
}

QJsonObject point(double m, double r) { return QJsonObject {{"moment", m}, {"rotation", r}}; }

QJsonObject baseResult(const QString &statusKind)
{
    QJsonObject rigidity {{"mjRd", 100.0e6}, {"sjIni", 1.0e11}, {"phiCd", 0.002}, {"secantTwoThirds", 1.0e11}, {"med", 90.0e6}, {"medReached", true}, {"aboveTwoThirds", true}};
    rigidity["points"] = QJsonArray {point(0.0, 0.0), point(40.0e6, 4.0e-4), point(100.0e6, 2.0e-3)};
    QJsonObject c {{"id", "ELU"}, {"status", "ok"}, {"utilization", 0.87}, {"loadFactorAtLimit", 1.15}, {"governing", QJsonObject {{"component", "plate:mesa"}}}, {"equilibriumError", 1e-6}};
    c["bolts"] = QJsonArray {};
    c["rigidity"] = rigidity;
    QJsonObject root {{"schema", "structura.cbfem.result"}, {"version", 3}, {"status", "ok"}, {"indicative", statusKind != "validated"}, {"utilization", 0.87}, {"loadFactorAtLimit", 1.15},
                      {"governing", QJsonObject {{"component", "plate:mesa"}}}, {"governingCase", "ELU"}, {"engine", QJsonObject {{"core", "0.9"}, {"inputHash", "x"}}},
                      {"variant", QJsonObject {{"thicknessRule", "lobatto5"}, {"strainMeasure", "equivalentPlasticNonlocalMean"}, {"strainLimit", 0.05}}}};
    root["assumptions"] = QJsonArray {};
    root["warnings"] = QJsonArray {};
    root["unverifiable"] = QJsonArray {};
    root["welds"] = QJsonArray {};
    root["cases"] = QJsonArray {c};
    QJsonObject ref {{"status", statusKind}, {"inDomain", statusKind != "indicative"}, {"distanceToDomain", 0.0}, {"fromGenerator", true}, {"reason", ""}, {"outside", QJsonArray {}}};
    if (statusKind == "validated") {
        ref["caseId"] = "tstub-tf20-m4";
        ref["verdict"] = "VALIDADO";
        ref["differencePercent"] = -2.44;
    } else if (statusKind == "attention") {
        ref["caseId"] = "tstub-tf10-m4";
        ref["verdict"] = "ATENCAO";
        ref["differencePercent"] = 5.0839;
    } else {
        ref["caseId"] = "tstub-tf20-m4";
        ref["verdict"] = "VALIDADO";
        ref["differencePercent"] = -2.44;
        ref["reason"] = "fora do dominio de validacao (plate0.thickness)";
    }
    root["reference"] = ref;
    return root;
}

QString writeJson(const QString &folder, const QJsonObject &o, const QString &name = QStringLiteral("result.json"))
{
    QDir().mkpath(folder);
    QFile f(folder + QLatin1Char('/') + name);
    f.open(QIODevice::WriteOnly);
    f.write(QJsonDocument(o).toJson());
    return folder;
}

bool processAlive(DWORD pid)
{
    HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) {
        return false;
    }
    const bool alive = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
    CloseHandle(h);
    return alive;
}

QString fakeHost() { return QCoreApplication::applicationDirPath() + QStringLiteral("/FakeHost.exe"); }

void writeMode(const QString &job, const char *mode)
{
    QDir().mkpath(job);
    QFile f(job + QStringLiteral("/mode.txt"));
    f.open(QIODevice::WriteOnly);
    f.write(mode);
}

} // namespace

class TestCbfemApp : public QObject
{
    Q_OBJECT
private slots:
    /// Os icones do modulo vem do recurso embutido: o ribbon, as tipologias e a janela usam estes nomes.
    void iconsLoad()
    {
        for (const char *name : {"cbfem", "cbfem-node", "cbfem-blank", "cbfem-open", "cbfem-endplate", "cbfem-splice", "cbfem-columnbase",
                                 "cbfem-gusset", "cbfem-doubleangle", "cbfem-tstub", "cbfem-plate", "cbfem-bolts", "cbfem-weld", "cbfem-calculate",
                                 "cbfem-stress", "cbfem-rigidity"}) {
            const QIcon icon = Structura::Cbfem::cbfemIcon(QString::fromLatin1(name));
            QVERIFY2(!icon.isNull() && !icon.pixmap(24, 24).toImage().isNull(), name);
        }
        QVERIFY(Structura::Cbfem::cbfemIcon(QStringLiteral("cbfem-inexistente")).isNull());
        QCOMPARE(Structura::Cbfem::cbfemIconNameForCommand(QStringLiteral("Forças nos\nparafusos")), QStringLiteral("cbfem-boltforce"));
        QVERIFY(Structura::Cbfem::cbfemIconNameForCommand(QStringLiteral("Texto qualquer")).isEmpty());
    }
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    // Adendo 19, item 4: o limite de tempo do calculo e configuracao do app, guardada entre execucoes e enviada ao host
    void timeLimitIsAnAppSetting()
    {
        QFile::remove(CbfemMainWindow::settingsFile());
        QTemporaryDir dir;
        const QString model = dir.filePath("m.cbfem.json");
        writeJson(dir.path(), QJsonObject {{"schema", "structura.cbfem.input"}, {"version", 3}, {"typology", "tstub"}}, "m.cbfem.json");
        writeMode(model + ".job", "ok");
        {
            CbfemMainWindow window(AppArgs {model, {}, true, {}}, LicenseGate::fromStdinText(tokenJson()));
            auto *box = window.findChild<QSpinBox *>(QStringLiteral("timeLimit"));
            QVERIFY(box);
            QCOMPARE(box->value(), 1800);   // padrao ate o dono decidir
            box->setValue(2400);
        }
        CbfemMainWindow window(AppArgs {model, {}, true, {}}, LicenseGate::fromStdinText(tokenJson()));
        QCOMPARE(window.findChild<QSpinBox *>(QStringLiteral("timeLimit"))->value(), 2400);
        window.setHostExecutable(fakeHost());
        QSignalSpy finished(window.runner(), &HostRunner::finished);
        QVERIFY(window.calculate());
        QFile input(model + QStringLiteral(".job/input.json"));
        QVERIFY(input.open(QIODevice::ReadOnly));
        QCOMPARE(QJsonDocument::fromJson(input.readAll()).object().value("limits").toObject().value("timeSeconds").toInt(), 2400);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 6000);
        QFile::remove(CbfemMainWindow::settingsFile());
    }

    void arguments()
    {
        AppArgs a = parseAppArgs({"--model", "a.cbfem.json", "--result", "pasta", "--token-stdin"});
        QVERIFY(a.error.isEmpty());
        QCOMPARE(a.modelPath, QStringLiteral("a.cbfem.json"));
        QCOMPARE(a.resultFolder, QStringLiteral("pasta"));
        QVERIFY(a.tokenStdin);
        QVERIFY(parseAppArgs({}).error.isEmpty());
        QVERIFY(!parseAppArgs({"--model"}).error.isEmpty());
        QVERIFY(!parseAppArgs({"--model", "--result", "x"}).error.isEmpty());
        QVERIFY(!parseAppArgs({"--token", "abc"}).error.isEmpty());   // o token NUNCA vai em argumento: nao existe a opcao
        QVERIFY(parseAppArgs({"--token", "abc"}).error.contains("desconhecido"));
    }

    void plateDxf()
    {
        const QJsonObject plate {{"id", "chapa 1"}, {"width", 200.0}, {"height", 100.0}, {"thickness", 10.0},
                                 {"holes", QJsonArray {QJsonObject {{"u", 50.0}, {"v", 50.0}, {"diameter", 22.0}}, QJsonObject {{"u", 150.0}, {"v", 50.0}, {"diameter", 22.0}}}},
                                 {"cutouts", QJsonArray {QJsonObject {{"u0", 160.0}, {"v0", 70.0}, {"u1", 200.0}, {"v1", 100.0}}}}};
        const QJsonObject second {{"id", "b"}, {"width", 60.0}, {"height", 40.0}, {"thickness", 8.0}, {"holes", QJsonArray {}}};
        const QJsonObject broken {{"id", "sem-medida"}, {"thickness", 8.0}};
        QStringList skipped;
        const QString dxf = buildPlateDxf(QJsonObject {{"plates", QJsonArray {plate, second, broken}}}, &skipped);
        QVERIFY(dxf.startsWith("0\nSECTION\n"));
        QVERIFY(dxf.endsWith("0\nEOF\n"));
        QCOMPARE(dxf.count("\nCIRCLE\n"), 2);
        QCOMPARE(dxf.count("\nLINE\n"), 6 + 4);   // contorno com um canto recortado (6 lados) e retangulo (4)
        QVERIFY(dxf.contains("\n40\n11\n"));          // raio do furo
        QVERIFY(dxf.contains("chapa 1  t=10"));
        QVERIFY(dxf.contains("CHAPA_1"));
        QCOMPARE(skipped, QStringList {"sem-medida"});
        QVERIFY(buildPlateDxf(QJsonObject {}).isEmpty());
        // recorte no meio da chapa vira contorno interno: 4 + 4 lados
        QJsonObject window = second;
        window["cutouts"] = QJsonArray {QJsonObject {{"u0", 20.0}, {"v0", 10.0}, {"u1", 40.0}, {"v1", 30.0}}};
        QCOMPARE(buildPlateDxf(QJsonObject {{"plates", QJsonArray {window}}}).count("\nLINE\n"), 8);
        // contorno ortogonal em L: 6 lados
        const QJsonObject shaped {{"id", "l"}, {"width", 60.0}, {"height", 60.0}, {"thickness", 8.0},
                                  {"outline", QJsonDocument::fromJson("[[0,0],[60,0],[60,30],[30,30],[30,60],[0,60]]").array()}};
        QCOMPARE(buildPlateDxf(QJsonObject {{"plates", QJsonArray {shaped}}}).count("\nLINE\n"), 6);
    }

    void dxfFromWindow()
    {
        QTemporaryDir dir;
        CbfemMainWindow w(parseAppArgs({}), LicenseGate());   // somente leitura
        QVERIFY(!w.dxfButton()->isEnabled());
        QVERIFY(!w.exportPlateDxf(dir.filePath("a.dxf")));
        QFile f(dir.filePath("m.cbfem.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"({"schema":"structura.cbfem.input","version":3,"plates":[{"id":"p","width":100,"height":50,"thickness":8,"holes":[]}]})");
        f.close();
        QVERIFY(w.openModel(f.fileName()));
        QVERIFY(w.dxfButton()->isEnabled());
        QVERIFY(w.exportPlateDxf(dir.filePath("a.dxf")));
        QFile out(dir.filePath("a.dxf"));
        QVERIFY(out.open(QIODevice::ReadOnly));
        QCOMPARE(out.readAll().count("\nLINE\n"), 4);
    }

    void report()
    {
        QTemporaryDir dir;
        ReportPage page;
        page.setMemorialExecutable(dir.filePath("nao-existe.exe"));
        QVERIFY(!page.load(dir.path(), std::nullopt));
        QVERIFY(page.preview()->toPlainText().contains(QStringLiteral("memorial")));
        QVERIFY(!page.pdfButton()->isEnabled());
        QVERIFY(!page.exportPdf(dir.filePath("a.pdf")));
        QFile f(dir.filePath("memorial.html"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        QByteArray html = "<html><body><h1>Memorial sintetico</h1><p>INDICATIVO</p><svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 1 1\"><path d=\"M0 0\"/></svg>";
        for (int i = 0; i < 200; ++i) {
            html += "<p>linha de tabela</p>";
        }
        f.write(html + "</body></html>");
        f.close();
        RigidityData r;
        r.mjRd = 100.0e6;
        r.sjIni = 1.0e11;
        r.points = {{0.0, 0.0}, {100.0e6, 2.0e-3}};
        QVERIFY(page.load(dir.path(), r));
        QVERIFY(page.preview()->toPlainText().contains(QStringLiteral("Memorial sintetico")));
        QVERIFY(page.pdfButton()->isEnabled());
        const QImage chart = page.preview()->document()->resource(QTextDocument::ImageResource, QUrl("grafico-rigidez")).value<QImage>();
        QVERIFY(!chart.isNull() && chart.width() >= 600);
        QVERIFY(page.exportPdf(dir.filePath("a.pdf")));
        QFile pdf(dir.filePath("a.pdf"));
        QVERIFY(pdf.open(QIODevice::ReadOnly));
        const QByteArray bytes = pdf.readAll();
        QVERIFY(bytes.startsWith("%PDF"));
        QVERIFY(bytes.count("/Type /Page\n") > 1);
    }

    void modelPage()
    {
        QTemporaryDir dir;
        ModelPage page;
        QVERIFY(!page.setGeneratorExecutable(dir.filePath("nao-existe.exe")));
        QVERIFY(!page.generateButton()->isEnabled());
        QVERIFY(page.problems().contains("cbfem_generate"));
        QVERIFY(page.setGeneratorExecutable(QCoreApplication::applicationDirPath() + "/FakeHost.exe"));
        QCOMPARE(page.templates()->count(), 2);
        QCOMPARE(page.fields()->rowCount(), 2);
        QVERIFY(page.generateButton()->isEnabled());
        page.templates()->setCurrentIndex(1);
        QCOMPARE(page.fields()->rowCount(), 1);
        page.templates()->setCurrentIndex(0);
        QSignalSpy spy(&page, &ModelPage::generated);
        QVERIFY(page.generate(dir.path()).isEmpty());   // sem dados
        QVERIFY(page.problems().contains("FALTA INFORMAR"));
        QCOMPARE(spy.count(), 0);
        page.fields()->item(0, 1)->setText("cem");
        QVERIFY(page.generate(dir.path()).isEmpty());
        QVERIFY(page.problems().contains("Largura"));
        page.fields()->item(0, 1)->setText("100");
        page.fields()->item(1, 1)->setText("50,5");   // virgula decimal
        const QString input = page.generate(dir.path());
        QVERIFY(input.endsWith("input.json"));
        QCOMPARE(spy.count(), 1);
        QVERIFY(page.problems().isEmpty());
        QCOMPARE(page.preview()->lineCount(), 4);
        QCOMPARE(page.preview()->circleCount(), 1);
        page.preview()->resize(400, 300);
        QImage image(400, 300, QImage::Format_ARGB32);
        image.fill(Qt::white);
        page.preview()->render(&image);
        int drawn = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                drawn += image.pixelColor(x, y).blue() < 200 ? 1 : 0;
            }
        }
        QVERIFY(drawn > 300);
    }

    void fieldMap()
    {
        QTemporaryDir dir;
        FieldMapView view;
        QVERIFY(!view.load(dir.path()));
        QVERIFY(!view.message().isEmpty());
        if (!FieldMapView::available()) {
            QSKIP("build sem VTK: mapa nao disponivel (nao conta como aprovado)");
        }
        QFile f(dir.filePath("s.vtu"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"(<?xml version="1.0"?><VTKFile type="UnstructuredGrid" version="1.0"><UnstructuredGrid><Piece NumberOfPoints="4" NumberOfCells="1">
<PointData><DataArray type="Float64" Name="displacement" NumberOfComponents="3" format="ascii">0 0 0 0 0 1 0 0 2 0 0 0</DataArray></PointData>
<CellData><DataArray type="Float64" Name="vonMisesMax" format="ascii">100</DataArray><DataArray type="Float64" Name="equivalentPlasticStrain" format="ascii">0.03</DataArray></CellData>
<Points><DataArray type="Float64" NumberOfComponents="3" format="ascii">0 0 0 10 0 0 10 10 0 0 10 0</DataArray></Points>
<Cells><DataArray type="Int64" Name="connectivity" format="ascii">0 1 2 3</DataArray><DataArray type="Int64" Name="offsets" format="ascii">4</DataArray>
<DataArray type="UInt8" Name="types" format="ascii">9</DataArray></Cells></Piece></UnstructuredGrid></VTKFile>)");
        f.close();
        QVERIFY(view.load(f.fileName()));
        QCOMPARE(view.arrays()->count(), 2);
        const auto painted = [&view] {
            int n = 0;
            for (int y = 0; y < view.image().height(); y += 4) {
                for (int x = 0; x < view.image().width(); x += 4) {
                    const QColor c = view.image().pixelColor(x, y);
                    n += (std::abs(c.red() - 31) > 4 || std::abs(c.green() - 33) > 4 || std::abs(c.blue() - 38) > 4) ? 1 : 0;
                }
            }
            return n;
        };
        QVERIFY(painted() > 500);
        QVERIFY(view.show("vonMisesMax", 0.0));
        QCOMPARE(view.arrays()->currentText(), QStringLiteral("vonMisesMax"));
        const QImage before = view.image();
        view.rotate(40.0, 30.0);
        QVERIFY(view.image() != before);
        QVERIFY(!view.show("nao-existe", 0.0));
    }

    void homeButtons()
    {
        CbfemMainWindow window(parseAppArgs({}), LicenseGate());
        QVERIFY(window.findChild<QPushButton *>("openModelButton"));
        QVERIFY(window.findChild<QPushButton *>("openResultButton"));
    }

    void license()
    {
        const LicenseGate ok = LicenseGate::fromStdinText(tokenJson());
        QVERIFY(ok.canCalculate());
        QVERIFY(ok.requiresEntitlement() && LicenseGate().requiresEntitlement());
        QVERIFY(ok.readOnlyReason().isEmpty());
        QVERIFY(!LicenseGate().canCalculate());
        QVERIFY(!LicenseGate::fromStdinText("nao e json").canCalculate());
        QVERIFY(LicenseGate::fromStdinText("nao e json").readOnlyReason().contains("somente leitura"));
        QVERIFY(!LicenseGate::fromStdinText(R"({"token":"x","publicKey":"y"})").canCalculate());
        LicenseGate revoked = ok;
        revoked.revoke(QStringLiteral("recusado"));
        QVERIFY(!revoked.canCalculate() && revoked.readOnlyReason() == QStringLiteral("recusado"));
    }

    void developmentBuild()
    {
#if defined(STRUCTURA_DEV_BUILD)
        const LicenseGate gate = LicenseGate::development();
        QVERIFY(gate.canCalculate() && !gate.requiresEntitlement() && gate.hostInput().isEmpty());
        QTemporaryDir dir;
        writeJson(dir.path(), QJsonObject {{"schema", "structura.cbfem.input"}, {"version", 3}}, "m.cbfem.json");
        CbfemMainWindow window(AppArgs {dir.filePath("m.cbfem.json"), {}, false, {}}, gate);
        QVERIFY(!window.readOnly() && window.calculateButton()->isEnabled());
        QVERIFY(!window.banner()->isHidden() && window.banner()->text().contains("DESENVOLVIMENTO"));
#else
        QSKIP("so existe no build de desenvolvimento");
#endif
    }

    void readOnlyWithoutToken()
    {
        QTemporaryDir dir;
        const QString model = dir.filePath("m.cbfem.json");
        writeJson(dir.path(), QJsonObject {{"schema", "structura.cbfem.input"}, {"version", 3}, {"typology", "tstub"}, {"origin", QJsonObject {{"kind", "node"}}}}, "m.cbfem.json");
        writeJson(dir.filePath("res"), baseResult("validated"));
        CbfemMainWindow window(AppArgs {model, dir.filePath("res"), false, {}}, LicenseGate());
        QVERIFY(window.readOnly());
        QVERIFY(!window.banner()->isHidden());
        QVERIFY(window.banner()->text().contains("somente leitura"));
        QVERIFY(window.banner()->text().contains("token"));
        QVERIFY(!window.calculateButton()->isEnabled());
        QVERIFY(!window.calculate());
        QVERIFY(!window.runner()->running());
        QVERIFY(window.verification()->statusBadge().contains("validado contra cálculo manual (caso tstub-tf20-m4)"));   // abre resultado calculado
    }

    void sealStates()
    {
        QTemporaryDir dir;
        for (const auto &c : {std::make_pair("validated", "validado contra cálculo manual (caso tstub-tf20-m4)"), std::make_pair("attention", "ATENÇÃO (caso tstub-tf10-m4, diferença +5,1 %)"),
                              std::make_pair("indicative", "INDICATIVO (fora do domínio de validação)")}) {
            const QString folder = writeJson(dir.filePath(c.first), baseResult(c.first));
            CbfemMainWindow window(AppArgs {}, LicenseGate::fromStdinText(tokenJson()));
            QVERIFY(window.openResultFolder(folder));
            QVERIFY2(window.verification()->statusBadge().contains(QString::fromUtf8(c.second)), qPrintable(window.verification()->statusBadge()));
        }
    }

    void failuresWithCode()
    {
        QTemporaryDir dir;
        for (const auto &c : {std::make_pair("timeout", "tempo esgotado"), std::make_pair("maxSteps", "máximo de passos"), std::make_pair("noConvergence", "não convergiu")}) {
            QJsonObject o {{"schema", "structura.cbfem.result"}, {"version", 3}, {"status", "failed"}, {"failure", "caso t: x"}, {"failureCode", c.first}, {"indicative", true}};
            CbfemMainWindow window(AppArgs {}, LicenseGate());
            QVERIFY(window.openResultFolder(writeJson(dir.filePath(c.first), o)));
            const auto *item = window.verification()->table()->item(0, 2);
            QVERIFY(item && item->text().contains(QString::fromUtf8(c.second)));
        }
    }

    // Adendo 13, R9: a tela mostra a classe em portugues, o motivo (Kv/Kp) e a rigidez para a analise global
    void rigidityClassificationTexts()
    {
        QTemporaryDir dir;
        QJsonObject result = baseResult("validated");
        QJsonArray cases = result["cases"].toArray();
        QJsonObject one = cases[0].toObject(), rigidity = one["rigidity"].toObject();
        rigidity["classification"] = QJsonObject {{"valid", true}, {"indicative", true}, {"class", "semiRigid"}, {"rule", "NBR 8800:2024, 6.1.2.1"}, {"stiffnessUsed", 3.0e12},
                                                  {"pinnedLimit", 5.0e10}, {"rigidLimit", 2.5e12}, {"globalStiffness", 3.0e12},
                                                  {"notes", QJsonArray {"Kv/Kp < 0,1 no andar: ligacao com rigidez de rigida e considerada semirrigida"}}};
        one["rigidity"] = rigidity;
        cases[0] = one;
        result["cases"] = cases;
        CbfemMainWindow window(AppArgs {}, LicenseGate());
        QVERIFY(window.openResultFolder(writeJson(dir.filePath("r"), result)));
        const QString text = window.rigiditySummary()->text();
        QVERIFY2(text.contains(QString::fromUtf8("Classificação: semirrígida")), qPrintable(text));
        QVERIFY2(text.contains("Kv/Kp < 0,1"), qPrintable(text));
        QVERIFY2(text.contains(QString::fromUtf8("Rigidez para a análise global: 3000000,0 kN·m/rad")), qPrintable(text));
    }

    // Adendo 16, 1b: a rigidez calculada aparece com o selo ao lado e sem gravar nada no projeto
    void rigidityShownWithSeal()
    {
        QTemporaryDir dir;
        CbfemMainWindow window(AppArgs {}, LicenseGate());
        const auto label = [&window] { return window.findChild<QLabel *>(QStringLiteral("rigidityValue")); };
        QVERIFY(label());
        QVERIFY(label()->text().contains(QString::fromUtf8("⊘")));
        QVERIFY(window.openResultFolder(writeJson(dir.filePath("a"), baseResult("attention"))));
        QString text = label()->text();
        QVERIFY2(text.contains(QString::fromUtf8("Sj,ini = 100000,0 kN·m/rad")), qPrintable(text));
        QVERIFY2(text.contains(QString::fromUtf8("ATENÇÃO")), qPrintable(text));
        QVERIFY2(text.contains(QString::fromUtf8("rigidez sem validação")), qPrintable(text));
        QVERIFY2(text.contains(QString::fromUtf8("não gravada no projeto")), qPrintable(text));
        QVERIFY(window.openResultFolder(writeJson(dir.filePath("v"), baseResult("validated"))));
        text = label()->text();
        QVERIFY2(text.contains(QString::fromUtf8("validado contra cálculo manual")), qPrintable(text));
        QVERIFY2(text.contains(QString::fromUtf8("rigidez sem validação")), qPrintable(text));
    }

    void rigidityTabAndCsv()
    {
        QTemporaryDir dir;
        CbfemMainWindow window(AppArgs {}, LicenseGate());
        QVERIFY(window.rigiditySummary()->text().contains("⊘"));
        QVERIFY(!window.exportRigidityCsv(dir.filePath("x.csv")));   // sem curva: nada exportado
        QVERIFY(window.openResultFolder(writeJson(dir.filePath("r"), baseResult("validated"))));
        QCOMPARE(window.rigidityTable()->rowCount(), 3);
        QVERIFY(window.rigiditySummary()->text().contains("Mj,Rd = 100,00 kN·m"));
        QVERIFY(window.rigiditySummary()->text().contains("validado contra cálculo manual"));
        QVERIFY(window.exportRigidityCsv(dir.filePath("x.csv")));
        QFile csv(dir.filePath("x.csv"));
        QVERIFY(csv.open(QIODevice::ReadOnly));
        QByteArray bytes = csv.readAll();
        QVERIFY(bytes.startsWith("\xEF\xBB\xBF"));   // UTF-8 com BOM
        bytes.remove(0, 3);
        const QList<QByteArray> lines = bytes.trimmed().split('\n');
        QCOMPARE(lines.size(), 4);
        QCOMPARE(lines[0].trimmed(), QByteArray("momento_Nmm;rotacao_rad"));
        QCOMPARE(lines[2].trimmed(), QByteArray("40000000;0,0004"));   // virgula decimal
        QVERIFY(lines[3].startsWith("100000000;"));
        // opcao do usuario: ponto decimal e ',' entre colunas
        auto *point = window.findChild<QCheckBox *>(QStringLiteral("csvPointOption"));
        QVERIFY(point && !point->isChecked());
        point->setChecked(true);
        QVERIFY(window.exportRigidityCsv(dir.filePath("y.csv")));
        QFile other(dir.filePath("y.csv"));
        QVERIFY(other.open(QIODevice::ReadOnly));
        const QList<QByteArray> dotted = other.readAll().mid(3).trimmed().split('\n');
        QCOMPARE(dotted[0].trimmed(), QByteArray("momento_Nmm,rotacao_rad"));
        QCOMPARE(dotted[2].trimmed(), QByteArray("40000000,0.0004"));
        QCOMPARE(window.fieldButtons().size(), 5);
    }

    void detailTabs()
    {
        QTemporaryDir dir;
        QJsonObject o = baseResult("validated");
        QJsonObject c = o["cases"].toArray()[0].toObject();
        c["bolts"] = QJsonArray {QJsonObject {{"group", "g1"}, {"position", 1}, {"force", 46900.0}, {"ratio", 0.71}}};
        o["cases"] = QJsonArray {c};
        o["welds"] = QJsonArray {QJsonObject {{"id", "s1"}, {"maxEquivalentPlasticStrain", 0.01}}};
        o["variant"] = QJsonObject {{"thicknessRule", "lobatto5"}, {"strainMeasure", "x"}, {"strainLimit", 0.02}};
        CbfemMainWindow window(AppArgs {}, LicenseGate());
        QVERIFY(window.openResultFolder(writeJson(dir.filePath("r"), o)));
        auto *tabs = window.detailTabs();
        QCOMPARE(tabs->count(), 4);
        QCOMPARE(tabs->tabText(0), QStringLiteral("Chapas"));
        QCOMPARE(tabs->tabText(1), QStringLiteral("Parafusos"));
        QCOMPARE(tabs->tabText(2), QStringLiteral("Soldas"));
        QCOMPARE(tabs->tabText(3), QStringLiteral("Contato"));
        const auto cell = [&](int tab, int row, int column) {
            const auto *table = qobject_cast<QTableWidget *>(tabs->widget(tab));
            return table && table->item(row, column) ? table->item(row, column)->text() : QString();
        };
        QCOMPARE(cell(0, 0, 0), QStringLiteral("mesa"));
        QCOMPARE(cell(0, 0, 1), QStringLiteral("87,0 %"));
        QCOMPARE(cell(1, 0, 0), QStringLiteral("ELU"));
        QCOMPARE(cell(1, 0, 1), QStringLiteral("g1 #1"));
        QCOMPARE(cell(1, 0, 2), QStringLiteral("46,9"));
        QCOMPARE(cell(1, 0, 3), QStringLiteral("71,0 %"));
        QCOMPARE(cell(2, 0, 0), QStringLiteral("s1"));
        QCOMPARE(cell(2, 0, 2), QStringLiteral("50,0 %"));   // 0,01 / limite 0,02 do proprio resultado, nao 0,05 fixo
        QVERIFY(cell(3, 0, 0).contains(QStringLiteral("⊘")));
        const QString details = window.verification()->findChild<QPlainTextEdit *>()->toPlainText();
        QVERIFY2(details.contains("limite 2 %") && !details.contains("%%"), qPrintable(details));
        QVERIFY(cell(2, 0, 2) != QString());
        bool weldRow = false;
        const auto *main = window.verification()->table();
        for (int row = 0; row < main->rowCount(); ++row) {
            weldRow = weldRow || (main->item(row, 0)->text() == QStringLiteral("Solda s1") && main->item(row, 1)->text() == QStringLiteral("50,0 %"));
        }
        QVERIFY(weldRow);
    }

    void realHostOutput()
    {
        // pasta com result.json e input.json gravados pelo cbfem_host real; pulado sem a variavel
        const QString folder = qEnvironmentVariable("CBFEM_APP_REAL_JOB");
        if (folder.isEmpty()) {
            QSKIP("CBFEM_APP_REAL_JOB nao definida");
        }
        CbfemMainWindow window(AppArgs {folder + "/input.json", folder, false, {}}, LicenseGate());
        QVERIFY(window.statusLine()->text().startsWith("Resultado aberto"));
        QVERIFY(!window.modelPath().isEmpty());
        QVERIFY(window.verification()->table()->rowCount() >= 2);
        if (qEnvironmentVariableIsSet("CBFEM_APP_SHOT")) {
            window.resize(1000, 750);
            window.show();
            window.grab().toImage().save(qEnvironmentVariable("CBFEM_APP_SHOT"));
        }
    }

    void launcher()
    {
        QTemporaryDir dir;
        std::unique_ptr<QAction> absent(createLauncherAction(nullptr, dir.path()));
        QCOMPARE(absent->objectName(), QStringLiteral("cbfemOpenAction"));
        QVERIFY(!absent->isEnabled());
        QVERIFY(absent->toolTip().contains(QStringLiteral("módulo CBFEM não instalado")));
        absent->trigger();
        QVERIFY(QFile::copy(fakeHost(), dir.filePath("cbfem_app.exe")));
        std::unique_ptr<QAction> present(createLauncherAction(nullptr, dir.path()));
        QVERIFY(present->isEnabled());
        present->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(dir.filePath("launched.txt")), 5000);
        QFile mark(dir.filePath("launched.txt"));
        QVERIFY(mark.open(QIODevice::ReadOnly));
        QCOMPARE(mark.readAll().trimmed(), QByteArray("1"));   // so o executavel, nenhum argumento
        mark.close();
        QTest::qWait(300);   // o processo falso sai antes de a pasta temporaria ser apagada
        // Fase D: com um arquivo o modulo recebe --model <arquivo>; desistencia nao abre nada
        QVERIFY(QFile::remove(dir.filePath("launched.txt")));
        QFile model(dir.filePath("m com espaço.cbfem.json"));
        QVERIFY(model.open(QIODevice::WriteOnly));
        model.close();
        std::optional<QString> answer;
        std::unique_ptr<QAction> exporting(createLauncherAction(nullptr, dir.path(), [&answer] { return answer; }));
        exporting->trigger();
        QTest::qWait(500);
        QVERIFY(!QFile::exists(dir.filePath("launched.txt")));
        answer = model.fileName();
        exporting->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(dir.filePath("launched.txt")), 5000);
        QTest::qWait(300);
        QFile second(dir.filePath("launched.txt"));
        QVERIFY(second.open(QIODevice::ReadOnly));
        QCOMPARE(second.readAll().trimmed(), QByteArray("3 existe"));
    }

    static QByteArray nodeFile()
    {
        return R"({"schema":"structura.cbfem.input","version":3,"typology":"custom","materials":[],"plates":[],
            "source":{"origin":"structura","nodeId":36,"connections":[],
            "members":[{"memberId":11,"end":"J","section":"HEB300","material":"S355","family":"W Laminado","direction":[0,0,-1],"depthAxis":[1,0,0],
                        "lengthMm":3000,"geometry":{"d":300,"bf":300,"tf":19,"tw":11},"E":200000,"nu":0.3,"fy":355,"fu":490},
                       {"memberId":12,"end":"I","section":"IPE360","material":"S355","family":"W Laminado","direction":[1,0,0],"depthAxis":[0,0,1],
                        "lengthMm":6000,"geometry":{"d":360,"bf":170,"tf":12.7,"tw":8},"E":200000,"fy":355,"fu":490}],
            "loadCases":[{"combination":"C1","members":[{"memberId":11,"end":"J","N":-86000,"Vy":12000,"Vz":0,"T":0,"My":0,"Mz":-124000000},
                                                         {"memberId":12,"end":"I","N":12000,"Vy":86000,"Vz":0,"T":0,"My":0,"Mz":124000000}]}],
            "missing":["materiais das chapas"]}})";
    }

    static QString value(const ModelPage *page, const char *name)
    {
        for (int row = 0; row < page->fields()->rowCount(); ++row) {
            if (page->fields()->item(row, 0)->data(Qt::UserRole).toString() == QLatin1String(name)) {
                return page->fields()->item(row, 1)->text();
            }
        }
        return QStringLiteral("(sem campo)");
    }

    void nodeImport()
    {
        QTemporaryDir dir;
        QFile f(dir.filePath("no36.cbfem.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(nodeFile());
        f.close();
        CbfemMainWindow window(AppArgs {f.fileName(), {}, false, {}}, LicenseGate());
        QStringList tabs;
        for (int i = 0; i < window.tabs()->count(); ++i) {
            tabs << window.tabs()->tabText(i);
        }
        QCOMPARE(tabs.join(','), QStringLiteral("Início,Modelo,Verificação,Rigidez,Relatório"));
        QCOMPARE(window.tabs()->currentIndex(), 1);   // o no importado abre direto no Modelo
        QVERIFY(window.headerText().contains("Nó 36"));
        QVERIFY(window.nodeView() && window.nodeView()->memberCount() == 2 && window.nodeView()->faceCount() > 20);
        QVERIFY(window.forcesTable());
        QCOMPARE(window.forcesTable()->rowCount(), 2);
        QCOMPARE(window.forcesTable()->item(0, 2)->text(), QStringLiteral("-86,0"));    // ponta J: N interno = +lf (compressao)
        QCOMPARE(window.forcesTable()->item(1, 2)->text(), QStringLiteral("-12,0"));    // ponta I: N interno = -lf
        QVERIFY(window.modelTree() && !window.modelTree()->findItems("IPE360", Qt::MatchContains | Qt::MatchRecursive).isEmpty());
        if (qEnvironmentVariableIsSet("CBFEM_APP_SHOT_DIR")) {   // capturas para conferir com o mockup
            window.resize(1440, 900);
            window.show();
            const QString result = qEnvironmentVariable("CBFEM_APP_SHOT_RESULT");
            auto *templates = window.modelPage()->templates();
            templates->setCurrentIndex(std::max(0, templates->findData(QStringLiteral("columnbase"))));
            for (int i = 0; i < window.tabs()->count(); ++i) {
                if (i == 2 && !result.isEmpty()) {
                    window.openResultFolder(result);
                }
                window.tabs()->setCurrentIndex(i);
                QTest::qWait(100);
                window.grab().save(qEnvironmentVariable("CBFEM_APP_SHOT_DIR") + QStringLiteral("/tela%1.png").arg(i));
            }
        }
    }

    void otherModelClearsNode()
    {
        QTemporaryDir dir;
        QFile f(dir.filePath("no36.cbfem.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(nodeFile());
        f.close();
        writeJson(dir.path(), QJsonObject {{"schema", "structura.cbfem.input"}, {"version", 3}}, "outro.cbfem.json");
        CbfemMainWindow window(AppArgs {f.fileName(), {}, false, {}}, LicenseGate());
        QVERIFY(window.openModel(dir.filePath("outro.cbfem.json")));
        QCOMPARE(window.nodeView()->memberCount(), 0);
        QCOMPARE(window.forcesTable()->rowCount(), 0);
        QVERIFY(!window.headerText().contains("36") && window.sourceText().isEmpty());
    }

    // correcao do dono (13/12/2026): o no e calculado com TODAS as barras e ligacoes juntas, nao uma ligacao por vez
    void wholeNode()
    {
        QJsonObject root = QJsonDocument::fromJson(nodeFile()).object();
        QJsonObject source = root["source"].toObject();
        QJsonArray members = source["members"].toArray();
        QJsonObject third = members[1].toObject();
        third["memberId"] = 13;
        third["direction"] = QJsonArray {0, 1, 0};
        members.append(third);
        source["members"] = members;
        const auto option = [](int connectionId, int memberId, const QString &name, double z) {
            return QJsonObject {{"connectionId", connectionId}, {"memberId", memberId}, {"atEnd", false}, {"type", 7}, {"baseType", 7}, {"typeName", name},
                                {"group", "Momento"}, {"values", QJsonObject {}}, {"parts", QJsonArray {name + " peca"}}, {"trimMm", 20.0},
                                {"mesh", QJsonObject {{"points", QJsonArray {0, 0, z, 100, 0, z, 0, 100, z}}, {"triangles", QJsonArray {0, 1, 2}}, {"colors", QJsonArray {200, 120, 20}}}}};
        };
        // barra 12 com ligacao gravada; barra 13 so com sugestoes; a barra 11 (pilar) e o apoio
        source["options"] = QJsonArray {option(5, 12, "Gravada", 10), option(0, 12, "Outra 12", 20), option(0, 13, "Sugerida 13", 30), option(0, 13, "Segunda 13", 40)};
        root["source"] = source;
        QTemporaryDir dir;
        writeJson(dir.path(), root, "no36.cbfem.json");
        NodeView bare, single;
        bare.setMembers(members);
        single.setMembers(members, source["options"].toArray().first().toObject());
        const int expected = bare.faceCount() + 2 * (single.faceCount() - bare.faceCount());
        QVERIFY(single.faceCount() > bare.faceCount());
        CbfemMainWindow window(AppArgs {dir.filePath("no36.cbfem.json"), {}, false, {}}, LicenseGate());
        const auto found = [&window](const QString &text) { return window.modelTree()->findItems(text, Qt::MatchContains | Qt::MatchRecursive).size(); };
        QCOMPARE(window.nodeView()->faceCount(), expected);   // as duas ligacoes juntas
        QCOMPARE(found("Gravada peca"), 1);
        QCOMPARE(found("Sugerida 13 peca"), 1);
        QCOMPARE(found("barra 11: apoio"), 1);
        window.chooseTypology(3);   // troca so a da barra 13
        QCOMPARE(window.nodeView()->faceCount(), expected);
        QCOMPARE(found("Gravada peca"), 1);
        QCOMPARE(found("Segunda 13 peca"), 1);
        QCOMPARE(found("Sugerida 13 peca"), 0);
        // regra do no inteiro (decisao do dono, 18/12/2026): barra de apoio + todas as barras que chegam, cada uma com suas operacoes,
        // no mesmo modelo; as duas barras tem operacao suportada, entao o modelo pode ser gerado
        QVERIFY2(window.modelPage()->generateButton()->isEnabled(), qPrintable(window.modelPage()->problems()));
        QVERIFY2(window.modelPage()->problems().contains(QString::fromUtf8("Nó inteiro automático")), qPrintable(window.modelPage()->problems()));
    }

    // Regra do botao "Gerar modelo" no no inteiro: so liga quando ha barra de apoio e TODA barra que chega tem pelo menos uma operacao
    // suportada; senao fica desligado e diz, barra a barra, o motivo.
    void wholeNodeRule()
    {
        const QJsonObject source = QJsonDocument::fromJson(nodeFile()).object()["source"].toObject();
        QJsonArray members = source["members"].toArray();
        QJsonObject third = members[1].toObject();
        third["memberId"] = 13;
        third["direction"] = QJsonArray {-1, 0, 0};
        members.append(third);
        QJsonObject withThird = source;
        withThird["members"] = members;
        const auto op = [](int memberId, int baseType, const QString &name) {
            return QJsonObject {{"connectionId", 0}, {"memberId", memberId}, {"atEnd", false}, {"type", baseType}, {"baseType", baseType}, {"typeName", name}, {"group", "Momento"}, {"values", QJsonObject {}}, {"trimMm", 20.0}};
        };
        const auto fresh = [&](const QJsonObject &src) {
            auto page = std::make_unique<ModelPage>();
            page->setNodeData(src, "C1");
            return page;
        };
        {   // as duas barras com operacao suportada (tala de alma e chapa de topo): liga
            auto page = fresh(withThird);
            page->setWholeNode(2, QJsonArray {op(12, 0, "Tala"), op(13, 7, "Chapa de topo")});
            QVERIFY2(page->generateButton()->isEnabled(), qPrintable(page->problems()));
        }
        {   // varias operacoes na mesma barra tambem valem
            auto page = fresh(withThird);
            page->setWholeNode(2, QJsonArray {op(12, 0, "Tala"), op(12, 2, "Gusset"), op(13, 7, "Chapa de topo")});
            QVERIFY2(page->generateButton()->isEnabled(), qPrintable(page->problems()));
        }
        {   // uma barra sem operacao: desliga e diz qual
            auto page = fresh(withThird);
            page->setWholeNode(1, QJsonArray {op(12, 0, "Tala")});
            QVERIFY(!page->generateButton()->isEnabled());
            QVERIFY2(page->problems().contains(QString::fromUtf8("barra 13: sem operação")), qPrintable(page->problems()));
        }
        {   // tipologia ainda sem calculo: desliga e diz qual
            auto page = fresh(withThird);
            page->setWholeNode(2, QJsonArray {op(12, 0, "Tala"), op(13, 9, "Outra")});
            QVERIFY(!page->generateButton()->isEnabled());
            QVERIFY2(page->problems().contains(QString::fromUtf8("barra 13: tipologia ainda sem cálculo")), qPrintable(page->problems()));
        }
        {   // no de uma so chegada tambem e o no inteiro: liga com a operacao da unica barra
            auto page = fresh(source);
            page->setWholeNode(1, QJsonArray {op(12, 7, "Chapa de topo")});
            QVERIFY2(page->generateButton()->isEnabled(), qPrintable(page->problems()));
        }
    }

    void typologyFromStructura()
    {
        QJsonObject root = QJsonDocument::fromJson(nodeFile()).object();
        QJsonObject source = root["source"].toObject();
        const auto option = [](int connectionId, int type, int baseType, const QString &name, const QJsonObject &values) {
            return QJsonObject {{"connectionId", connectionId}, {"memberId", 12}, {"atEnd", false}, {"type", type}, {"baseType", baseType}, {"typeName", name},
                                {"group", "Momento"}, {"values", values}, {"parts", QJsonArray {"PL 22,4 x 170 x 450", "4 x M20"}}, {"trimMm", 22.4},
                                {"mesh", QJsonObject {{"points", QJsonArray {0, 0, 0, 100, 0, 0, 0, 100, 0}}, {"triangles", QJsonArray {0, 1, 2}}, {"colors", QJsonArray {200, 120, 20}}}}};
        };
        source["options"] = QJsonArray {option(0, 7, 7, "Chapa de extremidade", {{"plateT", 19.0}, {"plateW", 220.0}, {"gauge", 120.0}, {"db", 20.0}, {"plateFy", 250.0}, {"plateFu", 400.0}, {"boltFub", 825.0}}),
                                        option(0, 9, 9, "Tipologia sem calculo", {{"plateT", 9.5}})};
        root["source"] = source;
        QTemporaryDir dir;
        QFile f(dir.filePath("no36.cbfem.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(root).toJson());
        f.close();
        CbfemMainWindow window(AppArgs {f.fileName(), {}, false, {}}, LicenseGate());
        const auto fields = [](const QStringList &names) {
            QJsonArray a;
            for (const QString &n : names) {
                a.append(QJsonObject {{"name", n}, {"label", n}, {"unit", ""}});
            }
            return a;
        };
        window.modelPage()->setTemplates(QJsonArray {
            QJsonObject {{"id", "tstub"}, {"label", "T-stub"}, {"fields", fields({"flangeThickness"})}},
            QJsonObject {{"id", "endplate"}, {"label", "Chapa"}, {"fields", fields({"plateThickness", "plateWidth", "gauge", "boltDiameter", "fy", "fu", "boltUltimate", "effectiveLength"})}}});
        QVERIFY(window.openModel(f.fileName()));
        QCOMPARE(window.gallery()->count(), 2);
        NodeView only;   // agora o no abre ja com a primeira sugestao; a base de comparacao e a vista sem ligacao
        only.setMembers(source["members"].toArray());
        const int bare = only.faceCount();
        window.chooseTypology(0);
        QVERIFY(window.nodeView()->faceCount() > 0 && window.nodeView()->faceCount() != bare);
        // no de uma chegada com a chapa de extremidade e o no inteiro: gera o modelo 3D completo a partir dos dados do cardapio
        QVERIFY2(window.modelPage()->generateButton()->isEnabled(), qPrintable(window.modelPage()->problems()));
        QVERIFY(window.modelPage()->problems().contains(QString::fromUtf8("Nó inteiro automático")));
        QVERIFY(window.modelTree()->findItems("4 x M20", Qt::MatchContains | Qt::MatchRecursive).size() == 1);
        window.chooseTypology(1);   // tipologia ainda sem calculo: nao deixa gerar um modelo de outra coisa
        QVERIFY(!window.modelPage()->generateButton()->isEnabled());
        QVERIFY2(window.modelPage()->problems().contains(QString::fromUtf8("barra 12: tipologia ainda sem cálculo")), qPrintable(window.modelPage()->problems()));
        window.chooseTypology(0);
        QVERIFY(window.modelPage()->generateButton()->isEnabled());
    }

    void catalogCategoriesAndBlankNode()
    {
        QJsonObject root = QJsonDocument::fromJson(nodeFile()).object();
        QJsonObject source = root["source"].toObject();
        const auto option = [](int type, int baseType, const QString &name, const QString &group) {
            return QJsonObject {{"connectionId", 0}, {"memberId", 12}, {"atEnd", false}, {"type", type}, {"baseType", baseType}, {"typeName", name},
                                {"group", group}, {"values", QJsonObject {{"plateT", 12.0}, {"db", 20.0}}}, {"parts", QJsonArray {"PL 12 x 160 x 260"}},
                                {"trimMm", 20.0}, {"mesh", QJsonObject {{"points", QJsonArray {0, 0, 0, 100, 0, 0, 0, 100, 0}}, {"triangles", QJsonArray {0, 1, 2}}, {"colors", QJsonArray {200, 120, 20}}}}};
        };
        source["options"] = QJsonArray {option(0, 0, "Tala de alma", "Cisalhamento"),
                                        option(7, 7, "Chapa de topo", "Momento")};
        root["source"] = source;
        QTemporaryDir dir;
        QFile f(dir.filePath("no36.cbfem.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(root).toJson());
        f.close();

        CbfemMainWindow window(parseAppArgs({}), LicenseGate::fromStdinText(tokenJson()));
        QVERIFY(window.modelPage()->setGeneratorExecutable(fakeHost()));
        QVERIFY(window.openModel(f.fileName()));

        // 1. Cardapio catalogado por tipos: "Todas", "Cisalhamento", "Momento"
        QStringList cats;
        for (int i = 0; i < window.galleryCategories()->count(); ++i) {
            cats << window.galleryCategories()->item(i)->text();
        }
        QCOMPARE(cats, QStringList({"Todas", "Cisalhamento", "Momento"}));
        window.filterGalleryByCategory(QStringLiteral("Cisalhamento"));
        QVERIFY(!window.gallery()->item(0)->isHidden());
        QVERIFY(window.gallery()->item(1)->isHidden());
        window.filterGalleryByCategory(QStringLiteral("Momento"));
        QVERIFY(window.gallery()->item(0)->isHidden());
        QVERIFY(!window.gallery()->item(1)->isHidden());
        window.filterGalleryByCategory(QStringLiteral("Todas"));
        QVERIFY(!window.gallery()->item(0)->isHidden());
        QVERIFY(!window.gallery()->item(1)->isHidden());

        // 2. Modelo ja aparece pronto ao abrir o CBFEM com a ligacao do cardapio
        QVERIFY(window.modelPath().endsWith(QStringLiteral("input.json")));
        QVERIFY(window.calculateButton()->isEnabled());
        QVERIFY(window.modelPage()->problems().contains(QString::fromUtf8("Nó inteiro automático")));

        // 3. Ligacao em branco: mostra apenas as barras que chegam ao no
        NodeView only;
        only.setMembers(source["members"].toArray());
        window.chooseBlankNode();
        QCOMPARE(window.nodeView()->faceCount(), only.faceCount());
        QVERIFY(!window.modelPage()->generateButton()->isEnabled());
        QVERIFY(!window.calculateButton()->isEnabled());
        QVERIFY(window.modelPage()->problems().contains(QString::fromUtf8("Ligação em branco")));
        QVERIFY(window.modelTree()->findItems(QString::fromUtf8("ligação em branco"), Qt::MatchContains | Qt::MatchRecursive).size() == 1);

        // 4. Escolher novamente no cardapio gera o modelo pronto de novo
        window.chooseTypology(1);
        QVERIFY(window.modelPage()->generateButton()->isEnabled());
        QVERIFY(window.calculateButton()->isEnabled());
        QVERIFY(window.nodeView()->faceCount() != only.faceCount());
    }

    void nodePrefill()
    {
        ModelPage page;
        const auto fields = [](const QStringList &names) {
            QJsonArray a;
            for (const QString &n : names) {
                a.append(QJsonObject {{"name", n}, {"label", n}, {"unit", ""}});
            }
            return a;
        };
        page.setTemplates(QJsonArray {
            QJsonObject {{"id", "columnbase"}, {"label", "Base"}, {"fields", fields({"columnDepth", "columnFlangeWidth", "columnFlangeThickness", "columnWebThickness", "axialForce", "moment", "fy", "E", "plateThickness"})}},
            QJsonObject {{"id", "doubleangle"}, {"label", "Cantoneira"}, {"fields", fields({"webThickness", "shear", "thickness"})}}});
        const QJsonObject source = QJsonDocument::fromJson(nodeFile()).object()["source"].toObject();
        page.setNodeData(source, "C1");
        QCOMPARE(value(&page, "columnDepth"), QStringLiteral("300"));
        QCOMPARE(value(&page, "columnFlangeThickness"), QStringLiteral("19"));
        QCOMPARE(value(&page, "columnWebThickness"), QStringLiteral("11"));
        QCOMPARE(value(&page, "axialForce"), QStringLiteral("-86000"));
        QCOMPARE(value(&page, "moment"), QStringLiteral("124000000"));
        QCOMPARE(value(&page, "E"), QStringLiteral("200000"));
        QCOMPARE(value(&page, "fy"), QString());              // aco da chapa nao esta no projeto
        QCOMPARE(value(&page, "plateThickness"), QString());
        QVERIFY(page.useMemberSteel());
        QCOMPARE(value(&page, "fy"), QStringLiteral("355"));
        page.templates()->setCurrentIndex(1);                  // trocar de modelo preenche de novo, da viga
        QCOMPARE(value(&page, "webThickness"), QStringLiteral("8"));
        QCOMPARE(value(&page, "shear"), QStringLiteral("86000"));
        QCOMPARE(value(&page, "thickness"), QString());
    }

    void sourceImport()
    {
        // D4: o arquivo exportado pelo Structura e aberto com a origem, as ligacoes, os esforcos e o que falta
        QTemporaryDir dir;
        QFile f(dir.filePath("no36.cbfem.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"({"schema":"structura.cbfem.input","version":3,"typology":"custom","materials":[],"plates":[],
            "source":{"origin":"structura","nodeId":36,"connections":[{"id":7,"memberId":11,"typeName":"Cantoneira dupla"}],
            "members":[{"memberId":11,"end":"J","section":"W310x38,7","material":"A572"}],
            "loadCases":[{"combination":"C1","members":[{"memberId":11,"end":"J","N":106000,"Vy":107000,"Vz":0,"T":0,"My":0,"Mz":111000000}]}],
            "missing":["materiais das chapas"]}})");
        f.close();
        CbfemMainWindow window(parseAppArgs({}), LicenseGate::fromStdinText("x"));
        QVERIFY(window.openModel(f.fileName()));
        const QString text = window.sourceText();
        QVERIFY(text.contains("Origem: nó 36 do projeto"));
        QVERIFY(text.contains("ligação 7 (Cantoneira dupla), barra 11"));
        QVERIFY(text.contains("C1") && text.contains("106000") && text.contains("111000000"));
        QVERIFY(text.contains("materiais das chapas"));
        QCOMPARE(window.hostModel().contains("source"), false);   // o host nao recebe o bloco
    }

    void screenshotWithTolerance()
    {
        QTemporaryDir dir;
        CbfemMainWindow window(AppArgs {}, LicenseGate());
        QVERIFY(window.openResultFolder(writeJson(dir.filePath("r"), baseResult("attention"))));
        window.resize(1000, 700);
        window.show();
        const QImage a = window.grab().toImage(), b = window.grab().toImage();
        QVERIFY(!a.isNull() && a.size() == b.size());
        if (qEnvironmentVariableIsSet("CBFEM_APP_SHOT")) {
            a.save(qEnvironmentVariable("CBFEM_APP_SHOT"));
        }
        long long different = 0;
        bool hasBlue = false;
        for (int y = 0; y < a.height(); ++y) {
            for (int x = 0; x < a.width(); ++x) {
                const QColor ca = a.pixelColor(x, y), cb = b.pixelColor(x, y);
                different += std::abs(ca.red() - cb.red()) + std::abs(ca.green() - cb.green()) + std::abs(ca.blue() - cb.blue()) > 24;
                hasBlue = hasBlue || (ca.blue() > ca.red() + 60 && ca.blue() > 150);   // o azul do Structura (#0d7fb9) dos botoes
            }
        }
        QVERIFY2(different <= a.width() * a.height() / 200, "duas capturas seguidas diferem alem da tolerancia (0,5 % dos pixels)");
        QVERIFY(hasBlue);
    }

    void cancelKillsHostAndChild()
    {
        QTemporaryDir dir;
        writeMode(dir.path(), "sleep");
        HostRunner runner;
        QSignalSpy finished(&runner, &HostRunner::finished);
        QVERIFY(runner.start(fakeHost(), dir.path(), false, {}, 0));
        QTRY_VERIFY_WITH_TIMEOUT(runner.lastStep() >= 2, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(dir.filePath("child.pid")), 3000);
        QFile pidFile(dir.filePath("child.pid"));
        QVERIFY(pidFile.open(QIODevice::ReadOnly));
        const DWORD child = pidFile.readAll().trimmed().toUInt();
        QVERIFY(child != 0 && processAlive(child));
        QElapsedTimer timer;
        timer.start();
        runner.cancel();
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QVERIFY2(timer.elapsed() < 2500, "cancelar tem de ser imediato");
        QCOMPARE(runner.outcome(), HostRunner::Outcome::Cancelled);
        QTRY_VERIFY_WITH_TIMEOUT(!processAlive(child), 3000);   // o filho do host morreu junto (Job Object)
        QVERIFY(!QFile::exists(dir.filePath("result.json")));
    }

    void timeLimit()
    {
        QTemporaryDir dir;
        writeMode(dir.path(), "sleep");
        HostRunner runner;
        QSignalSpy finished(&runner, &HostRunner::finished);
        QVERIFY(runner.start(fakeHost(), dir.path(), false, {}, 700));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 6000);
        QCOMPARE(runner.outcome(), HostRunner::Outcome::TimedOut);
    }

    void exitCodes()
    {
        QTemporaryDir dir;
        writeMode(dir.filePath("a"), "license");
        HostRunner runner;
        QSignalSpy finished(&runner, &HostRunner::finished);
        QVERIFY(runner.start(fakeHost(), dir.filePath("a"), true, tokenJson() + "\n", 0));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 6000);
        QCOMPARE(runner.outcome(), HostRunner::Outcome::NotLicensed);
        writeMode(dir.filePath("b"), "ok");
        QVERIFY(runner.start(fakeHost(), dir.filePath("b"), false, {}, 0));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 6000);
        QCOMPARE(runner.outcome(), HostRunner::Outcome::Done);
        QVERIFY(QFile::exists(dir.filePath("b/result.json")));
        QVERIFY(!runner.start(QStringLiteral("C:/nao/existe/host.exe"), dir.filePath("b"), false, {}, 0));
    }

    void tokenOnlyThroughStdin()
    {
        QTemporaryDir dir;
        const QString model = dir.filePath("m.cbfem.json");
        writeJson(dir.path(), QJsonObject {{"schema", "structura.cbfem.input"}, {"version", 3}, {"typology", "tstub"}}, "m.cbfem.json");
        writeMode(model + ".job", "ok");
        CbfemMainWindow window(AppArgs {model, {}, true, {}}, LicenseGate::fromStdinText(tokenJson()));
        window.setHostExecutable(fakeHost());
        QVERIFY(!window.readOnly());
        QVERIFY(window.calculateButton()->isEnabled());
        QSignalSpy finished(window.runner(), &HostRunner::finished);
        QVERIFY(window.calculate());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 8000);
        // o host recebeu o token pelo stdin (tamanho conferido), e o valor nao esta em nenhum arquivo criado
        QFile bytes(model + ".job/stdin_bytes.txt");
        QVERIFY(bytes.open(QIODevice::ReadOnly));
        QCOMPARE(bytes.readAll().trimmed().toInt(), tokenJson().size() + 1);
        int scanned = 0;
        QDirIterator it(dir.path(), QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QFile f(it.next());
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY2(!f.readAll().contains(kToken), qPrintable("token encontrado em " + f.fileName()));
            ++scanned;
        }
        QVERIFY(scanned >= 3);
        QVERIFY(!window.statusLine()->text().contains(kToken));
        QVERIFY(!window.banner()->text().contains(kToken));
    }

    void hostRefusesToken()
    {
        QTemporaryDir dir;
        const QString model = dir.filePath("m.cbfem.json");
        writeJson(dir.path(), QJsonObject {{"schema", "structura.cbfem.input"}, {"version", 3}}, "m.cbfem.json");
        writeMode(model + ".job", "license");
        CbfemMainWindow window(AppArgs {model, {}, true, {}}, LicenseGate::fromStdinText(tokenJson()));
        window.setHostExecutable(fakeHost());
        QSignalSpy finished(window.runner(), &HostRunner::finished);
        QVERIFY(window.calculate());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 8000);
        QVERIFY(window.readOnly());   // o host recusou o direito: volta ao modo somente leitura, com o motivo
        QVERIFY(window.banner()->text().contains("recusou"));
        QVERIFY(!window.calculateButton()->isEnabled());
    }
};

QTEST_MAIN(TestCbfemApp)
#include "TestCbfemApp.moc"
