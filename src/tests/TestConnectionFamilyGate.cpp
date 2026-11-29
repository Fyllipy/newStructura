// F6 (auditoria de UI/UX): perfil que nao e I/H era tratado como I/H porque o criterio era a presenca das chaves tf e tw na geometria (U, caixao, T e duplo U
// tambem as tem). A FAMILIA da secao no modelo decide, e o resultado e NAO VERIFICAVEL com a causa. Inclui o caso de referencia com perfis W, cujas dimensoes das
// ligacoes sao GERADAS a partir do modelo (nao copiadas dos valores gravados).
#include "app/ISceneModelGateway.h"
#include "app/services/ConnectionService.h"
#include "app/services/DatModelIoService.h"
#include "design/Connections.h"

#include <QApplication>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>
#include <deque>
#include <type_traits>
#include <utility>

using namespace Structura::App::Services;
using Structura::App::ProjectData::NodeConnection;
using SC = ConnectionService::SectionClass;
namespace D = Structura::Design::Connections;

namespace {

// deteccao: o ponto de entrada compila SEM o MemberLookup? (0 = evaluate, 1 = evaluateExactGated, 2 = applyGates)
template <class S, int Which, class = void>
struct NoLookupCompiles : std::false_type {};
template <class S>
struct NoLookupCompiles<S, 0, std::void_t<decltype(S::evaluate(std::declval<const NodeConnection &>(), std::declval<const typename S::Forces &>()))>> : std::true_type {};
template <class S>
struct NoLookupCompiles<S, 1, std::void_t<decltype(S::evaluateExactGated(std::declval<const NodeConnection &>(), std::declval<const typename S::Forces &>()))>> : std::true_type {};
template <class S>
struct NoLookupCompiles<S, 2, std::void_t<decltype(S::applyGates(std::declval<const NodeConnection &>(), std::declval<typename S::Evaluation>()))>> : std::true_type {};

class MemoryGateway : public Structura::App::ISceneModelGateway
{
public:
    std::vector<Structura::App::SceneNodeInfo> nodeInfos() const override
    {
        std::vector<Structura::App::SceneNodeInfo> result;
        for (const auto &node : m_nodes) {
            Structura::App::SceneNodeInfo info;
            info.id = node.id();
            info.externalId = node.externalId();
            info.x = node.x();
            info.y = node.y();
            info.z = node.z();
            result.push_back(info);
        }
        return result;
    }
    std::vector<Structura::App::SceneBarInfo> bars() const override { return m_bars; }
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
        Structura::App::SceneBarInfo info;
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
    std::vector<Structura::App::SceneBarInfo> m_bars;
};

ConnectionService::BeamInfo beamOf(const QString &family, const QMap<QString, double> &geometry)
{
    ConnectionService::BeamInfo b;
    b.name = family;
    b.family = family;
    b.geometry = geometry;
    b.depth = geometry.value(QStringLiteral("d"));
    b.bf = geometry.value(QStringLiteral("bf"));
    b.tf = geometry.value(QStringLiteral("tf"));
    b.tw = geometry.value(QStringLiteral("tw"));
    b.area = 4900.0;
    b.fy = 345.0;
    b.fu = 450.0;
    return b;
}

const QMap<QString, double> kW {{"d", 310}, {"bf", 165}, {"tw", 5.8}, {"tf", 9.7}, {"r", 10}};
const QMap<QString, double> kU {{"d", 203}, {"bf", 57}, {"tw", 5.6}, {"tf", 9.5}};

/// Ligacao do tipo dado com as dimensoes DA SECAO (nunca valores soltos), no no 10, viga 14.
NodeConnection connectionFor(int type, const ConnectionService::BeamInfo &beam)
{
    NodeConnection c = ConnectionService::makeDefault(type, beam, 250.0, 400.0);
    c.id = 1;
    c.nodeId = 10;
    c.memberId = 14;
    return c;
}

/// Vincula a barra de apoio copiando as dimensoes da SECAO dela (como faz attachConnectionToSupport).
void linkSupport(NodeConnection &c, int memberId, const ConnectionService::BeamInfo &support, double supType)
{
    const auto &g = support.geometry;
    c.values["supMember"] = memberId;
    c.values["supD"] = g.value(QStringLiteral("d"));
    c.values["supBf"] = g.value(QStringLiteral("bf"));
    c.values["supTf"] = g.value(QStringLiteral("tf"));
    c.values["supTw"] = g.value(QStringLiteral("tw"));
    c.values["supR"] = g.value(QStringLiteral("r"), 0.0);
    c.values["supFy"] = support.fy;
    c.values["supFu"] = support.fu;
    c.values["supType"] = supType;
    c.values["supEnd"] = 1.0;
}

ConnectionService::MemberLookup lookupOf(const QMap<int, ConnectionService::BeamInfo> &members)
{
    return [members](int id) -> std::optional<ConnectionService::BeamInfo> {
        const auto it = members.constFind(id);
        return it == members.constEnd() ? std::nullopt : std::optional<ConnectionService::BeamInfo>(it.value());
    };
}

bool blockedBy(const ConnectionService::Evaluation &e, const QString &text)
{
    return e.incomplete() && e.problems().join(QLatin1Char(' ')).contains(text);
}

} // namespace

