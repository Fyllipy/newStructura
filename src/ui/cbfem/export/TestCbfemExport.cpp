// Exportacao para o CBFEM sobre um projeto sintetico em kN e m: campo a campo; dado ausente sai como falta, nunca zero.
#include "CbfemExport.h"
#include "CbfemExportDialog.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QtTest/QtTest>

using namespace Structura::Cbfem;

class TestCbfemExport : public QObject
{
    Q_OBJECT

    static ExportSource source()
    {
        ExportSource s;
        s.forceToN = 1000.0;   // kN
        s.lengthToMm = 1000.0; // m
        s.connections = {{7, 36, 11, true, 1, "Cantoneira dupla", "A325", {{"db", 20.0}, {"rows", 3.0}}},
                         {8, 36, 12, false, 2, "Chapa de nó", "A325", {}},
                         {9, 99, 11, false, 1, "Cantoneira dupla", "A325", {}}};
        s.members = {{11, 30, 36, "W310x38,7", "A572"}, {12, 36, 41, "", "A572"}, {13, 36, 50, "W200x22,5", "A572"}, {14, 60, 61, "W200x22,5", "A572"}};
        const auto forces = [](double base) {
            std::array<double, 12> f {};
            for (int i = 0; i < 12; ++i) {
                f[static_cast<std::size_t>(i)] = base + i;
            }
            return f;
        };
        s.combinations = {{"C1", {{11, forces(100.0)}, {12, forces(10.0)}, {13, forces(1.0)}}},
                          {"C2", {{11, forces(-100.0)}, {12, forces(-10.0)}, {13, forces(-1.0)}}},
                          {"C3", {{11, forces(0.0)}, {12, forces(0.0)}, {13, forces(0.0)}}}};
        return s;
    }

    static QJsonObject member(const QJsonObject &loadCase, int id)
    {
        for (const QJsonValue &m : loadCase["members"].toArray()) {
            if (m.toObject()["memberId"].toInt() == id) {
                return m.toObject();
            }
        }
        return {};
    }

    static bool lists(const QJsonObject &source, const QString &part)
    {
        for (const QJsonValue &v : source["missing"].toArray()) {
            if (v.toString().contains(part)) {
                return true;
            }
        }
        return false;
    }

private slots:
    void typologyOptions()
    {
        ExportSource s = source();
        s.optionsForNode = [](int nodeId) {
            ExportOption o;
            o.connectionId = 0;
            o.memberId = 12;
            o.type = 7;
            o.baseType = 7;
            o.typeName = "Chapa de extremidade";
            o.group = "Momento";
            o.values = {{"plateT", double(nodeId)}};
            o.parts = QStringList {"PL 22,4 x 170 x 450"};
            o.points = {0, 0, 0, 1, 0, 0, 0, 1, 0};
            o.triangles = {0, 1, 2};
            o.colors = {10, 20, 30};
            o.trimMm = 22.4;
            o.copes = {{true, 60.0, 25.0}};
            return QList<ExportOption> {o};
        };
        const QJsonObject o = buildExport(s, {36, 0, CombinationChoice::All, {}})["source"].toObject()["options"].toArray().first().toObject();
        QCOMPARE(o["memberId"].toInt(), 12);
        QCOMPARE(o["typeName"].toString(), QStringLiteral("Chapa de extremidade"));
        QCOMPARE(o["values"].toObject()["plateT"].toDouble(), 36.0);   // as sugestoes sao do no pedido
        QCOMPARE(o["parts"].toArray().size(), 1);
        QCOMPARE(o["mesh"].toObject()["points"].toArray().size(), 9);
        QCOMPARE(o["mesh"].toObject()["triangles"].toArray().size(), 3);
        QCOMPARE(o["mesh"].toObject()["colors"].toArray().size(), 3);
        QCOMPARE(o["trimMm"].toDouble(), 22.4);
        QCOMPARE(o["copes"].toArray().first().toObject()["length"].toDouble(), 60.0);
    }

