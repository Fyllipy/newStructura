#pragma once

// Validacao contra o mCalcLIG (fora do produto: so ferramenta de teste). Gera os casos a rodar (CASOS_A_RODAR.csv e VERIFICACOES_A_PREENCHER.csv) a partir do
// proprio Structura e compara os resultados preenchidos pelo usuario. Regra: a norma decide; o mCalcLIG e referencia, nao verdade. Linhas sem dado do mCalcLIG
// ficam "nao validado" e NUNCA contam como validadas. Unidades: kN, mm, MPa, kN.m; separador ';' e ponto decimal.

#include "app/ProjectDataTypes.h"
#include "app/services/ConnectionCatalog.h"
#include "app/services/ConnectionService.h"
#include "design/BasePlate.h"

#include <QDir>
#include <QFile>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QTextStream>

#include <algorithm>
#include <cmath>
#include <optional>

namespace McalcligValidation {

using Structura::App::ProjectData::NodeConnection;
using Structura::App::Services::ConnectionService;
namespace D = Structura::Design::Connections;

constexpr double kToleranceRatio = 0.05;   // 5 %: <= confere; > investigar

struct Case {
    QString id;
    int type {0};
    QString description;
    QString kind;       // folgado | proximo | reprovado | tracao-...
    double targetEta {0.0};
    double eta {0.0};   // o que o Structura obteve (maior razao calculada)
    QString governing;
    QString grade;
    QMap<QString, double> values;
    // pilar/viga (perfil I laminado)
    double d {310.0}, bf {165.0}, tw {5.8}, tf {9.7}, fy {345.0}, fu {450.0};
    // esforcos de calculo (kN, kN.m); N > 0 = tracao
    double shearKn {0.0}, axialKn {0.0}, momentKnm {0.0};
};

inline QString num(double v) { return QString::number(v, 'g', 12); }

inline ConnectionService::BeamInfo beamOf(const Case &c)
{
    ConnectionService::BeamInfo b;
    b.name = QStringLiteral("W (d=%1)").arg(c.d);
    b.family = QStringLiteral("W Laminado");
    b.depth = c.d;
    b.bf = c.bf;
    b.tf = c.tf;
    b.tw = c.tw;
    b.geometry = {{"d", c.d}, {"bf", c.bf}, {"tw", c.tw}, {"tf", c.tf}, {"r", 10.0}};
    b.area = 2.0 * c.bf * c.tf + (c.d - 2.0 * c.tf) * c.tw;
    b.fy = c.fy;
    b.fu = c.fu;
    return b;
}

inline ConnectionService::Forces forcesOf(const Case &c, double scale = 1.0)
{
    ConnectionService::Forces f;
    ConnectionService::ForceCase fc;
    fc.name = QStringLiteral("ELU1");
    fc.shear = c.shearKn * scale * 1000.0;
    fc.axial = c.axialKn * scale * 1000.0;
    fc.moment = std::abs(c.momentKnm) * scale * 1e6;
    fc.momentMajor = fc.moment;
    fc.momentMinor = 0.0;
    f.shear = fc.shear;
    f.axial = fc.axial;
    f.tension = std::max(0.0, fc.axial);
    f.compression = std::max(0.0, -fc.axial);
    f.moment = fc.moment;
    f.cases = {fc};
    return f;
}

inline NodeConnection connectionOf(const Case &c)
{
    NodeConnection n;
    n.id = 1;
    n.nodeId = 10;
    n.memberId = 14;
    n.type = c.type;
    n.grade = c.grade;
    n.values = c.values;
    return n;
}

inline ConnectionService::Evaluation evaluate(const Case &c, double scale = 1.0)
{
    return ConnectionService::evaluate(connectionOf(c), forcesOf(c, scale), ConnectionService::withoutModel());
}

/// Maior razao das verificacoes calculadas QUE DEPENDEM DO ESFORCO (exclui regras construtivas e faixas de validade), e se algum item esta NAO VERIFICAVEL alem do limite do metodo das bases.
inline double calibrationEta(const Case &c, double scale, bool *valid = nullptr)
{
    const auto e = ConnectionService::evaluateUngated(connectionOf(c), forcesOf(c, scale));
    double worst = 0.0;
    bool ok = !e.checks.empty();
    for (const auto &k : e.checks) {
        // so as verificacoes que dependem do esforco calibram a escala: regras de minimo/maximo construtivo e faixas de validade tem razao propria (fixa) e ficam
        // visiveis na folha de verificacoes, mas nao permitem um caso "folgado" de esforco
        if (k.status == D::CheckStatus::Evaluated && !k.minimumRule && !k.rangeRule) {
            worst = std::max(worst, std::min(k.ratio(), 1.0e6));
        }
    }
    if (valid) {   // validade = o que a ficha mostra (com os portoes de dados e contexto): nenhuma verificacao nao verificavel, salvo o limite de metodo das bases
        for (const auto &k : ConnectionService::evaluate(connectionOf(c), forcesOf(c, scale), ConnectionService::withoutModel()).checks) {
            if (k.status == D::CheckStatus::Unverifiable && k.name != "Ancoragem dos chumbadores no concreto") {
                ok = false;
            }
        }
    }
    if (valid) {
        *valid = ok;
    }
    return worst;
}

/// Ajusta a escala dos esforcos ate a maior razao ficar proxima de `target` (bissecao em escala logaritmica). Devolve a escala.
inline double calibrate(const Case &c, double target)
{
    double lo = 1.0e-3, hi = 1.0e3;
    if (calibrationEta(c, lo) >= target) {
        return lo;   // a razao nao desce a esse alvo (regra construtiva domina): fica o menor esforco
    }
    if (calibrationEta(c, hi) <= target) {
        return hi;
    }
    for (int i = 0; i < 60; ++i) {
        const double mid = std::sqrt(lo * hi);
        (calibrationEta(c, mid) < target ? lo : hi) = mid;
    }
    return std::sqrt(lo * hi);
}

inline QString csvSafe(QString s)
{
    s.replace(QLatin1Char(';'), QLatin1Char(',')).replace(QLatin1Char('\n'), QLatin1Char(' ')).replace(QLatin1Char('\r'), QLatin1Char(' '));
    return s;
}

inline QString encodeValues(const QMap<QString, double> &v)
{
    QStringList parts;
    for (auto it = v.begin(); it != v.end(); ++it) {
        parts << it.key() + QLatin1Char('=') + num(it.value());
    }
    return parts.join(QLatin1Char('|'));
}

inline QMap<QString, double> decodeValues(const QString &text)
{
    QMap<QString, double> v;
    for (const QString &part : text.split(QLatin1Char('|'), Qt::SkipEmptyParts)) {
        const int eq = part.indexOf(QLatin1Char('='));
        if (eq > 0) {
            v[part.left(eq)] = part.mid(eq + 1).toDouble();
        }
    }
    return v;
}

inline const QStringList &caseHeader()
{
    static const QStringList h {"caso", "tipologia", "descricao", "tipo_de_caso", "eta_alvo", "eta_structura", "verificacao_governante_structura", "aco_parafuso_ou_grau",
                                "perfil_d_mm", "perfil_bf_mm", "perfil_tw_mm", "perfil_tf_mm", "perfil_fy_MPa", "perfil_fu_MPa", "V_kN", "N_kN_tracao_positiva", "M_kNm",
                                "entradas_chave=valor(mm,MPa)", "modulo_mcalclig", "observacao"};
    return h;
}

inline const QStringList &checkHeader()
{
    static const QStringList h {"caso", "verificacao", "clausula_structura", "unidade", "solicitante_structura", "resistencia_structura", "razao_structura", "mcalclig_solicitante",
                                "mcalclig_resistencia", "mcalclig_razao", "mcalclig_modulo_e_observacao"};
    return h;
}

inline void writeCsv(const QString &path, const QStringList &header, const QList<QStringList> &rows)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return;
    }
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    out.setGenerateByteOrderMark(true);
    out << header.join(QLatin1Char(';')) << "\n";
    for (const QStringList &r : rows) {
        out << r.join(QLatin1Char(';')) << "\n";
    }
}