// Projeto .dat carregado em memoria (para os casos de referencia COMMITADOS), com o contexto do modelo que a ligacao enxerga
namespace {
struct LoadedDat {
    MemoryGateway gateway;
    QVector<Structura::App::ProjectData::MaterialInfo> materials;
    QVector<Structura::App::ProjectData::SectionInfo> sections;
    QVector<Structura::App::ProjectData::NodeSupport> supports;
    QVector<Structura::App::ProjectData::NodalLoad> nodal;
    QVector<Structura::App::ProjectData::MemberLoad> member;
    Structura::App::ProjectData::ProjectExtras extras;
    QString error;

    bool load(const QString &path)
    {
        QUuid lastMaterial, lastSection;
        QStringList warnings;
        Structura::App::Services::DatModelIoService service(true);
        return service.load(path, &gateway, materials, sections, supports, nodal, member, extras, lastMaterial, lastSection, &error, &warnings);
    }

    ConnectionService::MemberLookup lookup() const
    {
        return [this](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            for (const auto &bar : gateway.bars()) {
                if (bar.externalId != memberId) {
                    continue;
                }
                for (const auto &section : sections) {
                    if (section.uuid == bar.sectionId) {
                        ConnectionService::BeamInfo info;
                        info.name = section.name;
                        info.family = section.family;
                        info.geometry = section.geometry;
                        return info;
                    }
                }
            }
            return std::nullopt;
        };
    }
};

ConnectionService::Forces referenceForces()
{
    ConnectionService::Forces forces;
    forces.shear = 20.0e3;      // V = 20 kN
    forces.moment = 20.0e6;     // M = 20 kN.m (mesmos esforcos de referencia da StructuraDatAudit)
    return forces;
}
} // namespace

class TestConnectionFamilyGate : public QObject
{
    Q_OBJECT
private slots:
    // ------------------------------------------------------------------------------------------------------------ classificacao pela FAMILIA
    void familyDecidesNotThePresenceOfTfAndTw()
    {
        QCOMPARE(ConnectionService::sectionClass(QStringLiteral("W Laminado"), kW), SC::IHSymmetric);
        QCOMPARE(ConnectionService::sectionClass(QStringLiteral("I Laminado"), kW), SC::IRolled);   // sem flange_angle_deg: o campo nao decide
        QCOMPARE(ConnectionService::sectionClass(QStringLiteral("I Alma Variavel"), {{"d1", 300}, {"d2", 500}, {"bf", 200}, {"tw", 6.3}, {"tf", 12.5}}), SC::IVariableWeb);
        // I soldado: simetrico (bfi/tfi ausentes, 0 ou iguais) x monossimetrico
        QCOMPARE(ConnectionService::sectionClass(QStringLiteral("I Soldado"), {{"d", 400}, {"bf", 200}, {"tw", 6.3}, {"tf", 12.5}}), SC::IHSymmetric);
        QCOMPARE(ConnectionService::sectionClass(QStringLiteral("I Soldado"), {{"d", 400}, {"bf", 200}, {"tw", 6.3}, {"tf", 12.5}, {"bfi", 0}, {"tfi", 0}}), SC::IHSymmetric);
        QCOMPARE(ConnectionService::sectionClass(QStringLiteral("I Soldado"), {{"d", 400}, {"bf", 200}, {"tw", 6.3}, {"tf", 12.5}, {"bfi", 200}, {"tfi", 12.5}}), SC::IHSymmetric);
        QCOMPARE(ConnectionService::sectionClass(QStringLiteral("I Soldado"), {{"d", 400}, {"bf", 200}, {"tw", 6.3}, {"tf", 12.5}, {"bfi", 150}, {"tfi", 12.5}}), SC::IMonosymmetric);
        QCOMPARE(ConnectionService::sectionClass(QStringLiteral("I Soldado"), {{"d", 400}, {"bf", 200}, {"tw", 6.3}, {"tf", 12.5}, {"bfi", 200}, {"tfi", 16}}), SC::IMonosymmetric);
        QCOMPARE(ConnectionService::sectionClass(QStringLiteral("U Laminado"), kU), SC::Channel);
        QCOMPARE(ConnectionService::sectionClass(QStringLiteral("U Inclinado Laminado"), kU), SC::Channel);
        // todas estas TEM tf e tw e eram aceitas como I/H
        for (const char *family : {"Caixao Soldado", "T Laminado", "Duplo U Costas", "Duplo U Face a Face"}) {
            QCOMPARE(ConnectionService::sectionClass(QString::fromLatin1(family), kW), SC::Other);
        }
        QCOMPARE(ConnectionService::sectionClass(QString(), kW), SC::Unknown);   // so propriedades, sem familia
    }

