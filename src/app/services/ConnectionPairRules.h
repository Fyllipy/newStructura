#pragma once

// Parte 1A (Fechamento Fase 3): funcao unica de pares aplicaveis e cobertura no no, compartilhada pelo
// gerenciador (ConnectionManagerPanel / MainWindowConnectionStates) e pela tela do no (NodeRequirementPanel).
// Regras:
//   - Uma ligacao `c` cobre o par (beamId, otherId) no no `nodeId` quando:
//       (c.nodeId == nodeId && c.memberId == beamId && (supId == otherId || (supId == 0 && kind == BeamColumn)))
//       OU (c.nodeId == nodeId && c.memberId == otherId && supId == beamId)  [nunca o inverso de um par coberto].
//   - Pares aplicaveis como proposta (sem ligacao): somente pares viga -> pilar aplicaveis
//     (kind == BeamColumn && basis != NotApplicable) e ainda nao cobertos por nenhuma ligacao do no.
//     Nunca lista o pilar como viga, nunca lista o inverso de um par coberto e nunca lista viga-viga "nao aplicavel".

#include "app/ProjectDataTypes.h"
#include "design/jointengine/RequiredBehavior.h"

#include <QVector>

namespace Structura::App::Services {

struct ApplicablePair {
    int nodeId {0};
    int beamId {0};
    int supportId {0};
};

inline bool pairCoveredByConnection(const Structura::App::ProjectData::NodeConnection &c,
                                    int nodeId, int beamId, int otherId,
                                    Structura::Design::JointClass::JointKind kind)
{
    if (c.nodeId != nodeId) {
        return false;
    }
    const int supId = static_cast<int>(c.values.value(QStringLiteral("supMember"), 0.0) + 0.5);
    if (c.memberId == beamId && (supId == otherId || (supId == 0 && kind == Structura::Design::JointClass::JointKind::BeamColumn))) {
        return true;
    }
    if (c.memberId == otherId && supId == beamId) {
        return true;
    }
    return false;
}

inline bool isApplicableProposalPair(const Structura::Design::JointEngine::RequiredBehaviorItem &item)
{
    return item.kind == Structura::Design::JointClass::JointKind::BeamColumn
        && item.basis != Structura::Design::JointEngine::RequirementBasis::NotApplicable;
}

inline QVector<ApplicablePair> uncoveredApplicablePairs(const Structura::Design::JointEngine::RequiredBehaviorAssessment &assessment,
                                                        const QVector<Structura::App::ProjectData::NodeConnection> &connections)
{
    QVector<ApplicablePair> out;
    for (const auto &item : assessment.items) {
        if (!isApplicableProposalPair(item)) {
            continue;
        }
        bool covered = false;
        for (const auto &c : connections) {
            if (pairCoveredByConnection(c, assessment.nodeId, item.beamId, item.otherId, item.kind)) {
                covered = true;
                break;
            }
        }
        if (!covered) {
            out.append({assessment.nodeId, item.beamId, item.otherId});
        }
    }
    return out;
}

} // namespace Structura::App::Services