inline QList<QStringList> readCsv(const QString &path)
{
    QList<QStringList> rows;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return rows;
    }
    QTextStream in(&f);
    in.setEncoding(QStringConverter::Utf8);
    bool first = true;
    while (!in.atEnd()) {
        const QString line = in.readLine();
        if (first) {
            first = false;
            continue;   // cabecalho
        }
        if (!line.trimmed().isEmpty()) {
            rows << line.split(QLatin1Char(';'));
        }
    }
    return rows;
}

/// Tipologias cobertas, por prioridade, e o gabarito de esforcos de cada familia.
struct Plan {
    int type;
    QString description;
    double v, n, m;       // gabarito (kN, kN, kN.m)
    QString kindPrefix;
};

inline QList<Plan> plans()
{
    QList<Plan> p;
    for (const int t : {4, 172, 173}) {
        const QString name = t == 4 ? QStringLiteral("Base flexível/articulada") : (t == 172 ? QStringLiteral("Base rígida com chapa de enrijecimento") : QStringLiteral("Base engastada"));
        p.append({t, name + QStringLiteral(" - compressão com momento"), 20.0, -300.0, 30.0, QStringLiteral("compressao")});
        p.append({t, name + QStringLiteral(" - tração"), 0.0, 100.0, 0.0, QStringLiteral("tracao")});
    }
    for (const int t : {7, 147, 135}) {
        p.append({t, QStringLiteral("Chapa de extremidade / emenda com chapa de topo"), 80.0, 0.0, 120.0, QStringLiteral("momento")});
    }
    for (const int t : {0, 1, 152}) {
        p.append({t, QStringLiteral("Cisalhamento com chapa ou cantoneiras"), 80.0, 0.0, 0.0, QStringLiteral("cortante")});
    }
    for (const int t : {101, 102, 103, 104, 105, 106, 107, 108, 111, 112, 113, 114, 115, 116}) {
        p.append({t, QStringLiteral("Talas e chapa flexível"), 80.0, 0.0, 0.0, QStringLiteral("cortante")});
    }
    for (const int t : {3, 131, 136, 148}) {
        p.append({t, QStringLiteral("Emenda de viga ou de pilar"), 40.0, 150.0, 60.0, QStringLiteral("axial-momento")});
    }
    return p;
}

