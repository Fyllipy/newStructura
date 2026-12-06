#include <QtTest/QtTest>

#include "app/ISceneModelGateway.h"
#include "app/services/ConnectionHistoryService.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"
#include "app/services/DatModelIoService.h"
#include "app/services/DimensionService.h"

#include <QFile>
#include <QTemporaryDir>
#include <string>

#include <deque>
#include <functional>

using namespace Structura::App;
using namespace Structura::App::Services;

namespace {

/// Gateway minimo em memoria para exercitar o DatModelIoService sem VTK.
class MemoryGateway : public ISceneModelGateway
{
public:
    std::vector<SceneNodeInfo> nodeInfos() const override
    {
        std::vector<SceneNodeInfo> result;
        for (const auto &node : m_nodes) {
            SceneNodeInfo info;
            info.id = node.id();
            info.externalId = node.externalId();
            info.x = node.x();
            info.y = node.y();
            info.z = node.z();
            result.push_back(info);
        }
        return result;
    }
    std::vector<SceneBarInfo> bars() const override { return m_bars; }
    QUuid addPointWithId(double x, double y, double z, int externalId) override
    {
        m_nodes.emplace_back(QUuid::createUuid(), externalId, x, y, z);
        return m_nodes.back().id();
    }
    Structura::Model::Node *findNode(const QUuid &id) override
    {
        for (auto &node : m_nodes) {
            if (node.id() == id) {
                return &node;
            }
        }
        return nullptr;
    }
    QUuid addBar(const QUuid &startNodeId, const QUuid &endNodeId, const QUuid &materialId, const QUuid &sectionId) override
    {
        SceneBarInfo info;
        info.id = QUuid::createUuid();
        info.startNodeId = startNodeId;
        info.endNodeId = endNodeId;
        info.materialId = materialId;
        info.sectionId = sectionId;
        m_bars.push_back(info);
        return info.id;
    }
    void setBarExternalId(const QUuid &barId, int externalId) override
    {
        for (auto &bar : m_bars) {
            if (bar.id == barId) {
                bar.externalId = externalId;
            }
        }
    }

private:
    std::deque<Structura::Model::Node> m_nodes;
    std::vector<SceneBarInfo> m_bars;
};

struct Loaded {
    QVector<ProjectData::MaterialInfo> materials;
    QVector<ProjectData::SectionInfo> sections;
    QVector<ProjectData::NodeSupport> supports;
    QVector<ProjectData::NodalLoad> nodal;
    QVector<ProjectData::MemberLoad> member;
    ProjectData::ProjectExtras extras;
    QUuid lastMaterial;
    QUuid lastSection;
};

bool load(const DatModelIoService &service, const QString &path, Loaded &out)
{
    MemoryGateway gateway;
    QString error;
    QStringList warnings;
    return service.load(path, &gateway, out.materials, out.sections, out.supports, out.nodal, out.member, out.extras, out.lastMaterial, out.lastSection,
                        &error, &warnings);
}

/// Carrega com o servico dado e regrava (as edicoes se encontram aqui: a Comercial grava o que a Demonstrativa preservou).
bool resave(const DatModelIoService &service, const QString &from, const QString &to, const std::function<void(Loaded &)> &edit = {})
{
    MemoryGateway gateway;
    Loaded loaded;
    QString error;
    QStringList warnings;
    if (!service.load(from, &gateway, loaded.materials, loaded.sections, loaded.supports, loaded.nodal, loaded.member, loaded.extras, loaded.lastMaterial,
                      loaded.lastSection, &error, &warnings)) {
        return false;
    }
    if (edit) {
        edit(loaded);
    }
    return service.save(to, &gateway, loaded.materials, loaded.sections, loaded.supports, loaded.nodal, loaded.member, loaded.extras, &error);
}

QString readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(file.readAll()) : QString();
}

/// Projeto da edicao Comercial: dimensionamento, ligacoes, detalhamento, resultados derivados e itens que nenhuma versao conhece.
const char *kCommercialProject = R"(
[MATERIALS]
1 2.1e11 8.1e10

[MATERIAL_PROPS]
1 78.5

[SECTIONS]
1 0.0049 3.4e-5 7.2e-6 1.0e-7

[SECTION_GEOMETRY]
1 W_Laminado 0 d=310 bf=165 tw=5.8 tf=9.7 r=10

[NODES]
1 0 0 0 1 1 1 1 1 1
2 4 0 0 0 0 0 0 0 0

[MEMBERS]
1 1 2 1 1

[LOAD_CASES]
CP PP 1
SC SC 0

[COMBINATIONS]
ELU CP=1.35 SC=1.5

[NODAL_LOADS]
2 0 0 -20 0 0 0 SC

[DESIGN_SETTINGS]
DEFAULT_STEEL MR250
RECT_TUBE_STANDARD AUTO
AMPLIFY_B1 0
SECOND_ORDER 1
VON_MISES 1
FIRE_CHECK 1
FIRE_TRRF 90
TARGET_ETA 0.85
GROUP_BY_FAMILY 1
COMBINATION ELU
CHAVE_DO_FUTURO 7 abc
DEFAULTS 0.8 0.9 1 1 0 0 0 1 1

[MEMBER_DESIGN]
1 ASTM_A572_Gr.50 0.8 0.9 1 3 2.5 1 0 1.1 0.9

[CONNECTIONS]
1 0 2 1 1 0.55 1 ASTM_A325 Governante bolts=4 tp=9.5

[COMPOSITE_FLOOR]
BEAM 1 hc 100
DECK tcr 75

[SHEET_LAYOUTS]
LAYOUT Prancha_1
EDIT 1 chave 1.5 2.5 0

[TITLE_BLOCK]
COMPANY Empresa_X

[NONLINEAR]
force=1 steps=5 ficha_futura=9

[ANALYSIS_RESULTS]
FINGERPRINT abc123
RUN ELU
N 1 0 0 0 0 0 0 1 2 3 0 0 0
CHAVE_DE_RESULTADO 1 2 3

[DESIGN_RESULTS]
1 W_310 0.55 Flexao ELU 4

[BUCKLING_RESULTS]
COMBINATION ELU
FACTOR 3.2

[MODAL_RESULTS]
SOURCE massa
MODE 10 0.5 0.1 0

[SECAO_DO_FUTURO]
# comentario preservado
alfa 1 2 3
beta gama
)";

QString writeProject(const QTemporaryDir &dir, const QString &name, const char *content)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        file.write(content);
    }
    return path;
}

} // namespace

class TestDatPreservation : public QObject
{
    Q_OBJECT

private slots:
    void commercialKeepsSectionsAndKeysItDoesNotKnow()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = writeProject(dir, QStringLiteral("a.dat"), kCommercialProject);
        const QString saved = dir.filePath(QStringLiteral("b.dat"));
        DatModelIoService commercial(true);
        QVERIFY(resave(commercial, source, saved));

        const QString text = readAll(saved);
        QVERIFY(text.contains(QStringLiteral("[SECAO_DO_FUTURO]")));
        QVERIFY(text.contains(QStringLiteral("# comentario preservado")));
        QVERIFY(text.contains(QStringLiteral("alfa 1 2 3")));
        QVERIFY(text.contains(QStringLiteral("beta gama")));
        QVERIFY(text.contains(QStringLiteral("CHAVE_DO_FUTURO 7 abc")));
        QVERIFY(text.contains(QStringLiteral("ficha_futura=9")));
        QVERIFY(text.contains(QStringLiteral("CHAVE_DE_RESULTADO 1 2 3")));

