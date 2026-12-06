// Fase 9, frente 3: auditoria e limpeza de ligacoes iguais ou redundantes (grupos, desempates, orfas, mescla, historico, desfazer).
#include "app/services/ConnectionCatalog.h"
#include "app/services/ConnectionDuplicateService.h"
#include "app/services/ConnectionHistoryService.h"
#include "app/services/ConnectionService.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QtTest/QtTest>

using namespace Structura::App::Services;
using Structura::App::ProjectData::NodeConnection;
using Structura::App::ProjectData::ProjectExtras;

namespace {

ConnectionService::BeamInfo beam()
{
    ConnectionService::BeamInfo b;
    b.name = QStringLiteral("W 310x32.7");
    b.family = QStringLiteral("W Laminado");
    b.depth = 313.0;
    b.bf = 102.0;
    b.tw = 6.6;
    b.tf = 10.8;
    b.fy = 345.0;
    b.fu = 450.0;
    return b;
}

NodeConnection conn(int id, int node, int member, int support, int type = NodeConnection::kShearTab)
{
    NodeConnection c = ConnectionService::makeDefault(type, beam(), 250.0, 400.0);
    c.id = id;
    c.nodeId = node;
    c.memberId = member;
    if (support > 0) {
        c.values[QStringLiteral("supMember")] = support;
    }
    return c;
}

ProjectExtras extrasOf(const QVector<NodeConnection> &list)
{
    ProjectExtras e;
    e.connections = list;
    for (const auto &c : list) {
        e.noteConnectionRemoved(c.id);
    }
    return e;
}

const ConnectionDuplicateService::DuplicateGroup *groupWith(const ConnectionDuplicateService::Audit &a, int id)
{
    for (const auto &g : a.duplicates) {
        if (g.keepId == id || g.removeIds.contains(id)) {
            return &g;
        }
    }
    return nullptr;
}

} // namespace

class TestConnectionDuplicates : public QObject
{
    Q_OBJECT
private slots:
    void samePairInAnyOrderSameTypeAndCompatibleDataIsADuplicateGroup()
    {
        const ProjectExtras e = extrasOf({conn(1, 10, 14, 18), conn(2, 10, 18, 14), conn(3, 10, 14, 18), conn(4, 10, 14, 19)});
        const auto audit = ConnectionDuplicateService::audit(e);
        QCOMPARE(audit.duplicates.size(), 1);
        const auto &g = audit.duplicates.first();
        QCOMPARE(g.removeIds.size() + 1, 3);   // 1, 2 e 3 (a 4 e outro par)
        QVERIFY(!g.removeIds.contains(4) && g.keepId != 4);
        QCOMPARE(audit.removableCount(), 2);
        QVERIFY(audit.otherTypes.isEmpty() && audit.otherNodes.isEmpty() && audit.orphans.isEmpty());
    }

    void conflictingDataIsNotADuplicate()
    {
        NodeConnection b = conn(2, 10, 14, 18);
        b.values[QStringLiteral("plateT")] = b.values.value(QStringLiteral("plateT")) + 3.0;   // dado diferente: sao ligacoes diferentes
        const auto audit = ConnectionDuplicateService::audit(extrasOf({conn(1, 10, 14, 18), b}));
        QVERIFY(audit.duplicates.isEmpty());
    }

    void keepsTheMostCompleteThenMostRecentResultThenHistoryThenNonProposalThenLowestNumber()
    {
        // 1) mais campos preenchidos
        NodeConnection poor = conn(1, 10, 14, 18);
        poor.values.remove(QStringLiteral("setback"));
        NodeConnection rich = conn(2, 10, 14, 18);
        auto audit = ConnectionDuplicateService::audit(extrasOf({poor, rich}));
        QCOMPARE(audit.duplicates.first().keepId, 2);
        QVERIFY2(audit.duplicates.first().mergedValues.isEmpty(), "a mais completa nao precisa de nada da outra");
        // 2) resultado mais recente (campos iguais)
        NodeConnection oldRes = conn(3, 10, 14, 18), newRes = conn(4, 10, 14, 18);
        oldRes.verified = true;
        oldRes.values[QStringLiteral("modifiedAt")] = 1000.0;
        newRes.verified = true;
        newRes.values[QStringLiteral("modifiedAt")] = 2000.0;
        audit = ConnectionDuplicateService::audit(extrasOf({oldRes, newRes}));
        QCOMPARE(audit.duplicates.first().keepId, 4);
        // 3) com historico
        ProjectExtras e = extrasOf({conn(5, 10, 14, 18), conn(6, 10, 14, 18)});
        ConnectionHistoryService::recordVersion(e, e.connections[1], ConnectionHistoryService::originEdit());
        audit = ConnectionDuplicateService::audit(e);
        QCOMPARE(audit.duplicates.first().keepId, 6);
        // 4) nao-proposta
        ProjectExtras p = extrasOf({conn(7, 10, 14, 18), conn(8, 10, 14, 18)});
        ConnectionHistoryService::recordVersion(p, p.connections[0], ConnectionHistoryService::originProposeLighter());
        ConnectionHistoryService::recordVersion(p, p.connections[1], ConnectionHistoryService::originEdit());
        audit = ConnectionDuplicateService::audit(p);
        QCOMPARE(audit.duplicates.first().keepId, 8);
        // 5) tudo igual: o menor numero
        audit = ConnectionDuplicateService::audit(extrasOf({conn(9, 10, 14, 18), conn(10, 10, 14, 18)}));
        QCOMPARE(audit.duplicates.first().keepId, 9);
        QVERIFY(audit.duplicates.first().keepReason.contains(QStringLiteral("menor número")));
    }