/// Gera os casos: por plano, tres razoes alvo (folgado 0,5; proximo do limite 0,95; reprovado 1,2). So entram casos validos no Structura (nenhuma verificacao
/// NAO VERIFICAVEL alem do limite de metodo das bases).
inline QList<Case> generate(QStringList *skipped = nullptr)
{
    QList<Case> out;
    struct Target {
        QString label;
        double eta;
    };
    const QList<Target> targets {{QStringLiteral("folgado"), 0.5}, {QStringLiteral("proximo"), 0.95}, {QStringLiteral("reprovado"), 1.2}};
    for (const Plan &plan : plans()) {
        if (ConnectionService::fields(plan.type).isEmpty()) {
            if (skipped) {
                *skipped << QStringLiteral("tipologia %1 ausente do catálogo").arg(plan.type);
            }
            continue;
        }
        Case base;
        base.type = plan.type;
        base.description = plan.description;
        const auto made = ConnectionService::interactiveDefaults(plan.type, beamOf(base), 250.0, 400.0);   // chapa de extremidade com 1 fileira tracionada (verificavel)
        base.values = made.values;
        base.grade = made.grade;
        base.shearKn = plan.v;
        base.axialKn = plan.n;
        base.momentKnm = plan.m;
        for (auto it = base.values.begin(); it != base.values.end();) {   // todo valor esta explicito no CSV: nada fica "padrao aguardando revisao" (IM-11)
            it = it.key().startsWith(QLatin1String("pad_")) ? base.values.erase(it) : std::next(it);
        }
        if (base.values.contains(QStringLiteral("supD")) || plan.type == 7 || plan.type == 147) {   // perfil de apoio (pilar) explicito nas tipologias que o usam
            const QMap<QString, double> column {{"supType", 1.0}, {"supD", 260.0}, {"supBf", 146.0}, {"supTf", 12.7}, {"supTw", 7.6}, {"supR", 10.0}, {"supFy", 250.0}, {"supFu", 400.0}, {"supConfirmed", 1.0}};
            for (auto it = column.begin(); it != column.end(); ++it) {
                if (it.key() == "supType" && base.values.contains(it.key())) {
                    continue;   // o padrao da tipologia (mesa ou alma) e mantido
                }
                base.values[it.key()] = it.value();
            }
        }
        if (plan.type == 4 || plan.type == 172 || plan.type == 173) {   // ancoragem por aderencia completamente especificada (NBR 6118:2023, 9.4.2)
            base.values["anchorFy"] = 250.0;
            base.values["anchorSurface"] = 1.0;   // CA-25 / barra lisa: eta1 = 1,00
            base.values["anchorEmbed"] = 1000.0;   // folga suficiente para o minimo 0,3 lb nao impedir o caso folgado
            base.values["anchorHook"] = 2.0;
            base.values["anchorBond"] = 1.0;
        }
        base.shearKn = plan.v;
        base.axialKn = plan.n;
        base.momentKnm = plan.m;
        for (const Target &t : targets) {
            Case c = base;
            const double scale = calibrate(c, t.eta);
            c.shearKn *= scale;
            c.axialKn *= scale;
            c.momentKnm *= scale;
            bool valid = false;
            c.eta = calibrationEta(c, 1.0, &valid);
            if (!valid) {
                if (skipped) {
                    QString why;
                    for (const auto &k : ConnectionService::evaluate(connectionOf(c), forcesOf(c, scale), ConnectionService::withoutModel()).checks) {
                        if (k.status == D::CheckStatus::Unverifiable && k.name != "Ancoragem dos chumbadores no concreto") {
                            why = QString::fromStdString(k.name + ": " + k.reason);
                            break;
                        }
                    }
                    *skipped << QStringLiteral("tipologia %1 (%2, %3): há verificação não verificável (%4); caso não gerado").arg(plan.type).arg(plan.kindPrefix, t.label, why);
                }
                continue;
            }
            c.kind = plan.kindPrefix + QLatin1Char('-') + t.label;
            c.targetEta = t.eta;
            c.id = QStringLiteral("T%1-%2").arg(plan.type).arg(c.kind);
            const auto e = ConnectionService::evaluateUngated(connectionOf(c), forcesOf(c));
            c.governing = e.governing;
            out << c;
        }
    }
    return out;
}

