#include "ConnectionDuplicateService.h"

#include "app/services/ConnectionHistoryService.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"

#include <QDateTime>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace Structura::App::Services {

using Structura::App::ProjectData::ConnectionVersion;
using Structura::App::ProjectData::NodeConnection;
using Structura::App::ProjectData::ProjectExtras;

namespace {

bool volatileKey(const QString &key)
{
    // supMember entra na identidade do par (em qualquer ordem), nao na comparacao dos dados
    return key == QLatin1String("modifiedAt") || key == QLatin1String("supMember") || key.startsWith(QLatin1String("pad_"));
}

int supportOf(const NodeConnection &c)
{
    return static_cast<int>(c.values.value(QStringLiteral("supMember"), 0.0) + 0.5);
}

/// Par fisico sem ordem; sem barra de apoio a identidade da ligacao e (barra, no).
QPair<int, int> pairOf(const NodeConnection &c)
{
    const int sup = supportOf(c);
    if (sup > 0) {
        return {std::min(c.memberId, sup), std::max(c.memberId, sup)};
    }
    return {c.memberId, 0};
}

int filledCount(const NodeConnection &c)
{
    int n = 0;
    for (auto it = c.values.constBegin(); it != c.values.constEnd(); ++it) {
        if (!volatileKey(it.key())) {
            ++n;
        }
    }
    return n;
}

/// Dados que nao se contradizem: as chaves que as duas trazem tem o mesmo valor (e o mesmo parafuso, se ambas o informam).
bool compatible(const NodeConnection &a, const NodeConnection &b)
{
    if (!a.grade.isEmpty() && !b.grade.isEmpty() && a.grade != b.grade) {
        return false;
    }
    for (auto it = a.values.constBegin(); it != a.values.constEnd(); ++it) {
        if (volatileKey(it.key()) || !b.values.contains(it.key())) {
            continue;
        }
        const double x = it.value(), y = b.values.value(it.key());
        if (std::abs(x - y) > 1e-9 * std::max(1.0, std::max(std::abs(x), std::abs(y)))) {
            return false;
        }
    }
    return true;
}

struct Rank {
    int filled {0};
    qint64 resultAt {0};
    bool history {false};
    bool notProposal {true};
    int id {0};
};

bool better(const Rank &a, const Rank &b)
{
    if (a.filled != b.filled) {
        return a.filled > b.filled;
    }
    if (a.resultAt != b.resultAt) {
        return a.resultAt > b.resultAt;
    }
    if (a.history != b.history) {
        return a.history;
    }
    if (a.notProposal != b.notProposal) {
        return a.notProposal;
    }
    return a.id < b.id;
}

Rank rankOf(const NodeConnection &c, const ProjectExtras &extras)
{
    Rank r;
    r.id = c.id;
    r.filled = filledCount(c);
    r.resultAt = c.verified ? static_cast<qint64>(c.values.value(QStringLiteral("modifiedAt"), 1.0)) : 0;
    if (const auto *h = ConnectionHistoryService::findHistory(extras, c.id); h && !h->versions.isEmpty()) {
        r.history = true;
        r.notProposal = h->versions.last().origin != ConnectionHistoryService::originProposeLighter();
    }
    return r;
}

QString label(int id) { return ConnectionStateService::idLabel(id); }

QString fieldLabel(int type, const QString &key)
{
    for (const auto &def : ConnectionService::fields(type)) {
        if (def.key == key) {
            return def.label;
        }
    }
    return QObject::tr("dado da ligação");
}

} // namespace