    // ------------------------------------------------------------------------------------------------------------ matriz por tipologia
    void typologyMatrixIsExplicit()
    {
        using PU = ConnectionService::ProfileUse;
        for (const int type : {NodeConnection::kShearTab, NodeConnection::kDoubleAngle, 101, 103, 106, 111, 116, 107, 108, 152}) {
            QCOMPARE(ConnectionService::beamProfileUse(type), PU::WebOnly);
        }
        for (const int type : {NodeConnection::kEndPlate, NodeConnection::kSplice, NodeConnection::kBasePlate, 143, 144, 145, 146, 147, 135, 148, 136, 131, 161, 165, 172, 173}) {
            QCOMPARE(ConnectionService::beamProfileUse(type), PU::Flanged);
        }
        // linhas ainda nao confirmadas: comportamento INALTERADO (nao dependem de I/H)
        for (const int type : {NodeConnection::kGusset, NodeConnection::kTubular, NodeConnection::kColdFormed, 121, 125, 181, 186, 132, 133, 137}) {
            QCOMPARE(ConnectionService::beamProfileUse(type), PU::Any);
        }
    }

    // ------------------------------------------------------------------------------------------------------------ bloqueio da viga
    void nonIHBeamBlocksTypologiesThatUseFlangesAndWeb()
    {
        for (const char *family : {"U Laminado", "Caixao Soldado", "T Laminado", "Duplo U Costas", "Duplo U Face a Face"}) {
            const auto beam = beamOf(QString::fromLatin1(family), family == std::string("U Laminado") ? kU : kW);
            const auto lookup = lookupOf({{14, beam}});
            for (const int type : {NodeConnection::kEndPlate, 143, 147, 135}) {
                NodeConnection c = connectionFor(type, beamOf(QStringLiteral("W Laminado"), kW));   // dimensoes ja geradas; a familia vem do MODELO
                const auto e = ConnectionService::evaluate(c, {}, lookup);
                QVERIFY2(blockedBy(e, QStringLiteral("exclusiva de perfil I/H")), qPrintable(QStringLiteral("%1 tipo %2").arg(QString::fromLatin1(family)).arg(type)));
                QVERIFY(e.maxRatio >= D::kUnverifiableEtaFloor);
            }
        }
    }

    void iRolledIsAcceptedByWebOnlyAndUnverifiableWhereFlangesMatter()
    {
        const auto beam = beamOf(QStringLiteral("I Laminado"), {{"d", 203}, {"bf", 101}, {"tw", 5.8}, {"tf", 10.8}});
        const auto lookup = lookupOf({{14, beam}});
        QVERIFY(ConnectionService::contextViolations(connectionFor(NodeConnection::kShearTab, beam), lookup).isEmpty());
        QVERIFY(ConnectionService::contextViolations(connectionFor(101, beam), lookup).isEmpty());
        const auto flanged = ConnectionService::evaluate(connectionFor(NodeConnection::kEndPlate, beam), {}, lookup);
        QVERIFY(blockedBy(flanged, QStringLiteral("perfil I laminado ainda não é verificável")));
    }

