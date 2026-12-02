// Regressao dos defeitos funcionais F1-F6 da auditoria de UI/UX do modulo de ligacoes
// (mantido ativo apos a remocao do dialogo legado; 0 referencias ao dialogo antigo, usando ConnectionSheet e servicos).
#include "app/ISceneModelGateway.h"
#include "app/services/ConnectionCopyReport.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"
#include "app/services/DatModelIoService.h"
#include "app/services/IntegrityService.h"
#include "design/Connections.h"
#include "ui/ConnectionChecksTable.h"
#include "ui/ConnectionPreview.h"
#include "ui/ConnectionSheet.h"
#include "ui/PendingConnectionRequest.h"

#include <QApplication>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QLabel>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>
#include <deque>
#include <memory>

using namespace Structura::App::Services;
using Structura::App::ProjectData::NodeConnection;
using Structura::UI::ConnectionPreview;
using Structura::UI::ConnectionSheet;
using Structura::UI::PendingConnectionRequest;

namespace {

ConnectionService::BeamInfo ipe300()
{
    ConnectionService::BeamInfo b;
    b.fy = 250.0;
    b.fu = 400.0;
    b.tw = 7.1;
    b.tf = 10.7;
    b.name = "IPE300";
    b.family = "W Laminado";
    b.geometry = {{"d", 300.0}, {"bf", 150.0}, {"tw", 7.1}, {"tf", 10.7}};
    b.depth = 300.0;
    b.bf = 150.0;
    return b;
}

ConnectionService::Forces someForces()
{
    ConnectionService::Forces f;
    f.shear = 20.0e3;
    f.moment = 20.0e6;
    return f;
}

std::unique_ptr<ConnectionSheet> openSheet(const NodeConnection &c, const ConnectionService::MemberLookup &lookup = ConnectionService::withoutModel())
{
    ConnectionSheet::Callbacks cb;
    cb.forces = [](const NodeConnection &) { return std::optional<ConnectionService::Forces>(someForces()); };
    cb.modelMember = lookup;
    cb.stateInputs = [lookup](const NodeConnection &) {
        StateInputs in;
        in.context.lookup = lookup;
        return in;
    };
    auto sheet = std::make_unique<ConnectionSheet>(cb);
    sheet->resize(1280, 820);
    sheet->showConnection(c);
    sheet->show();
    QApplication::processEvents();
    return sheet;
}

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

NodeConnection smallBeamEndPlate()
{
    NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
    c.id = 1;
    c.nodeId = 10;
    c.memberId = 14;
    c.values["beamD"] = 60.0;
    c.values["bfl"] = 30.0;
    c.values["tfl"] = 3.0;
    c.values["tw"] = 3.0;
    return c;
}

NodeConnection endPlateOnMember14()
{
    NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
    c.id = 1;
    c.nodeId = 10;
    c.memberId = 14;
    return c;
}

ConnectionService::MemberLookup modelWithDepth(double depth)
{
    return [depth](int memberId) -> std::optional<ConnectionService::BeamInfo> {
        if (memberId != 14) {
            return std::nullopt;
        }
        ConnectionService::BeamInfo b = ipe300();
        b.depth = depth;
        b.geometry["d"] = depth;
        return b;
    };
}

NodeConnection failedAndUnverifiableConnection()
{
    NodeConnection c = ConnectionService::makeDefault(143, ipe300(), 250.0, 400.0);
    c.id = 1;
    c.nodeId = 10;
    c.memberId = 14;
    c.values["stW"] = 60.0;
    c.values["db"] = 40.0;
    return c;
}

} // namespace

class TestConnectionUiDefects : public QObject
{
    Q_OBJECT
private slots:
    // F4: chapa de cisalhamento (tipo 0) e um pedido valido
    void f4_shearTabRequestIsAValidPendingRequest()
    {
        const PendingConnectionRequest none;
        QVERIFY(!none.startsNewConnection());
        const auto shearTab = PendingConnectionRequest::make(10, 14, 18, NodeConnection::kShearTab);
        QCOMPARE(shearTab.type, 0);
        QVERIFY(shearTab.startsNewConnection());
        const auto endPlate = PendingConnectionRequest::make(10, 14, 18, NodeConnection::kEndPlate);
        QVERIFY(endPlate.startsNewConnection());
    }

