#pragma once
// Gerador do modelo de grade com ligacoes (lote_10_ligacoes.dat, lote_1000_ligacoes.dat), compartilhado pelos testes:
// quem precisa do arquivo o gera na propria execucao, sem depender de pasta local.
#include "app/ISceneModelGateway.h"
#include "app/services/ConnectionService.h"
#include "app/services/DatModelIoService.h"

#include <QHash>
#include <QString>
#include <QUuid>

#include <deque>

namespace GridModelFixture {

using namespace Structura::App;
using namespace Structura::App::Services;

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

inline bool writeGridModel(const QString &filePath, int nx, int ny, int nz, int targetConnections, QString *error)
{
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

    if (extras.connections.size() != targetConnections) {
        if (error) {
            *error = QStringLiteral("grade menor que o numero de ligacoes pedido");
        }
        return false;
    }
    DatModelIoService io(true);
    return io.save(filePath, &gw, mats, secs, supports, nodalLoads, memberLoads, extras, error);
}

} // namespace GridModelFixture