/// Geometria da placa de base que o Structura deriva do diametro do chumbador (NBR 8800:2024, Tabela 18); sem ela o caso nao estaria completo para quem digita no mCalcLIG.
inline QString derivedGeometryNote(const Case &c)
{
    if (c.type != 4 && c.type != 172 && c.type != 173) {
        return {};
    }
    const auto &t = D::anchorFor(c.values.value(QStringLiteral("anchorD"), 25.0));
    const int nb = std::max(4, std::min(8, static_cast<int>(c.values.value(QStringLiteral("anchors"), 4.0) + 0.5)));
    const double lx = c.values.value(QStringLiteral("colD"), 300.0) + 4.0 * t.a1;
    const double ly = (0.5 * nb - 1.0) * t.a2 + 2.0 * t.a1;
    const double bn = c.values.value(QStringLiteral("blockN"), 0.0) > 0.0 ? c.values.value(QStringLiteral("blockN")) : std::max({t.blockMin, lx + 2.0 * t.en, lx + 2.0 * (t.a3 - t.a1)});
    const double bb = c.values.value(QStringLiteral("blockB"), 0.0) > 0.0 ? c.values.value(QStringLiteral("blockB")) : std::max(ly + 2.0 * t.en, ly + 2.0 * (t.a3 - t.a1));
    return QStringLiteral("geometria derivada (mm): placa H=%1 x B=%2; chumbador a borda a=%3 (nos dois sentidos), a face externa da mesa b=%4, espacamento entre chumbadores s=%5; bloco de concreto Hc=%6 x Bc=%7")
        .arg(num(lx), num(ly), num(t.a1), num((lx - c.values.value(QStringLiteral("colD"), 300.0)) / 2.0 - t.a1), num(t.a2), num(bn), num(bb));
}