ConnectionDuplicateService::Audit ConnectionDuplicateService::audit(const ProjectExtras &extras, const ModelRefs &refs)
{
    Audit out;
    const auto &all = extras.connections;
    // orfas
    for (const NodeConnection &c : all) {
        const int sup = supportOf(c);
        const bool badMember = refs.memberExists && (!refs.memberExists(c.memberId) || (sup > 0 && !refs.memberExists(sup)));
        const bool badNode = refs.nodeExists && c.nodeId > 0 && !refs.nodeExists(c.nodeId);
        if (badMember || badNode) {
            out.orphans.append(c.id);
        }
    }
    const QSet<int> orphanSet(out.orphans.begin(), out.orphans.end());
    // 1. duplicadas: mesmo par, mesmo no, mesma tipologia, dados compativeis (greedy em ordem de numero)
    QVector<int> order;
    for (int i = 0; i < all.size(); ++i) {
        order << i;
    }
    std::sort(order.begin(), order.end(), [&](int x, int y) { return all[x].id < all[y].id; });
    QSet<int> grouped;
    for (int ai = 0; ai < order.size(); ++ai) {
        const NodeConnection &a = all[order[ai]];
        if (grouped.contains(a.id) || orphanSet.contains(a.id)) {
            continue;
        }
        QVector<const NodeConnection *> members {&a};
        for (int bi = ai + 1; bi < order.size(); ++bi) {
            const NodeConnection &b = all[order[bi]];
            if (grouped.contains(b.id) || orphanSet.contains(b.id) || b.type != a.type || b.nodeId != a.nodeId || pairOf(b) != pairOf(a)) {
                continue;
            }
            bool ok = true;
            for (const NodeConnection *m : members) {
                ok = ok && compatible(*m, b);
            }
            if (ok) {
                members.append(&b);
            }
        }
        if (members.size() < 2) {
            continue;
        }
        DuplicateGroup g;
        g.type = a.type;
        g.nodeId = a.nodeId;
        g.memberA = pairOf(a).first;
        g.memberB = pairOf(a).second;
        const NodeConnection *keep = members.first();
        Rank bestRank = rankOf(*keep, extras);
        for (const NodeConnection *m : members) {
            const Rank r = rankOf(*m, extras);
            if (better(r, bestRank)) {
                bestRank = r;
                keep = m;
            }
        }
        g.keepId = keep->id;
        for (const NodeConnection *m : members) {
            grouped.insert(m->id);
            if (m->id == keep->id) {
                continue;
            }
            g.removeIds.append(m->id);
            for (auto it = m->values.constBegin(); it != m->values.constEnd(); ++it) {
                if (!volatileKey(it.key()) && !keep->values.contains(it.key()) && !g.mergedValues.contains(it.key())) {
                    g.mergedValues.insert(it.key(), it.value());
                    g.mergedLabels << fieldLabel(a.type, it.key());
                }
            }
        }
        g.keepReason = QObject::tr("%1 campos preenchidos").arg(bestRank.filled);
        if (g.removeIds.size() >= 1) {
            QStringList why;
            for (const int id : g.removeIds) {
                for (const NodeConnection &c : all) {
                    if (c.id == id) {
                        const Rank rr = rankOf(c, extras);
                        if (rr.filled != bestRank.filled) {
                            why << QObject::tr("%1 tem %2 campos preenchidos contra %3").arg(label(keep->id)).arg(bestRank.filled).arg(rr.filled);
                        } else if (rr.resultAt != bestRank.resultAt) {
                            why << QObject::tr("o resultado de %1 é mais recente").arg(label(keep->id));
                        } else if (rr.history != bestRank.history) {
                            why << QObject::tr("%1 tem histórico").arg(label(keep->id));
                        } else if (rr.notProposal != bestRank.notProposal) {
                            why << QObject::tr("%1 não é proposta").arg(label(keep->id));
                        } else {
                            why << QObject::tr("empate em tudo: fica a de menor número (%1)").arg(label(keep->id));
                        }
                    }
                }
            }
            why.removeDuplicates();
            g.keepReason = why.join(QStringLiteral("; "));
        }
        out.duplicates.append(g);
    }
    // 2 e 3: agrupa por par fisico entre as que nao entraram em duplicadas como removidas
    QSet<int> removed;
    for (const auto &g : out.duplicates) {
        for (const int id : g.removeIds) {
            removed.insert(id);
        }
    }
    QMap<QPair<int, int>, QVector<const NodeConnection *>> byPair;
    for (const NodeConnection &c : all) {
        if (!removed.contains(c.id) && !orphanSet.contains(c.id) && supportOf(c) > 0) {
            byPair[pairOf(c)].append(&c);
        }
    }
    for (auto it = byPair.constBegin(); it != byPair.constEnd(); ++it) {
        if (it.value().size() < 2) {
            continue;
        }
        QSet<int> types, nodes;
        QVector<int> ids;
        for (const NodeConnection *c : it.value()) {
            types.insert(c->type);
            nodes.insert(c->nodeId);
            ids << c->id;
        }
        const QString pair = QObject::tr("barras %1 e %2").arg(it.key().first).arg(it.key().second);
        if (types.size() > 1) {
            QStringList names;
            for (const NodeConnection *c : it.value()) {
                names << QObject::tr("%1 (%2)").arg(label(c->id), ConnectionService::typeName(c->type));
            }
            out.otherTypes.append({ids, QObject::tr("%1: %2").arg(pair, names.join(QStringLiteral("; ")))});
        }
        if (nodes.size() > 1) {
            QStringList names;
            for (const NodeConnection *c : it.value()) {
                names << QObject::tr("%1 (nó %2)").arg(label(c->id)).arg(c->nodeId);
            }
            out.otherNodes.append({ids, QObject::tr("%1: %2").arg(pair, names.join(QStringLiteral("; ")))});
        }
    }
    return out;
}

