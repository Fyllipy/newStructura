#include "app/services/ConnectionCopyReport.h"

#include "design/Connections.h"

#include <QObject>

namespace Structura::App::Services {

void ConnectionCopyReport::add(const Structura::App::ProjectData::NodeConnection &connection, bool haveForces, const ConnectionService::Evaluation &evaluation)
{
    Entry entry;
    entry.nodeId = connection.nodeId;
    entry.memberId = connection.memberId;
    entry.eta = evaluation.maxRatio;
    entry.governing = evaluation.governing;
    const auto summary = evaluation.summary();
    const bool domainBlocked = !ConnectionService::domainViolations(connection).isEmpty();   // independe dos esforcos
    auto firstCause = [&]() { return summary.problems.empty() ? QString() : QString::fromStdString(summary.problems.front()); };
    if (!haveForces) {
        // sem esforcos nada de resistencia vale; so o que independe deles (dominio dos campos) segue valendo
        entry.kind = domainBlocked ? Kind::NotVerifiable : Kind::NoForces;
        entry.cause = domainBlocked ? firstCause() : QString();
    } else if (summary.failed > 0) {
        entry.kind = Kind::Fails;   // reprovacao tem precedencia sobre nao verificavel
    } else if (summary.unverifiable > 0 || summary.status != Structura::Design::Connections::Summary::Approved) {
        entry.kind = Kind::NotVerifiable;
        entry.cause = firstCause();
    } else {
        entry.kind = Kind::Passes;
    }
    m_entries.append(entry);
}

int ConnectionCopyReport::count(Kind kind) const
{
    int n = 0;
    for (const Entry &e : m_entries) {
        n += e.kind == kind ? 1 : 0;
    }
    return n;
}

bool ConnectionCopyReport::needsAttention(bool analysisRan) const
{
    return !analysisRan || count(Kind::Fails) > 0 || count(Kind::NotVerifiable) > 0 || count(Kind::NoForces) > 0;
}

QString ConnectionCopyReport::details(bool analysisRan) const
{
    QStringList parts;
    auto listOf = [this](Kind kind, auto describe) {
        QStringList lines;
        for (const Entry &e : m_entries) {
            if (e.kind == kind) {
                lines << QObject::tr("• nó %1, viga %2%3").arg(e.nodeId).arg(e.memberId).arg(describe(e));
            }
        }
        return lines.join(QLatin1Char('\n'));
    };
    if (!analysisRan) {
        parts << QObject::tr("Não foi possível obter os esforços (rode a análise): as cópias ficam sem verificação.");
    }
    if (const int n = count(Kind::Fails); n > 0) {
        parts << QObject::tr("%1 não atende(m) e fica(m) em vermelho:\n%2").arg(n).arg(listOf(Kind::Fails, [](const Entry &e) {
            return e.eta >= Structura::Design::Connections::kFailedRatioCap ? QObject::tr(": sem resistência (%1)").arg(e.governing)
                                                                           : QObject::tr(": η = %1 (%2)").arg(e.eta, 0, 'f', 2).arg(e.governing);
        }));
    }
    if (const int n = count(Kind::NotVerifiable); n > 0) {
        parts << QObject::tr("%1 NÃO VERIFICÁVEL(is) — não são aprovação nem reprovação; corrija o dado indicado:\n%2").arg(n).arg(listOf(Kind::NotVerifiable, [](const Entry &e) {
            return e.cause.isEmpty() ? QString() : QStringLiteral(": ") + e.cause;
        }));
    }
    if (const int n = count(Kind::NoForces); n > 0 && analysisRan) {
        parts << QObject::tr("%1 sem esforços no nó de destino (barra sem resultado da análise):\n%2").arg(n).arg(listOf(Kind::NoForces, [](const Entry &) { return QString(); }));
    }
    if (parts.isEmpty() && analysisRan) {
        parts << QObject::tr("Todas atendem à resistência para os esforços dos nós de destino (o comportamento requerido de cada nó de destino não foi avaliado).");
    }
    return parts.join(QStringLiteral("\n\n"));
}

} // namespace Structura::App::Services