    // F1: valores fora do dominio bloqueiam sem numeros e sem sobrescrever o dado gravado
    void f1_valueOutsideTheFieldDomainBlocksWithoutNumbers()
    {
        const NodeConnection c = smallBeamEndPlate();
        const auto violations = ConnectionService::domainViolations(c);
        QStringList keys;
        for (const auto &v : violations) {
            keys << v.key;
        }
        QVERIFY2(keys.contains(QStringLiteral("beamD")) && keys.contains(QStringLiteral("bfl")) && keys.contains(QStringLiteral("tfl")), qPrintable(keys.join(',')));
        QVERIFY(!keys.contains(QStringLiteral("tw")));

        const auto e = ConnectionService::evaluate(c, someForces(), ConnectionService::withoutModel());
        QVERIFY(e.incomplete());
        QVERIFY(!e.approved());
        QVERIFY(e.maxRatio >= Structura::Design::Connections::kUnverifiableRatio);
        QVERIFY(e.statusText().contains(QStringLiteral("NÃO VERIFICÁVEL")));
        QVERIFY(!e.checks.empty());
        for (const auto &check : e.checks) {
            QVERIFY(check.status == Structura::Design::Connections::CheckStatus::Unverifiable);
        }
        QVERIFY(e.problems().join(' ').contains(QStringLiteral("fora do domínio")));
        QCOMPARE(c.values.value("beamD"), 60.0);
    }

    void f1_valuesInsideTheDomainAreNotBlocked()
    {
        NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
        QVERIFY(ConnectionService::domainViolations(c).isEmpty());
        c.values["beamD"] = 100.0;
        QVERIFY(ConnectionService::domainViolations(c).isEmpty());
    }

    // F1 (migrado para ConnectionSheet): valor fracionario gravado nao e arredondado ao abrir a ficha
    void f1_fractionalStoredValueIsNotRoundedByTheField()
    {
        NodeConnection c = endPlateOnMember14();
        c.values["beamD"] = 303.45;
        auto sheet = openSheet(c);
        sheet->beginEdit();
        QApplication::processEvents();
        bool found = false;
        for (auto *box : sheet->findChildren<QDoubleSpinBox *>()) {
            found = found || qFuzzyCompare(box->value(), 303.45);
        }
        QVERIFY(found);
    }

    // F3: resistencia negativa vira geometria invalida (nao verificavel), nunca reprovacao
    void f3_negativeResistanceIsInvalidGeometryNotAFailure()
    {
        namespace D = Structura::Design::Connections;
        D::Check negative;
        negative.name = "T: alma tracionada";
        negative.demand = 25.0;
        negative.resistance = -7.11;
        negative.unit = "kN";
        D::Check zeroCapacity;
        zeroCapacity.name = "sem capacidade";
        zeroCapacity.demand = 10.0;
        zeroCapacity.resistance = 0.0;
        D::Check minimum;
        minimum.name = "minimo";
        minimum.minimumRule = true;
        minimum.demand = 5.0;
        minimum.resistance = 4.0;
        D::Check fine;
        fine.name = "ok";
        fine.demand = 1.0;
        fine.resistance = 10.0;
        std::vector<D::Check> checks {negative, zeroCapacity, minimum, fine};
        QCOMPARE(D::normalizeInvalidResistances(checks), 1);
        QVERIFY(checks[0].status == D::CheckStatus::Unverifiable);
        QVERIFY(checks[0].reason.find("Geometria inválida") != std::string::npos);
        QVERIFY(checks[1].status == D::CheckStatus::Evaluated);
        QVERIFY(checks[2].status == D::CheckStatus::Evaluated);
        QVERIFY(checks[3].status == D::CheckStatus::Evaluated);
        const auto summary = D::summarize(checks);
        QVERIFY(summary.status != D::Summary::Approved);
        QVERIFY(summary.unverifiable == 1);
    }