QString ConnectionDuplicateService::previewText(const Audit &audit)
{
    QStringList lines;
    int n = 0;
    for (const DuplicateGroup &g : audit.duplicates) {
        QStringList removed;
        for (const int id : g.removeIds) {
            removed << label(id);
        }
        lines << QObject::tr("Grupo %1 — %2, nó %3, barras %4%5").arg(++n).arg(ConnectionService::typeName(g.type)).arg(g.nodeId).arg(g.memberA).arg(g.memberB > 0 ? QObject::tr(" e %1").arg(g.memberB) : QString());
        lines << QObject::tr("   Preservar: %1 (%2)").arg(label(g.keepId), g.keepReason);
        lines << QObject::tr("   Remover: %1").arg(removed.join(QStringLiteral(", ")));
        lines << (g.mergedLabels.isEmpty() ? QObject::tr("   Dados trazidos para a preservada: nenhum")
                                           : QObject::tr("   Dados trazidos para a preservada: %1").arg(g.mergedLabels.join(QStringLiteral("; "))));
    }
    if (!audit.otherTypes.isEmpty()) {
        lines << QString() << QObject::tr("Mesmo par com tipologias diferentes (nada será removido; decida você):");
        for (const auto &g : audit.otherTypes) {
            lines << QStringLiteral("   ") + g.description;
        }
    }
    if (!audit.otherNodes.isEmpty()) {
        lines << QString() << QObject::tr("Mesma ligação física registrada em nós diferentes (nada será removido; decida você):");
        for (const auto &g : audit.otherNodes) {
            lines << QStringLiteral("   ") + g.description;
        }
    }
    if (!audit.orphans.isEmpty()) {
        QStringList ids;
        for (const int id : audit.orphans) {
            ids << label(id);
        }
        lines << QString() << QObject::tr("Órfãs — barra ou nó que não existe mais no modelo (nada será removido): %1").arg(ids.join(QStringLiteral(", ")));
    }
    return lines.join(QLatin1Char('\n'));
}

QList<int> ConnectionDuplicateService::apply(ProjectExtras &extras, const Audit &audit, QVector<QPair<int, NodeConnection>> *removedOut)
{
    QList<int> removedIds;
    for (const DuplicateGroup &g : audit.duplicates) {
        NodeConnection *keep = nullptr;
        for (auto &c : extras.connections) {
            if (c.id == g.keepId) {
                keep = &c;
            }
        }
        if (!keep) {
            continue;
        }
        const NodeConnection previous = *keep;
        QStringList notes;
        for (const int id : g.removeIds) {
            int versions = 0;
            if (const auto *h = ConnectionHistoryService::findHistory(extras, id)) {
                versions = static_cast<int>(h->versions.size());
            }
            notes << (versions > 0 ? QObject::tr("%1 (%2 versão(ões) no histórico)").arg(label(id)).arg(versions) : label(id));
        }
        for (auto it = g.mergedValues.constBegin(); it != g.mergedValues.constEnd(); ++it) {
            keep->values[it.key()] = it.value();
        }
        if (!g.mergedValues.isEmpty()) {
            keep->verified = false;   // o resultado guardado era dos dados anteriores
        }
        keep->values[QStringLiteral("modifiedAt")] = static_cast<double>(QDateTime::currentSecsSinceEpoch());
        QString note = QObject::tr("Duplicadas removidas e incorporadas a esta ligação: %1.").arg(notes.join(QStringLiteral(", ")));
        if (!g.mergedLabels.isEmpty()) {
            note += QObject::tr(" Dados trazidos: %1.").arg(g.mergedLabels.join(QStringLiteral("; ")));
        }
        ConnectionHistoryService::recordVersion(extras, *keep, QObject::tr("Limpeza de duplicadas"), {}, note, 0, previous);
        for (const int id : g.removeIds) {
            for (int i = 0; i < extras.connections.size(); ++i) {
                if (extras.connections.at(i).id == id) {
                    if (removedOut) {
                        removedOut->append({i, extras.connections.at(i)});
                    }
                    extras.noteConnectionRemoved(id);
                    extras.connections.removeAt(i);
                    removedIds << id;
                    break;
                }
            }
        }
    }
    return removedIds;
}

} // namespace Structura::App::Services
