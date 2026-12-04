#pragma once

// Fase 4 — C6: nucleo do historico e versoes das ligacoes (sem UI).
// Regras de engenharia (PLANO_FASE4_C6.md, E1-E9):
//   - Sem limite automatico de retencao: nenhuma versao e apagada automaticamente.
//   - Resumo da epoca com campos separados (resistencia, requerido, eta_max, Sj,ini +/-, Mj,Rd +/-, modelFingerprint).
//   - Diff de parametros usa a lista unica `ConnectionStateService::isDerivedOrVisualKey(key)` (ignora modifiedAt, nmCount, nm*, ne*).
//   - Restaurar versao vK cria v(N+1) com origem "Restauração de vK", nunca apagando o passado.
//   - Arquivos sem historico abrem com v1 implicita somente em memoria, sem gravar nada ate a primeira edicao real.
//   - Versao antiga incompativel com o modelo atual (barra removida, no alterado ou perfil incompativel) resulta em
//     "⊘ não verificável — versão incompatível com o modelo atual", nunca erro.

#include "app/ProjectDataTypes.h"
#include "app/services/ConnectionMechanicalResponseService.h"
#include "app/services/ConnectionService.h"
#include "app/services/ConnectionStateService.h"

#include <QDateTime>
#include <QSet>
#include <QString>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <optional>

namespace Structura::App::Services {

struct ConnectionParameterDiff {
    QString key;
    QString valueA;
    QString valueB;
    bool numeric {false};
    double delta {0.0};
};

struct ConnectionVersionModelCheck {
    bool compatible {true};
    QString statusText;   ///< vazio quando compativel; "⊘ não verificável — versão incompatível com o modelo atual" quando incompativel
    QString detail;       ///< motivo especifico (barra removida, no alterado, perfil incompativel)
};

class ConnectionHistoryService
{
public:
    using NodeConnection = Structura::App::ProjectData::NodeConnection;
    using ConnectionEraSummary = Structura::App::ProjectData::ConnectionEraSummary;
    using ConnectionVersion = Structura::App::ProjectData::ConnectionVersion;
    using ConnectionHistory = Structura::App::ProjectData::ConnectionHistory;
    using ProjectExtras = Structura::App::ProjectData::ProjectExtras;

    static QString originCreation() { return QStringLiteral("Criação"); }
    static QString originEdit() { return QStringLiteral("Edição"); }
    static QString originReplaceTypology() { return QStringLiteral("Substituir tipologia"); }
    static QString originModelDimensions() { return QStringLiteral("Dimensões do modelo"); }
    static QString originDefaultsToReview() { return QStringLiteral("Padrão a revisar"); }
    static QString originProposeLighter() { return QStringLiteral("Proposta mais leve"); }
    static QString originRestore(int versionNumber) { return QStringLiteral("Restauração de v%1").arg(versionNumber); }
    static QString originReplica(int sourceConnectionId) { return QStringLiteral("Réplica de L-%1").arg(sourceConnectionId); }

    static QString incompatibleModelStatusText()
    {
        return QStringLiteral("⊘ não verificável — versão incompatível com o modelo atual");
    }

    /// Monta o resumo informativo da epoca com campos separados (E3).
    [[nodiscard]] static ConnectionEraSummary eraFromState(const ConnectionState *state,
                                                           const ConnectionMechanicalBoth *mech = nullptr,
                                                           const QString &modelFingerprint = {})
    {
        ConnectionEraSummary era;
        era.modelFingerprint = modelFingerprint;
        if (state) {
            era.resistanceVerdict = ConnectionStateService::resistanceText(*state);
            era.requirementVerdict = ConnectionStateService::requirementText(*state);
            era.etaMax = state->eta;
            if (era.modelFingerprint.isEmpty()) {
                era.modelFingerprint = state->fingerprint;
            }
        }
        if (mech) {
            if (mech->positive.available || mech->positive.resistanceOnly) {
                era.sjIniPos = mech->positive.initialStiffnessKnm;
                era.mjRdPos = mech->positive.available ? mech->positive.resistanceKnm : mech->positive.nbrResistanceKnm;
            }
            if (mech->negative.available || mech->negative.resistanceOnly) {
                era.sjIniNeg = mech->negative.initialStiffnessKnm;
                era.mjRdNeg = mech->negative.available ? mech->negative.resistanceKnm : mech->negative.nbrResistanceKnm;
            }
        }
        return era;
    }

    /// Retorna ponteiro para o historico explicito da ligacao (nullptr se nao existe).
    [[nodiscard]] static ConnectionHistory *findHistory(ProjectExtras &extras, int connectionId)
    {
        for (auto &h : extras.connectionHistories) {
            if (h.connectionId == connectionId) {
                return &h;
            }
        }
        return nullptr;
    }