    void samePairWithOtherTypeOrOtherNodeIsReportedAndNeverRemoved()
    {
        const ProjectExtras e = extrasOf({conn(1, 10, 14, 18), conn(2, 10, 14, 18, NodeConnection::kEndPlate), conn(3, 11, 14, 18)});
        const auto audit = ConnectionDuplicateService::audit(e);
        QVERIFY(audit.duplicates.isEmpty());
        QCOMPARE(audit.removableCount(), 0);
        QCOMPARE(audit.otherTypes.size(), 1);
        QCOMPARE(audit.otherNodes.size(), 1);
        QVERIFY(audit.otherTypes.first().ids.contains(2));
        QVERIFY(audit.otherNodes.first().ids.contains(3));
        const QString text = ConnectionDuplicateService::previewText(audit);
        QVERIFY2(text.contains(QStringLiteral("nada será removido")), qPrintable(text));
    }

    void orphansAreReportedAndNeverGrouped()
    {
        ConnectionDuplicateService::ModelRefs refs;
        refs.memberExists = [](int id) { return id != 99; };
        refs.nodeExists = [](int id) { return id != 77; };
        const ProjectExtras e = extrasOf({conn(1, 10, 14, 18), conn(2, 10, 14, 99), conn(3, 77, 14, 18), conn(4, 10, 14, 99)});
        const auto audit = ConnectionDuplicateService::audit(e, refs);
        QCOMPARE(audit.orphans, (QVector<int> {2, 3, 4}));
        QVERIFY(audit.duplicates.isEmpty());   // as orfas nao entram em grupo (nao ha o que preservar)
    }

    void applyMergesWhatTheKeptLacksRecordsHistoryAndRemovesOnlyTheCopies()
    {
        NodeConnection keep = conn(1, 10, 14, 18);
        keep.values.remove(QStringLiteral("setback"));   // a mais completa e a 2; a 1 ganha o que lhe falta
        NodeConnection other = conn(2, 10, 14, 18);
        NodeConnection third = conn(3, 10, 14, 18);
        third.values.remove(QStringLiteral("setback"));
        third.values[QStringLiteral("extraNote")] = 5.0;   // dado so da terceira
        ProjectExtras e = extrasOf({keep, other, third, conn(4, 10, 20, 21)});
        const auto audit = ConnectionDuplicateService::audit(e);
        QCOMPARE(audit.duplicates.size(), 1);
        QCOMPARE(audit.duplicates.first().keepId, 2);
        QVERIFY(audit.duplicates.first().mergedValues.contains(QStringLiteral("extraNote")));
        QVERIFY2(!audit.duplicates.first().mergedLabels.isEmpty() && !audit.duplicates.first().mergedLabels.join(QString()).contains(QStringLiteral("extraNote")), "a previa nao mostra codigos");
        QVector<QPair<int, NodeConnection>> removed;
        const QList<int> ids = ConnectionDuplicateService::apply(e, audit, &removed);
        QCOMPARE(ids.size(), 2);
        QCOMPARE(e.connections.size(), 2);   // a preservada e a ligacao de outro par
        QVERIFY(e.connections[0].id == 2 && e.connections[1].id == 4);
        QCOMPARE(e.connections[0].values.value(QStringLiteral("extraNote")), 5.0);   // so recebeu o que nao tinha
        QCOMPARE(e.connections[0].values.value(QStringLiteral("plateT")), other.values.value(QStringLiteral("plateT")));   // nada do que ela tinha mudou
        QVERIFY(!e.connections[0].verified);
        const auto *history = ConnectionHistoryService::findHistory(e, 2);
        QVERIFY(history && !history->versions.isEmpty());
        QVERIFY2(history->versions.last().note.contains(QStringLiteral("L-001")) && history->versions.last().note.contains(QStringLiteral("L-003")), qPrintable(history->versions.last().note));
        QCOMPARE(removed.size(), 2);
        QVERIFY(e.nextConnectionId >= 5);
        // desfazer: as removidas voltam nas mesmas posicoes com os mesmos numeros
        for (int n = removed.size() - 1; n >= 0; --n) {
            e.connections.insert(std::min(removed[n].first, static_cast<int>(e.connections.size())), removed[n].second);
        }
        QCOMPARE(e.connections.size(), 4);
    }