    // F3 (migrado para ConnectionSheet): parafuso grande demais em perfil T e nao verificavel e nunca exibe 1000000000
    void f3_tStubWithTooLargeBoltsIsNotVerifiableAndShowsNoNumber()
    {
        NodeConnection c = failedAndUnverifiableConnection();
        if (!ConnectionService::domainViolations(c).isEmpty()) {
            QSKIP("o caso de teste ficou fora do dominio dos campos (outro bloqueio)");
        }
        const auto e = ConnectionService::evaluate(c, someForces(), ConnectionService::withoutModel());
        namespace D = Structura::Design::Connections;
        for (const auto &check : e.checks) {
            QVERIFY2(!(check.status == D::CheckStatus::Evaluated && check.resistance < 0.0), check.name.c_str());
        }
        QVERIFY(!e.approved());
        QVERIFY(e.summary().unverifiable >= 1);
        QVERIFY(e.problems().join(' ').contains(QStringLiteral("Geometria inválida")));
        auto sheet = openSheet(c);
        QVERIFY(!sheet->verificationsText().contains(QStringLiteral("1000000000")));
        QVERIFY(sheet->verificationsText().contains(QStringLiteral("NÃO VERIFICÁVEL")));
    }

    // A (migrado para ConnectionStateService + ConnectionSheet): reprovacao tem precedencia sobre nao verificavel
    void a_failureTakesPrecedenceOverUnverifiableInTheStoredState()
    {
        NodeConnection c = failedAndUnverifiableConnection();
        const auto e = ConnectionService::evaluate(c, someForces(), ConnectionService::withoutModel());
        const auto summary = e.summary();
        QVERIFY(summary.status == Structura::Design::Connections::Summary::Failed);
        QVERIFY(summary.unverifiable >= 1);
        QVERIFY2(e.maxRatio < Structura::Design::Connections::kUnverifiableEtaFloor, "reprovacao: eta guardado nao pode ser o sentinela");
        QVERIFY(e.maxRatio > 1.0);
        c.eta = e.maxRatio;
        c.verified = true;
        QVERIFY(ConnectionService::resistanceState(c) == ConnectionService::ResistanceState::Fails);
        auto sheet = openSheet(c);
        QCOMPARE(sheet->state().resistance, ResistanceStatus::Fails);
        QVERIFY(sheet->state().unverifiableCount >= 1);
        QVERIFY2(ConnectionStateService::resistanceText(sheet->state()).contains(QStringLiteral("reprova")),
                 qPrintable(ConnectionStateService::resistanceText(sheet->state())));
    }

    // C (IntegrityService): fora do dominio -> nao verificavel; reprovada + nao verificavel -> reprovada com demanda exata
    void c_integrityRowsBlockOutOfDomainAndKeepThreeStates()
    {
        IntegrityService::Input in;
        in.memberLookup = ConnectionService::withoutModel();
        in.nodes = {{1, 0, 0, 0, true}, {2, 6, 0, 0, true}, {3, 6, 6, 0, true}, {4, 0, 6, 0, true}, {11, 0, 0, 4, false}, {12, 6, 0, 4, false}, {13, 6, 6, 4, false}, {14, 0, 6, 4, false}};
        for (int i = 0; i < 4; ++i) {
            in.bars.append({100 + i, i + 1, i + 11, "pilar", 5000.0, 3000.0});
            in.columnLoads.append({100 + i, 8.0e6});
        }
        in.bars.append({201, 11, 12, "viga", 600.0, 300.0});
        in.bars.append({202, 12, 13, "viga", 600.0, 300.0});
        in.bars.append({203, 13, 14, "viga", 600.0, 300.0});
        NodeConnection blocked = smallBeamEndPlate();
        blocked.memberId = 201;
        blocked.nodeId = 11;
        NodeConnection failed = failedAndUnverifiableConnection();
        failed.memberId = 202;
        failed.nodeId = 12;
        in.connections = {blocked, failed};
        const auto rows = IntegrityService::run(in);
        const IntegrityService::Row *rowBlocked = nullptr, *rowFailed = nullptr;
        for (const auto &row : rows) {
            if (row.description.startsWith(QStringLiteral("Ligação da contenção 201")) && row.description.contains(QStringLiteral("força de tração exigida"))) {
                rowBlocked = &row;
            }
            if (row.description.startsWith(QStringLiteral("Ligação da contenção 202")) && row.description.contains(QStringLiteral("força de tração exigida"))) {
                rowFailed = &row;
            }
        }
        QVERIFY2(rowBlocked && rowFailed, "linhas de ligacao da contencao (4.13.7) nao encontradas");
        QVERIFY(!rowBlocked->verifiable);
        QVERIFY(!rowBlocked->ok);
        QVERIFY(rowBlocked->eta < 0.0);
        QVERIFY(rowBlocked->resistanceKn < 0.0);
        QVERIFY2(rowBlocked->note.contains(QStringLiteral("domínio")), qPrintable(rowBlocked->note));
        QVERIFY(rowFailed->verifiable);
        QVERIFY(!rowFailed->ok);
        QVERIFY(rowFailed->eta > 1.0 && rowFailed->eta < Structura::Design::Connections::kUnverifiableEtaFloor);
        QVERIFY(std::abs(rowFailed->demandKn - 80.0) < 1e-9);
    }