    void variableWebAndMonosymmetricAreRefusedEverywhereThatUsesIH()
    {
        const auto variable = beamOf(QStringLiteral("I Alma Variavel"), {{"d1", 300}, {"d2", 500}, {"bf", 200}, {"tw", 6.3}, {"tf", 12.5}});
        const auto mono = beamOf(QStringLiteral("I Soldado"), {{"d", 400}, {"bf", 200}, {"tw", 6.3}, {"tf", 12.5}, {"bfi", 150}, {"tfi", 12.5}});
        for (const auto &beam : {variable, mono}) {
            for (const int type : {NodeConnection::kShearTab, NodeConnection::kEndPlate, 143, 101, 107}) {
                QVERIFY2(!ConnectionService::contextViolations(connectionFor(type, beamOf(QStringLiteral("W Laminado"), kW)), lookupOf({{14, beam}})).isEmpty(), qPrintable(QString::number(type)));
            }
        }
    }

    void tipology131AcceptsChannelButTheOtherSplicesDoNot()
    {
        const auto lookup = lookupOf({{14, beamOf(QStringLiteral("U Laminado"), kU)}});
        QVERIFY(ConnectionService::contextViolations(connectionFor(131, beamOf(QStringLiteral("U Laminado"), kU)), lookup).isEmpty());
        QVERIFY(!ConnectionService::contextViolations(connectionFor(136, beamOf(QStringLiteral("W Laminado"), kW)), lookup).isEmpty());
        QVERIFY(!ConnectionService::contextViolations(connectionFor(NodeConnection::kSplice, beamOf(QStringLiteral("W Laminado"), kW)), lookup).isEmpty());
    }

    void channelBeamInWebConnectionsReportsTheShearCenterEccentricity()
    {
        // e0 = 3 b^2 tf / (h tw + 6 b tf), b = bf - tw/2, h = d - tf (recalculado aqui de forma independente)
        const double b = 57.0 - 5.6 / 2.0, h = 203.0 - 9.5;
        const double expected = 3.0 * b * b * 9.5 / (h * 5.6 + 6.0 * b * 9.5);
        QVERIFY(std::abs(ConnectionService::channelShearCenterOffset(kU) - expected) < 1e-9);
        for (const int type : {NodeConnection::kShearTab, NodeConnection::kDoubleAngle, 101, 107}) {
            const auto beam = beamOf(QStringLiteral("U Laminado"), kU);
            const auto e = ConnectionService::evaluate(connectionFor(type, beam), {}, lookupOf({{14, beam}}));
            QVERIFY2(blockedBy(e, QStringLiteral("centro de cisalhamento")), qPrintable(QString::number(type)));
            const QString text = e.problems().join(QLatin1Char(' '));
            QVERIFY(text.contains(QString::number(expected, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(','))));
            // texto neutro: nao afirma quem resiste a torcao nem que ha regra pendente
            QVERIFY2(text.contains(QStringLiteral("a carga não passa pelo centro de cisalhamento")), qPrintable(text));
            QVERIFY2(text.contains(QStringLiteral("da linha média da alma")), qPrintable(text));
            QVERIFY2(text.contains(QStringLiteral("a torção na viga e na ligação não é verificada")), qPrintable(text));
            QVERIFY2(!text.contains(QStringLiteral("deve transmitir")) && !text.contains(QStringLiteral("ao apoio")) && !text.contains(QStringLiteral("pendente")), qPrintable(text));
        }
    }

    void typologiesThatDoNotDependOnIHAreUnchanged()
    {
        const auto lookup = lookupOf({{14, beamOf(QStringLiteral("U Laminado"), kU)}});
        for (const int type : {NodeConnection::kGusset, NodeConnection::kTubular, NodeConnection::kColdFormed, 121, 181, 132}) {
            NodeConnection c = connectionFor(type, beamOf(QStringLiteral("W Laminado"), kW));
            // F6 (familia do perfil): nada muda para estas tipologias. A divergencia de DIMENSOES com o modelo (decisao 5) e outra regra, testada em TestConnectionUiDefects.
            QVERIFY2(ConnectionService::profileViolations(c, lookup).isEmpty(), qPrintable(QString::number(type)));
        }
    }