    [[nodiscard]] static const ConnectionHistory *findHistory(const ProjectExtras &extras, int connectionId)
    {
        for (const auto &h : extras.connectionHistories) {
            if (h.connectionId == connectionId) {
                return &h;
            }
        }
        return nullptr;
    }

    [[nodiscard]] static bool hasExplicitHistory(const ProjectExtras &extras, int connectionId)
    {
        const auto *h = findHistory(extras, connectionId);
        return h != nullptr && !h->versions.isEmpty();
    }

    /// Registra uma nova versao imutavel (sem limite automatico de retencao).
    /// Se a ligacao ainda nao tinha historico explicito e `previousSnapshot` for fornecido (ex.: 1a edicao de arquivo antigo),
    /// grava primeiro a v1 implicita (estado anterior) antes de gravar a nova versao v2.
    static int recordVersion(ProjectExtras &extras,
                             const NodeConnection &connection,
                             const QString &origin,
                             const ConnectionEraSummary &era = {},
                             const QString &note = {},
                             qint64 epochOverride = 0,
                             const std::optional<NodeConnection> &previousSnapshot = std::nullopt)
    {
        if (connection.id <= 0) {
            return 0;
        }
        ConnectionHistory *history = findHistory(extras, connection.id);
        if (!history) {
            ConnectionHistory fresh;
            fresh.connectionId = connection.id;
            fresh.nextVersionNumber = 1;
            extras.connectionHistories.append(fresh);
            history = &extras.connectionHistories.last();
        }
        int nextVer = std::max(1, history->nextVersionNumber);
        for (const auto &v : history->versions) {
            nextVer = std::max(nextVer, v.versionNumber + 1);
        }
        if (history->versions.isEmpty() && previousSnapshot.has_value() && previousSnapshot->id == connection.id) {
            ConnectionVersion base;
            base.versionNumber = nextVer++;
            base.timestampEpoch = static_cast<qint64>(previousSnapshot->values.value(QStringLiteral("modifiedAt"), 0.0));
            base.origin = originCreation();
            base.snapshot = *previousSnapshot;
            history->versions.append(base);
        }
        ConnectionVersion ver;
        ver.versionNumber = nextVer++;
        ver.timestampEpoch = epochOverride > 0 ? epochOverride : QDateTime::currentSecsSinceEpoch();
        ver.origin = origin;
        ver.note = note;
        ver.snapshot = connection;
        ver.era = era;
        history->versions.append(ver);
        history->nextVersionNumber = nextVer;
        return ver.versionNumber;
    }

    /// E9: devolve as versoes da ligacao. Se o arquivo nao possui historico explicito, retorna uma v1 implicita em memoria
    /// sem alterar `extras` nem gravar nada em disco.
    [[nodiscard]] static QVector<ConnectionVersion> versionsOf(const ProjectExtras &extras, const NodeConnection &currentConnection)
    {
        if (const auto *h = findHistory(extras, currentConnection.id); h && !h->versions.isEmpty()) {
            return h->versions;
        }
        if (currentConnection.id <= 0) {
            return {};
        }
        ConnectionVersion implicitV1;
        implicitV1.versionNumber = 1;
        implicitV1.timestampEpoch = static_cast<qint64>(currentConnection.values.value(QStringLiteral("modifiedAt"), 0.0));
        implicitV1.origin = originCreation();
        implicitV1.snapshot = currentConnection;
        return {implicitV1};
    }

    /// Restaura a versao `targetVersion` criando v(N+1) com origem "Restauração de vK", sem apagar nenhuma versao anterior.
    [[nodiscard]] static std::optional<int> restoreVersion(ProjectExtras &extras,
                                                           int connectionId,
                                                           int targetVersion,
                                                           const ConnectionEraSummary &era = {},
                                                           qint64 epochOverride = 0)
    {
        const ConnectionHistory *history = findHistory(extras, connectionId);
        if (!history) {
            return std::nullopt;
        }
        const ConnectionVersion *found = nullptr;
        for (const auto &v : history->versions) {
            if (v.versionNumber == targetVersion) {
                found = &v;
                break;
            }
        }
        if (!found) {
            return std::nullopt;
        }
        NodeConnection restored = found->snapshot;
        restored.id = connectionId;
        const qint64 now = epochOverride > 0 ? epochOverride : QDateTime::currentSecsSinceEpoch();
        restored.values[QStringLiteral("modifiedAt")] = static_cast<double>(now);
        bool updatedCurrent = false;
        for (auto &c : extras.connections) {
            if (c.id == connectionId) {
                c = restored;
                updatedCurrent = true;
                break;
            }
        }
        if (!updatedCurrent) {
            return std::nullopt;
        }
        return recordVersion(extras, restored, originRestore(targetVersion), era, {}, now);
    }

