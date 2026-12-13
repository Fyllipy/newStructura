#include "CbfemExport.h"

#include <QJsonArray>
#include <QSet>

#include <algorithm>

namespace Structura::Cbfem {

namespace {

const char *const kEffort[6] = {"N", "Vy", "Vz", "T", "My", "Mz"};

/// Posicao em localForces da ponta da barra que chega ao no.
int offsetAt(const ExportMember &m, int nodeId) { return m.nodeI == nodeId ? 0 : 6; }

/// Para cada barra e cada esforco da ponta no no, a combinacao de maior e a de menor valor; repetidas saem uma vez.
QSet<int> criticalCombinations(const ExportSource &s, const QList<ExportMember> &members, int nodeId)
{
    QSet<int> out;
    for (const ExportMember &m : members) {
        for (int k = 0; k < 6; ++k) {
            const auto at = static_cast<std::size_t>(offsetAt(m, nodeId) + k);
            int low = -1, high = -1;
            double least = 0.0, most = 0.0;
            for (int i = 0; i < s.combinations.size(); ++i) {
                const auto found = s.combinations[i].localForces.constFind(m.memberId);
                if (found == s.combinations[i].localForces.constEnd()) {
                    continue;
                }
                const double v = (*found)[at];
                if (low < 0 || v < least) {
                    low = i;
                    least = v;
                }
                if (high < 0 || v > most) {
                    high = i;
                    most = v;
                }
            }
            if (low >= 0) {
                out.insert(low);
                out.insert(high);
            }
        }
    }
    return out;
}

} // namespace

QJsonObject buildExport(const ExportSource &source, const ExportRequest &request, QString *error)
{
    const auto fail = [error](const QString &why) {
        if (error) {
            *error = why;
        }
        return QJsonObject();
    };
    QJsonArray connections;
    for (const ExportConnection &c : source.connections) {
        if (c.nodeId != request.nodeId || (request.connectionId != 0 && c.id != request.connectionId)) {
            continue;
        }
        QJsonObject values;
        for (auto it = c.values.constBegin(); it != c.values.constEnd(); ++it) {
            values.insert(it.key(), it.value());
        }
        connections.append(QJsonObject {{"id", c.id}, {"memberId", c.memberId}, {"atEnd", c.atEnd}, {"type", c.type}, {"typeName", c.typeName}, {"grade", c.grade}, {"values", values}});
    }
    if (connections.isEmpty()) {
        return fail(QStringLiteral("o nó %1 não tem a ligação pedida").arg(request.nodeId));
    }
    QStringList missing {QStringLiteral("chapas, parafusos e soldas do modelo (o Structura não os descreve como o módulo precisa)"),
                         QStringLiteral("materiais das chapas")};
    QList<ExportMember> members;
    QJsonArray memberList;
    for (const ExportMember &m : source.members) {
        if (m.nodeI != request.nodeId && m.nodeJ != request.nodeId) {
            continue;
        }
        members.append(m);
        memberList.append(QJsonObject {{"memberId", m.memberId}, {"nodeI", m.nodeI}, {"nodeJ", m.nodeJ}, {"end", m.nodeI == request.nodeId ? "I" : "J"},
                                       {"section", m.section}, {"material", m.material}});
        if (m.section.isEmpty()) {
            missing.append(QStringLiteral("barra %1: sem nome de seção").arg(m.memberId));
        }
        if (m.material.isEmpty()) {
            missing.append(QStringLiteral("barra %1: sem nome de material").arg(m.memberId));
        }
    }

    QJsonArray loadCases;
    if (!source.noResultsReason.isEmpty()) {
        missing.append(QStringLiteral("esforços: ") + source.noResultsReason);
    } else {
        const QSet<int> critical = request.choice == CombinationChoice::Critical ? criticalCombinations(source, members, request.nodeId) : QSet<int>();
        for (int i = 0; i < source.combinations.size(); ++i) {
            const ExportCombination &combination = source.combinations[i];
            if ((request.choice == CombinationChoice::Critical && !critical.contains(i))
                || (request.choice == CombinationChoice::Chosen && !request.chosen.contains(combination.name))) {
                continue;
            }
            QJsonArray ends;
            for (const ExportMember &m : members) {
                const auto found = combination.localForces.constFind(m.memberId);
                if (found == combination.localForces.constEnd()) {
                    missing.append(QStringLiteral("barra %1: sem esforços na combinação %2").arg(m.memberId).arg(combination.name));
                    continue;
                }
                QJsonObject end {{"memberId", m.memberId}, {"end", m.nodeI == request.nodeId ? "I" : "J"}};
                for (int k = 0; k < 6; ++k) {
                    const double value = (*found)[static_cast<std::size_t>(offsetAt(m, request.nodeId) + k)];
                    end.insert(QLatin1String(kEffort[k]), value * source.forceToN * (k < 3 ? 1.0 : source.lengthToMm));
                }
                ends.append(end);
            }
            loadCases.append(QJsonObject {{"combination", combination.name}, {"members", ends}});
        }
        if (loadCases.isEmpty()) {
            missing.append(QStringLiteral("esforços: nenhuma combinação exportada"));
        }
    }

    return {{"schema", "structura.cbfem.input"},
            {"version", 3},
            {"units", QJsonObject {{"length", "mm"}, {"force", "N"}, {"stress", "MPa"}}},
            {"typology", "custom"},
            {"materials", QJsonArray()},
            {"plates", QJsonArray()},
            {"source", QJsonObject {{"origin", "structura"},
                                    {"nodeId", request.nodeId},
                                    {"connections", connections},
                                    {"members", memberList},
                                    {"loadCases", loadCases},
                                    {"axes", "esforços de ponta nos eixos locais de cada barra, como a análise os dá (N, N mm)"},
                                    {"missing", QJsonArray::fromStringList(missing)}}}};
}

} // namespace Structura::Cbfem