    // A: o MemberLookup e obrigatorio; quem calcula sem modelo (calculadora avulsa) declara isso com `ConnectionService::withoutModel()`
    void theMemberLookupIsMandatoryInEveryGatedEntryPoint()
    {
        constexpr bool evaluateOk = NoLookupCompiles<ConnectionService, 0>::value;
        constexpr bool exactOk = NoLookupCompiles<ConnectionService, 1>::value;
        constexpr bool gatesOk = NoLookupCompiles<ConnectionService, 2>::value;
        QVERIFY2(!evaluateOk, "evaluate(c, forces) sem lookup ainda compila");
        QVERIFY2(!exactOk, "evaluateExactGated(c, forces) sem lookup ainda compila");
        QVERIFY2(!gatesOk, "applyGates(c, evaluation) sem lookup ainda compila");
    }

    void withoutModelIsAnExplicitDeclarationAndAppliesNoContextGate()
    {
        const auto uBeam = beamOf(QStringLiteral("U Laminado"), kU);
        const NodeConnection flanged = connectionFor(NodeConnection::kEndPlate, uBeam);
        QVERIFY(!ConnectionService::withoutModel());   // lookup vazio = nenhuma barra conhecida
        // com modelo (viga U): bloqueada; sem modelo (declarado): nenhum bloqueio de contexto
        QVERIFY(blockedBy(ConnectionService::evaluate(flanged, {}, lookupOf({{14, uBeam}})), QStringLiteral("não é aceito")) || !ConnectionService::contextViolations(flanged, lookupOf({{14, uBeam}})).isEmpty());
        QVERIFY(ConnectionService::contextViolations(flanged, ConnectionService::withoutModel()).isEmpty());
    }

    void withoutLookupNothingIsAssumed()
    {
        QVERIFY(ConnectionService::contextViolations(connectionFor(NodeConnection::kEndPlate, beamOf(QStringLiteral("W Laminado"), kW)), {}).isEmpty());
    }

    // B: com o modelo presente, viga ou apoio vinculado que nao existem nele = NAO VERIFICAVEL ("barra X nao encontrada no modelo")
    void aMemberMissingFromThePresentModelIsNotVerifiable()
    {
        const auto w = beamOf(QStringLiteral("W Laminado"), kW);
        for (const int type : {NodeConnection::kEndPlate, NodeConnection::kShearTab, NodeConnection::kGusset, NodeConnection::kTubular}) {
            const NodeConnection c = connectionFor(type, w);
            const QStringList missing = ConnectionService::contextViolations(c, lookupOf({}));   // modelo presente, sem a barra 14
            QVERIFY2(missing.join(QLatin1Char(' ')).contains(QStringLiteral("barra 14 não encontrada no modelo")), qPrintable(QString::number(type)));
            QVERIFY(blockedBy(ConnectionService::evaluate(c, {}, lookupOf({})), QStringLiteral("barra 14 não encontrada no modelo")));
            QVERIFY(ConnectionService::contextViolations(c, ConnectionService::withoutModel()).isEmpty());   // sem modelo: nada e presumido
        }
        // apoio vinculado inexistente
        NodeConnection c = connectionFor(NodeConnection::kEndPlate, w);
        c.values[QStringLiteral("supMember")] = 18.0;
        const QStringList support = ConnectionService::contextViolations(c, lookupOf({{14, w}}));
        QVERIFY2(support.join(QLatin1Char(' ')).contains(QStringLiteral("barra 18 não encontrada no modelo")), qPrintable(support.join(QLatin1Char('|'))));
        QVERIFY(!support.join(QLatin1Char(' ')).contains(QStringLiteral("barra 14")));
        // ambas presentes: sem aviso de presenca
        QVERIFY(!ConnectionService::contextViolations(c, lookupOf({{14, w}, {18, w}})).join(QLatin1Char(' ')).contains(QStringLiteral("não encontrada")));
    }

