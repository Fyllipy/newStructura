#include "app/services/ConnectionStateService.h"
#include "app/services/BaseResistanceService.h"

#include <QCryptographicHash>
#include <QObject>

#include <algorithm>
#include <cmath>

namespace Structura::App::Services {

namespace D = Structura::Design::Connections;
using Structura::App::ProjectData::NodeConnection;

namespace {

QString num(double v)
{
    return QString::number(v, 'g', 12);
}

QString connectionText(const NodeConnection &c)
{
    QString out = QStringLiteral("T%1|N%2|M%3|E%4|G%5|").arg(c.type).arg(c.nodeId).arg(c.memberId).arg(c.atEnd ? 1 : 0).arg(c.grade);
    QStringList keys = c.values.keys();
    std::sort(keys.begin(), keys.end());
    for (const QString &key : keys) {
        if (ConnectionStateService::isDerivedOrVisualKey(key)) {
            continue;   // chaves derivadas do modelo ou apenas visuais (lista unica compartilhada com C6)
        }
        out += key + QLatin1Char('=') + num(c.values.value(key)) + QLatin1Char(';');
    }
    return out;
}

QString stampText(const MemberStamp &m)
{
    return QStringLiteral("[%1|%2|%3|E%4|fy%5|fu%6|%7|L%8|C%9|S%10]")
        .arg(m.memberId).arg(m.section, m.material, num(m.youngMPa), num(m.fy), num(m.fu), m.steelName, num(m.lengthMm)).arg(m.continuousAtNode ? 1 : 0).arg(num(m.skewDeg));
}

} // namespace

bool ConnectionStateService::isDerivedOrVisualKey(const QString &key)
{
    if (key == QLatin1String("modifiedAt") || key == QLatin1String("nmCount")) {
        return true;
    }
    auto isIndexedPrefix = [&](QLatin1String prefix) {
        if (!key.startsWith(prefix) || key.size() <= prefix.size()) {
            return false;
        }
        for (int i = prefix.size(); i < key.size(); ++i) {
            if (!key.at(i).isDigit()) {
                return false;
            }
        }
        return true;
    };
    return isIndexedPrefix(QLatin1String("nm")) || isIndexedPrefix(QLatin1String("ne"));
}

QString ConnectionStateService::storeyStampText(const QVector<MemberStamp> &storeyMembers)
{
    QVector<MemberStamp> sorted = storeyMembers;
    std::sort(sorted.begin(), sorted.end(), [](const MemberStamp &a, const MemberStamp &b) { return a.memberId < b.memberId; });
    QString out;
    for (const MemberStamp &m : sorted) {
        out += stampText(m);
    }
    return out;
}

QString ConnectionStateService::fingerprint(const NodeConnection &connection, const StateContext &ctx)
{
    QString text = connectionText(connection) + QStringLiteral("#M");
    QVector<MemberStamp> members = ctx.members;
    std::sort(members.begin(), members.end(), [](const MemberStamp &a, const MemberStamp &b) { return a.memberId < b.memberId; });
    for (const MemberStamp &m : members) {
        text += stampText(m);
    }
    text += QStringLiteral("#A");
    if (!ctx.storeyFingerprint.isEmpty()) {
        text += ctx.storeyFingerprint;
    } else {
        text += storeyStampText(ctx.storeyMembers);
    }
    text += QStringLiteral("#N");
    QVector<NodeConnection> others = ctx.sameNode;
    std::sort(others.begin(), others.end(), [](const NodeConnection &a, const NodeConnection &b) { return a.id < b.id; });
    for (const NodeConnection &o : others) {
        if (o.id != connection.id) {
            text += QStringLiteral("{%1}").arg(connectionText(o));
        }
    }
    text += QStringLiteral("#D%1|%2|%3|%4#F%5#S%6#V%7").arg(ctx.structuralSystem).arg(ctx.bracingCondition).arg(ctx.defaultSteel).arg(ctx.defaultSteelDeclared ? 1 : 0)
                .arg(ctx.analysisFingerprint, ctx.standardEdition, ctx.engineVersion);
    // o que o modelo mostra de cada barra (secao, familia, aco) e as divergencias resultantes
    text += QStringLiteral("#L");
    if (ctx.lookup) {
        QVector<int> ids;
        ids.append(connection.memberId);
        const int support = static_cast<int>(connection.values.value(QStringLiteral("supMember"), 0.0) + 0.5);
        if (support > 0) {
            ids.append(support);
        }
        for (const MemberStamp &m : ctx.members) {
            if (!ids.contains(m.memberId)) {
                ids.append(m.memberId);
            }
        }
        for (const int id : ids) {
            const auto info = ctx.lookup(id);
            if (!info) {
                text += QStringLiteral("(%1:-)").arg(id);
                continue;
            }
            text += QStringLiteral("(%1:%2|%3|fy%4|fu%5|E%6|").arg(id).arg(info->name, info->family, num(info->fy), num(info->fu), num(info->youngMPa));
            QStringList gk = info->geometry.keys();
            std::sort(gk.begin(), gk.end());
            for (const QString &k : gk) {
                text += k + QLatin1Char('=') + num(info->geometry.value(k)) + QLatin1Char(',');
            }
            text += QLatin1Char(')');
        }
        for (const auto &d : ConnectionService::modelDivergences(connection, ctx.lookup)) {
            text += QStringLiteral("<div %1>").arg(d.key);
        }
    }
    return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
}

Freshness ConnectionStateService::freshness(const ConnectionState &state, const NodeConnection &connection, const StateContext &context)
{
    return !state.fingerprint.isEmpty() && state.fingerprint == fingerprint(connection, context) ? Freshness::Current : Freshness::Stale;
}

ConnectionState ConnectionStateService::fromEvaluation(const NodeConnection &connection, const ConnectionService::Evaluation &evaluation)
{
    ConnectionState state;
    state.connectionId = connection.id;
    const auto summary = evaluation.summary();
    state.failedCount = summary.failed;
    state.unverifiableCount = summary.unverifiable;
    // REPROVACAO TEM PRECEDENCIA sobre nao verificavel; a reprovada que tambem tem nao verificaveis mostra as duas coisas (contagem)
    if (summary.status == D::Summary::Failed) {
        state.resistance = ResistanceStatus::Fails;
        state.eta = std::min(D::reportedRatio(evaluation.checks), D::kFailedRatioCap);
    } else if (summary.status == D::Summary::Approved) {
        state.resistance = ResistanceStatus::Passes;
        state.eta = summary.worstRatio;
    } else {
        state.resistance = ResistanceStatus::Unverifiable;
    }
    if (summary.unverifiable > 0 || evaluation.checks.empty()) {
        state.category = ConnectionService::unverifiableCategory(evaluation);
        state.unverifiableCause = ConnectionService::unverifiableCause(evaluation);
        state.dataMissing = state.unverifiableCause == ConnectionService::UnverifiableCause::MissingInput || state.unverifiableCause == ConnectionService::UnverifiableCause::InvalidInput;
        for (const D::Check &check : evaluation.checks) {
            if (check.status == D::CheckStatus::Unverifiable) {
                state.missingItem = ConnectionService::missingItemOfCheck(check);
                break;
            }
        }
    }
    for (const D::Check &check : evaluation.checks) {
        if (state.resistance == ResistanceStatus::Fails && !check.ok() && check.status != D::CheckStatus::Unverifiable) {
            state.cause = QString::fromStdString(check.name) + QStringLiteral(": ") + QObject::tr("aproveitamento %1").arg(QString::number(std::min(check.ratio(), D::kFailedRatioCap), 'f', 2));
            break;
        }
        if (state.resistance == ResistanceStatus::Unverifiable && check.status == D::CheckStatus::Unverifiable) {
            if (check.origin == D::CheckOrigin::ColumnFlangeLeverNbr && check.reason.find("fileiras tracionadas") != std::string::npos) {
                state.cause = QObject::tr("alavanca na mesa do pilar validada pelo programa só para 1 fileira tracionada; a norma não impõe esse limite");
            } else {
                state.cause = QString::fromStdString(check.name) + QStringLiteral(": ") + QString::fromStdString(check.reason);
            }
            break;
        }
    }
    if (state.cause.isEmpty() && state.resistance == ResistanceStatus::Unverifiable) {
        state.cause = QObject::tr("nenhuma verificação executada");
    }
    return state;
}

ConnectionState ConnectionStateService::compute(const NodeConnection &connection, const StateInputs &inputs)
{
    ConnectionState state;
    state.connectionId = connection.id;
    if (inputs.forces) {
        state = fromEvaluation(connection, ConnectionService::evaluate(connection, *inputs.forces, inputs.context.lookup ? inputs.context.lookup : ConnectionService::MemberLookup(ConnectionService::NoModel {})));
    } else {
        state.resistance = ResistanceStatus::NotRun;
        state.cause = QObject::tr("sem esforços da análise");
    }
    // resposta mecanica: so resistencia e distinto de indisponivel (ES2)
    if (inputs.withMechanical) {
        if (inputs.youngMPa > 0.0) {
            const auto both = ConnectionMechanicalResponseService::evaluateBoth(connection, inputs.youngMPa, 40);
            const bool anyCurve = both.positive.available || both.negative.available;
            const bool anyResistance = both.positive.resistanceOnly || both.negative.resistanceOnly;
            state.mechanical = anyCurve ? MechanicalStatus::Curve : anyResistance ? MechanicalStatus::ResistanceOnly : MechanicalStatus::Unavailable;
            const auto &lead = both.positive.available || both.positive.resistanceOnly ? both.positive : both.negative.available || both.negative.resistanceOnly ? both.negative : both.positive;
            state.mjRdKnm = lead.resistanceKnm > 0.0 ? lead.resistanceKnm : lead.nbrResistanceKnm;
            state.mechanicalNote = QString::fromStdString(lead.message);
            if (inputs.requirement) {
                if (const auto directional = inputs.requirement(both)) {
                    using O = Structura::Design::JointEngine::ComparisonOutcome;
                    state.requiredKind = QString::fromStdString(Structura::Design::JointEngine::requiredKindName(directional->positive.required));
                    if (state.resistance == ResistanceStatus::Unverifiable && state.dataMissing) {
                        state.requirement = RequirementStatus::NotAssessed;
                        state.requirementSummary = QObject::tr("não verificado: dados ausentes");
                    } else {
                        state.requirement = directional->overall == O::Meets ? RequirementStatus::Meets
                                          : directional->overall == O::DoesNotMeet ? RequirementStatus::DoesNotMeet
                                          : directional->overall == O::NotApplicable ? RequirementStatus::NotApplicable
                                                                                     : RequirementStatus::Indeterminate;
                        state.requirementSummary = QString::fromStdString(directional->summary);
                        state.positiveClass = QString::fromStdString(directional->positive.real.classLabel);
                        state.negativeClass = QString::fromStdString(directional->negative.real.classLabel);
                    }
                }
            }
        } else {
            state.mechanical = MechanicalStatus::Unavailable;
            state.mechanicalNote = QObject::tr("módulo de elasticidade do aço da viga não informado: sem resposta mecânica (nada é presumido)");
        }
    }
    if (inputs.withMechanical && BaseStiffnessService::isBase(connection)) {
        // Mj,Rd da base COM tracao (EN 1993-1-8, complementar): so resistencia; nao toca nem Sj,ini nem o requerido nem o veredito da NBR.
        const BaseResistanceResult br = BaseResistanceService::evaluate(connection, inputs.forces);
        state.baseMjRdKnm = br.available ? br.mjRdKnm : 0.0;
        state.baseMjRdCause = br.available ? ConnectionService::UnverifiableCause::None : br.cause;
        QStringList brNote;
        for (const std::string &line : br.lines) {
            brNote << QString::fromStdString(line);
        }
        if (!br.available) {
            brNote.prepend(QObject::tr("Mj,Rd da base com tração (EN 1993-1-8, complementar): ⊘ %1 — %2")
                               .arg(ConnectionService::unverifiableCauseLabel(br.cause), QString::fromStdString(br.reason)));
        }
        state.baseMjRdNote = brNote.join(QLatin1Char('\n'));
        // BASES: so a rigidez inicial, so sem tracao nos chumbadores; nenhuma curva, nenhum Mj,Rd (a Tabela 6.7 nao esta validada). O requerido segue o fluxo
        // acima e fica indeterminado (⁇) sempre que a classificacao 5.2.2.5(2) nao for conclusiva.
        const BaseStiffnessResult base = BaseStiffnessService::evaluate(connection, inputs.forces, inputs.baseColumn, inputs.context.bracingCondition, inputs.youngMPa);
        if (base.available) {
            state.mechanical = MechanicalStatus::StiffnessOnly;
            state.sjIniKnm = base.sjIniKnm;
            state.mjRdKnm = 0.0;
            state.baseStiffnessDeclaration = true;
            QStringList note;
            for (const std::string &line : base.lines) {
                note << QString::fromStdString(line);
            }
            note << QString::fromStdString(base.classification);
            state.mechanicalNote = note.join(QLatin1Char('\n'));
            if (base.classKind == Structura::Design::JointComponents::ColumnBaseClass::Undetermined) {
                state.requirement = RequirementStatus::Indeterminate;
                state.requirementSummary = QObject::tr("⁇ indeterminado: base sem classificação conclusiva (só Sj,ini)");
            }
        } else {
            state.mechanical = MechanicalStatus::Unavailable;
            state.sjIniKnm = 0.0;
            state.mechanicalNote = QString::fromStdString(base.reason);
        }
    }
    state.fingerprint = fingerprint(connection, inputs.context);
    state.freshness = Freshness::Current;
    return state;
}

QString ConnectionStateService::idLabel(int connectionId)
{
    return QStringLiteral("L-%1").arg(connectionId, 3, 10, QLatin1Char('0'));
}

QString ConnectionStateService::resistanceChip(const ConnectionState &state)
{
    QString text = resistanceText(state);
    const bool computed = state.resistance == ResistanceStatus::Passes || state.resistance == ResistanceStatus::Fails;
    if (computed && std::isfinite(state.eta) && state.eta < Structura::Design::Connections::kFailedRatioCap) {
        text += QLatin1Char(' ') + QString::number(state.eta, 'f', 2).replace(QLatin1Char('.'), QLatin1Char(','));
    }
    return text;
}

QString ConnectionStateService::resistanceText(const ConnectionState &state)
{
    switch (state.resistance) {
    case ResistanceStatus::Passes:
        return QObject::tr("✔ atende");
    case ResistanceStatus::Fails:
        return state.unverifiableCount > 0 ? QObject::tr("✖ reprova (+%1 não verificáveis)").arg(state.unverifiableCount) : QObject::tr("✖ reprova");
    case ResistanceStatus::Unverifiable:
        return QObject::tr("⊘ não verificável — %1").arg(unverifiableLabel(state));
    case ResistanceStatus::NotRun:
        break;
    }
    return QObject::tr("○ não calculada");
}

ConnectionService::RequirementVerdict ConnectionStateService::requirementVerdict(const ConnectionState &state)
{
    using RV = ConnectionService::RequirementVerdict;
    switch (state.requirement) {
    case RequirementStatus::Meets: return RV::Meets;
    case RequirementStatus::DoesNotMeet: return RV::DoesNotMeet;
    case RequirementStatus::Indeterminate: return RV::Indeterminate;
    case RequirementStatus::NotApplicable: return RV::NotApplicable;
    case RequirementStatus::NotAssessed: break;
    }
    return RV::NotCalculated;
}

QString ConnectionStateService::unverifiableLabel(const ConnectionState &state)
{
    if (state.category.isEmpty()) {
        return {};
    }
    const QString label = ConnectionService::unverifiableCauseLabel(state.unverifiableCause);
    if (state.dataMissing || state.unverifiableCause == ConnectionService::UnverifiableCause::MethodLimit) {
        const int plus = state.category.lastIndexOf(QLatin1Char('+'));
        const QString extra = plus >= 0 ? QStringLiteral(" ") + state.category.mid(plus) : QString();
        return label + (state.missingItem.isEmpty() ? QString() : QStringLiteral(": ") + state.missingItem) + extra;
    }
    return state.category;
}

QString ConnectionStateService::mechanicalText(const ConnectionState &state)
{
    switch (state.mechanical) {
    case MechanicalStatus::Curve:
        return QObject::tr("● curva M–θ");
    case MechanicalStatus::ResistanceOnly:
        return state.mjRdKnm > 0.0 ? QObject::tr("◐ só resistência (Mj,Rd = %1 kN·m)").arg(QString::number(state.mjRdKnm, 'f', 1)) : QObject::tr("◐ só resistência");
    case MechanicalStatus::StiffnessOnly:
        return QObject::tr("◐ só rigidez (Sj,ini = %1 kN·m/rad)").arg(QString::number(state.sjIniKnm, 'f', 0));
    case MechanicalStatus::Unavailable:
        return state.mechanicalNote.startsWith(QStringLiteral("⁇")) ? QObject::tr("⁇ indeterminado") : QObject::tr("— indisponível");
    case MechanicalStatus::NotComputed:
        break;
    }
    return QObject::tr("○ não calculada");
}

QString ConnectionStateService::stiffnessMethodNote(const ConnectionState &state)
{
    if (state.baseStiffnessDeclaration) {
        return QString::fromStdString(BaseStiffnessResult::declaration());
    }
    return state.mechanical == MechanicalStatus::Curve
               ? QObject::tr("Rigidez e curva M–θ: método dos componentes da EN 1993-1-8:2005, usado como método complementar; a resistência segue a NBR 8800:2024.")
               : QString();
}

QString ConnectionStateService::requirementText(const ConnectionState &state)
{
    if (state.resistance == ResistanceStatus::Unverifiable && state.dataMissing) {
        return QObject::tr("⊘ não verificado: dados ausentes");
    }
    switch (state.requirement) {
    case RequirementStatus::Meets:
        return QObject::tr("✔ atende ao requerido");
    case RequirementStatus::DoesNotMeet:
        return QObject::tr("✖ não atende ao requerido");
    case RequirementStatus::Indeterminate:
        return QObject::tr("⁇ indeterminado");
    case RequirementStatus::NotApplicable:
        return QObject::tr("— não aplicável");
    case RequirementStatus::NotAssessed:
        break;
    }
    return QObject::tr("○ não calculado");
}

QString ConnectionStateService::freshnessText(Freshness freshness)
{
    return freshness == Freshness::Stale ? QObject::tr("⟳ desatualizada") : QString();
}

ConnectionStateService::VisualState ConnectionStateService::visualState(const ConnectionState &state)
{
    if (state.freshness == Freshness::Stale && !state.fingerprint.isEmpty()) {
        return VisualState::Stale;
    }
    switch (state.resistance) {
    case ResistanceStatus::Fails: return VisualState::Fails;
    case ResistanceStatus::Unverifiable: return VisualState::Unverifiable;
    case ResistanceStatus::NotRun: return VisualState::NotCalculated;
    case ResistanceStatus::Passes: break;
    }
    if (state.requirement == RequirementStatus::Meets || state.requirement == RequirementStatus::NotApplicable) {
        return VisualState::Meets;
    }
    // atende a resistencia: requerido NAO atendido = atencao (ambar); indeterminado = marca propria; nao calculado = cinza
    if (state.requirement == RequirementStatus::Indeterminate) {
        return VisualState::Indeterminate;
    }
    return state.requirement == RequirementStatus::NotAssessed ? VisualState::NotCalculated : VisualState::Attention;
}

QString ConnectionStateService::visualSymbol(VisualState v)
{
    switch (v) {
    case VisualState::Meets: return QStringLiteral("✔");
    case VisualState::Attention: return QStringLiteral("▲");
    case VisualState::Fails: return QStringLiteral("✖");
    case VisualState::Unverifiable: return QStringLiteral("⊘");
    case VisualState::NotCalculated: return QStringLiteral("○");
    case VisualState::Indeterminate: return QStringLiteral("⁇");
    case VisualState::Stale: break;
    }
    return QStringLiteral("⟳");
}

QString ConnectionStateService::visualColorHex(VisualState v)
{
    switch (v) {
    case VisualState::Meets: return QStringLiteral("#3caa5a");
    case VisualState::Attention: return QStringLiteral("#e6b428");
    case VisualState::Fails: return QStringLiteral("#cd3232");
    case VisualState::Unverifiable: return QStringLiteral("#8c5ab4");
    case VisualState::NotCalculated: return QStringLiteral("#96a0b0");
    case VisualState::Indeterminate: return QStringLiteral("#e07b39");
    case VisualState::Stale: break;
    }
    return QStringLiteral("#4678be");
}

QString ConnectionStateService::visualColorName(VisualState v)
{
    switch (v) {
    case VisualState::Meets: return QObject::tr("verde");
    case VisualState::Attention: return QObject::tr("âmbar");
    case VisualState::Fails: return QObject::tr("vermelho");
    case VisualState::Unverifiable: return QObject::tr("roxo");
    case VisualState::NotCalculated: return QObject::tr("cinza");
    case VisualState::Indeterminate: return QObject::tr("laranja");
    case VisualState::Stale: break;
    }
    return QObject::tr("azul");
}

QString ConnectionStateService::visualWord(VisualState v)
{
    switch (v) {
    case VisualState::Meets: return QObject::tr("atende (resistência e requerido)");
    case VisualState::Attention: return QObject::tr("atende à resistência; requerido não atende");
    case VisualState::Fails: return QObject::tr("reprova");
    case VisualState::Unverifiable: return QObject::tr("não verificável");
    case VisualState::NotCalculated: return QObject::tr("não calculado");
    case VisualState::Indeterminate: return QObject::tr("atende à resistência; requerido indeterminado");
    case VisualState::Stale: break;
    }
    return QObject::tr("desatualizada");
}

double ConnectionStateService::glyphValue(const ConnectionState &state)
{
    // escala de ConnectionSolids::color: eta > 0 = verde/amarelo/vermelho; 0 = azul; < 0 = cores proprias (-1 cinza, -2 roxo)
    switch (visualState(state)) {
    case VisualState::Meets: return std::clamp(std::max(state.eta, 1e-6), 1e-6, 0.7);
    case VisualState::Attention: return 0.85;
    case VisualState::Fails: return std::max(state.eta, 1.0 + 1e-6);
    case VisualState::Unverifiable: return -2.0;
    case VisualState::NotCalculated: return -1.0;
    case VisualState::Indeterminate: return -3.0;
    case VisualState::Stale: break;
    }
    return 0.0;
}

QString ConnectionStateService::legendHtml()
{
    QStringList rows;
    rows << QObject::tr("<b>Ligações no 3D</b>");
    for (const VisualState v : {VisualState::Meets, VisualState::Attention, VisualState::Fails, VisualState::Unverifiable, VisualState::NotCalculated, VisualState::Stale, VisualState::Indeterminate}) {
        rows << QStringLiteral("<span style='color:%1'>&#9632;</span> %2 <b>%3</b> %4").arg(visualColorHex(v), visualColorName(v), visualSymbol(v), visualWord(v));
    }
    return rows.join(QStringLiteral("<br>"));
}

QString ConnectionStateService::glyphSymbol(const ConnectionState &state)
{
    return visualSymbol(visualState(state));
}

QString ConnectionStateService::overallText(const ConnectionState &state)
{
    QString text;
    if (state.resistance == ResistanceStatus::Passes && state.requirement == RequirementStatus::DoesNotMeet) {
        text = QObject::tr("▲ atende à resistência, não atende ao requerido");
    } else if (state.resistance == ResistanceStatus::Passes && state.requirement == RequirementStatus::Indeterminate) {
        text = QObject::tr("⁇ atende à resistência; requerido indeterminado");
    } else if (state.resistance == ResistanceStatus::Passes && state.requirement == RequirementStatus::NotAssessed) {
        text = QObject::tr("○ atende à resistência; requerido não calculado");
    } else if (state.resistance == ResistanceStatus::Passes) {
        text = state.requirement == RequirementStatus::Meets ? QObject::tr("✔ atende (resistência e requerido)") : QObject::tr("✔ atende à resistência (requerido não se aplica)");
    } else {
        text = resistanceText(state);
    }
    const QString stale = freshnessText(state.freshness);
    return stale.isEmpty() ? text : text + QStringLiteral(" · ") + stale;
}

} // namespace Structura::App::Services