        // e os dados que a Comercial conhece continuam interpretados
        Loaded again;
        QVERIFY(load(commercial, saved, again));
        QVERIFY(again.extras.design.vonMises);
        QCOMPARE(again.extras.design.fireTrrf, 90.0);
        QCOMPARE(again.extras.design.targetEta, 0.85);
        QCOMPARE(again.extras.design.members.size(), 1);
        QCOMPARE(again.extras.connections.size(), 1);
        QCOMPARE(again.extras.results.design.size(), 1);
        QVERIFY(again.extras.nonlinear.force);
    }

    void demoDoesNotInterpretDesignDataButKeepsItIntact()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = writeProject(dir, QStringLiteral("a.dat"), kCommercialProject);
        const QString demoSaved = dir.filePath(QStringLiteral("demo.dat"));
        DatModelIoService demo(false);
        DatModelIoService commercial(true);

        // a Demo nao carrega nada de dimensionamento/ligacoes/detalhamento na memoria ...
        Loaded asDemo;
        QVERIFY(load(demo, source, asDemo));
        QVERIFY(asDemo.extras.design.members.isEmpty());
        QVERIFY(asDemo.extras.connections.isEmpty());
        QVERIFY(asDemo.extras.compositeBeams.isEmpty());
        QVERIFY(asDemo.extras.sheetLayouts.isEmpty());
        QVERIFY(asDemo.extras.results.design.isEmpty());
        QVERIFY(asDemo.extras.results.bucklingFactors.isEmpty());
        QVERIFY(!asDemo.extras.design.vonMises);
        QVERIFY(asDemo.extras.design.secondOrder);   // ... mas as opcoes da analise sim
        QVERIFY(asDemo.extras.nonlinear.force);

        // ... e ao salvar devolve tudo ao arquivo: a Comercial reabre o projeto sem perder nada
        QVERIFY(resave(demo, source, demoSaved));
        Loaded original, afterDemo;
        QVERIFY(load(commercial, source, original));
        QVERIFY(load(commercial, demoSaved, afterDemo));
        QVERIFY(afterDemo.extras.design.vonMises);
        QVERIFY(afterDemo.extras.design.fireCheck);
        QCOMPARE(afterDemo.extras.design.fireTrrf, 90.0);
        QCOMPARE(afterDemo.extras.design.targetEta, 0.85);
        QVERIFY(afterDemo.extras.design.groupByFamily);
        QVERIFY(!afterDemo.extras.design.amplifyB1);
        QCOMPARE(afterDemo.extras.design.combinations, original.extras.design.combinations);
        QCOMPARE(afterDemo.extras.design.defaults.kx, 0.8);
        QCOMPARE(afterDemo.extras.design.members.size(), 1);
        QCOMPARE(afterDemo.extras.design.members.first().kx, 0.8);
        QCOMPARE(afterDemo.extras.design.members.first().steel, original.extras.design.members.first().steel);
        QCOMPARE(afterDemo.extras.connections.size(), 1);
        QCOMPARE(afterDemo.extras.connections.first().values.value(QStringLiteral("bolts")), 4.0);
        QCOMPARE(afterDemo.extras.compositeBeams.value(1).value(QStringLiteral("hc")), 100.0);
        QCOMPARE(afterDemo.extras.deckSlab.value(QStringLiteral("tcr")), 75.0);
        QCOMPARE(afterDemo.extras.sheetLayouts.size(), 1);
        QCOMPARE(afterDemo.extras.sheetEdits.size(), 1);
        QCOMPARE(afterDemo.extras.results.design.size(), 1);
        QCOMPARE(afterDemo.extras.results.bucklingFactors.size(), 1);
        QCOMPARE(afterDemo.extras.results.modalOmega.size(), 1);
        QCOMPARE(afterDemo.extras.results.fingerprint, QStringLiteral("abc123"));

        // inclusive o que nenhuma edicao conhece
        const QString text = readAll(demoSaved);
        QVERIFY(text.contains(QStringLiteral("[SECAO_DO_FUTURO]")));
        QVERIFY(text.contains(QStringLiteral("CHAVE_DO_FUTURO 7 abc")));
        QVERIFY(text.contains(QStringLiteral("ficha_futura=9")));
    }

    void demoEditsOnlyAnalysisSettings()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = writeProject(dir, QStringLiteral("a.dat"), kCommercialProject);
        const QString saved = dir.filePath(QStringLiteral("demo.dat"));
        DatModelIoService demo(false);
        QVERIFY(resave(demo, source, saved, [](Loaded &loaded) {
            loaded.extras.design.secondOrder = false;
            loaded.extras.design.stabilityFunctions = true;
            loaded.extras.design.rigidZoneFactor = 0.5;
        }));

        Loaded again;
        QVERIFY(load(DatModelIoService(true), saved, again));
        QVERIFY(!again.extras.design.secondOrder);
        QVERIFY(again.extras.design.stabilityFunctions);
        QCOMPARE(again.extras.design.rigidZoneFactor, 0.5);
        // as opcoes de dimensionamento ficaram como estavam
        QVERIFY(again.extras.design.vonMises);
        QCOMPARE(again.extras.design.fireTrrf, 90.0);
        QCOMPARE(again.extras.design.members.size(), 1);
        QCOMPARE(again.extras.connections.size(), 1);
    }

    void demoDropsDerivedResultsWhenAnalysisIsRedone()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = writeProject(dir, QStringLiteral("a.dat"), kCommercialProject);
        const QString saved = dir.filePath(QStringLiteral("demo.dat"));
        DatModelIoService demo(false);
        QVERIFY(resave(demo, source, saved, [](Loaded &loaded) { loaded.extras.results.fingerprint = QStringLiteral("analise-refeita"); }));

        Loaded again;
        QVERIFY(load(DatModelIoService(true), saved, again));
        // resultados de dimensionamento, flambagem e modal descreviam a analise antiga: nao sao mais gravados
        QVERIFY(again.extras.results.design.isEmpty());
        QVERIFY(again.extras.results.bucklingFactors.isEmpty());
        QVERIFY(again.extras.results.modalOmega.isEmpty());
        // os dados de entrada do dimensionamento permanecem
        QCOMPARE(again.extras.design.members.size(), 1);
        QCOMPARE(again.extras.connections.size(), 1);
        QCOMPARE(again.extras.compositeBeams.size(), 1);
    }

    void referenceAxesWithSpacesAndAccentsRoundTrip()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = writeProject(dir, QStringLiteral("a.dat"), kCommercialProject);
        const QString saved = dir.filePath(QStringLiteral("axes.dat"));
        const DatModelIoService service(true);
        const QString level = QString::fromUtf8("TÃ©rreo 1");
        QVERIFY(resave(service, source, saved, [&](Loaded &loaded) {
            Structura::App::ProjectData::AxisLevel l;
            l.name = level;
            l.elevation = 0.0;
            l.x.append({QStringLiteral("EIXO A"), 0.0});
            l.x.append({QStringLiteral("B"), 4.5});
            l.y.append({QString::fromUtf8("ÃREA 1"), 2.0});
            loaded.extras.axes.levels.clear();
            loaded.extras.axes.levels.append(l);
        }));
        Loaded again;
        QVERIFY(load(service, saved, again));
        QCOMPARE(again.extras.axes.levels.size(), 1);
        QCOMPARE(again.extras.axes.levels.first().name, level);
        QCOMPARE(again.extras.axes.levels.first().x.size(), 2);
        QCOMPARE(again.extras.axes.levels.first().x.first().label, QStringLiteral("EIXO A"));
        QCOMPARE(again.extras.axes.levels.first().x.at(1).value, 4.5);
        QCOMPARE(again.extras.axes.levels.first().y.first().label, QString::fromUtf8("ÃREA 1"));
    }

    void loadsGeneratedByAreaLoadsStayTagged()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = writeProject(dir, QStringLiteral("a.dat"), kCommercialProject);
        const QString saved = dir.filePath(QStringLiteral("area.dat"));
        const DatModelIoService service(true);
        QVERIFY(resave(service, source, saved, [](Loaded &loaded) {
            Structura::App::ProjectData::MemberLoad plain;
            plain.memberId = 1;
            plain.system = QStringLiteral("GLOBAL");
            plain.qz = -3.0;
            plain.loadCase = QStringLiteral("SC");
            Structura::App::ProjectData::MemberLoad fromArea = plain;
            fromArea.qz = -5.0;
            fromArea.fromArea = true;
            loaded.member = {plain, fromArea};
        }));
        Loaded again;
        QVERIFY(load(service, saved, again));
        QCOMPARE(again.member.size(), 2);
        QVERIFY(!again.member.at(0).fromArea);
        QVERIFY(again.member.at(1).fromArea);
        QCOMPARE(again.member.at(1).qz, -5.0);
        QCOMPARE(again.member.at(1).loadCase, QStringLiteral("SC"));
    }

    void dimensionsAreSavedAndGeometryIsConsistent()
    {
        using Structura::App::Services::DimensionService;
        // afastamento padrao: perpendicular em planta (segmento horizontal) e na direcao X (segmento vertical)
        const auto horizontal = DimensionService::defaultOffset({0, 0, 0}, {10, 0, 0});
        QCOMPARE(horizontal[0], 0.0);
        QCOMPARE(horizontal[1], 1.0);
        const auto vertical = DimensionService::defaultOffset({0, 0, 0}, {0, 0, 3});
        QCOMPARE(vertical[0], 0.3);
        QCOMPARE(vertical[2], 0.0);

        Structura::App::ProjectData::DimensionLine d;
        d.a = {1.0, 2.0, 0.0};
        d.b = {7.0, 10.0, 0.0};
        d.offset = {-0.8, 0.6, 0.0};
        const auto geometry = DimensionService::build(d);
        QCOMPARE(geometry.length, 10.0);
        QCOMPARE(geometry.lines.size(), static_cast<std::size_t>(5));   // duas chamadas, a linha de cota e duas marcas
        QCOMPARE(geometry.labelPosition[0], 4.0 - 0.8);
        QCOMPARE(geometry.labelPosition[1], 6.0 + 0.6);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = writeProject(dir, QStringLiteral("a.dat"), kCommercialProject);
        const QString saved = dir.filePath(QStringLiteral("dim.dat"));
        const DatModelIoService service(true);
        QVERIFY(resave(service, source, saved, [&](Loaded &loaded) { loaded.extras.dimensions = {d}; }));
        Loaded again;
        QVERIFY(load(service, saved, again));
        QCOMPARE(again.extras.dimensions.size(), 1);
        QCOMPARE(again.extras.dimensions.first().b[1], 10.0);
        QCOMPARE(again.extras.dimensions.first().offset[0], -0.8);
        // a Demonstrativa tambem guarda e regrava as cotas
        const QString viaDemo = dir.filePath(QStringLiteral("dim_demo.dat"));
        QVERIFY(resave(DatModelIoService(false), saved, viaDemo));
        Loaded fromDemo;
        QVERIFY(load(service, viaDemo, fromDemo));
        QCOMPARE(fromDemo.extras.dimensions.size(), 1);
    }

    void projectWithoutDesignDataStaysWithoutIt()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = writeProject(dir, QStringLiteral("a.dat"),
                                            "[MATERIALS]\n1 2.1e11 8.1e10\n[SECTIONS]\n1 0.01 1e-4 1e-4 1e-4\n"
                                            "[NODES]\n1 0 0 0 1 1 1 1 1 1\n2 3 0 0 0 0 0 0 0 0\n[MEMBERS]\n1 1 2 1 1\n");
        const QString saved = dir.filePath(QStringLiteral("demo.dat"));
        QVERIFY(resave(DatModelIoService(false), source, saved));
        const QString text = readAll(saved);
        QVERIFY(!text.contains(QStringLiteral("[DESIGN_SETTINGS]")));
        QVERIFY(!text.contains(QStringLiteral("[MEMBER_DESIGN]")));
        QVERIFY(!text.contains(QStringLiteral("[CONNECTIONS]")));
    }

    // C1: contador NEXT_ID em [CONNECTIONS]: um id excluido nunca e reutilizado (excluir, salvar, reabrir e criar), gravado mesmo sem ligacoes; arquivos antigos abrem.
    void nextConnectionIdIsNeverReused()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const std::string base = "[MATERIALS]__N__1 2.1e11 8.1e10__N__[SECTIONS]__N__1 0.01 1e-4 1e-4 1e-4__N__[NODES]__N__1 0 0 0 1 1 1 1 1 1__N__2 3 0 0 0 0 0 0 0 0__N__[MEMBERS]__N__1 1 2 1 1__N__";
        auto text = [&](const std::string &connections) {
            std::string s = base + connections;
            for (std::size_t pos = s.find("__N__"); pos != std::string::npos; pos = s.find("__N__", pos)) {
                s.replace(pos, 5, "__NEWLINE__");
            }
            for (std::size_t pos = s.find("__NEWLINE__"); pos != std::string::npos; pos = s.find("__NEWLINE__", pos)) {
                s.replace(pos, 11, std::string(1, char(10)));
            }
            return s;
        };
        const std::string old = text("[CONNECTIONS]__N__1 0 2 1 1 0.55 1 ASTM_A325 Governante bolts=4 tp=9.5__N__2 0 2 1 1 0.55 1 ASTM_A325 Governante bolts=4 tp=9.5__N__3 0 2 1 1 0.55 1 ASTM_A325 Governante bolts=4 tp=9.5__N__");
        const QString oldPath = writeProject(dir, QStringLiteral("antigo.dat"), old.c_str());
        DatModelIoService commercial(true);
        Loaded a;
        QVERIFY(load(commercial, oldPath, a));   // arquivo antigo (sem NEXT_ID) abre
        QCOMPARE(a.extras.connections.size(), 3);
        QCOMPARE(a.extras.nextConnectionId, 4);   // sem a linha: maior id + 1
        // cria a 4 e exclui (a de maior id): o contador nao volta
        QCOMPARE(a.extras.allocateConnectionId(), 4);
        QCOMPARE(a.extras.nextConnectionId, 5);
        a.extras.noteConnectionRemoved(4);
        const QString saved = dir.filePath(QStringLiteral("salvo.dat"));
        QVERIFY(resave(commercial, oldPath, saved, [](Loaded &l) {
            l.extras.nextConnectionId = 5;   // o que o programa tinha na memoria
        }));
        const QString written = readAll(saved);
        QVERIFY2(written.contains(QStringLiteral("NEXT_ID 5")), qPrintable(written));
        Loaded b;
        QVERIFY(load(commercial, saved, b));
        QCOMPARE(b.extras.nextConnectionId, 5);
        QCOMPARE(b.extras.allocateConnectionId(), 5);   // nao reutiliza o 4
        // NEXT_ID menor que maior id + 1 (arquivo editado a mao): vale o maior
        const std::string lowNext = text("[CONNECTIONS]__N__NEXT_ID 2__N__1 0 2 1 1 0.55 1 ASTM_A325 Governante bolts=4 tp=9.5__N__7 0 2 1 1 0.55 1 ASTM_A325 Governante bolts=4 tp=9.5__N__");
        const QString lowPath = writeProject(dir, QStringLiteral("baixo.dat"), lowNext.c_str());
        Loaded c;
        QVERIFY(load(commercial, lowPath, c));
        QCOMPARE(c.extras.nextConnectionId, 8);
        // sem ligacoes mas com contador: a secao e gravada e o contador sobrevive
        const QString emptyPath = dir.filePath(QStringLiteral("vazio.dat"));
        QVERIFY(resave(commercial, oldPath, emptyPath, [](Loaded &l) {
            l.extras.connections.clear();
            l.extras.nextConnectionId = 9;
        }));
        QVERIFY(readAll(emptyPath).contains(QStringLiteral("NEXT_ID 9")));
        Loaded d;
        QVERIFY(load(commercial, emptyPath, d));
        QCOMPARE(d.extras.connections.size(), 0);
        QCOMPARE(d.extras.nextConnectionId, 9);
        // projeto sem ligacoes e sem contador: nada e gravado
        const std::string none = text("");
        const QString nonePath = writeProject(dir, QStringLiteral("nenhuma.dat"), none.c_str());
        const QString noneSaved = dir.filePath(QStringLiteral("nenhuma2.dat"));
        QVERIFY(resave(commercial, nonePath, noneSaved));
        QVERIFY(!readAll(noneSaved).contains(QStringLiteral("[CONNECTIONS]")));
        // o formato antigo ignora a linha: tem 2 campos (< 9) e e lida como comentario de dados desconhecidos
        QVERIFY(written.contains(QStringLiteral("NEXT_ID 5")) && written.indexOf(QStringLiteral("NEXT_ID 5")) < written.indexOf(QStringLiteral("1 0 2 1 1")));
    }

    void declaredDefaultSteelIsRememberedEvenWhenItIsTheInitialValue()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const std::string base = "[MATERIALS]\n1 2.1e11 8.1e10\n[SECTIONS]\n1 0.01 1e-4 1e-4 1e-4\n[NODES]\n1 0 0 0 1 1 1 1 1 1\n2 3 0 0 0 0 0 0 0 0\n[MEMBERS]\n1 1 2 1 1\n";
        const std::string withSteel = base + "[DESIGN_SETTINGS]\nDEFAULT_STEEL MR250\n";
        const std::string withoutSteel = base + "[DESIGN_SETTINGS]\nVON_MISES 1\n";
        const QString declared = writeProject(dir, QStringLiteral("d.dat"), withSteel.c_str());
        const QString silent = writeProject(dir, QStringLiteral("s.dat"), withoutSteel.c_str());
        DatModelIoService commercial(true);
        Loaded a, b, c;
        QVERIFY(load(commercial, declared, a));
        QVERIFY2(a.extras.design.defaultSteelDeclared, "DEFAULT_STEEL no arquivo = declarado, mesmo sendo MR250");
        QVERIFY(load(commercial, silent, b));
        QVERIFY2(!b.extras.design.defaultSteelDeclared, "sem DEFAULT_STEEL: o MR250 e so o valor inicial");
        const QString saved = dir.filePath(QStringLiteral("d2.dat"));
        QVERIFY(resave(commercial, declared, saved));
        QVERIFY(readAll(saved).contains(QStringLiteral("DEFAULT_STEEL MR250")));
        QVERIFY(load(commercial, saved, c));
        QVERIFY(c.extras.design.defaultSteelDeclared);
    }

    // Fase 4 (C6 — F2, F3, E1, E3, E9): round-trip sem perda de [CONNECTION_HISTORY] (mesmo serializador de [CONNECTIONS],
    // sem limite automatico de retencao), arquivo antigo com v1 implicita sem gravar nada e preservacao intacta na Demo.
    void c6_connectionHistoryRoundTripDemoPreservationAndImplicitV1()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DatModelIoService commercial(true);
        DatModelIoService demo(false);

        const QString basePath = writeProject(dir, QStringLiteral("base_c6.dat"), kCommercialProject);
        Loaded loaded;
        QVERIFY(load(commercial, basePath, loaded));
        QVERIFY(!loaded.extras.connections.isEmpty());
        QVERIFY(loaded.extras.connectionHistories.isEmpty());

        // E9: arquivo sem historico abre com v1 implicita em memoria sem gravar nada
        const auto implicitVers = ConnectionHistoryService::versionsOf(loaded.extras, loaded.extras.connections.first());
        QCOMPARE(implicitVers.size(), 1);
        QCOMPARE(implicitVers.first().versionNumber, 1);
        QCOMPARE(implicitVers.first().origin, ConnectionHistoryService::originCreation());
        QVERIFY(loaded.extras.connectionHistories.isEmpty());
        const QString savedNoHist = dir.filePath(QStringLiteral("no_hist.dat"));
        QVERIFY(resave(commercial, basePath, savedNoHist));
        QVERIFY2(!readAll(savedNoHist).contains(QStringLiteral("[CONNECTION_HISTORY]")), "Arquivo sem historico nao deve gravar [CONNECTION_HISTORY]");

        // E1/E3: grava 25 versoes (acima de 20 para comprovar ausencia de limite automatico de retencao) com campos separados na era e nota com espacos/acentos
        const QString savedWithHist = dir.filePath(QStringLiteral("with_hist.dat"));
        QVERIFY(resave(commercial, basePath, savedWithHist, [](Loaded &l) {
            auto &c = l.extras.connections[0];
            for (int i = 1; i <= 25; ++i) {
                c.values[QStringLiteral("tp")] = 8.0 + i * 0.5;
                ProjectData::ConnectionEraSummary era;
                era.resistanceVerdict = (i % 2 == 0) ? QStringLiteral("✔ atende") : QStringLiteral("✖ reprova");
                era.requirementVerdict = QStringLiteral("✖ não atende ao requerido");
                era.etaMax = 0.45 + i * 0.02;
                era.sjIniPos = 439.5 + i;
                era.sjIniNeg = 410.2 + i;
                era.mjRdPos = 82.4 + i;
                era.mjRdNeg = 79.1 + i;
                era.modelFingerprint = QStringLiteral("fp_model_%1").arg(i);
                const QString origin = (i == 1) ? ConnectionHistoryService::originCreation() : ConnectionHistoryService::originEdit();
                const QString note = (i == 10) ? QStringLiteral("Revisão estrutural #10: chapa reforçada") : QString();
                const int verNum = ConnectionHistoryService::recordVersion(l.extras, c, origin, era, note, 1733000000 + i * 60);
                QCOMPARE(verNum, i);
                if (i == 10) {
                    auto *h = ConnectionHistoryService::findHistory(l.extras, c.id);
                    QVERIFY(h != nullptr);
                    h->versions.last().pinned = true;
                }
            }
        }));
        const QString rawWithHist = readAll(savedWithHist);
        QVERIFY2(rawWithHist.contains(QStringLiteral("[CONNECTION_HISTORY]")), "Deve gravar secao [CONNECTION_HISTORY]");

        // Round-trip na Comercial: todas as 25 versoes voltam intactas
        Loaded reloaded;
        QVERIFY(load(commercial, savedWithHist, reloaded));
        const auto *hist = ConnectionHistoryService::findHistory(reloaded.extras, reloaded.extras.connections.first().id);
        QVERIFY(hist != nullptr);
        QCOMPARE(hist->versions.size(), 25);
        QCOMPARE(hist->versions.first().versionNumber, 1);
        QCOMPARE(hist->versions.last().versionNumber, 25);
        QCOMPARE(hist->versions.at(9).pinned, true);
        QCOMPARE(hist->versions.at(9).note, QStringLiteral("Revisão estrutural #10: chapa reforçada"));
        QCOMPARE(hist->versions.at(9).era.resistanceVerdict, QStringLiteral("✔ atende"));
        QCOMPARE(hist->versions.at(9).era.requirementVerdict, QStringLiteral("✖ não atende ao requerido"));
        QVERIFY(std::abs(hist->versions.at(9).era.sjIniPos - 449.5) < 1e-6);
        QVERIFY(std::abs(hist->versions.at(9).era.mjRdNeg - 89.1) < 1e-6);
        QCOMPARE(hist->versions.at(9).era.modelFingerprint, QStringLiteral("fp_model_10"));
        QVERIFY(std::abs(hist->versions.at(9).snapshot.values.value(QStringLiteral("tp")) - 13.0) < 1e-6);

        // F3: Edicao Demonstrativa preserva [CONNECTION_HISTORY] sem interpretar
        const QString demoSaved = dir.filePath(QStringLiteral("demo_preserved.dat"));
        QVERIFY(resave(demo, savedWithHist, demoSaved));
        QVERIFY2(readAll(demoSaved).contains(QStringLiteral("[CONNECTION_HISTORY]")), "Demo deve preservar [CONNECTION_HISTORY] intacto");
        Loaded afterDemo;
        QVERIFY(load(commercial, demoSaved, afterDemo));
        const auto *histAfterDemo = ConnectionHistoryService::findHistory(afterDemo.extras, afterDemo.extras.connections.first().id);
        QVERIFY(histAfterDemo != nullptr);
        QCOMPARE(histAfterDemo->versions.size(), 25);
        QCOMPARE(histAfterDemo->versions.at(9).note, QStringLiteral("Revisão estrutural #10: chapa reforçada"));
    }

    // Fase 4 (C6 — F1, F4, E4, E5, E6, E7): ciclo de versoes, origens, restaurar v(N+1), excluir+desfazer,
    // Ctrl+Z/Ctrl+Y (ProjectExtras), lote, replica, diff ignorando chaves derivadas/visuais e versao incompativel -> ⊘.
    void c6_connectionHistoryLifecycleDiffUndoBatchReplicateAndIncompatibleModel()
    {
        ProjectData::ProjectExtras extras;
        ProjectData::NodeConnection c1;
        c1.id = extras.allocateConnectionId();
        c1.nodeId = 10;
        c1.memberId = 14;
        c1.type = ProjectData::NodeConnection::kEndPlate;
        c1.grade = QStringLiteral("ASTM A325");
        c1.values[QStringLiteral("plateT")] = 16.0;
        c1.values[QStringLiteral("beamD")] = 313.0;
        c1.values[QStringLiteral("supMember")] = 18.0;
        extras.connections.append(c1);

        // 1. Criacao -> v1
        QCOMPARE(ConnectionHistoryService::recordVersion(extras, c1, ConnectionHistoryService::originCreation(), {}, {}, 1000), 1);

        // 2. Rascunho local NAO cria versao (editar copia local sem recordVersion)
        ProjectData::NodeConnection draft = c1;
        draft.values[QStringLiteral("plateT")] = 19.0;
        QCOMPARE(ConnectionHistoryService::versionsOf(extras, c1).size(), 1);

        // 3. Aplicar (Edicao) -> v2; simula StateGuard (Ctrl+Z / Ctrl+Y) com copia de ProjectExtras
        const ProjectData::ProjectExtras beforeApply = extras;
        extras.connections[0] = draft;
        QCOMPARE(ConnectionHistoryService::recordVersion(extras, draft, ConnectionHistoryService::originEdit(), {}, {}, 2000), 2);
        const ProjectData::ProjectExtras afterApply = extras;
        QCOMPARE(ConnectionHistoryService::versionsOf(extras, extras.connections[0]).size(), 2);
        // Ctrl+Z desfaz a versao criada por Aplicar
        extras = beforeApply;
        QCOMPARE(ConnectionHistoryService::versionsOf(extras, extras.connections[0]).size(), 1);
        // Ctrl+Y recria a versao
        extras = afterApply;
        QCOMPARE(ConnectionHistoryService::versionsOf(extras, extras.connections[0]).size(), 2);

        // 4. Outras origens: Substituir tipologia (v3), Dimensoes do modelo (v4), Proposta mais leve (v5)
        extras.connections[0].type = ProjectData::NodeConnection::kShearTab;
        QCOMPARE(ConnectionHistoryService::recordVersion(extras, extras.connections[0], ConnectionHistoryService::originReplaceTypology(), {}, {}, 3000), 3);
        extras.connections[0].values[QStringLiteral("beamD")] = 320.0;
        QCOMPARE(ConnectionHistoryService::recordVersion(extras, extras.connections[0], ConnectionHistoryService::originModelDimensions(), {}, {}, 4000), 4);
        extras.connections[0].values[QStringLiteral("plateT")] = 12.5;
        QCOMPARE(ConnectionHistoryService::recordVersion(extras, extras.connections[0], ConnectionHistoryService::originProposeLighter(), {}, {}, 5000), 5);

        // 5. Restaurar v1 cria v6 ("Restauração de v1") sem apagar v1..v5
        const auto restoredVer = ConnectionHistoryService::restoreVersion(extras, c1.id, 1, {}, 6000);
        QVERIFY(restoredVer.has_value());
        QCOMPARE(*restoredVer, 6);
        const auto *hist = ConnectionHistoryService::findHistory(extras, c1.id);
        QVERIFY(hist != nullptr);
        QCOMPARE(hist->versions.size(), 6);
        QCOMPARE(hist->versions.last().origin, QStringLiteral("Restauração de v1"));
        QCOMPARE(extras.connections[0].type, ProjectData::NodeConnection::kEndPlate);
        QVERIFY(std::abs(extras.connections[0].values.value(QStringLiteral("plateT")) - 16.0) < 1e-9);

        // 6. Excluir + desfazer exclusao mantem o historico intacto
        const auto removed = extras.connections.takeFirst();
        extras.noteConnectionRemoved(removed.id);
        QVERIFY(ConnectionHistoryService::findHistory(extras, removed.id) != nullptr);
        extras.connections.append(removed);
        QCOMPARE(ConnectionHistoryService::versionsOf(extras, extras.connections[0]).size(), 6);

        // 7. Replicar (E7): nova ligacao nasce na v1 com origem "Réplica de L-1"
        ProjectData::NodeConnection replica = extras.connections[0];
        replica.id = extras.allocateConnectionId();
        replica.nodeId = 20;
        replica.memberId = 48;
        extras.connections.append(replica);
        QCOMPARE(ConnectionHistoryService::recordVersion(extras, replica, ConnectionHistoryService::originReplica(c1.id), {}, {}, 7000), 1);
        const auto repVers = ConnectionHistoryService::versionsOf(extras, replica);
        QCOMPARE(repVers.size(), 1);
        QCOMPARE(repVers.first().origin, QStringLiteral("Réplica de L-%1").arg(c1.id));

        // 8. Lote "Usar dimensoes do modelo" (E7): cria 1 versao por ligacao afetada
        for (auto &conn : extras.connections) {
            conn.values[QStringLiteral("beamD")] = 350.0;
            ConnectionHistoryService::recordVersion(extras, conn, ConnectionHistoryService::originModelDimensions(), {}, {}, 8000);
        }
        QCOMPARE(ConnectionHistoryService::versionsOf(extras, extras.connections[0]).size(), 7);
        QCOMPARE(ConnectionHistoryService::versionsOf(extras, extras.connections[1]).size(), 2);

        // 9. Diff ignora chaves derivadas/visuais (E4) pela lista unica compartilhada com ConnectionStateService::fingerprint
        ProjectData::NodeConnection a = extras.connections[0];
        ProjectData::NodeConnection b = a;
        b.values[QStringLiteral("modifiedAt")] = 9999999.0;
        b.values[QStringLiteral("nmCount")] = 3.0;
        b.values[QStringLiteral("nm0")] = 14.0;
        b.values[QStringLiteral("ne0")] = 10.0;
        QVERIFY2(ConnectionHistoryService::diffParameters(a, b).isEmpty(), "Diff deve ignorar modifiedAt, nmCount, nm* e ne*");
        StateContext ctx;
        QCOMPARE(ConnectionStateService::fingerprint(a, ctx), ConnectionStateService::fingerprint(b, ctx));
        b.values[QStringLiteral("plateT")] = 22.0;
        const auto diffs = ConnectionHistoryService::diffParameters(a, b);
        QCOMPARE(diffs.size(), 1);
        QCOMPARE(diffs.first().key, QStringLiteral("plateT"));
        QVERIFY(diffs.first().numeric && std::abs(diffs.first().delta - 6.0) < 1e-9);

        // 10. Versao antiga incompativel com o modelo atual (E5) -> ⊘ "não verificável — versão incompatível com o modelo atual"
        const auto &v1 = ConnectionHistoryService::findHistory(extras, c1.id)->versions.first();
        // 10a. Barra removida do modelo
        const auto removedBarLookup = [](int) -> std::optional<ConnectionService::BeamInfo> { return std::nullopt; };
        const auto chkRemoved = ConnectionHistoryService::checkCompatibilityWithCurrentModel(v1, extras.connections[0], removedBarLookup);
        QVERIFY(!chkRemoved.compatible);
        QCOMPARE(chkRemoved.statusText, QStringLiteral("⊘ não verificável — versão incompatível com o modelo atual"));

        // 10b. No alterado
        ProjectData::NodeConnection movedNode = extras.connections[0];
        movedNode.nodeId = 99;
        const auto chkNode = ConnectionHistoryService::checkCompatibilityWithCurrentModel(v1, movedNode, {});
        QVERIFY(!chkNode.compatible);
        QCOMPARE(chkNode.statusText, QStringLiteral("⊘ não verificável — versão incompatível com o modelo atual"));

        // 10c. Perfil incompativel (perfil U em chapa de extremidade I/H)
        const auto incompatibleProfileLookup = [](int id) -> std::optional<ConnectionService::BeamInfo> {
            ConnectionService::BeamInfo info;
            info.name = (id == 14) ? QStringLiteral("U 254x22.8") : QStringLiteral("W250x73");
            info.family = (id == 14) ? QStringLiteral("U Laminado") : QStringLiteral("W Laminado");
            info.depth = 254.0;
            info.bf = 67.0;
            info.tf = 11.1;
            info.tw = 6.1;
            info.fy = 345.0;
            info.fu = 450.0;
            return info;
        };
        const auto chkProfile = ConnectionHistoryService::checkCompatibilityWithCurrentModel(v1, extras.connections[0], incompatibleProfileLookup);
        QVERIFY(!chkProfile.compatible);
        QCOMPARE(chkProfile.statusText, QStringLiteral("⊘ não verificável — versão incompatível com o modelo atual"));
    }

    // Parte 1 (C1, C2) e Fase 5 (5.3): gera os .dat de conferencia em build-dev/tmp/ usando os proprios servicos do programa
    // (DatModelIoService + ConnectionService::makeDefault), somente sob opcao explicita (STRUCTURA_GENERATE_TMP_DATS=1 — A4).
    void generateConferenceAndScaleDatsInBuildTmp()
    {
        if (qEnvironmentVariableIsEmpty("STRUCTURA_GENERATE_TMP_DATS")) {
            QSKIP("Defina STRUCTURA_GENERATE_TMP_DATS=1 para gerar os arquivos .dat em build-dev/tmp/");
        }
        const QDir rootDir(QStringLiteral(STRUCTURA_SOURCE_DIR));
        QDir tmpDir(rootDir.filePath(QStringLiteral("build-dev/tmp")));
        if (!tmpDir.exists()) {
            QVERIFY(rootDir.mkpath(QStringLiteral("build-dev/tmp")));
        }

        // C1: copia de docs/architecture/joint_engine/visual/ref_perfis_W.dat -> build-dev/tmp/ref_perfis_W_teste_c6.dat
        const QString refSrc = QDir(QStringLiteral(STRUCTURA_SOURCE_DIR)).filePath(QStringLiteral("docs/architecture/joint_engine/visual/ref_perfis_W.dat"));
        const QString c1Dst = tmpDir.filePath(QStringLiteral("ref_perfis_W_teste_c6.dat"));
        if (QFile::exists(refSrc)) {
            QFile::remove(c1Dst);
            QVERIFY(QFile::copy(refSrc, c1Dst));
        }

        auto writeGridModel = [&](const QString &filePath, int nx, int ny, int nz, int targetConnections) {
            MemoryGateway gw;
            QVector<ProjectData::MaterialInfo> mats;
            ProjectData::MaterialInfo steel;
            steel.uuid = QUuid::createUuid();
            steel.externalId = 1;
            steel.name = QStringLiteral("A572 Gr.50");
            steel.youngModulus = 2.0e11;
            steel.shearModulus = 7.7e10;
            steel.unitWeight = 78.5;
            steel.fy = 345.0;
            steel.fu = 450.0;
            mats.append(steel);

            QVector<ProjectData::SectionInfo> secs;
            ProjectData::SectionInfo secW;
            secW.uuid = QUuid::createUuid();
            secW.externalId = 1;
            secW.name = QStringLiteral("W310x38.7");
            secW.family = QStringLiteral("W Laminado");
            secW.area = 4.94e-3;
            secW.iz = 8.51e-5;
            secW.iy = 7.27e-6;
            secW.j = 1.27e-7;
            secW.geometry = {{QStringLiteral("d"), 310.0}, {QStringLiteral("bf"), 165.0}, {QStringLiteral("tw"), 5.8}, {QStringLiteral("tf"), 9.7}, {QStringLiteral("r"), 10.0}};
            secs.append(secW);

            QVector<ProjectData::NodeSupport> supports;
            QVector<ProjectData::NodalLoad> nodalLoads;
            QVector<ProjectData::MemberLoad> memberLoads;
            ProjectData::ProjectExtras extras;
            extras.design.defaultSteel = QStringLiteral("ASTM A572 Gr.50");
            extras.design.defaultSteelDeclared = true;
            extras.design.structuralSystem = 1;
            extras.design.bracingCondition = 1;

            ProjectData::LoadCase lc;
            lc.name = QStringLiteral("CP");
            lc.abbreviation = QStringLiteral("CP");
            lc.selfWeight = true;
            extras.loadCases.append(lc);
            ProjectData::LoadCombination comb;
            comb.name = QStringLiteral("ELU1");
            comb.factors.append({QStringLiteral("CP"), 1.4});
            extras.combinations.append(comb);

            // Cria grade de nos (nx x ny x (nz+1))
            QVector<QVector<QVector<QUuid>>> nodeUid(nx, QVector<QVector<QUuid>>(ny, QVector<QUuid>(nz + 1)));
            QVector<QVector<QVector<int>>> nodeExt(nx, QVector<QVector<int>>(ny, QVector<int>(nz + 1, 0)));
            int nextNodeId = 1;
            for (int iz = 0; iz <= nz; ++iz) {
                for (int iy = 0; iy < ny; ++iy) {
                    for (int ix = 0; ix < nx; ++ix) {
                        const int ext = nextNodeId++;
                        nodeExt[ix][iy][iz] = ext;
                        nodeUid[ix][iy][iz] = gw.addPointWithId(ix * 6.0, iy * 6.0, iz * 3.5, ext);
                        if (iz == 0) {
                            ProjectData::NodeSupport sup;
                            sup.nodeId = ext;
                            for (int d = 0; d < 6; ++d) {
                                sup.restraints[d] = true;
                            }
                            supports.append(sup);
                        }
                    }
                }
            }

            // Pilares verticais
            int nextBarId = 1;
            QHash<int, int> colAtNode;
            for (int iz = 0; iz < nz; ++iz) {
                for (int iy = 0; iy < ny; ++iy) {
                    for (int ix = 0; ix < nx; ++ix) {
                        const int bid = nextBarId++;
                        const QUuid bu = gw.addBar(nodeUid[ix][iy][iz], nodeUid[ix][iy][iz + 1], steel.uuid, secW.uuid);
                        gw.setBarExternalId(bu, bid);
                        colAtNode.insert(nodeExt[ix][iy][iz + 1], bid);
                    }
                }
            }

            ConnectionService::BeamInfo beamInfo;
            beamInfo.name = secW.name;
            beamInfo.family = secW.family;
            beamInfo.geometry = secW.geometry;
            beamInfo.depth = 310.0;
            beamInfo.bf = 165.0;
            beamInfo.tf = 9.7;
            beamInfo.tw = 5.8;
            beamInfo.fy = 345.0;
            beamInfo.fu = 450.0;

            auto addBeamAndConnections = [&](int nA, QUuid uA, int nB, QUuid uB) {
                const int bid = nextBarId++;
                const QUuid bu = gw.addBar(uA, uB, steel.uuid, secW.uuid);
                gw.setBarExternalId(bu, bid);
                ProjectData::MemberLoad ml;
                ml.memberId = bid;
                ml.system = QStringLiteral("GLOBAL");
                ml.qz = -15.0;
                ml.loadCase = QStringLiteral("CP");
                memberLoads.append(ml);
                for (int end = 0; end < 2; ++end) {
                    if (extras.connections.size() >= targetConnections) {
                        break;
                    }
                    const int nid = end == 0 ? nA : nB;
                    const int supBar = colAtNode.value(nid, 0);
                    if (supBar <= 0) {
                        continue;
                    }
                    const int type = (extras.connections.size() % 2 == 0) ? ProjectData::NodeConnection::kEndPlate : ProjectData::NodeConnection::kShearTab;
                    auto conn = ConnectionService::interactiveDefaults(type, beamInfo, 250.0, 400.0);
                    conn.id = extras.allocateConnectionId();
                    conn.nodeId = nid;
                    conn.memberId = bid;
                    conn.atEnd = (end == 1);
                    conn.values[QStringLiteral("supMember")] = static_cast<double>(supBar);
                    conn.values[QStringLiteral("supConfirmed")] = 1.0;
                    conn.values[QStringLiteral("supType")] = 1.0;
                    conn.values[QStringLiteral("supD")] = 310.0;
                    conn.values[QStringLiteral("supBf")] = 165.0;
                    conn.values[QStringLiteral("supTf")] = 9.7;
                    conn.values[QStringLiteral("supTw")] = 5.8;
                    conn.values[QStringLiteral("supR")] = 10.0;
                    conn.values[QStringLiteral("supFy")] = 345.0;
                    conn.values[QStringLiteral("supFu")] = 450.0;
                    extras.connections.append(conn);
                }
            };

            // Vigas em X e em Y
            for (int iz = 1; iz <= nz; ++iz) {
                for (int iy = 0; iy < ny; ++iy) {
                    for (int ix = 0; ix + 1 < nx; ++ix) {
                        addBeamAndConnections(nodeExt[ix][iy][iz], nodeUid[ix][iy][iz], nodeExt[ix + 1][iy][iz], nodeUid[ix + 1][iy][iz]);
                    }
                }
                for (int ix = 0; ix < nx; ++ix) {
                    for (int iy = 0; iy + 1 < ny; ++iy) {
                        addBeamAndConnections(nodeExt[ix][iy][iz], nodeUid[ix][iy][iz], nodeExt[ix][iy + 1][iz], nodeUid[ix][iy + 1][iz]);
                    }
                }
            }

            QCOMPARE(extras.connections.size(), targetConnections);
            DatModelIoService io(true);
            QString err;
            QVERIFY2(io.save(filePath, &gw, mats, secs, supports, nodalLoads, memberLoads, extras, &err), qPrintable(err));
        };

        // C2: lote_10_ligacoes.dat (12 ligacoes em portico 3x2x2)
        writeGridModel(tmpDir.filePath(QStringLiteral("lote_10_ligacoes.dat")), 3, 2, 2, 12);
        // Fase 5 (5.3): lote_1000_ligacoes.dat (1.000 ligacoes em portico 8x7x6)
        writeGridModel(tmpDir.filePath(QStringLiteral("lote_1000_ligacoes.dat")), 8, 7, 6, 1000);
    }

    // 1.4: amostra para conferir na tela as bases 4, 172 e 173 (rigidez Sj,ini, classe, requerido, ⁇). Duas arquivos em build-dev/tmp/ (somente sob STRUCTURA_GENERATE_TMP_DATS=1):
    //   bases_4_172_173_abd.dat (contraventamento DECLARADO como contraventado): 9 pilares de 4 m, W 310 x 38,7, um por tipologia e variacao:
    //     a = so compressao (PERM -500 kN), agregado informado (granito);   b = so compressao, sem agregado nem Ec;   d = com combinacao em tracao (ELU2 = PERM + 1,5 VENTO, liquido +350 kN).
    //   bases_4_172_173_c_sem_contraventamento.dat (contraventamento NAO DECLARADO no projeto): 3 pilares, so compressao, agregado informado.
    void generateBaseStiffnessSampleDatsInBuildTmp()
    {
        if (qEnvironmentVariableIsEmpty("STRUCTURA_GENERATE_TMP_DATS")) {
            QSKIP("Defina STRUCTURA_GENERATE_TMP_DATS=1 para gerar os arquivos .dat em build-dev/tmp/");
        }
        const QDir rootDir(QStringLiteral(STRUCTURA_SOURCE_DIR));
        QDir tmpDir(rootDir.filePath(QStringLiteral("build-dev/tmp")));
        if (!tmpDir.exists()) {
            QVERIFY(rootDir.mkpath(QStringLiteral("build-dev/tmp")));
        }
        struct Column {
            int type;
            char variant;   // 'a', 'b', 'c' (agregado informado, usado no arquivo sem contraventamento) ou 'd'
        };
        auto write = [&](const QString &filePath, const QVector<Column> &columns, int bracing) {
            MemoryGateway gw;
            QVector<ProjectData::MaterialInfo> mats;
            ProjectData::MaterialInfo steel;
            steel.uuid = QUuid::createUuid();
            steel.externalId = 1;
            steel.name = QStringLiteral("A572 Gr.50");
            steel.youngModulus = 2.0e11;
            steel.shearModulus = 7.7e10;
            steel.unitWeight = 78.5;
            steel.fy = 345.0;
            steel.fu = 450.0;
            mats.append(steel);
            QVector<ProjectData::SectionInfo> secs;
            ProjectData::SectionInfo secW;
            secW.uuid = QUuid::createUuid();
            secW.externalId = 1;
            secW.name = QStringLiteral("W310x38.7");
            secW.family = QStringLiteral("W Laminado");
            secW.area = 4.94e-3;
            secW.iz = 8.581e-5;   // eixo forte = eixo de Mx do modelo
            secW.iy = 7.27e-6;
            secW.j = 1.27e-7;
            secW.geometry = {{QStringLiteral("d"), 310.0}, {QStringLiteral("bf"), 165.0}, {QStringLiteral("tw"), 5.8}, {QStringLiteral("tf"), 9.7}, {QStringLiteral("r"), 10.0}};
            secs.append(secW);
            QVector<ProjectData::NodeSupport> supports;
            QVector<ProjectData::NodalLoad> nodalLoads;
            QVector<ProjectData::MemberLoad> memberLoads;
            ProjectData::ProjectExtras extras;
            extras.design.defaultSteel = QStringLiteral("ASTM A572 Gr.50");
            extras.design.defaultSteelDeclared = true;
            extras.design.structuralSystem = 1;
            extras.design.bracingCondition = bracing;
            ProjectData::LoadCase perm;
            perm.name = QStringLiteral("PERM");
            perm.abbreviation = QStringLiteral("PERM");
            ProjectData::LoadCase wind;
            wind.name = QStringLiteral("VENTO");
            wind.abbreviation = QStringLiteral("VENTO");
            extras.loadCases.append(perm);
            extras.loadCases.append(wind);
            ProjectData::LoadCombination elu1;
            elu1.name = QStringLiteral("ELU1");
            elu1.factors.append({QStringLiteral("PERM"), 1.4});
            ProjectData::LoadCombination elu2;
            elu2.name = QStringLiteral("ELU2");
            elu2.factors.append({QStringLiteral("PERM"), 1.0});
            elu2.factors.append({QStringLiteral("VENTO"), 1.5});
            extras.combinations.append(elu1);
            extras.combinations.append(elu2);

            ConnectionService::BeamInfo column;
            column.name = secW.name;
            column.family = secW.family;
            column.geometry = secW.geometry;
            column.depth = 310.0;
            column.bf = 165.0;
            column.tf = 9.7;
            column.tw = 5.8;
            column.fy = 345.0;
            column.fu = 450.0;
            int nodeId = 1;
            int barId = 1;
            for (int i = 0; i < columns.size(); ++i) {
                const Column &col = columns.at(i);
                const int baseExt = nodeId++;
                const int topExt = nodeId++;
                const QUuid baseUid = gw.addPointWithId(i * 4.0, 0.0, 0.0, baseExt);
                const QUuid topUid = gw.addPointWithId(i * 4.0, 0.0, 4.0, topExt);
                const int bid = barId++;
                const QUuid bu = gw.addBar(baseUid, topUid, steel.uuid, secW.uuid);
                gw.setBarExternalId(bu, bid);
                ProjectData::NodeSupport sup;
                sup.nodeId = baseExt;
                for (int d = 0; d < 6; ++d) {
                    sup.restraints[d] = true;
                }
                supports.append(sup);
                ProjectData::NodalLoad down;
                down.nodeId = topExt;
                down.loadCase = QStringLiteral("PERM");
                down.fz = col.variant == 'd' ? -100.0e3 : -500.0e3;
                nodalLoads.append(down);
                if (col.variant == 'd') {
                    ProjectData::NodalLoad up;
                    up.nodeId = topExt;
                    up.loadCase = QStringLiteral("VENTO");
                    up.fz = 300.0e3;
                    nodalLoads.append(up);
                }
                auto conn = ConnectionService::makeDefault(col.type, column, 250.0, 400.0);
                conn.id = extras.allocateConnectionId();
                conn.nodeId = baseExt;
                conn.memberId = bid;
                conn.atEnd = false;
                conn.values[QStringLiteral("concAgg")] = col.variant == 'b' ? 0.0 : 1.0;   // 1 = granito/gnaisse (alphaE 1,0); b = nao informado
                extras.connections.append(conn);
            }
            DatModelIoService io(true);
            QString err;
            QVERIFY2(io.save(filePath, &gw, mats, secs, supports, nodalLoads, memberLoads, extras, &err), qPrintable(err));
        };
        QVector<Column> abd;
        for (const int type : {4, 172, 173}) {
            for (const char v : {'a', 'b', 'd'}) {
                abd.append({type, v});
            }
        }
        write(tmpDir.filePath(QStringLiteral("bases_4_172_173_abd.dat")), abd, 1);
        write(tmpDir.filePath(QStringLiteral("bases_4_172_173_c_sem_contraventamento.dat")), {{4, 'c'}, {172, 'c'}, {173, 'c'}}, 0);
    }

    // B3: abrir e verificar um .dat que grava supMember SEM supType nao pode preencher supType/supD/... sozinho
    // nem alterar qualquer chave da ligacao (applyModelDimensions so roda em acoes explicitas do usuario).
    void b3_openingAndVerifyingDatWithSupMemberWithoutSupTypeNeverMutatesKeys()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("old_sup_no_type.dat"));
        const QString refPath = QStringLiteral(STRUCTURA_SOURCE_DIR "/docs/architecture/joint_engine/visual/ref_perfis_W.dat");
        if (!QFileInfo::exists(refPath)) {
            QSKIP("ref_perfis_W.dat ausente");
        }
        DatModelIoService io(true);
        MemoryGateway gwLoaded;
        Loaded loaded;
        QString err;
        QStringList warn;
        QVERIFY2(io.load(refPath, &gwLoaded, loaded.materials, loaded.sections, loaded.supports, loaded.nodal, loaded.member, loaded.extras, loaded.lastMaterial, loaded.lastSection, &err, &warn), qPrintable(err));

        ProjectData::NodeConnection oldConn = loaded.extras.connections.first();
        oldConn.id = 9;
        oldConn.type = ProjectData::NodeConnection::kEndPlate;
        oldConn.values[QStringLiteral("supMember")] = 18.0;
        oldConn.values.remove(QStringLiteral("supType"));
        oldConn.values.remove(QStringLiteral("supD"));
        oldConn.values.remove(QStringLiteral("supBf"));
        oldConn.values.remove(QStringLiteral("supTf"));
        oldConn.values.remove(QStringLiteral("supTw"));
        loaded.extras.connections = {oldConn};

        QVERIFY2(io.save(path, &gwLoaded, loaded.materials, loaded.sections, loaded.supports, loaded.nodal, loaded.member, loaded.extras, &err), qPrintable(err));

        // Reabre o .dat e roda verificacoes (somente leitura)
        MemoryGateway gwReopened;
        Loaded reopened;
        QVERIFY2(io.load(path, &gwReopened, reopened.materials, reopened.sections, reopened.supports, reopened.nodal, reopened.member, reopened.extras, reopened.lastMaterial, reopened.lastSection, &err, &warn), qPrintable(err));
        QCOMPARE(reopened.extras.connections.size(), 1);
        const ProjectData::NodeConnection &c = reopened.extras.connections.first();
        const auto keysBefore = c.values;
        QVERIFY(!c.values.contains(QStringLiteral("supType")));
        QVERIFY(!c.values.contains(QStringLiteral("supD")));
        QCOMPARE(c.values.value(QStringLiteral("supMember")), 18.0);

        auto lookup = [&](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            for (const auto &bar : gwReopened.bars()) {
                if (bar.externalId != memberId) continue;
                for (const auto &sec : reopened.sections) {
                    if (sec.uuid == bar.sectionId) {
                        ConnectionService::BeamInfo info;
                        info.name = sec.name; info.family = sec.family; info.geometry = sec.geometry;
                        info.depth = sec.geometry.value(QStringLiteral("d"), 0.0);
                        info.bf = sec.geometry.value(QStringLiteral("bf"), 0.0);
                        info.tw = sec.geometry.value(QStringLiteral("tw"), 0.0);
                        info.tf = sec.geometry.value(QStringLiteral("tf"), 0.0);
                        info.fy = 345.0; info.fu = 450.0;
                        return info;
                    }
                }
            }
            return std::nullopt;
        };

        ConnectionService::Forces f; f.shear = 20.0e3; f.moment = 20.0e6;
        const auto ev = ConnectionService::evaluate(c, f, lookup);
        QVERIFY(ev.incomplete());   // nao presumiu nem preencheu supType sozinho
        const auto divs = ConnectionService::modelDivergences(c, lookup);
        Q_UNUSED(divs);
        StateInputs stIn;
        stIn.context.lookup = lookup;
        stIn.forces = f;
        stIn.withMechanical = false;
        const auto st = ConnectionStateService::compute(c, stIn);
        QCOMPARE(st.resistance, ResistanceStatus::Unverifiable);

        // Nenhuma chave alterada ou criada pela abertura/verificacao
        QCOMPARE(c.values, keysBefore);
        QVERIFY(!c.values.contains(QStringLiteral("supType")));
        QVERIFY(!c.values.contains(QStringLiteral("supD")));
    }
};

QTEST_APPLESS_MAIN(TestDatPreservation)
#include "TestDatPreservation.moc"