    // B (ConnectionCopyReport): separa 4 grupos distintos
    void b_copyReportSeparatesFailedNotVerifiableAndNoForces()
    {
        using Report = ConnectionCopyReport;
        Report report;
        NodeConnection blocked = smallBeamEndPlate();
        blocked.nodeId = 21;
        report.add(blocked, true, ConnectionService::evaluate(blocked, someForces(), ConnectionService::withoutModel()));
        NodeConnection failed = failedAndUnverifiableConnection();
        failed.nodeId = 22;
        report.add(failed, true, ConnectionService::evaluate(failed, someForces(), ConnectionService::withoutModel()));
        NodeConnection noForces = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
        noForces.nodeId = 23;
        report.add(noForces, false, ConnectionService::evaluate(noForces, {}, ConnectionService::withoutModel()));
        NodeConnection blockedNoForces = smallBeamEndPlate();
        blockedNoForces.nodeId = 24;
        report.add(blockedNoForces, false, ConnectionService::evaluate(blockedNoForces, {}, ConnectionService::withoutModel()));

        QCOMPARE(report.count(Report::Kind::NotVerifiable), 2);
        QCOMPARE(report.count(Report::Kind::Fails), 1);
        QCOMPARE(report.count(Report::Kind::NoForces), 1);
        QCOMPARE(report.count(Report::Kind::Passes), 0);
        QVERIFY(report.entries().at(0).cause.contains(QStringLiteral("fora do domínio")));
        Report onlyBlocked;
        onlyBlocked.add(blocked, true, ConnectionService::evaluate(blocked, someForces(), ConnectionService::withoutModel()));
        QVERIFY(onlyBlocked.needsAttention(true));
        const QString text = report.details(true);
        QVERIFY(text.contains(QStringLiteral("NÃO VERIFICÁVEL")));
        QVERIFY(text.contains(QStringLiteral("nó 21")) && text.contains(QStringLiteral("nó 24")));
        QVERIFY(text.contains(QStringLiteral("fora do domínio")));
        QVERIFY(text.contains(QStringLiteral("não atende")) && text.contains(QStringLiteral("nó 22")));
        QVERIFY(text.contains(QStringLiteral("sem esforços")) && text.contains(QStringLiteral("nó 23")));
        Report clean;
        QVERIFY(!clean.needsAttention(true));
        QVERIFY(clean.needsAttention(false));
    }