    /// Frente 3.3: so escreve o CSV do catalogo (assinaturas por tipologia) quando STRUCTURA_CATALOG_AUDIT aponta uma pasta.
    void writeCatalogSignaturesWhenAsked()
    {
        const QString dir = qEnvironmentVariable("STRUCTURA_CATALOG_AUDIT");
        if (dir.isEmpty()) {
            QSKIP("defina STRUCTURA_CATALOG_AUDIT=<pasta> para gerar as assinaturas do catalogo");
        }
        QDir().mkpath(dir);
        QFile out(dir + QStringLiteral("/catalogo.csv"));
        QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream ts(&out);
        ts.setEncoding(QStringConverter::Utf8);
        ts << "tipo;nome;grupo;base_de_calculo;preset;campos;padroes;verificacoes;assinatura_campos;assinatura_padroes;assinatura_verificacoes"<<'\n';
        auto beamInfo = beam();
        beamInfo.geometry = {{QStringLiteral("d"), 313.0}, {QStringLiteral("bf"), 102.0}, {QStringLiteral("tf"), 10.8}, {QStringLiteral("tw"), 6.6}, {QStringLiteral("r"), 8.0}};
        std::vector<int> types {0, 1, 2, 3, 4, 5, 6, 7};
        for (const auto &e : ConnectionCatalog::entries()) {
            types.push_back(e.id);
        }
        for (const int type : types) {
            const auto *entry = ConnectionCatalog::find(type);
            QStringList keys;
            for (const auto &f : ConnectionService::fields(type)) {
                keys << f.key;
            }
            NodeConnection c = ConnectionService::makeDefault(type, beamInfo, 250.0, 400.0);
            c.id = 1;
            c.nodeId = 10;
            c.memberId = 20;
            QStringList values;
            for (auto it = c.values.constBegin(); it != c.values.constEnd(); ++it) {
                values << QStringLiteral("%1=%2").arg(it.key()).arg(it.value(), 0, 'g', 10);
            }
            ConnectionService::Forces forces;
            forces.shear = 60.0;
            forces.moment = 30.0;
            const auto ev = ConnectionService::evaluate(c, forces, [&](int) { return std::optional<ConnectionService::BeamInfo>(beamInfo); });
            QStringList checks;
            for (const auto &check : ev.checks) {
                checks << QString::fromStdString(check.name);
            }
            QStringList preset;
            if (entry) {
                for (auto it = entry->preset.constBegin(); it != entry->preset.constEnd(); ++it) {
                    preset << QStringLiteral("%1=%2").arg(it.key()).arg(it.value());
                }
            }
            const auto hash = [](const QStringList &l) { return QString::fromLatin1(QCryptographicHash::hash(l.join(QLatin1Char('|')).toUtf8(), QCryptographicHash::Sha1).toHex().left(10)); };
            ts << type << ';' << QString(entry ? entry->name : ConnectionService::typeName(type)).replace(';', ',') << ';' << QString(entry ? entry->group : QString()).replace(';', ',') << ';'
               << ConnectionCatalog::baseType(type) << ';' << preset.join(QStringLiteral(", ")) << ';' << keys.size() << ';' << values.size() << ';' << checks.size() << ';' << hash(keys) << ';' << hash(values) << ';'
               << hash(checks) << '\n';
        }
    }

    void noDuplicatesMeansAnEmptyAuditAndNothingIsChanged()
    {
        ProjectExtras e = extrasOf({conn(1, 10, 14, 18), conn(2, 11, 20, 21)});
        const ProjectExtras before = e;
        const auto audit = ConnectionDuplicateService::audit(e);
        QVERIFY(audit.empty());
        QVERIFY(ConnectionDuplicateService::apply(e, audit).isEmpty());
        QCOMPARE(e.connections.size(), before.connections.size());
    }
};

QTEST_MAIN(TestConnectionDuplicates)
#include "TestConnectionDuplicates.moc"