    void nodeWithoutConnection()
    {
        ExportSource s = source();
        s.connections.clear();
        QString error;
        const QJsonObject o = buildExport(s, {36, 0, CombinationChoice::All, {}}, &error);
        QVERIFY2(!o.isEmpty(), qPrintable(error));
        QCOMPARE(o["source"].toObject()["members"].toArray().size(), 3);
        QCOMPARE(o["source"].toObject()["loadCases"].toArray().size(), 3);
        QVERIFY(o["source"].toObject()["connections"].toArray().isEmpty());
        QVERIFY(buildExport(s, {999, 0, CombinationChoice::All, {}}).isEmpty());   // no sem barras
    }

    void memberData()
    {
        ExportSource s = source();
        s.members[0].family = "W Laminado";
        s.members[0].geometry = {{"d", 310.0}, {"tw", 5.8}};
        s.members[0].direction = {1.0, 0.0, 0.0};   // de I para J
        s.members[0].depthAxis = {0.0, 0.0, 1.0};
        s.members[0].lengthMm = 6000.0;
        s.members[0].fyMpa = 345.0;
        s.members[0].youngMpa = 200000.0;
        const QJsonArray members = buildExport(s, {36, 0, CombinationChoice::All, {}})["source"].toObject()["members"].toArray();
        const QJsonObject m = members[0].toObject();   // barra 11 chega ao no pela ponta J
        QCOMPARE(m["family"].toString(), QStringLiteral("W Laminado"));
        QCOMPARE(m["geometry"].toObject()["d"].toDouble(), 310.0);
        QCOMPARE(m["direction"].toArray()[0].toDouble(), -1.0);
        QCOMPARE(m["depthAxis"].toArray()[2].toDouble(), 1.0);
        QCOMPARE(m["lengthMm"].toDouble(), 6000.0);
        QCOMPARE(m["fy"].toDouble(), 345.0);
        QCOMPARE(m["E"].toDouble(), 200000.0);
        QVERIFY(!m.contains("fu"));   // nao informado: nao vai zero
        QVERIFY(!members[1].toObject().contains("geometry") && !members[1].toObject().contains("direction"));
    }