    // ------------------------------------------------------------------------------------------------------------ apoio vinculado
    void linkedNonIHSupportIsNotVerifiableEvenWithSupTypeFilled()
    {
        const auto w = beamOf(QStringLiteral("W Laminado"), kW);
        for (const char *family : {"U Laminado", "Caixao Soldado", "T Laminado", "Duplo U Costas"}) {
            const auto support = beamOf(QString::fromLatin1(family), kU);
            NodeConnection c = connectionFor(NodeConnection::kEndPlate, w);
            linkSupport(c, 18, support, 1.0);   // o criterio antigo (tf e tw presentes) preenchia supType = 1 para o U
            const auto e = ConnectionService::evaluate(c, {}, lookupOf({{14, w}, {18, support}}));
            QVERIFY2(blockedBy(e, QStringLiteral("não é perfil I/H")), family);
        }
        // geometria MANUAL so vale sem barra vinculada: sem supMember nao ha o que decidir pela familia
        NodeConnection manual = connectionFor(NodeConnection::kEndPlate, w);
        QVERIFY(ConnectionService::contextViolations(manual, lookupOf({{14, w}, {18, beamOf(QStringLiteral("U Laminado"), kU)}})).isEmpty());
        // I laminado como apoio: so na face da alma
        const auto rolled = beamOf(QStringLiteral("I Laminado"), {{"d", 203}, {"bf", 101}, {"tw", 5.8}, {"tf", 10.8}});
        NodeConnection onWeb = connectionFor(NodeConnection::kShearTab, w);
        linkSupport(onWeb, 18, rolled, 2.0);
        QVERIFY(ConnectionService::contextViolations(onWeb, lookupOf({{14, w}, {18, rolled}})).isEmpty());
        NodeConnection onFlange = connectionFor(NodeConnection::kShearTab, w);
        linkSupport(onFlange, 18, rolled, 1.0);
        QVERIFY(!ConnectionService::contextViolations(onFlange, lookupOf({{14, w}, {18, rolled}})).isEmpty());
    }

    // ------------------------------------------------------------------------------------------------------------ D: casos de referencia COMMITADOS (regressao)
    // ref_perfis_W.dat: 2 ligacoes APROVADAS (razoes 0,892 e 0,857) com V = 20 kN e M = 20 kN.m; os inc6 com perfis U: NAO VERIFICAVEIS.
    void committedWReferenceFileStaysApproved()
    {
        const QString path = QStringLiteral(STRUCTURA_SOURCE_DIR "/docs/architecture/joint_engine/visual/ref_perfis_W.dat");
        QVERIFY2(QFileInfo::exists(path), "o caso de referencia W deve existir no repositorio");
        LoadedDat dat;
        QVERIFY2(dat.load(path), qPrintable(dat.error));
        QCOMPARE(dat.extras.connections.size(), 2);
        const auto lookup = dat.lookup();
        const QMap<int, double> expectedRatio {{1, 0.891892}, {2, 0.857143}};
        for (const auto &c : dat.extras.connections) {
            QVERIFY2(ConnectionService::modelDivergences(c, lookup).isEmpty(), qPrintable(QString::number(c.id)));
            QVERIFY2(ConnectionService::domainViolations(c).isEmpty(), qPrintable(QString::number(c.id)));
            QVERIFY2(ConnectionService::contextViolations(c, lookup).isEmpty(), qPrintable(QString::number(c.id)));
            const auto e = ConnectionService::evaluateExactGated(c, referenceForces(), lookup);
            QVERIFY2(e.summary().status == D::Summary::Approved, qPrintable(QString::number(c.id)));
            QCOMPARE(e.summary().failed, 0);
            QCOMPARE(e.summary().unverifiable, 0);
            QVERIFY2(expectedRatio.contains(c.id), qPrintable(QString::number(c.id)));
            QVERIFY2(std::abs(e.maxRatio - expectedRatio.value(c.id)) < 5e-4, qPrintable(QString::number(e.maxRatio)));
        }
    }

    void committedChannelProjectsStayNotVerifiable()
    {
        for (const char *name : {"inc6_t143_projeto.dat", "inc6_t147_projeto.dat"}) {
            const QString path = QStringLiteral(STRUCTURA_SOURCE_DIR "/docs/architecture/joint_engine/visual/") + QLatin1String(name);
            QVERIFY2(QFileInfo::exists(path), name);
            LoadedDat dat;
            QVERIFY2(dat.load(path), qPrintable(dat.error));
            QVERIFY2(!dat.extras.connections.isEmpty(), name);
            const auto lookup = dat.lookup();
            for (const auto &c : dat.extras.connections) {
                const auto e = ConnectionService::evaluateExactGated(c, referenceForces(), lookup);
                QVERIFY2(e.summary().status != D::Summary::Approved, name);
                QVERIFY2(e.summary().unverifiable > 0, name);
                QVERIFY2(e.maxRatio >= D::kUnverifiableEtaFloor, name);   // nenhum numero de razao sai de uma ligacao bloqueada
            }
        }
    }

