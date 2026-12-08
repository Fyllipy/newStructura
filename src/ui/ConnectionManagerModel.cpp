#include "app/services/TypologyCapabilityService.h"
#include "ConnectionManagerModel.h"

#include "app/services/ConnectionService.h"

#include <QDate>
#include <QDateTime>
#include <QMap>
#include <QObject>
#include <QSet>

#include <algorithm>

namespace Structura::UI {

using namespace Structura::App::Services;
using Structura::App::ProjectData::NodeConnection;

void ConnectionManagerModel::setData(const QVector<NodeConnection> &connections, const QHash<int, ConnectionState> &states, const QVector<Pair> &pairs, const std::function<QString(int)> &levelOf)
{
    m_all.clear();
    QSet<QPair<int, int>> covered;
    for (const auto &c : connections) {
        Row row;
        row.id = c.id;
        row.nodeId = c.nodeId;
        row.memberId = c.memberId;
        row.supportId = static_cast<int>(c.values.value(QStringLiteral("supMember"), 0.0) + 0.5);
        row.type = c.type;
        const auto it = states.constFind(c.id);
        if (it != states.constEnd()) {
            row.state = it.value();
        } else {
            row.state.connectionId = c.id;
            row.state.freshness = Freshness::Current;   // sem estado calculado: "nao calculada"
        }
        row.level = levelOf ? levelOf(c.nodeId) : QString();
        row.modifiedAt = static_cast<qint64>(c.values.value(QStringLiteral("modifiedAt"), 0.0));
        covered.insert({c.nodeId, c.memberId});
        m_all.append(row);
    }
    for (const auto &pair : pairs) {
        if (covered.contains({pair.nodeId, pair.memberId})) {
            continue;
        }
        Row row;
        row.proposal = true;
        row.nodeId = pair.nodeId;
        row.memberId = pair.memberId;
        row.supportId = pair.supportId;
        row.level = levelOf ? levelOf(pair.nodeId) : QString();
        m_all.append(row);
    }
}

void ConnectionManagerModel::setSearch(const QString &text)
{
    m_search = text;
}

void ConnectionManagerModel::setFilter(const QString &key)
{
    m_filter = key;
}

void ConnectionManagerModel::setGrouping(const QString &key)
{
    m_grouping = key;
}

QStringList ConnectionManagerModel::columnTitles()
{
    return {QObject::tr("ID"), QObject::tr("Nó"), QObject::tr("Par"), QObject::tr("Tipologia"), QObject::tr("Requerido"), QObject::tr("Resistência"), QObject::tr("Resposta mecânica"),
            QObject::tr("Ao requerido"), QObject::tr("Alterada")};
}

QStringList ConnectionManagerModel::groupings()
{
    return {QStringLiteral("method"), QStringLiteral("none"), QStringLiteral("node"), QStringLiteral("type"), QStringLiteral("level")};
}

QString ConnectionManagerModel::simplified(const QString &text)
{
    QString out;
    const QString decomposed = text.normalized(QString::NormalizationForm_D);
    for (const QChar ch : decomposed) {
        if (ch.category() != QChar::Mark_NonSpacing) {
            out.append(ch.toLower());
        }
    }
    return out;
}

QString ConnectionManagerModel::cell(const Row &row, int column) const
{
    const auto &s = row.state;
    switch (column) {
    case 0: return row.proposal ? QString() : ConnectionStateService::idLabel(row.id);
    case 1: return QString::number(row.nodeId);
    case 2: return row.supportId > 0 ? QStringLiteral("%1 → %2").arg(row.memberId).arg(row.supportId) : QStringLiteral("%1 → —").arg(row.memberId);
    case 3: return row.proposal ? QObject::tr("— proposta (sem ligação)") : ConnectionService::typeName(row.type);
    case 4: return row.proposal || s.requiredKind.isEmpty() ? QStringLiteral("—") : s.requiredKind;
    case 5: return row.proposal ? QStringLiteral("—") : ConnectionStateService::resistanceChip(s);
    // R7/T1: resposta mecanica e comportamento requerido (classificacao) so existem para o grupo do modelo mecanico; nos demais a celula fica oculta (vazia)
    case 6:
    case 7:
        if (row.proposal) {
            return QStringLiteral("—");
        }
        if (TypologyCapabilityService::methodOf(row.type) != AnalysisMethod::MechanicalModel) {
            return {};
        }
        return column == 6 ? ConnectionStateService::mechanicalText(s) : ConnectionStateService::requirementText(s);
    case 8: {
        if (row.proposal) {
            return QString();
        }
        QString text = QStringLiteral("—");   // sem registro persistente: traco de proposito
        if (row.modifiedAt > 0) {
            const QDate day = QDateTime::fromSecsSinceEpoch(row.modifiedAt).date();
            const qint64 age = day.daysTo(QDate::currentDate());
            text = age <= 0 ? QObject::tr("hoje") : age == 1 ? QObject::tr("ontem") : day.toString(QStringLiteral("dd/MM"));
        }
        if (s.freshness == Freshness::Stale && !s.fingerprint.isEmpty()) {
            text += (row.modifiedAt > 0 ? QStringLiteral(" · ") : QStringLiteral(" ")) + ConnectionStateService::freshnessText(Freshness::Stale);
        }
        return text;
    }
    default: break;
    }
    return {};
}

QString ConnectionManagerModel::rowSearchText(const Row &row) const
{
    QStringList parts;
    for (int col = 0; col < 9; ++col) {
        parts << cell(row, col);
    }
    if (!row.proposal) {
        parts << ConnectionStateService::overallText(row.state) << row.state.category << row.state.cause << ConnectionStateService::unverifiableLabel(row.state);
    }
    parts << row.level;
    return simplified(parts.join(QLatin1Char(' ')));
}

bool ConnectionManagerModel::matchesFilter(const Row &row, const QString &filter) const
{
    using VS = ConnectionStateService::VisualState;
    if (filter == QLatin1String("proposals")) {
        return row.proposal;
    }
    if (row.proposal) {
        return filter == QLatin1String("all");
    }
    const auto &s = row.state;
    const VS visual = ConnectionStateService::visualState(s);
    if (filter == QLatin1String("all")) {
        return true;
    }
    if (filter == QLatin1String("passes")) {
        return visual == VS::Meets;
    }
    if (filter == QLatin1String("resistancePasses")) {   // so o eixo da resistencia (nao e filtro salvo da lista)
        return s.resistance == ResistanceStatus::Passes && s.freshness == Freshness::Current;
    }
    if (filter == QLatin1String("fails")) {
        return s.resistance == ResistanceStatus::Fails;
    }
    if (filter == QLatin1String("unverifiable")) {
        return s.resistance == ResistanceStatus::Unverifiable;
    }
    if (filter == QLatin1String("notCalculated")) {
        return visual == VS::NotCalculated;
    }
    if (filter == QLatin1String("stale")) {
        return s.freshness == Freshness::Stale && !s.fingerprint.isEmpty();
    }
    if (filter == QLatin1String("requirementFails")) {
        return s.requirement == RequirementStatus::DoesNotMeet;
    }
    if (filter == QLatin1String("indeterminate")) {
        return s.requirement == RequirementStatus::Indeterminate;
    }
    return true;
}

QVector<ConnectionManagerModel::Row> ConnectionManagerModel::rows() const
{
    QVector<Row> out;
    const QString needle = simplified(m_search.trimmed());
    for (const auto &row : m_all) {
        if (!matchesFilter(row, m_filter)) {
            continue;
        }
        if (!needle.isEmpty() && !rowSearchText(row).contains(needle)) {
            continue;
        }
        out.append(row);
    }
    return out;
}

QVector<ConnectionManagerModel::Group> ConnectionManagerModel::groups() const
{
    const auto visible = rows();
    if (m_grouping == QLatin1String("none")) {
        return {Group {QObject::tr("Todas"), visible}};
    }
    QMap<QString, Group> map;
    for (const auto &row : visible) {
        QString key;
        QString title;
        if (m_grouping == QLatin1String("method")) {
            // a chave numerica ordena os grupos; as propostas (sem metodo) vao por ultimo
            const int order = row.proposal ? 9 : static_cast<int>(TypologyCapabilityService::methodOf(row.type));
            key = QString::number(order);
            title = row.proposal ? QObject::tr("Propostas (sem ligação)") : TypologyCapabilityService::methodTitle(static_cast<AnalysisMethod>(order));
        } else if (m_grouping == QLatin1String("node")) {
            key = QStringLiteral("%1").arg(row.nodeId, 8, 10, QLatin1Char('0'));   // ordenacao natural pelo numero
        } else if (m_grouping == QLatin1String("type")) {
            key = row.proposal ? QObject::tr("Propostas (sem ligação)") : ConnectionService::typeName(row.type);
        } else {
            key = row.level.isEmpty() ? QObject::tr("Sem nível") : row.level;
        }
        if (!map.contains(key)) {
            map.insert(key, Group {title.isEmpty() ? key : title, {}});
        }
        map[key].rows.append(row);
    }
    QVector<Group> out;
    for (auto it = map.begin(); it != map.end(); ++it) {
        Group g = it.value();
        if (m_grouping == QLatin1String("node")) {
            g.title = QObject::tr("Nó %1").arg(g.rows.first().nodeId);
        }
        out.append(g);
    }
    return out;
}

QVector<ConnectionManagerModel::SavedFilter> ConnectionManagerModel::savedFilters() const
{
    const QVector<QPair<QString, QString>> defs = {{QStringLiteral("all"), QObject::tr("Todas")},
                                                   {QStringLiteral("passes"), QObject::tr("✔ Atendem")},
                                                   {QStringLiteral("fails"), QObject::tr("✖ Reprovam")},
                                                   {QStringLiteral("unverifiable"), QObject::tr("⊘ Não verificáveis")},
                                                   {QStringLiteral("notCalculated"), QObject::tr("○ Não calculadas")},
                                                   {QStringLiteral("stale"), QObject::tr("⟳ Desatualizadas")},
                                                   {QStringLiteral("requirementFails"), QObject::tr("▲ Fora do requerido")},
                                                   {QStringLiteral("indeterminate"), QObject::tr("⁇ Indeterminadas")},
                                                   {QStringLiteral("proposals"), QObject::tr("Propostas")}};
    QVector<SavedFilter> out;
    for (const auto &d : defs) {
        SavedFilter f;
        f.key = d.first;
        f.title = d.second;
        for (const auto &row : m_all) {
            const bool counted = f.key == QLatin1String("all") ? !row.proposal : matchesFilter(row, f.key);
            f.count += counted ? 1 : 0;
        }
        out.append(f);
    }
    return out;
}

ConnectionManagerModel::Summary ConnectionManagerModel::summary(const Row &row) const
{
    Summary s;
    s.canShowInModel = true;
    if (row.proposal) {
        s.title = QObject::tr("Par viga %1 → apoio %2, nó %3").arg(row.memberId).arg(row.supportId).arg(row.nodeId);
        s.state = QObject::tr("○ sem ligação");
        s.cause = QObject::tr("Par sem ligação definida: crie a ligação para verificá-la.");
        s.stateLines = {QObject::tr("Resistência: ○ não calculada"), QObject::tr("Resposta mecânica: —"), QObject::tr("Classificação: —"), QObject::tr("Ao requerido: —")};
        s.canOpenSheet = false;
        return s;
    }
    s.title = QObject::tr("%1 — %2 (nó %3)").arg(ConnectionStateService::idLabel(row.id)).arg(ConnectionService::typeName(row.type)).arg(row.nodeId);
    s.state = ConnectionStateService::overallText(row.state);
    // causa principal: TODOS os eixos pendentes, com o texto que o calculo ja produz (nunca \"sem pendencia\" se algo nao atende)
    {
        const auto &q = row.state;
        QStringList causes;
        const QString label = ConnectionStateService::unverifiableLabel(q);
        if (q.resistance == ResistanceStatus::Unverifiable) {
            causes << (!label.isEmpty() ? label + (q.cause.isEmpty() ? QString() : QStringLiteral(" — ") + q.cause) : q.cause);
        } else if (q.resistance == ResistanceStatus::Fails) {
            causes << QObject::tr("Resistência: %1").arg(q.cause.isEmpty() ? QObject::tr("não atende") : q.cause);
        } else if (q.resistance == ResistanceStatus::NotRun) {
            causes << QObject::tr("Resistência ainda não calculada: use \"Verificar todas\" ou abra a ficha.");
        }
        auto stripLeadingPrefix = [](QString text, const QStringList &prefixes) {
            text = text.trimmed();
            bool changed = true;
            while (changed) {
                changed = false;
                for (const QString &p : prefixes) {
                    if (text.startsWith(p, Qt::CaseInsensitive)) {
                        text = text.mid(p.size()).trimmed();
                        if (text.startsWith(QLatin1Char(':'))) {
                            text = text.mid(1).trimmed();
                        }
                        changed = true;
                    }
                }
            }
            return text;
        };
        if (q.requirement == RequirementStatus::DoesNotMeet) {
            QString detail = stripLeadingPrefix(q.requirementSummary,
                                                {QStringLiteral("Não atende ao requerido"), QStringLiteral("Não atende"), QStringLiteral("✖")});
            detail.replace(QStringLiteral(" ao requerido."), QStringLiteral("."), Qt::CaseInsensitive);
            detail.replace(QStringLiteral(" ao requerido"), QString(), Qt::CaseInsensitive);
            if (detail.isEmpty()) {
                causes << QObject::tr("Não atende ao requerido.");
            } else if (detail.contains(QStringLiteral("não atende"), Qt::CaseInsensitive)) {
                detail[0] = detail[0].toUpper();
                causes << QObject::tr("Requerido — %1").arg(detail);
            } else {
                causes << QObject::tr("Não atende ao requerido: %1").arg(detail);
            }
        } else if (q.requirement == RequirementStatus::Indeterminate) {
            QString detail = stripLeadingPrefix(q.requirementSummary,
                                                {QStringLiteral("Requerido indeterminado"), QStringLiteral("Indeterminado"), QStringLiteral("⁇")});
            if (detail.isEmpty()) {
                causes << QObject::tr("Requerido indeterminado.");
            } else {
                causes << QObject::tr("Requerido indeterminado: %1").arg(detail);
            }
        }
        if (q.freshness == Freshness::Stale && !q.fingerprint.isEmpty()) {
            causes << QObject::tr("Desatualizada: as entradas mudaram desde o cálculo; reverifique.");
        }
        causes.removeAll(QString());
        s.cause = causes.isEmpty() ? QObject::tr("Sem pendência: resistência e comportamento requerido atendem e o cálculo está atualizado.") : causes.join(QLatin1Char(10));
    }
    const auto &st = row.state;
    const QString classes = st.positiveClass.isEmpty() && st.negativeClass.isEmpty() ? QStringLiteral("—")
                            : QObject::tr("positivo: %1 · negativo: %2").arg(st.positiveClass.isEmpty() ? QStringLiteral("—") : st.positiveClass, st.negativeClass.isEmpty() ? QStringLiteral("—") : st.negativeClass);
    s.stateLines = {QObject::tr("Resistência: %1").arg(ConnectionStateService::resistanceText(st)), QObject::tr("Resposta mecânica: %1").arg(ConnectionStateService::mechanicalText(st)),
                    QObject::tr("Classificação: %1").arg(classes), QObject::tr("Ao requerido: %1").arg(ConnectionStateService::requirementText(st))};
    if (!Structura::App::Services::TypologyCapabilityService::mechanicalModelValidated(row.type)) {
        // R7/T1: tipologia sem modelo mecanico validado: so resistencia e a linha unica
        s.stateLines = {QObject::tr("Resistência: %1").arg(ConnectionStateService::resistanceText(st)),
                        QObject::tr("Modelo mecânico (rigidez e curva M–θ): não disponível para esta ligação")};
    }
    s.canOpenSheet = true;
    s.delivers = TypologyCapabilityService::deliversText(row.type);
    return s;
}

QString ConnectionManagerModel::csvField(const QString &text)
{
    if (text.contains(QLatin1Char(';')) || text.contains(QLatin1Char('"')) || text.contains(QChar(10))) {
        QString escaped = text;
        escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
        return QLatin1Char('"') + escaped + QLatin1Char('"');
    }
    return text;
}

QString ConnectionManagerModel::exportCsv() const
{
    QStringList lines;
    lines << columnTitles().join(QLatin1Char(';'));
    for (const auto &row : rows()) {
        QStringList cells;
        for (int col = 0; col < 9; ++col) {
            cells << csvField(cell(row, col));
        }
        lines << cells.join(QLatin1Char(';'));
    }
    return lines.join(QChar(10)) + QChar(10);
}

int ConnectionManagerModel::neighbourOf(int connectionId, int direction) const
{
    QVector<int> ids;
    for (const auto &group : groups()) {   // a ordem exibida (agrupada), nao a de cadastro
        for (const auto &row : group.rows) {
            if (!row.proposal) {
                ids.append(row.id);
            }
        }
    }
    const int index = ids.indexOf(connectionId);
    if (index < 0) {
        return 0;
    }
    const int next = index + (direction < 0 ? -1 : 1);
    return next >= 0 && next < ids.size() ? ids.at(next) : 0;
}

} // namespace Structura::UI