    // A: reportedRatio preserva falha e limita resistencia nula abaixo do piso de nao verificavel
    void a_reportedRatioKeepsFailureAndCapsZeroResistance()
    {
        namespace D = Structura::Design::Connections;
        auto check = [](double demand, double resistance) {
            D::Check c;
            c.name = "v";
            c.demand = demand;
            c.resistance = resistance;
            c.unit = "kN";
            return c;
        };
        const D::Check unverifiable = D::unverifiableCheck("x", "y", "falta dado");
        QCOMPARE(D::reportedRatio({check(20.0, 10.0), unverifiable}), 2.0);
        const double zero = D::reportedRatio({check(10.0, 0.0)});
        QCOMPARE(zero, D::kFailedRatioCap);
        QVERIFY(zero < D::kUnverifiableEtaFloor);
        NodeConnection c;
        c.verified = true;
        c.eta = zero;
        QVERIFY(ConnectionService::resistanceState(c) == ConnectionService::ResistanceState::Fails);
        QCOMPARE(D::reportedRatio({check(10.0, 0.0), unverifiable}), D::kFailedRatioCap);
        c.eta = D::reportedRatio({check(5.0, 10.0), unverifiable});
        QVERIFY(ConnectionService::resistanceState(c) == ConnectionService::ResistanceState::Unverifiable);
        QCOMPARE(D::reportedRatio({check(5.0, 10.0)}), 0.5);
    }

    // A: estado de falha sobrevive a salvar/reabrir .dat
    void a_stateSurvivesSaveAndReopen()
    {
        const QString path = QStringLiteral(STRUCTURA_SOURCE_DIR "/docs/architecture/joint_engine/visual/inc6_t147_projeto.dat");
        if (!QFileInfo::exists(path)) {
            QSKIP("projeto de evidencia ausente");
        }
        NodeConnection c = failedAndUnverifiableConnection();
        const auto e = ConnectionService::evaluate(c, someForces(), ConnectionService::withoutModel());
        c.eta = e.maxRatio;
        c.governing = e.governing;
        c.verified = true;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString saved = dir.filePath(QStringLiteral("a.dat"));
        DatModelIoService service(true);
        {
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
            QVERIFY2(service.load(path, &gateway, materials, sections, supports, nodal, member, extras, lastMaterial, lastSection, &error, &warnings), qPrintable(error));
            extras.connections = {c};
            QVERIFY2(service.save(saved, &gateway, materials, sections, supports, nodal, member, extras, &error), qPrintable(error));
        }
        MemoryGateway gateway2;
        QVector<Structura::App::ProjectData::MaterialInfo> materials2;
        QVector<Structura::App::ProjectData::SectionInfo> sections2;
        QVector<Structura::App::ProjectData::NodeSupport> supports2;
        QVector<Structura::App::ProjectData::NodalLoad> nodal2;
        QVector<Structura::App::ProjectData::MemberLoad> member2;
        Structura::App::ProjectData::ProjectExtras extras2;
        QUuid lastMaterial2, lastSection2;
        QString error2;
        QStringList warnings2;
        QVERIFY2(service.load(saved, &gateway2, materials2, sections2, supports2, nodal2, member2, extras2, lastMaterial2, lastSection2, &error2, &warnings2), qPrintable(error2));
        QCOMPARE(extras2.connections.size(), 1);
        QVERIFY(ConnectionService::resistanceState(extras2.connections.first()) == ConnectionService::ResistanceState::Fails);
    }

    // F3 (migrado para ConnectionSheet + ConnectionChecksTable): eta >= 1e8 nunca aparece como numero "1000000000"
    void f3_storedEtaAtOrAboveTheFloorIsNeverShownAsANumber()
    {
        NodeConnection c = endPlateOnMember14();
        c.verified = true;
        c.eta = 1.0e9;
        auto sheet = openSheet(c);
        auto *checksTable = sheet->findChild<Structura::UI::ConnectionChecksTable *>();
        QVERIFY(checksTable);
        for (int r = 0; r < checksTable->topLevelItemCount(); ++r) {
            for (int col = 0; col < Structura::UI::ConnectionChecksTable::kColumnCount; ++col) {
                QVERIFY2(!checksTable->cellText(r, col).contains(QStringLiteral("1000000000")), qPrintable(checksTable->cellText(r, col)));
            }
        }
        QVERIFY(ConnectionService::resistanceState(c) == ConnectionService::ResistanceState::Unverifiable);
    }