    void selectedNodeGoesStraight()
    {
        const std::optional<QString> path = launchExport(source(), 36, nullptr);   // um dialogo travaria o teste
        QVERIFY(path && !path->isEmpty());
        QFile f(*path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(QJsonDocument::fromJson(f.readAll()).object()["source"].toObject()["nodeId"].toInt(), 36);
    }

    void connection()
    {
        QString error;
        const QJsonObject o = buildExport(source(), {36, 7, CombinationChoice::All, {}}, &error);
        QCOMPARE(o["schema"].toString(), QStringLiteral("structura.cbfem.input"));
        QCOMPARE(o["version"].toInt(), 3);
        QCOMPARE(o["typology"].toString(), QStringLiteral("custom"));
        QVERIFY(o["plates"].toArray().isEmpty() && o["materials"].toArray().isEmpty());   // nada inventado
        QCOMPARE(o["units"].toObject()["force"].toString(), QStringLiteral("N"));
        const QJsonObject s = o["source"].toObject();
        QCOMPARE(s["origin"].toString(), QStringLiteral("structura"));
        QCOMPARE(s["nodeId"].toInt(), 36);
        QCOMPARE(s["connections"].toArray().size(), 1);
        const QJsonObject c = s["connections"].toArray()[0].toObject();
        QCOMPARE(c["id"].toInt(), 7);
        QCOMPARE(c["memberId"].toInt(), 11);
        QVERIFY(c["atEnd"].toBool());
        QCOMPARE(c["typeName"].toString(), QStringLiteral("Cantoneira dupla"));
        QCOMPARE(c["grade"].toString(), QStringLiteral("A325"));
        QCOMPARE(c["values"].toObject()["rows"].toDouble(), 3.0);
        QCOMPARE(s["members"].toArray().size(), 3);   // so as que chegam ao no
        QCOMPARE(s["members"].toArray()[0].toObject()["end"].toString(), QStringLiteral("J"));
        QCOMPARE(s["members"].toArray()[1].toObject()["end"].toString(), QStringLiteral("I"));
        QCOMPARE(s["loadCases"].toArray().size(), 3);
        const QJsonObject first = s["loadCases"].toArray()[0].toObject();
        QCOMPARE(first["combination"].toString(), QStringLiteral("C1"));
        // barra 11 chega pela ponta J (posicoes 6 a 11); kN -> N, kN m -> N mm
        QCOMPARE(member(first, 11)["N"].toDouble(), 106000.0);
        QCOMPARE(member(first, 11)["Mz"].toDouble(), 111.0e6);
        QCOMPARE(member(first, 12)["N"].toDouble(), 10000.0);   // ponta I
        QCOMPARE(member(first, 12)["My"].toDouble(), 14.0e6);
        QVERIFY(lists(s, "barra 12: sem nome de seção"));
        QVERIFY(lists(s, "chapas"));
    }

    void node()
    {
        const QJsonObject all = buildExport(source(), {36, 0, CombinationChoice::All, {}})["source"].toObject();
        QCOMPARE(all["connections"].toArray().size(), 2);
        // criticas: maximo e minimo de cada esforco em cada barra -> C1 e C2; C3 nunca e extremo; repetidas uma vez
        const QJsonArray critical = buildExport(source(), {36, 0, CombinationChoice::Critical, {}})["source"].toObject()["loadCases"].toArray();
        QCOMPARE(critical.size(), 2);
        QCOMPARE(critical[0].toObject()["combination"].toString(), QStringLiteral("C1"));
        QCOMPARE(critical[1].toObject()["combination"].toString(), QStringLiteral("C2"));
        const QJsonArray chosen = buildExport(source(), {36, 0, CombinationChoice::Chosen, {"C3"}})["source"].toObject()["loadCases"].toArray();
        QCOMPARE(chosen.size(), 1);
        QCOMPARE(chosen[0].toObject()["combination"].toString(), QStringLiteral("C3"));
    }

    void dialog()
    {
        CbfemExportDialog d(source());
        QCOMPARE(d.nodes()->count(), 2);   // so nos com ligacao
        QCOMPARE(d.nodes()->currentData().toInt(), 36);
        QCOMPARE(d.connections()->count(), 3);   // todas + duas
        QCOMPARE(d.combinations()->count(), 3);
        QCOMPARE(d.request().nodeId, 36);
        QCOMPARE(d.request().connectionId, 0);
        QCOMPARE(d.request().choice, CombinationChoice::Critical);
        QVERIFY(!d.combinations()->isEnabled());
        d.connections()->setCurrentIndex(1);
        d.choice()->setCurrentIndex(2);
        QVERIFY(d.combinations()->isEnabled());
        d.combinations()->item(2)->setCheckState(Qt::Checked);
        QCOMPARE(d.request().connectionId, 7);
        QCOMPARE(d.request().chosen, QStringList {"C3"});
        d.nodes()->setCurrentIndex(1);
        QCOMPARE(d.connections()->count(), 2);

        QTemporaryDir dir;
        QString error;
        const QString path = writeExport(source(), d.request(), dir.filePath("novo"), &error);
        QVERIFY2(path.endsWith("no99.cbfem.json"), qPrintable(error));
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(QJsonDocument::fromJson(file.readAll()).object()["source"].toObject()["nodeId"].toInt(), 99);
        QVERIFY(writeExport(source(), {77, 0, CombinationChoice::All, {}}, dir.path(), &error).isEmpty());
    }

    void missing()
    {
        ExportSource stale = source();
        stale.noResultsReason = QStringLiteral("análise desatualizada");
        const QJsonObject s = buildExport(stale, {36, 7, CombinationChoice::All, {}})["source"].toObject();
        QVERIFY(s["loadCases"].toArray().isEmpty());
        QVERIFY(lists(s, "análise desatualizada"));
        ExportSource partial = source();
        partial.combinations[0].localForces.remove(12);
        const QJsonObject p = buildExport(partial, {36, 7, CombinationChoice::All, {}})["source"].toObject();
        QVERIFY(member(p["loadCases"].toArray()[0].toObject(), 12).isEmpty());   // nunca zero
        QVERIFY(lists(p, "barra 12: sem esforços na combinação C1"));
        QString error;
        QVERIFY(buildExport(source(), {36, 9, CombinationChoice::All, {}}, &error).isEmpty());   // ligacao de outro no
        QVERIFY(!error.isEmpty());
        QVERIFY(buildExport(source(), {77, 0, CombinationChoice::All, {}}, &error).isEmpty());
    }
};

QTEST_MAIN(TestCbfemExport)
#include "TestCbfemExport.moc"
