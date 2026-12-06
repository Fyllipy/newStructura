// P1/P11 (Fase 3): chaves obrigatorias por tipologia. Chave ausente sem origem no modelo = NAO VERIFICAVEL "Dados ausentes" com a lista EXATA; o modelo entrega
// o que puder (origem visivel); "Preencher com o valor padrao para eu revisar" nunca age sozinho; chaves nao interpretadas nao sao tocadas.
#include "app/services/ConnectionRequiredKeys.h"
#include "app/services/ConnectionService.h"

#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QRegularExpression>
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
    void initTestCase() { setRequiredKeysEnforcedTypes({}); }   // usa o conjunto em vigor no produto
    void cleanupTestCase() {}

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
            QVERIFY2(reason.contains(ConnectionService::fieldPlace(c.type, key)), qPrintable(reason));   // diz o campo pelo nome (aba e grupo), nao pelo codigo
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

    // Fase 9, frente 2.2: o que o modelo sabe entra sozinho (arquivo novo ou antigo sem os dados), sem sobrescrever o que o usuario gravou e sem criar divergencia nova
    void modelFillsEveryDerivableDataForEachShippedTypologyAndNeverOverwrites()
    {
        auto modelBeam = wBeam();
        modelBeam.geometry = {{QStringLiteral("d"), 313.0}, {QStringLiteral("bf"), 102.0}, {QStringLiteral("tf"), 10.8}, {QStringLiteral("tw"), 6.6}, {QStringLiteral("r"), 8.0}};
        const auto lookup = lookupOf(modelBeam);
        const QStringList derivable {QStringLiteral("beamD"), QStringLiteral("beamDepth"), QStringLiteral("bfl"), QStringLiteral("beamBf"), QStringLiteral("tfl"), QStringLiteral("beamTf"), QStringLiteral("tw"),
                                     QStringLiteral("webT"), QStringLiteral("beamFy"), QStringLiteral("webFy"), QStringLiteral("beamFu"), QStringLiteral("webFu"), QStringLiteral("beamR"),
                                     QStringLiteral("colD"), QStringLiteral("colBf"), QStringLiteral("colTf"), QStringLiteral("colTw"), QStringLiteral("colFy"), QStringLiteral("colFu")};
        int typologiesWithDerivable = 0;
        for (auto it = requiredKeySets().constBegin(); it != requiredKeySets().constEnd(); ++it) {
            const int type = it.key();
            if (!requiredKeysEnforced(type)) {
                continue;
            }
            NodeConnection full = ConnectionService::makeDefault(type, modelBeam, 250.0, 400.0);
            full.id = 1;
            full.nodeId = 10;
            full.memberId = 20;
            NodeConnection old = full;   // "arquivo antigo": sem nenhum dado que o modelo entrega
            QStringList removed;
            for (const QString &key : derivable) {
                if ((it->file.contains(key) || it->model.contains(key)) && old.values.contains(key)) {
                    old.values.remove(key);
                    removed << key;
                }
            }
            if (removed.isEmpty()) {
                continue;
            }
            ++typologiesWithDerivable;
            const QStringList missing = ConnectionService::requiredMissingKeys(old, lookup);
            for (const QString &key : removed) {
                QVERIFY2(!missing.contains(key), qPrintable(QStringLiteral("tipo %1: o modelo entrega o dado e ele ainda e dado como ausente").arg(type)));
            }
            QStringList filled;
            const NodeConnection copy = ConnectionService::withModelFill(old, lookup, &filled);
            for (const QString &key : removed) {
                QVERIFY2(filled.contains(key) && copy.values.contains(key), qPrintable(QStringLiteral("tipo %1: o dado nao foi preenchido pelo modelo").arg(type)));
            }
            // "Usar as dimensoes do modelo" grava o que falta e deixa a ligacao completa
            NodeConnection synced = old;
            QVERIFY(ConnectionService::applyModelDimensions(synced, lookup) > 0);
            for (const QString &key : removed) {
                QVERIFY2(synced.values.contains(key), qPrintable(QStringLiteral("tipo %1: o dado nao foi gravado pela sincronizacao").arg(type)));
            }
            // nunca sobrescreve o que o usuario gravou, nem sinaliza divergencia nova nos dados que so ENTRAM quando faltam
            NodeConnection own = full;
            for (const QString &key : {QStringLiteral("beamR"), QStringLiteral("colD"), QStringLiteral("colFy")}) {
                if (own.values.contains(key)) {
                    own.values[key] = own.values.value(key) + 7.0;
                }
            }
            const NodeConnection kept = ConnectionService::withModelFill(own, lookup);
            for (auto v = own.values.constBegin(); v != own.values.constEnd(); ++v) {
                QCOMPARE(kept.values.value(v.key()), v.value());
            }
            for (const auto &div : ConnectionService::modelDivergences(own, lookup)) {
                QVERIFY2(div.key != QLatin1String("beamR") && div.key != QLatin1String("colD") && div.key != QLatin1String("colFy"), "dado so de preenchimento nao gera divergencia");
            }
        }
        QVERIFY2(typologiesWithDerivable >= 35, qPrintable(QString::number(typologiesWithDerivable)));
    }

    // Fase 9, frente 2.3: dado que falta = mensagem com O QUE, ONDE e POR QUE, nunca o codigo interno
    void missingDataMessageNamesWhatWhereAndWhyWithoutInternalCodes()
    {
        const QString one = ConnectionService::missingDataMessage(4, {QStringLiteral("anchorEmbed")});
        QVERIFY2(one.startsWith(QStringLiteral("Falta informar: Comprimento embutido disponível do chumbador")), qPrintable(one));
        QVERIFY2(one.contains(QStringLiteral("aba Geometria, grupo Chumbadores")), qPrintable(one));
        QVERIFY2(one.contains(QStringLiteral("aderência")), qPrintable(one));
        int checked = 0;
        for (auto it = requiredKeySets().constBegin(); it != requiredKeySets().constEnd(); ++it) {
            const int type = it.key();
            if (!requiredKeysEnforced(type)) {
                continue;
            }
            const NodeConnection full = ConnectionService::makeDefault(type, wBeam(), 250.0, 400.0);
            for (const QString &key : it->file) {
                if (!full.values.contains(key) || key.size() < 3) {
                    continue;
                }
                const QString message = ConnectionService::missingDataMessage(type, {key});
                QVERIFY2(message.startsWith(QStringLiteral("Falta informar:")) && message.contains(QStringLiteral("aba Geometria")), qPrintable(message));
                QVERIFY2(!message.contains(QStringLiteral("chave"), Qt::CaseInsensitive) && !message.contains(QStringLiteral("P1")), qPrintable(message));
                bool labelHasKey = false;   // simbolos de engenharia (fck, fy) fazem parte do rotulo; codigo interno nunca
                for (const auto &def : ConnectionService::fields(type)) {
                    labelHasKey = labelHasKey || (def.key == key && def.label.contains(key));
                }
                QVERIFY2(labelHasKey || !message.contains(QRegularExpression(QStringLiteral("\\b%1\\b").arg(QRegularExpression::escape(key)))), qPrintable(QString::number(type) + QStringLiteral(" ") + key + QStringLiteral(": ") + message));
                ++checked;
            }
        }
        QVERIFY2(checked > 500, qPrintable(QString::number(checked)));
        // a avaliacao devolve a mesma mensagem (e nunca "chave(s)")
        NodeConnection c = ConnectionService::makeDefault(0, wBeam(), 250.0, 400.0);
        c.id = 1;
        c.nodeId = 10;
        c.memberId = 20;
        c.values.remove(QStringLiteral("plateT"));
        const auto violations = ConnectionService::contextViolations(c, ConnectionService::withoutModel());
        QVERIFY(!violations.isEmpty());
        QVERIFY2(violations.first().startsWith(QStringLiteral("Falta informar:")) && violations.first().contains(QStringLiteral("Espessura da chapa")), qPrintable(violations.first()));
        QVERIFY(!violations.first().contains(QStringLiteral("chave"), Qt::CaseInsensitive));
    }

    /// H1: a inclinacao do banzo (skew) vem da geometria do no na verificacao, sem gravar; valor gravado vence; no inexistente continua pedindo o dado.
    void skewComesFromTheNodeGeometryForOldFilesWithoutWritingIt()
    {
        int type = -1;
        for (auto it = requiredKeySets().constBegin(); it != requiredKeySets().constEnd(); ++it) {
            if (requiredKeysEnforced(it.key()) && (it->file.contains(QStringLiteral("skew")) || it->model.contains(QStringLiteral("skew")))) {
                type = it.key();
                break;
            }
        }
        QVERIFY2(type >= 0, "nenhuma tipologia exige skew");
        NodeConnection old = complete(type);   // arquivo antigo: sem skew, com apoio vinculado
        old.values.remove(QStringLiteral("skew"));
        old.values[QStringLiteral("supMember")] = 30.0;
        const auto withSkew = [](std::optional<double> modelValue) {
            return [modelValue](int) {
                auto b = wBeam();
                b.skewToSupport = [modelValue](int, int) { return modelValue; };
                return std::optional<ConnectionService::BeamInfo>(b);
            };
        };
        // sem a geometria do no: continua faltando, com o campo nomeado na mensagem
        QVERIFY(ConnectionService::requiredMissingKeys(old, withSkew(std::nullopt)).contains(QStringLiteral("skew")));
        const QString message = ConnectionService::missingDataMessage(type, QStringList {QStringLiteral("skew")});
        QVERIFY2(message.contains(QStringLiteral("Inclinação")), qPrintable(message));
        // com a geometria: nao falta, o valor do modelo chega a verificacao e o arquivo nao e tocado
        const auto lookup = withSkew(23.5);
        QVERIFY(!ConnectionService::requiredMissingKeys(old, lookup).contains(QStringLiteral("skew")));
        QStringList filled;
        const NodeConnection used = ConnectionService::withModelFill(old, lookup, &filled);
        QVERIFY(filled.contains(QStringLiteral("skew")));
        QCOMPARE(used.values.value(QStringLiteral("skew")), 23.5);
        QVERIFY(!old.values.contains(QStringLiteral("skew")));
        const auto dim = ConnectionService::modelDimension(old, QStringLiteral("skew"), lookup);
        QVERIFY(dim && std::abs(dim->model - 23.5) < 1e-9);
        // barra perpendicular: o modelo entrega 0 e isso tambem conta como informado
        QVERIFY(!ConnectionService::requiredMissingKeys(old, withSkew(0.0)).contains(QStringLiteral("skew")));
        // valor gravado vence o do modelo
        NodeConnection stored = old;
        stored.values[QStringLiteral("skew")] = 10.0;
        QCOMPARE(ConnectionService::withModelFill(stored, lookup).values.value(QStringLiteral("skew")), 10.0);
        QVERIFY(!ConnectionService::modelDimension(stored, QStringLiteral("skew"), lookup).has_value());
    }

    /// Auditoria das chaves (Fase 9, frente 2.1): so escreve o CSV quando STRUCTURA_KEYS_AUDIT aponta uma pasta; nao afirma nada alem de existir.
    void writeKeyAuditWhenAsked()
    {
        const QString dir = qEnvironmentVariable("STRUCTURA_KEYS_AUDIT");
        if (dir.isEmpty()) {
            QSKIP("defina STRUCTURA_KEYS_AUDIT=<pasta> para gerar a auditoria");
        }
        QDir().mkpath(dir);
        QFile out(dir + QStringLiteral("/chaves.csv"));
        QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream ts(&out);
        ts.setEncoding(QStringConverter::Utf8);
        ts << "tipo;chave;lista;classe;vem_no_padrao_da_criacao;rotulo;grupo\n";
        auto modelBeam = wBeam();   // secao como o modelo a entrega: geometria da secao e aco da barra
        modelBeam.geometry = {{QStringLiteral("d"), 313.0}, {QStringLiteral("bf"), 102.0}, {QStringLiteral("tf"), 10.8}, {QStringLiteral("tw"), 6.6}};
        const auto lookup = lookupOf(modelBeam);
        for (auto it = requiredKeySets().constBegin(); it != requiredKeySets().constEnd(); ++it) {
            const int type = it.key();
            if (!requiredKeysEnforced(type)) {
                continue;
            }
            NodeConnection base = ConnectionService::makeDefault(type, wBeam(), 250.0, 400.0);
            base.id = 1;
            base.nodeId = 10;
            base.memberId = 20;
            if (!base.values.contains(QStringLiteral("supMember"))) {
                base.values[QStringLiteral("supMember")] = 30.0;   // apoio escolhido no modelo
            }
            QHash<QString, ConnectionService::FieldDef> defs;
            for (const auto &f : ConnectionService::fields(type)) {
                defs.insert(f.key, f);
            }
            for (const auto &entry : {std::make_pair(QStringLiteral("file"), it->file), std::make_pair(QStringLiteral("model"), it->model), std::make_pair(QStringLiteral("warn"), it->warn)}) {
                for (const QString &key : entry.second) {
                    QString cls;
                    if (entry.first == QLatin1String("warn")) {
                        cls = QStringLiteral("ii");   // padrao presumido com aviso
                    } else {
                        NodeConnection c = base;
                        c.values.remove(key);
                        cls = ConnectionService::requiredMissingKeys(c, lookup).contains(key) ? QStringLiteral("iii") : QStringLiteral("i");
                    }
                    const auto def = defs.value(key);
                    ts << type << ';' << key << ';' << entry.first << ';' << cls << ';' << (base.values.contains(key) ? 1 : 0) << ';' << QString(def.label).replace(';', ',') << ';' << QString(def.group).replace(';', ',') << '\n';
                }
            }
        }
    }

    void everyShippedTypologyCreatedByTheProgramIsCompleteAndAMissingKeyIsDadosAusentes()
    {
        const auto lookup = lookupOf(wBeam());
        int checked = 0;
        for (auto it = requiredKeySets().constBegin(); it != requiredKeySets().constEnd(); ++it) {
            const int type = it.key();
            if (!requiredKeysEnforced(type)) {
                continue;
            }
            ++checked;
            NodeConnection c = ConnectionService::makeDefault(type, wBeam(), 250.0, 400.0);
            QStringList missing = ConnectionService::requiredMissingKeys(c, lookup);
            if (type == 162 || type == 163) {   // viga de apoio: as dimensoes do apoio vem da escolha da barra de apoio
                for (const QString &k : {QStringLiteral("supD"), QStringLiteral("supBf"), QStringLiteral("supTf"), QStringLiteral("supTw"), QStringLiteral("supR")}) {
                    missing.removeAll(k);
                }
            }
            QVERIFY2(missing.isEmpty(), qPrintable(QStringLiteral("tipo %1 criado pelo programa falta: %2").arg(type).arg(missing.join(QStringLiteral(",")))));
            // tirar uma chave obrigatoria de arquivo (que o modelo nao entrega) vira Dados ausentes com ela na lista
            QString victim;
            for (const QString &k : it->file) {
                if (!k.startsWith(QLatin1String("sup")) && c.values.contains(k)) {
                    victim = k;   // fora as chaves do apoio (dispensadas com supType = 0)
                }
            }
            if (!victim.isEmpty() && c.values.contains(victim)) {
                c.values.remove(victim);
                QVERIFY2(ConnectionService::requiredMissingKeys(c, ConnectionService::withoutModel()).contains(victim), qPrintable(QStringLiteral("tipo %1 chave %2").arg(type).arg(victim)));
            }
        }
        QVERIFY2(checked >= 50, "grupo 1 + grupo 2 em vigor");
    }

    void presumedValuesAreWarnedWithTheirOriginAndWeldFwIsMaterial()
    {
        NodeConnection c = complete(0);
        QVERIFY(ConnectionService::presumedWarnings(c).isEmpty() || !ConnectionService::presumedWarnings(c).join(QStringLiteral(" ")).contains(QStringLiteral("weldFw")));
        c.values.remove(QStringLiteral("weldFw"));
        QVERIFY2(!ConnectionService::requiredMissingKeys(c, ConnectionService::withoutModel()).contains(QStringLiteral("weldFw")), "weldFw e material: nao bloqueia");
        const QString text = ConnectionService::presumedWarnings(c).join(QStringLiteral(" | "));
        QVERIFY2(text.contains(QStringLiteral("fw")) && text.contains(QStringLiteral("padrão do projeto")), qPrintable(text));
        NodeConnection cold = complete(6);
        cold.values.remove(QStringLiteral("thread"));
        QVERIFY(ConnectionService::presumedWarnings(cold).join(QStringLiteral(" ")).contains(QStringLiteral("rosca")));
        // padrao ainda nao revisado tambem aparece
        NodeConnection pending = complete(0);
        pending.values[QStringLiteral("pad_plateT")] = 1.0;
        QVERIFY(ConnectionService::presumedWarnings(pending).join(QStringLiteral(" ")).contains(QStringLiteral("plateT")));
    }

    // Autorizacao 1b: FORA do golden, um 0 explicito nas dimensoes do apoio (chapa soldada no apoio) nunca e dado valido: NAO VERIFICAVEL, jamais um valor calculado
    void explicitZeroSupportDimensionsAreNeverValidData()
    {
        for (const int type : {162, 163}) {
            NodeConnection c = ConnectionService::makeDefault(type, wBeam(), 250.0, 400.0);
            for (const char *k : {"supD", "supBf", "supTf", "supTw", "supR"}) {
                c.values[QString::fromLatin1(k)] = 0.0;
            }
            QVERIFY(c.values.value(QStringLiteral("supType")) != 0.0 || type == 162 || type == 163);
            ConnectionService::Forces f;
            f.shear = 50.0e3;
            f.moment = 30.0e6;
            const auto e = ConnectionService::evaluate(c, f, lookupOf(wBeam()));
            QVERIFY2(!e.approved(), qPrintable(QStringLiteral("tipo %1 aprovou com apoio de dimensoes 0").arg(type)));
            QVERIFY2(e.summary().status != Structura::Design::Connections::Summary::Approved, "zero explicito nao pode aprovar");
            // a verificacao dos dados do apoio diz NAO VERIFICAVEL com a causa (dimensao zero): o zero nunca e dado valido
            bool supportBlocked = false;
            for (const auto &check : e.checks) {
                if (check.status == Structura::Design::Connections::CheckStatus::Unverifiable && check.name.find("perfil de apoio") != std::string::npos
                    && check.reason.find("maior que zero") != std::string::npos) {
                    supportBlocked = true;
                }
            }
            QVERIFY2(supportBlocked, qPrintable(QStringLiteral("tipo %1: zero explicito nas dimensoes do apoio deve dar NAO VERIFICAVEL (d/tf/tw maiores que zero)").arg(type)));
            QVERIFY(ConnectionService::unverifiableCategory(e).size() > 0);
        }
    }

    void unreleasedTypologiesKeepTheOldBehaviourAndNeutralKeysOnlyWarn()
    {
        QVERIFY(requiredKeysEnforced(101));   // grupo 2 liberado
        QVERIFY(!requiredKeysEnforced(181));  // tubular do catalogo: regra propria
        QVERIFY(!requiredKeysEnforced(5));   // tubular: regra propria
        NodeConnection c = complete(6);
        c.values.remove(QStringLiteral("thread"));
        QVERIFY(ConnectionService::requiredMissingKeys(c, ConnectionService::withoutModel()).isEmpty());
        QCOMPARE(ConnectionService::warnedPresumedKeys(c), (QStringList {QStringLiteral("thread")}));
    }
};

QTEST_MAIN(TestRequiredKeys)
#include "TestRequiredKeys.moc"