    // D5: divergencia com o modelo dentro do dominio e NAO VERIFICAVEL
    void d5_divergentInDomainConnectionIsNotVerifiable()
    {
        const NodeConnection c = endPlateOnMember14();
        QVERIFY(ConnectionService::domainViolations(c).isEmpty());
        const auto e = ConnectionService::evaluate(c, someForces(), modelWithDepth(310.0));
        QVERIFY2(e.incomplete() && e.problems().join(QLatin1Char(' ')).contains(QStringLiteral("diferem do modelo")), qPrintable(e.problems().join(QLatin1Char(' '))));
        QVERIFY(e.maxRatio >= Structura::Design::Connections::kUnverifiableEtaFloor);
        QVERIFY(e.summary().executed == 0);
        const auto same = ConnectionService::evaluate(c, someForces(), modelWithDepth(300.0));
        QVERIFY(!same.problems().join(QLatin1Char(' ')).contains(QStringLiteral("diferem do modelo")));
    }

    // D5: applyModelDimensions altera apenas o que diverge e e idempotente
    void d5_useModelDimensionsAppliesOnlyWhatDiverges()
    {
        NodeConnection c = endPlateOnMember14();
        const double bfBefore = c.values.value("bfl");
        QCOMPARE(ConnectionService::applyModelDimensions(c, modelWithDepth(310.0)), 1);
        QCOMPARE(c.values.value("beamD"), 310.0);
        QCOMPARE(c.values.value("bfl"), bfBefore);
        QVERIFY(!c.verified);
        QVERIFY(ConnectionService::modelDivergences(c, modelWithDepth(310.0)).isEmpty());
        QCOMPARE(ConnectionService::applyModelDimensions(c, modelWithDepth(310.0)), 0);
        NodeConnection small = endPlateOnMember14();
        ConnectionService::applyModelDimensions(small, modelWithDepth(60.0));
        QVERIFY(!ConnectionService::domainViolations(small).isEmpty());
        QVERIFY(ConnectionService::evaluate(small, someForces(), modelWithDepth(60.0)).incomplete());
        NodeConnection onSupport = endPlateOnMember14();
        onSupport.values["supMember"] = 14;
        onSupport.values["supType"] = 1.0;
        onSupport.values["supD"] = 300.0;
        onSupport.values["supOffset"] = 150.0;
        onSupport.values["supTf"] = 10.7;
        QVERIFY(ConnectionService::applyModelDimensions(onSupport, modelWithDepth(320.0)) >= 1);
        QCOMPARE(onSupport.values.value("supD"), 320.0);
        QCOMPARE(onSupport.values.value("supOffset"), 160.0);
    }

    // Perfil incompativel nao e desenhado como viga I na ficha (migrado para ConnectionSheet)
    void incompatibleProfileIsNotDrawnAsAnIBeam()
    {
        auto previewNotice = [](const ConnectionService::MemberLookup &lookup) {
            auto sheet = openSheet(endPlateOnMember14(), lookup);
            auto *preview = sheet->findChild<ConnectionPreview *>(QStringLiteral("geometryPreview"));
            if (!preview) {
                preview = sheet->findChild<ConnectionPreview *>();
            }
            return preview ? preview->notice() : QStringLiteral("(sem previa)");
        };
        auto uLookup = [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            auto b = modelWithDepth(300.0)(memberId);
            if (b) {
                b->family = QStringLiteral("U Laminado");
            }
            return b;
        };
        QVERIFY(!ConnectionService::profileViolations(endPlateOnMember14(), uLookup).isEmpty());
        const QString onChannel = previewNotice(uLookup);
        QVERIFY2(!onChannel.isEmpty() && onChannel != QStringLiteral("(sem previa)"), qPrintable(onChannel));
        QVERIFY2(previewNotice(modelWithDepth(300.0)).isEmpty(), "perfil I compativel nao tem aviso no lugar do desenho");
    }