inline void writeCases(const QString &dir, const QList<Case> &cases)
{
    QList<QStringList> caseRows, checkRows;
    for (const Case &c : cases) {
        caseRows << QStringList {c.id, QString::number(c.type), csvSafe(c.description), c.kind, num(c.targetEta), num(c.eta), csvSafe(c.governing), csvSafe(c.grade), num(c.d), num(c.bf), num(c.tw),
                                 num(c.tf), num(c.fy), num(c.fu), num(c.shearKn), num(c.axialKn), num(c.momentKnm), csvSafe(encodeValues(c.values)), QString(), csvSafe(derivedGeometryNote(c))};
        const auto e = ConnectionService::evaluateUngated(connectionOf(c), forcesOf(c));
        for (const auto &k : e.checks) {
            if (k.status != D::CheckStatus::Evaluated) {
                continue;
            }
            checkRows << QStringList {c.id, csvSafe(QString::fromStdString(k.name)), csvSafe(QString::fromStdString(k.clause)), QString::fromStdString(k.unit), num(k.demand), num(k.resistance),
                                      num(k.ratio()), QString(), QString(), QString(), QString()};
        }
    }
    writeCsv(QDir(dir).filePath(QStringLiteral("CASOS_A_RODAR.csv")), caseHeader(), caseRows);
    writeCsv(QDir(dir).filePath(QStringLiteral("VERIFICACOES_A_PREENCHER.csv")), checkHeader(), checkRows);
}

inline Case caseFromRow(const QStringList &r)
{
    Case c;
    if (r.size() < 18) {
        return c;
    }
    c.id = r[0];
    c.type = r[1].toInt();
    c.description = r[2];
    c.kind = r[3];
    c.targetEta = r[4].toDouble();
    c.eta = r[5].toDouble();
    c.governing = r[6];
    c.grade = r[7];
    c.d = r[8].toDouble();
    c.bf = r[9].toDouble();
    c.tw = r[10].toDouble();
    c.tf = r[11].toDouble();
    c.fy = r[12].toDouble();
    c.fu = r[13].toDouble();
    c.shearKn = r[14].toDouble();
    c.axialKn = r[15].toDouble();
    c.momentKnm = r[16].toDouble();
    c.values = decodeValues(r[17]);
    return c;
}

struct Comparison {
    QString caseId, check, unit;
    double structuraResistance {0}, structuraRatio {0}, mcalcligResistance {0}, mcalcligRatio {0}, structuraDemand {0}, mcalcligDemand {0};
    bool hasResistance {false}, hasRatio {false}, hasDemand {false};
    QString note;             // coluna mcalclig_modulo_e_observacao (modulo, equivalencia DIRETA/APROXIMADA e hipoteses)
    double diffResistancePct {0}, diffRatioPct {0};
    QString direction;        // "inseguro" (Structura mais favoravel que o mCalcLIG) | "conservador" | "igual"
    QString classification;   // confere | investigar | nao validado
};

inline bool parseNumber(const QString &text, double &out)
{
    const QString t = text.trimmed();
    if (t.isEmpty()) {
        return false;
    }
    bool ok = false;
    out = QString(t).replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
    return ok;
}