    /// E4: diff de parametros entre duas versoes/snapshots usando a mesma lista unica `ConnectionStateService::isDerivedOrVisualKey`.
    [[nodiscard]] static QVector<ConnectionParameterDiff> diffParameters(const NodeConnection &a, const NodeConnection &b)
    {
        QVector<ConnectionParameterDiff> diffs;
        auto addStr = [&](const QString &key, const QString &va, const QString &vb) {
            if (va != vb) {
                diffs.append({key, va, vb, false, 0.0});
            }
        };
        if (a.type != b.type) {
            addStr(QStringLiteral("type"), QString::number(a.type), QString::number(b.type));
        }
        if (a.nodeId != b.nodeId) {
            addStr(QStringLiteral("nodeId"), QString::number(a.nodeId), QString::number(b.nodeId));
        }
        if (a.memberId != b.memberId) {
            addStr(QStringLiteral("memberId"), QString::number(a.memberId), QString::number(b.memberId));
        }
        if (a.atEnd != b.atEnd) {
            addStr(QStringLiteral("atEnd"), a.atEnd ? QStringLiteral("1") : QStringLiteral("0"), b.atEnd ? QStringLiteral("1") : QStringLiteral("0"));
        }
        if (a.grade != b.grade) {
            addStr(QStringLiteral("grade"), a.grade, b.grade);
        }

        QSet<QString> keySet;
        for (auto it = a.values.constBegin(); it != a.values.constEnd(); ++it) {
            keySet.insert(it.key());
        }
        for (auto it = b.values.constBegin(); it != b.values.constEnd(); ++it) {
            keySet.insert(it.key());
        }
        QStringList keys = keySet.values();
        std::sort(keys.begin(), keys.end());
        for (const QString &key : keys) {
            if (ConnectionStateService::isDerivedOrVisualKey(key)) {
                continue;
            }
            const bool hasA = a.values.contains(key);
            const bool hasB = b.values.contains(key);
            const double va = a.values.value(key, 0.0);
            const double vb = b.values.value(key, 0.0);
            if (hasA && hasB) {
                if (std::abs(va - vb) > 1e-9) {
                    diffs.append({key, QString::number(va, 'g', 10), QString::number(vb, 'g', 10), true, vb - va});
                }
            } else if (hasA && !hasB) {
                diffs.append({key, QString::number(va, 'g', 10), QStringLiteral("—"), false, 0.0});
            } else if (!hasA && hasB) {
                diffs.append({key, QStringLiteral("—"), QString::number(vb, 'g', 10), false, 0.0});
            }
        }
        return diffs;
    }

    /// E5: verifica se uma versao antiga e compativel com o modelo atual para comparacao justa.
    /// Se a barra foi removida, o no mudou ou o perfil atual e incompativel com a tipologia da versao,
    /// devolve `compatible = false` e `statusText = "⊘ não verificável — versão incompatível com o modelo atual"`, nunca erro.
    [[nodiscard]] static ConnectionVersionModelCheck checkCompatibilityWithCurrentModel(const ConnectionVersion &version,
                                                                                        const NodeConnection &currentConnection,
                                                                                        const ConnectionService::MemberLookup &lookup)
    {
        ConnectionVersionModelCheck res;
        const NodeConnection &snap = version.snapshot;
        if (currentConnection.nodeId > 0 && snap.nodeId != currentConnection.nodeId) {
            res.compatible = false;
            res.statusText = incompatibleModelStatusText();
            res.detail = QStringLiteral("nó alterado (versão: %1, atual: %2)").arg(snap.nodeId).arg(currentConnection.nodeId);
            return res;
        }
        if (currentConnection.memberId > 0 && snap.memberId != currentConnection.memberId) {
            res.compatible = false;
            res.statusText = incompatibleModelStatusText();
            res.detail = QStringLiteral("barra principal alterada (versão: %1, atual: %2)").arg(snap.memberId).arg(currentConnection.memberId);
            return res;
        }
        if (lookup) {
            const auto beam = lookup(snap.memberId);
            if (!beam.has_value()) {
                res.compatible = false;
                res.statusText = incompatibleModelStatusText();
                res.detail = QStringLiteral("barra %1 removida do modelo atual").arg(snap.memberId);
                return res;
            }
            const int supId = static_cast<int>(snap.values.value(QStringLiteral("supMember"), 0.0) + 0.5);
            if (supId > 0 && !lookup(supId).has_value()) {
                res.compatible = false;
                res.statusText = incompatibleModelStatusText();
                res.detail = QStringLiteral("barra de apoio %1 removida do modelo atual").arg(supId);
                return res;
            }
            const QStringList violations = ConnectionService::profileViolations(snap, lookup);
            if (!violations.isEmpty()) {
                res.compatible = false;
                res.statusText = incompatibleModelStatusText();
                res.detail = QStringLiteral("perfil atual incompatível com a tipologia da versão (%1)").arg(violations.first());
                return res;
            }
        }
        return res;
    }
};

} // namespace Structura::App::Services