    // Aco da viga do modelo segue a mesma regra das dimensoes (migrado para ConnectionSheet + ConnectionService)
    void beamSteelFromTheModelFollowsTheDimensionRule()
    {
        auto lookupWithSteel = [](double fy, double fu) {
            return [fy, fu](int memberId) -> std::optional<ConnectionService::BeamInfo> {
                if (memberId != 14) {
                    return std::nullopt;
                }
                ConnectionService::BeamInfo b = ipe300();
                b.fy = fy;
                b.fu = fu;
                return b;
            };
        };
        NodeConnection c = endPlateOnMember14();
        const QString key = c.values.contains("beamFy") ? QStringLiteral("beamFy") : QStringLiteral("webFy");
        QVERIFY(c.values.contains(key));
        c.values[key] = 345.0;
        QString fuKey = key;
        fuKey.replace(QStringLiteral("Fy"), QStringLiteral("Fu"));
        c.values[fuKey] = 450.0;
        QVERIFY(ConnectionService::modelDivergences(c, lookupWithSteel(345.0, 450.0)).isEmpty());
        const auto divergences = ConnectionService::modelDivergences(c, lookupWithSteel(250.0, 400.0));
        QCOMPARE(divergences.size(), 2);
        QVERIFY2(divergences.first().message().contains(QStringLiteral("MPa")), qPrintable(divergences.first().message()));
        QVERIFY(ConnectionService::evaluate(c, someForces(), lookupWithSteel(250.0, 400.0)).incomplete());
        auto sheet = openSheet(c, lookupWithSteel(250.0, 400.0));
        sheet->beginEdit();
        QApplication::processEvents();
        QVERIFY(sheet->verificationsText().contains(QStringLiteral("diferem do modelo")));
        QCOMPARE(ConnectionService::applyModelDimensions(c, lookupWithSteel(250.0, 400.0)), 2);
        QCOMPARE(c.values.value(key), 250.0);
    }

