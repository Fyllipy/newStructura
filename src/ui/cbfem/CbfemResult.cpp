#include "CbfemResult.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QXmlStreamReader>

namespace Structura::Cbfem {

namespace {

std::optional<double> optional(const QJsonObject &o, const char *key)
{
    const QJsonValue v = o.value(QLatin1String(key));
    if (v.isDouble()) {
        return v.toDouble();
    }
    return std::nullopt;
}

RigidityData parseRigidity(const QJsonObject &o)
{
    RigidityData r;
    r.mjRd = o.value("mjRd").toDouble();
    r.sjIni = o.value("sjIni").toDouble();
    r.phiCd = o.value("phiCd").toDouble();
    r.secantTwoThirds = o.value("secantTwoThirds").toDouble();
    r.med = o.value("med").toDouble();
    r.medReached = o.value("medReached").toBool();
    r.aboveTwoThirds = o.value("aboveTwoThirds").toBool();
    r.phiEd = optional(o, "phiEd");
    r.secantEd = optional(o, "secantEd");
    for (const QJsonValue &p : o.value("points").toArray()) {
        r.points.push_back({p.toObject().value("moment").toDouble(), p.toObject().value("rotation").toDouble()});
    }
    const QJsonObject c = o.value("classification").toObject();
    if (!c.isEmpty() && c.value("valid").toBool()) {
        r.hasClassification = true;
        r.className = c.value("class").toString();
        r.rule = c.value("rule").toString();
        r.stiffnessUsed = optional(c, "stiffnessUsed");
        r.pinnedLimit = optional(c, "pinnedLimit");
        r.rigidLimit = optional(c, "rigidLimit");
        r.globalStiffness = optional(c, "globalStiffness");
    }
    for (const QJsonValue &n : c.value("notes").toArray()) {
        r.notes << n.toString();
    }
    return r;
}

QStringList strings(const QJsonValue &v)
{
    QStringList out;
    for (const QJsonValue &s : v.toArray()) {
        out << s.toString();
    }
    return out;
}

} // namespace

ResultData parseResult(const QJsonObject &root)
{
    ResultData r;
    if (root.value("schema").toString() != QLatin1String("structura.cbfem.result")) {
        r.error = QStringLiteral("esquema desconhecido (esperado structura.cbfem.result)");
        return r;
    }
    const int version = root.value("version").toInt();
    if (version != 2 && version != 3) {
        r.error = QStringLiteral("versao do resultado nao suportada: %1").arg(root.value("version").toInt());
        return r;
    }
    r.valid = true;
    r.status = root.value("status").toString();
    r.failure = root.value("failure").toString();
    r.indicative = root.value("indicative").toBool(true);
    const QJsonObject variant = root.value("variant").toObject();
    r.thicknessRule = variant.value("thicknessRule").toString();
    r.strainMeasure = variant.value("strainMeasure").toString();
    r.strainLimit = variant.value("strainLimit").toDouble();
    r.assumptions = strings(root.value("assumptions"));
    r.warnings = strings(root.value("warnings"));
    for (const QJsonValue &u : root.value("unverifiable").toArray()) {
        r.unverifiable.push_back(u.toObject().value("path").toString() + QStringLiteral(": ") + u.toObject().value("message").toString());
    }
    r.utilization = optional(root, "utilization");
    r.loadFactorAtLimit = optional(root, "loadFactorAtLimit");
    r.alphaCr = optional(root, "alphaCr");
    r.governing = root.value("governing").toObject().value("component").toString();
    r.governingCase = root.value("governingCase").toString();
    r.engine = root.value("engine").toObject().value("core").toString();
    r.failureCode = root.value("failureCode").toString();
    if (root.contains("reference")) {
        const QJsonObject ref = root.value("reference").toObject();
        r.hasReference = true;
        r.referenceStatus = ref.value("status").toString();
        r.referenceCaseId = ref.value("caseId").toString();
        r.referenceVerdict = ref.value("verdict").toString();
        r.referenceReason = ref.value("reason").toString();
        r.referenceInDomain = ref.value("inDomain").toBool();
        r.referenceDifferencePercent = ref.value("differencePercent").toDouble();
        r.referenceDistance = ref.value("distanceToDomain").toDouble();
    }
    for (const QJsonValue &w : root.value("welds").toArray()) {
        const QJsonObject wo = w.toObject();
        r.weldIds.push_back(wo.value("id").toString());
        r.weldStrains.push_back(wo.value("maxEquivalentPlasticStrain").toDouble());
        r.welds.push_back({wo.value("id").toString(), wo.value("maxEquivalentPlasticStrain").toDouble(),
                           wo.value("maxEquivalentStress").toDouble(), wo.value("stressRatio").toDouble()});
    }
    if (root.contains("concrete") && root.value("concrete").isObject()) {
        const QJsonObject co = root.value("concrete").toObject();
        r.concrete = ConcreteData {co.value("maxStress").toDouble(), co.value("peakStress").toDouble(), co.value("bearingRatio").toDouble()};
    }
    if (root.contains("plates") && root.value("plates").isObject()) {
        const QJsonObject po = root.value("plates").toObject();
        r.plates = PlateSummaryData {po.value("maxPlasticStrain").toDouble(), po.value("maxEquivalentStress").toDouble(), po.value("stressRatio").toDouble()};
        for (const QJsonValue &iv : po.value("items").toArray()) {
            const QJsonObject io = iv.toObject();
            r.plateItems.push_back({io.value("id").toString(), io.value("maxEquivalentStress").toDouble(),
                                    io.value("maxPlasticStrain").toDouble(), io.value("stressRatio").toDouble(), io.value("strainRatio").toDouble()});
        }
    }
    for (const QJsonValue &cv : root.value("cases").toArray()) {
        const QJsonObject o = cv.toObject();
        CaseData c;
        c.id = o.value("id").toString();
        c.governing = o.value("governing").toObject().value("component").toString();
        c.utilization = o.value("utilization").toDouble();
        c.loadFactorAtLimit = o.value("loadFactorAtLimit").toDouble();
        c.equilibriumError = o.value("equilibriumError").toDouble();
        for (const QJsonValue &bv : o.value("bolts").toArray()) {
            const QJsonObject b = bv.toObject();
            c.bolts.push_back({b.value("group").toString(), b.value("position").toInt(), b.value("force").toDouble(), b.value("ratio").toDouble(),
                               b.value("shear").toDouble(), b.value("bearingRatio").toDouble(), b.value("punchingRatio").toDouble(), b.value("slipRatio").toDouble()});
        }
        if (o.contains("rigidity")) {
            c.rigidity = parseRigidity(o.value("rigidity").toObject());
        }
        r.cases.push_back(std::move(c));
    }
    return r;
}

ResultData readResultFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        ResultData r;
        r.error = QStringLiteral("arquivo ausente ou ilegivel: %1").arg(path);
        return r;
    }
    QJsonParseError parse;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parse);
    if (parse.error != QJsonParseError::NoError || !doc.isObject()) {
        ResultData r;
        r.error = QStringLiteral("JSON invalido: %1").arg(parse.errorString());
        return r;
    }
    return parseResult(doc.object());
}