/// Compara o que o usuario preencheu (VERIFICACOES_A_PREENCHER.csv) com o Structura recalculado a partir de CASOS_A_RODAR.csv. Diferenca % = (Structura - mCalcLIG)/mCalcLIG.
/// Resistencia maior no Structura (ou razao menor) = "inseguro" (o Structura aceita mais que a referencia); o contrario = "conservador".
inline QList<Comparison> compare(const QString &dir)
{
    QMap<QString, Case> byId;
    for (const QStringList &r : readCsv(QDir(dir).filePath(QStringLiteral("CASOS_A_RODAR.csv")))) {
        const Case c = caseFromRow(r);
        if (!c.id.isEmpty()) {
            byId.insert(c.id, c);
        }
    }
    QList<Comparison> out;
    QMap<QString, ConnectionService::Evaluation> cache;
    for (const QStringList &r : readCsv(QDir(dir).filePath(QStringLiteral("VERIFICACOES_A_PREENCHER.csv")))) {
        if (r.size() < 10) {
            continue;
        }
        Comparison cmp;
        cmp.caseId = r[0];
        cmp.check = r[1];
        cmp.unit = r[3];
        cmp.classification = QStringLiteral("não validado");
        if (!byId.contains(cmp.caseId)) {
            out << cmp;
            continue;
        }
        if (!cache.contains(cmp.caseId)) {
            cache.insert(cmp.caseId, ConnectionService::evaluateUngated(connectionOf(byId.value(cmp.caseId)), forcesOf(byId.value(cmp.caseId))));
        }
        for (const auto &k : cache.value(cmp.caseId).checks) {
            if (QString::fromStdString(k.name) == QString(cmp.check).replace(QLatin1Char(','), QLatin1Char(';')) || csvSafe(QString::fromStdString(k.name)) == cmp.check) {
                cmp.structuraResistance = k.resistance;
                cmp.structuraDemand = k.demand;
                cmp.structuraRatio = k.ratio();
                break;
            }
        }
        cmp.hasDemand = parseNumber(r[7], cmp.mcalcligDemand);
        cmp.note = r.size() > 10 ? r[10] : QString();
        cmp.hasResistance = parseNumber(r[8], cmp.mcalcligResistance);
        cmp.hasRatio = parseNumber(r[9], cmp.mcalcligRatio);
        if (cmp.hasResistance && std::abs(cmp.mcalcligResistance) > 1e-12) {
            cmp.diffResistancePct = 100.0 * (cmp.structuraResistance - cmp.mcalcligResistance) / std::abs(cmp.mcalcligResistance);
        }
        if (cmp.hasRatio && std::abs(cmp.mcalcligRatio) > 1e-12) {
            cmp.diffRatioPct = 100.0 * (cmp.structuraRatio - cmp.mcalcligRatio) / std::abs(cmp.mcalcligRatio);
        }
        if (cmp.hasResistance || cmp.hasRatio) {
            const double worst = std::max(cmp.hasResistance ? std::abs(cmp.diffResistancePct) : 0.0, cmp.hasRatio ? std::abs(cmp.diffRatioPct) : 0.0);
            cmp.classification = worst <= 100.0 * kToleranceRatio ? QStringLiteral("confere") : QStringLiteral("investigar");
            // direcao pelo canal de maior diferenca: resistencia maior no Structura = inseguro; razao menor no Structura = mais favoravel = inseguro
            const double byResistance = cmp.hasResistance ? cmp.diffResistancePct : 0.0;
            const double byRatio = cmp.hasRatio ? -cmp.diffRatioPct : 0.0;
            const double signedDiff = std::abs(byResistance) >= std::abs(byRatio) ? byResistance : byRatio;
            cmp.direction = std::abs(signedDiff) <= 100.0 * kToleranceRatio ? QStringLiteral("igual") : (signedDiff > 0.0 ? QStringLiteral("inseguro") : QStringLiteral("conservador"));
        }
        out << cmp;
    }
    return out;
}