    // ------------------------------------------------------------------------------------------------------------ caso de referencia com perfis W
    void wReferenceCaseIsGeneratedFromTheModel()
    {
        const QString path = QStringLiteral(STRUCTURA_SOURCE_DIR "/docs/architecture/joint_engine/visual/inc6_t147_projeto.dat");
        if (!QFileInfo::exists(path)) {
            QSKIP("projeto de evidencia ausente");
        }
        MemoryGateway gateway;
        QVector<Structura::App::ProjectData::MaterialInfo> materials;
        QVector<Structura::App::ProjectData::SectionInfo> sections;
        QVector<Structura::App::ProjectData::NodeSupport> supports;
        QVector<Structura::App::ProjectData::NodalLoad> nodal;
        QVector<Structura::App::ProjectData::MemberLoad> member;
        Structura::App::ProjectData::ProjectExtras extras;
        QUuid lastMaterial, lastSection;
        QString error;
        QStringList warnings;
        Structura::App::Services::DatModelIoService service(true);
        QVERIFY2(service.load(path, &gateway, materials, sections, supports, nodal, member, extras, lastMaterial, lastSection, &error, &warnings), qPrintable(error));

        // modelo original (so perfis U): o que as ligacoes gravadas enxergam
        auto lookupFor = [&](const QVector<Structura::App::ProjectData::SectionInfo> &secs) {
            return [&gateway, secs](int memberId) -> std::optional<ConnectionService::BeamInfo> {
                for (const auto &bar : gateway.bars()) {
                    if (bar.externalId != memberId) {
                        continue;
                    }
                    for (const auto &section : secs) {
                        if (section.uuid == bar.sectionId) {
                            ConnectionService::BeamInfo info = beamOf(section.family, section.geometry);
                            info.name = section.name;
                            info.area = section.area * 1.0e6;
                            return info;
                        }
                    }
                }
                return std::nullopt;
            };
        };
        const auto uLookup = lookupFor(sections);
        QCOMPARE(ConnectionService::sectionClass(uLookup(14)->family, uLookup(14)->geometry), SC::Channel);

        // troca cada secao U por um perfil W comercial (dimensoes explicitas; propriedades calculadas), mantendo uuid e id externo para as barras continuarem ligadas
        struct W {
            const char *name;
            double d, bf, tw, tf;
        };
        const W profiles[] = {{"W 310 x 38,7", 310, 165, 5.8, 9.7}, {"W 360 x 44", 352, 171, 6.9, 9.8}, {"W 410 x 53", 403, 177, 7.5, 10.9},
                              {"W 250 x 32,7", 258, 146, 6.1, 9.1}, {"W 460 x 60", 455, 153, 8.0, 13.3}};
        QVector<Structura::App::ProjectData::SectionInfo> wSections;
        for (int i = 0; i < sections.size(); ++i) {
            const W &p = profiles[std::min(i, 4)];
            Structura::App::ProjectData::SectionInfo w;
            w.uuid = sections[i].uuid;
            w.externalId = sections[i].externalId;
            w.name = QString::fromLatin1(p.name);
            w.family = QStringLiteral("W Laminado");
            w.geometry = {{"d", p.d}, {"bf", p.bf}, {"tw", p.tw}, {"tf", p.tf}, {"r", 10.0}};
            const double hw = p.d - 2.0 * p.tf;
            w.area = (2.0 * p.bf * p.tf + hw * p.tw) * 1.0e-6;                                              // m2
            w.iz = (p.bf * std::pow(p.d, 3) - (p.bf - p.tw) * std::pow(hw, 3)) / 12.0 * 1.0e-12;            // m4 (eixo forte)
            w.iy = (2.0 * p.tf * std::pow(p.bf, 3) + hw * std::pow(p.tw, 3)) / 12.0 * 1.0e-12;               // m4
            w.j = (2.0 * p.bf * std::pow(p.tf, 3) + hw * std::pow(p.tw, 3)) / 3.0 * 1.0e-12;                 // m4
            wSections.append(w);
        }
        const auto wLookup = lookupFor(wSections);
        QCOMPARE(ConnectionService::sectionClass(wLookup(14)->family, wLookup(14)->geometry), SC::IHSymmetric);

        // ligacoes GERADAS a partir do modelo W (nao copiadas do .dat): dimensoes da viga e do apoio vem das secoes
        const auto beam = *wLookup(14);
        const auto support = *wLookup(18);
        NodeConnection flanged = connectionFor(147, beam);   // flangeada fora do no
        flanged.id = 1;
        linkSupport(flanged, 18, support, 1.0);
        NodeConnection shearTab = connectionFor(NodeConnection::kShearTab, *wLookup(1228));
        shearTab.id = 2;
        shearTab.memberId = 1228;
        linkSupport(shearTab, 18, support, 2.0);
        const QVector<NodeConnection> generated {flanged, shearTab};
        for (const auto &c : generated) {
            QVERIFY2(ConnectionService::modelDivergences(c, wLookup).isEmpty(), qPrintable(QString::number(c.type)));
            QVERIFY2(ConnectionService::domainViolations(c).isEmpty(), qPrintable(QString::number(c.type)));
            QVERIFY2(ConnectionService::contextViolations(c, wLookup).isEmpty(), qPrintable(QString::number(c.type)));
            ConnectionService::Forces forces;
            forces.shear = 20.0e3;
            forces.moment = 5.0e6;
            const auto e = ConnectionService::evaluateExactGated(c, forces, wLookup);
            const QString problems = e.problems().join(QLatin1Char(' '));
            QVERIFY2(!problems.contains(QStringLiteral("domínio")) && !problems.contains(QStringLiteral("Perfil incompatível")), qPrintable(problems));
            QVERIFY(e.summary().executed > 0);   // ha numeros: o bloqueio de contexto nao se aplica ao perfil W
        }
        // as MESMAS ligacoes vistas pelo modelo U original: viga e apoio nao I/H
        QVERIFY(!ConnectionService::contextViolations(flanged, uLookup).isEmpty());   // flangeada exige I/H
        QVERIFY(!ConnectionService::contextViolations(shearTab, uLookup).isEmpty());  // alma: viga U (excentricidade) e apoio U

        // grava e reabre o projeto W: nada diverge nem sai do dominio depois do round-trip
        extras.connections = generated;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString saved = dir.filePath(QStringLiteral("referencia_perfis_W.dat"));
        QVERIFY2(service.save(saved, &gateway, materials, wSections, supports, nodal, member, extras, &error), qPrintable(error));
        if (const QByteArray out = qgetenv("STRUCTURA_REF_W_OUT"); !out.isEmpty()) {
            QFile::remove(QString::fromLocal8Bit(out));
            QVERIFY(QFile::copy(saved, QString::fromLocal8Bit(out)));
        }
        MemoryGateway gateway2;
        QVector<Structura::App::ProjectData::MaterialInfo> m2;
        QVector<Structura::App::ProjectData::SectionInfo> s2;
        QVector<Structura::App::ProjectData::NodeSupport> sup2;
        QVector<Structura::App::ProjectData::NodalLoad> n2;
        QVector<Structura::App::ProjectData::MemberLoad> l2;
        Structura::App::ProjectData::ProjectExtras x2;
        QUuid a, b;
        QStringList w2;
        QVERIFY2(service.load(saved, &gateway2, m2, s2, sup2, n2, l2, x2, a, b, &error, &w2), qPrintable(error));
        QCOMPARE(x2.connections.size(), 2);
        auto lookup2 = [&](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            for (const auto &bar : gateway2.bars()) {
                if (bar.externalId == memberId) {
                    for (const auto &section : s2) {
                        if (section.uuid == bar.sectionId) {
                            return beamOf(section.family, section.geometry);
                        }
                    }
                }
            }
            return std::nullopt;
        };
        for (const auto &c : x2.connections) {
            QVERIFY(ConnectionService::modelDivergences(c, lookup2).isEmpty());
            QVERIFY(ConnectionService::domainViolations(c).isEmpty());
            QVERIFY(ConnectionService::contextViolations(c, lookup2).isEmpty());
        }
    }
};

QTEST_MAIN(TestConnectionFamilyGate)
#include "TestConnectionFamilyGate.moc"