VtuSummary readVtuSummary(const QString &path)
{
    VtuSummary s;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        s.error = QStringLiteral("arquivo ausente ou ilegivel: %1").arg(path);
        return s;
    }
    QByteArray bytes = file.readAll();
    const int appended = bytes.indexOf("<AppendedData");
    if (appended >= 0) {
        bytes = bytes.left(appended) + "</VTKFile>";   // os dados anexados sao binarios e nao fazem parte do XML
    }
    QXmlStreamReader xml(bytes);
    enum class Scope { None, PointData, CellData } scope = Scope::None;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const QString name = xml.name().toString();
            if (name == QLatin1String("Piece")) {
                s.points = xml.attributes().value("NumberOfPoints").toInt();
                s.cells = xml.attributes().value("NumberOfCells").toInt();
            } else if (name == QLatin1String("PointData")) {
                scope = Scope::PointData;
            } else if (name == QLatin1String("CellData")) {
                scope = Scope::CellData;
            } else if (name == QLatin1String("DataArray") && scope != Scope::None) {
                (scope == Scope::PointData ? s.pointArrays : s.cellArrays) << xml.attributes().value("Name").toString();
            }
        } else if (xml.isEndElement()) {
            const QString name = xml.name().toString();
            if (name == QLatin1String("PointData") || name == QLatin1String("CellData")) {
                scope = Scope::None;
            }
        }
    }
    if (xml.hasError() || s.points <= 0) {
        s.error = xml.hasError() ? xml.errorString() : QStringLiteral("sem Piece/NumberOfPoints");
        return s;
    }
    s.valid = true;
    return s;
}

} // namespace Structura::Cbfem