inline QString report(const QList<Comparison> &rows)
{
    int validated = 0, agree = 0, investigate = 0;
    QSet<QString> casesValidated;
    for (const Comparison &c : rows) {
        if (c.classification == QStringLiteral("não validado")) {
            continue;
        }
        ++validated;
        casesValidated.insert(c.caseId);
        (c.classification == QStringLiteral("confere") ? agree : investigate)++;
    }
    QString md;
    QTextStream s(&md);
    s << "# Relatório de validação contra o mCalcLIG\n\n";
    s << "Regra: a norma decide; o mCalcLIG é referência, não verdade. Tolerância: até 5 % em resistência e razão = \"confere\"; acima = \"investigar\". "
         "Linhas sem dado do mCalcLIG são \"não validado\" e nunca contam como validadas.\n\n";
    if (validated == 0) {
        s << "**Nenhum caso validado contra o mCalcLIG.** (" << rows.size() << " verificações aguardam o preenchimento das colunas mcalclig_* em VERIFICACOES_A_PREENCHER.csv.)\n";
        return md;
    }
    s << "- Verificações comparadas: " << validated << " em " << casesValidated.size() << " caso(s); confere: " << agree << "; investigar: " << investigate << "; não validadas: "
      << rows.size() - validated << ".\n\n";
    struct Agg { int n {0}, ok {0}, unsafe {0}, conservative {0}; double worst {0}; QString equivalence; };
    QMap<QString, Agg> byCheck;
    for (const Comparison &c : rows) {
        if (c.classification == QStringLiteral("não validado")) {
            continue;
        }
        Agg &a = byCheck[c.check];
        ++a.n;
        a.ok += c.classification == QStringLiteral("confere");
        a.unsafe += c.classification != QStringLiteral("confere") && c.direction == QStringLiteral("inseguro");
        a.conservative += c.classification != QStringLiteral("confere") && c.direction == QStringLiteral("conservador");
        a.worst = std::max({a.worst, c.hasResistance ? std::abs(c.diffResistancePct) : 0.0, c.hasRatio ? std::abs(c.diffRatioPct) : 0.0});
        if (a.equivalence.isEmpty()) {
            a.equivalence = c.note.left(c.note.indexOf(QLatin1Char(' '))).remove(QLatin1Char(','));
        }
    }
    s << "## Resumo por verificação\n\n| Verificação | Equivalência | Casos | Confere | Investigar: inseguro | Investigar: conservador | Maior dif. % |\n|---|---|---|---|---|---|---|\n";
    for (auto it = byCheck.begin(); it != byCheck.end(); ++it) {
        s << "| " << it.key() << " | " << it.value().equivalence << " | " << it.value().n << " | " << it.value().ok << " | " << it.value().unsafe << " | " << it.value().conservative << " | "
          << QString::number(it.value().worst, 'f', 1) << " |\n";
    }
    s << "\nO detalhe de cada caso e verificação (solicitante, resistência e razão dos dois lados, diferença, direção e hipóteses) está em RESULTADOS.csv.\n";
    if (investigate > 0) {
        s << "\n## Divergências a investigar\n\nPara cada linha \"investigar\": ler a cláusula da norma (NBR 8800:2024 e demais, em `normas/`), decidir qual lado está certo e registrar aqui a cláusula e a "
             "decisão proposta. Nenhum cálculo do produto é alterado sem apresentar esta análise ao responsável.\n";
    }
    return md;
}

inline void writeResults(const QString &dir, const QList<Comparison> &rows)
{
    QList<QStringList> out;
    for (const Comparison &c : rows) {
        out << QStringList {c.caseId, csvSafe(c.check), c.unit, num(c.structuraDemand), c.hasDemand ? num(c.mcalcligDemand) : QString(), num(c.structuraResistance),
                            c.hasResistance ? num(c.mcalcligResistance) : QString(), c.hasResistance ? num(c.diffResistancePct) : QString(), num(c.structuraRatio), c.hasRatio ? num(c.mcalcligRatio) : QString(),
                            c.hasRatio ? num(c.diffRatioPct) : QString(), c.direction, c.classification, csvSafe(c.note)};
    }
    writeCsv(QDir(dir).filePath(QStringLiteral("RESULTADOS.csv")), QStringList {"caso", "verificacao", "unidade", "solicitante_structura", "solicitante_mcalclig", "resistencia_structura", "resistencia_mcalclig",
                                                                                 "dif_resistencia_pct", "razao_structura", "razao_mcalclig", "dif_razao_pct", "direcao", "classificacao", "equivalencia_e_hipoteses"}, out);
    QFile f(QDir(dir).filePath(QStringLiteral("RELATORIO.md")));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(report(rows).toUtf8());
    }
}

} // namespace McalcligValidation