    // Origem do aco (ex.: padrao do projeto) e reportada por modelDimension
    void steelOriginIsShownNextToTheModelValue()
    {
        auto lookup = [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId != 14) {
                return std::nullopt;
            }
            ConnectionService::BeamInfo b = ipe300();
            b.fy = 250.0;
            b.fu = 400.0;
            b.steelOrigin = QStringLiteral("padrão do projeto: MR250");
            return b;
        };
        NodeConnection c = endPlateOnMember14();
        const QString key = c.values.contains("beamFy") ? QStringLiteral("beamFy") : QStringLiteral("webFy");
        c.values[key] = 250.0;
        const auto dim = ConnectionService::modelDimension(c, key, lookup);
        QVERIFY(dim.has_value());
        QCOMPARE(dim->origin, QStringLiteral("padrão do projeto: MR250"));
    }

    // D5: copia, integridade e estado guardado seguem a mesma regra de divergencia
    void d5_copyIntegrityAndSavedStateFollowTheSameRule()
    {
        const auto lookup = modelWithDepth(310.0);
        NodeConnection c = endPlateOnMember14();
        ConnectionCopyReport report;
        report.add(c, true, ConnectionService::evaluate(c, someForces(), lookup));
        QCOMPARE(report.count(ConnectionCopyReport::Kind::NotVerifiable), 1);
        QVERIFY(report.entries().first().cause.contains(QStringLiteral("diferem do modelo")));
        QVERIFY(report.needsAttention(true));

        IntegrityService::Input in;
        in.nodes = {{1, 0, 0, 0, true}, {2, 6, 0, 0, true}, {3, 6, 6, 0, true}, {4, 0, 6, 0, true}, {11, 0, 0, 4, false}, {12, 6, 0, 4, false}, {13, 6, 6, 4, false}, {14, 0, 6, 4, false}};
        for (int i = 0; i < 4; ++i) {
            in.bars.append({100 + i, i + 1, i + 11, "pilar", 5000.0, 3000.0});
            in.columnLoads.append({100 + i, 8.0e6});
        }
        in.bars.append({14, 11, 12, "viga", 600.0, 300.0});
        c.memberId = 14;
        c.nodeId = 11;
        in.connections = {c};
        in.memberLookup = lookup;
        const auto rows = IntegrityService::run(in);
        const IntegrityService::Row *link = nullptr;
        for (const auto &row : rows) {
            if (row.description.startsWith(QStringLiteral("Ligação da contenção 14")) && row.description.contains(QStringLiteral("força de tração exigida"))) {
                link = &row;
            }
        }
        QVERIFY2(link, "linha da ligacao nao encontrada");
        QVERIFY(!link->verifiable);
        QVERIFY2(link->note.contains(QStringLiteral("diferem do modelo")), qPrintable(link->note));
        const auto e = ConnectionService::evaluate(c, someForces(), lookup);
        c.eta = e.maxRatio;
        c.verified = true;
        QVERIFY(ConnectionService::resistanceState(c) == ConnectionService::ResistanceState::Unverifiable);
        QVERIFY(!ConnectionService::contextViolations(c, lookup).isEmpty());
        QVERIFY(ConnectionService::profileViolations(c, lookup).isEmpty());
    }

    // F1: divergencias com o modelo sao reportadas sem corrigir silenciosamente
    void f1_modelDivergencesAreReportedNotFixed()
    {
        NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, ipe300(), 250.0, 400.0);
        c.id = 5;
        c.memberId = 14;
        c.values["beamD"] = 100.0;
        c.values["bfl"] = 50.0;
        c.values["tfl"] = 4.0;
        c.values["tw"] = 3.0;
        auto lookup = [](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            if (memberId != 14) {
                return std::nullopt;
            }
            ConnectionService::BeamInfo b;
            b.fy = 250.0;
            b.fu = 400.0;
            b.tw = 6.0;
            b.tf = 10.0;
            b.geometry = {{"d", 60.0}, {"bf", 30.0}, {"tf", 3.0}, {"tw", 3.0}};
            return b;
        };
        const auto divergences = ConnectionService::modelDivergences(c, lookup);
        QCOMPARE(divergences.size(), 3);
        QCOMPARE(divergences.first().stored, 100.0);
        QCOMPARE(divergences.first().model, 60.0);
        QCOMPARE(c.values.value("beamD"), 100.0);
        c.values["beamD"] = 60.0;
        c.values["bfl"] = 30.0;
        c.values["tfl"] = 3.0;
        QVERIFY(ConnectionService::modelDivergences(c, lookup).isEmpty());
        c.memberId = 99;
        QVERIFY(ConnectionService::modelDivergences(c, lookup).isEmpty());
    }

    // F1: evidencia real inc6_t147_projeto.dat sinaliza divergencias beamD/bfl/tfl
    void f1_savedAuditProjectIsFlagged()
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
        DatModelIoService service(true);
        QVERIFY2(service.load(path, &gateway, materials, sections, supports, nodal, member, extras, lastMaterial, lastSection, &error, &warnings), qPrintable(error));
        QVERIFY(!extras.connections.isEmpty());
        auto lookup = [&](int memberId) -> std::optional<ConnectionService::BeamInfo> {
            for (const auto &bar : gateway.bars()) {
                if (bar.externalId != memberId) {
                    continue;
                }
                for (const auto &section : sections) {
                    if (section.uuid == bar.sectionId) {
                        ConnectionService::BeamInfo info;
                        info.fy = 250.0;
                        info.fu = 400.0;
                        info.tw = 6.0;
                        info.tf = 10.0;
                        info.geometry = section.geometry;
                        return info;
                    }
                }
            }
            return std::nullopt;
        };
        const auto divergences = ConnectionService::modelDivergences(extras.connections.first(), lookup);
        QStringList keys;
        for (const auto &d : divergences) {
            keys << d.key;
        }
        QVERIFY2(keys.contains(QStringLiteral("beamD")), qPrintable(keys.join(',')));
        QVERIFY2(keys.contains(QStringLiteral("bfl")), qPrintable(keys.join(',')));
        QVERIFY2(keys.contains(QStringLiteral("tfl")), qPrintable(keys.join(',')));
    }
};

QTEST_MAIN(TestConnectionUiDefects)
#include "TestConnectionUiDefects.moc"
