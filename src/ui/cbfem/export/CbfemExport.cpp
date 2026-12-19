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
    if (connections.isEmpty() && request.connectionId != 0) {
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
        QJsonObject item {{"memberId", m.memberId}, {"nodeI", m.nodeI}, {"nodeJ", m.nodeJ}, {"end", m.nodeI == request.nodeId ? "I" : "J"},
                          {"section", m.section}, {"material", m.material}};
        if (!m.family.isEmpty()) {
            item.insert(QStringLiteral("family"), m.family);
        }
        if (!m.geometry.isEmpty()) {
            QJsonObject geometry;
            for (auto it = m.geometry.constBegin(); it != m.geometry.constEnd(); ++it) {
                geometry.insert(it.key(), it.value());
            }
            item.insert(QStringLiteral("geometry"), geometry);
        }
        const auto vector = [](const std::array<double, 3> &v, double sign) { return QJsonArray {sign * v[0], sign * v[1], sign * v[2]}; };
        if (m.direction != std::array<double, 3> {}) {
            item.insert(QStringLiteral("direction"), vector(m.direction, m.nodeI == request.nodeId ? 1.0 : -1.0));   // sempre do no para fora
        }
        if (m.depthAxis != std::array<double, 3> {}) {
            item.insert(QStringLiteral("depthAxis"), vector(m.depthAxis, 1.0));
        }
        if (m.offsetMm != std::array<double, 3> {}) {
            item.insert(QStringLiteral("offsetMm"), vector(m.offsetMm, 1.0));
        }
        const std::pair<const char *, double> numbers[] = {{"lengthMm", m.lengthMm}, {"E", m.youngMpa}, {"fy", m.fyMpa}, {"fu", m.fuMpa}, {"nu", m.poisson}};
        for (const auto &[key, value] : numbers) {
            if (value > 0.0) {
                item.insert(QLatin1String(key), value);
            }
        }
        memberList.append(item);
        if (m.section.isEmpty()) {
            missing.append(QStringLiteral("barra %1: sem nome de seção").arg(m.memberId));
        }
        if (m.material.isEmpty()) {
            missing.append(QStringLiteral("barra %1: sem nome de material").arg(m.memberId));
        }
    }

    if (members.isEmpty() && connections.isEmpty()) {
        return fail(QStringLiteral("o nó %1 não tem barras").arg(request.nodeId));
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

    QJsonArray options;
    const QList<ExportOption> offered = source.optionsForNode ? source.optionsForNode(request.nodeId) : QList<ExportOption>();
    for (const ExportOption &o : offered) {
        QJsonObject values;
        for (auto it = o.values.constBegin(); it != o.values.constEnd(); ++it) {
            values.insert(it.key(), it.value());
        }
        const auto numbers = [](const auto &list) {
            QJsonArray a;
            for (const auto v : list) {
                a.append(v);
            }
            return a;
        };
        QJsonArray copes;
        for (const ExportCope &c : o.copes) {
            copes.append(QJsonObject {{"top", c.top}, {"length", c.length}, {"depth", c.depth}});
        }
        options.append(QJsonObject {{"connectionId", o.connectionId}, {"memberId", o.memberId}, {"atEnd", o.atEnd}, {"type", o.type}, {"baseType", o.baseType},
                                    {"typeName", o.typeName}, {"group", o.group}, {"values", values}, {"parts", QJsonArray::fromStringList(o.parts)},
                                    {"mesh", QJsonObject {{"points", numbers(o.points)}, {"triangles", numbers(o.triangles)}, {"colors", numbers(o.colors)}}},
                                    {"trimMm", o.trimMm}, {"copes", copes}});
    }

    if (!offered.isEmpty()) {   // a ligacao e as tipologias foram descritas; so o calculo completo dela ainda nao existe
        missing.removeAll(QStringLiteral("chapas, parafusos e soldas do modelo (o Structura não os descreve como o módulo precisa)"));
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
                                    {"options", options},
                                    {"members", memberList},
                                    {"loadCases", loadCases},
                                    {"axes", "esforços de ponta nos eixos locais de cada barra, como a análise os dá (N, N mm)"},
                                    {"missing", QJsonArray::fromStringList(missing)}}}};
}

} // namespace Structura::Cbfem
