// P1/P11 (Fase 3): chaves obrigatorias por tipologia. Chave ausente sem origem no modelo = NAO VERIFICAVEL "Dados ausentes" com a lista EXATA; o modelo entrega
// o que puder (origem visivel); "Preencher com o valor padrao para eu revisar" nunca age sozinho; chaves nao interpretadas nao sao tocadas.
#include "app/services/ConnectionRequiredKeys.h"
#include "app/services/ConnectionService.h"

#include <QtTest/QtTest>

using namespace Structura::App::Services;
using Structura::App::ProjectData::NodeConnection;

namespace {

ConnectionService::BeamInfo wBeam()
{
    ConnectionService::BeamInfo b;
    b.name = QStringLiteral("W 310x32.7");
    b.family = QStringLiteral("W Laminado");
    b.depth = 313.0;
    b.bf = 102.0;
    b.tw = 6.6;
    b.tf = 10.8;
    b.area = 4180.0;
    b.fy = 345.0;
    b.fu = 450.0;
    b.youngMPa = 200000.0;
    return b;
}

ConnectionService::MemberLookup lookupOf(const ConnectionService::BeamInfo &beam)
{
    return [beam](int) { return std::optional<ConnectionService::BeamInfo>(beam); };
}

NodeConnection complete(int type)
{
    NodeConnection c = ConnectionService::makeDefault(type, wBeam(), 250.0, 400.0);
    c.id = 1;
    c.nodeId = 10;
    c.memberId = 20;
    return c;
}

bool hasMissingCheck(const ConnectionService::Evaluation &e)
{
    for (const auto &check : e.checks) {
        if (check.name == "Dados ausentes") {
            return true;
        }
    }
    return false;
}

} // namespace

class TestRequiredKeys : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase() { setRequiredKeysEnforcedTypes({0, 1, 2, 3, 4, 6, 7}); }
    void cleanupTestCase() { setRequiredKeysEnforcedTypes({}); }

    void aCompleteConnectionHasNothingMissing()
    {
        for (const int type : {0, 1, 2, 3, 4, 6, 7}) {
            const NodeConnection c = complete(type);
            const QStringList missing = ConnectionService::requiredMissingKeys(c, ConnectionService::withoutModel());
            QVERIFY2(missing.isEmpty(), qPrintable(QStringLiteral("tipo %1 criado pelo programa nao pode faltar chave: %2").arg(type).arg(missing.join(QStringLiteral(",")))));
        }
    }

    void missingKeyWithoutModelIsUnverifiableDadosAusentesWithTheExactList()
    {
        NodeConnection c = complete(0);
        const QStringList removed {QStringLiteral("plateT"), QStringLiteral("weldLeg")};
        for (const QString &key : removed) {
            QVERIFY(c.values.contains(key));
            c.values.remove(key);
        }
        const auto e = ConnectionService::evaluate(c, ConnectionService::Forces {}, ConnectionService::withoutModel());
        QVERIFY2(hasMissingCheck(e), "deve haver a verificacao \"Dados ausentes\"");
        QVERIFY(!e.approved());
        QVERIFY(ConnectionService::gateBlocked(e));
        QString reason;
        for (const auto &check : e.checks) {
            if (check.name == "Dados ausentes") {
                reason = QString::fromStdString(check.reason);
            }
        }
        for (const QString &key : removed) {
            QVERIFY2(reason.contains(key), qPrintable(reason));
        }
        QStringList got = ConnectionService::requiredMissingKeys(c, ConnectionService::withoutModel());
        got.sort();
        QStringList want = removed;
        want.sort();
        QCOMPARE(got, want);   // a lista e exata
        QVERIFY(ConnectionService::unverifiableCategory(e).contains(QStringLiteral("DADOS"), Qt::CaseInsensitive) || !ConnectionService::unverifiableCategory(e).isEmpty());
    }

    void theModelSuppliesWhatItCanAndTheNumbersAreTheSameAsWithTheKeysInTheFile()
    {
        const NodeConnection full = complete(0);
        const auto lookup = lookupOf(wBeam());
        NodeConnection partial = full;
        QStringList removed;
        for (const QString &key : {QStringLiteral("beamDepth"), QStringLiteral("webT"), QStringLiteral("webFy"), QStringLiteral("webFu")}) {
            if (partial.values.contains(key)) {
                partial.values.remove(key);
                removed << key;
            }
        }
        QVERIFY(!removed.isEmpty());
        QStringList filled;
        const NodeConnection copy = ConnectionService::withModelFill(partial, lookup, &filled);
        QVERIFY2(!filled.isEmpty(), "o MemberLookup entrega ao menos uma das chaves removidas");
        for (const QString &key : filled) {
            QVERIFY(copy.values.contains(key));
            QVERIFY2(!ConnectionService::requiredMissingKeys(partial, lookup).contains(key), "o que o modelo entrega nao e ausencia");
        }
        // o arquivo nao e alterado em silencio
        QVERIFY(!partial.values.contains(filled.first()));
        const ConnectionService::Forces forces {};
        const auto withFile = ConnectionService::evaluate(full, forces, lookup);
        const auto withModel = ConnectionService::evaluate(partial, forces, lookup);
        if (ConnectionService::requiredMissingKeys(partial, lookup).isEmpty()) {
            QCOMPARE(withModel.maxRatio, withFile.maxRatio);
            QCOMPARE(withModel.checks.size(), withFile.checks.size());
        }
    }

    void fillWithDefaultsMarksTheOriginAndOnlyThenAllowsVerification()
    {
        NodeConnection c = complete(0);
        c.values.remove(QStringLiteral("plateT"));
        c.values.remove(QStringLiteral("weldLeg"));
        QVERIFY(c.values.value(QStringLiteral("zzz_unknown_key"), -1.0) < 0.0);
        c.values[QStringLiteral("zzz_unknown_key")] = 42.0;   // chave nao interpretada: nunca e apagada nem alterada
        const NodeConnection before = c;
        // nada acontece sozinho
        QVERIFY(hasMissingCheck(ConnectionService::evaluate(c, ConnectionService::Forces {}, ConnectionService::withoutModel())));
        QCOMPARE(c.values, before.values);
        const QStringList filled = ConnectionService::fillMissingWithDefaults(c, ConnectionService::withoutModel());
        QVERIFY(filled.contains(QStringLiteral("plateT")) && filled.contains(QStringLiteral("weldLeg")));
        QCOMPARE(ConnectionService::pendingDefaultKeys(c), (QStringList {QStringLiteral("plateT"), QStringLiteral("weldLeg")}));   // origem "padrao (revisar)"
        QCOMPARE(c.values.value(QStringLiteral("zzz_unknown_key")), 42.0);
        QVERIFY(!hasMissingCheck(ConnectionService::evaluate(c, ConnectionService::Forces {}, ConnectionService::withoutModel())));
        QVERIFY(ConnectionService::requiredMissingKeys(c, ConnectionService::withoutModel()).isEmpty());
    }

    void unreleasedTypologiesKeepTheOldBehaviourAndNeutralKeysOnlyWarn()
    {
        QVERIFY(!requiredKeysEnforced(101));
        QVERIFY(!requiredKeysEnforced(5));   // tubular: regra propria
        NodeConnection c = complete(6);
        c.values.remove(QStringLiteral("thread"));
        QVERIFY(ConnectionService::requiredMissingKeys(c, ConnectionService::withoutModel()).isEmpty());
        QCOMPARE(ConnectionService::warnedPresumedKeys(c), (QStringList {QStringLiteral("thread")}));
    }
};

QTEST_MAIN(TestRequiredKeys)
#include "TestRequiredKeys.moc"
