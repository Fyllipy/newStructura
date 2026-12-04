#include "app/services/ConnectionCatalogInternal.h"

#include "design/ShearConnections.h"
#include "design/ColumnFlangeLever.h"

#include <QObject>

#include <algorithm>
#include <cmath>

namespace Structura::App::Services::catalog {

namespace D = Structura::Design::Connections;
using Structura::App::ProjectData::NodeConnection;
using Cat = ConnectionCatalog;

namespace {

bool columnKey(const QString &key)
{
    return key.startsWith(QLatin1String("sup")) || key.startsWith(QLatin1String("cont")) || key == QLatin1String("doubler");
}

bool columnCheck(const Structura::Design::Connections::Check &check)
{
    const std::string &name = check.name;
    // A2 e secao do pilar: identificados pela ORIGEM explicita; as demais verificacoes de pilar (pre-existentes) continuam por nome
    if (Structura::Design::Connections::isColumnFlangeLeverCheck(check) || check.origin == Structura::Design::Connections::CheckOrigin::ColumnSectionInfo) {
        return true;
    }
    return name.rfind("Apoio:", 0) == 0 || name.rfind("Painel de alma", 0) == 0 || name.rfind("Seção do pilar", 0) == 0 || name.find("nrijecedores") != std::string::npos;
}

} // namespace

QVector<Cat::FieldDef> endPlateSpliceFields(const Cat::Entry &entry)
{
    QVector<Cat::FieldDef> list;
    if (entry.preset.value(QStringLiteral("outside"), 0.0) != 0.0) {
        list += catalog::outsideFields();
    }
    // fora do no a viga e soldada ao pilar: os campos do pilar entram (enrijecedores e reforco ainda nao sao tratados nesta tipologia)
    const bool column = entry.preset.value(QStringLiteral("outside"), 0.0) != 0.0;
    static const QStringList columnFields {QStringLiteral("supD"), QStringLiteral("supBf"), QStringLiteral("supTf"), QStringLiteral("supTw"), QStringLiteral("supR"),
                                           QStringLiteral("supFy"), QStringLiteral("supFu"), QStringLiteral("supEnd"), QStringLiteral("supLb"),
                                           QStringLiteral("supConfirmed")};
    for (const auto &def : ConnectionService::fields(NodeConnection::kEndPlate)) {
        if (!columnKey(def.key)) {
            list.append(def);
        } else if (column && columnFields.contains(def.key)) {
            list.append(def);
        }
    }
    return list;
}

NodeConnection endPlateSpliceDefault(const Cat::Entry &entry, const Cat::BeamInfo &beam, double plateFy, double plateFu)
{
    NodeConnection c = ConnectionService::makeDefault(NodeConnection::kEndPlate, beam, plateFy, plateFu);
    c.values["supType"] = 0.0;   // sem verificacao local de pilar: a "mesa de apoio" e a outra chapa de extremidade
    c.values["supTf"] = c.values.value(QStringLiteral("plateT"), 22.4);
    c.values["supFy"] = plateFy;
    c.values["supFu"] = plateFu;
    c.values["cont"] = 0.0;
    c.values["doubler"] = 0.0;
    c.values["outside"] = entry.preset.value(QStringLiteral("outside"), 0.0);
    if (c.values["outside"] != 0.0) {
        // o apoio e um pilar de verdade: nada do que e do pilar tem valor presumido
        for (const char *key : {"supType", "supTf", "supFy", "supFu"}) {
            c.values.remove(QString::fromLatin1(key));
        }
        c.values["supEnd"] = 1.0;   // ate o projetista escolher, extremidade do pilar (lado conservador)
        c.values["outDist"] = 220.0;   // face do apoio ate o plano da junta
        catalog::supportWeldDefaults(c);
    }
    return c;
}

Cat::Evaluation endPlateSpliceEvaluate(const NodeConnection &c, const Cat::Forces &f)
{
    NodeConnection legacy = c;
    legacy.type = NodeConnection::kEndPlate;
    legacy.values["supTf"] = c.values.value(QStringLiteral("plateT"), 22.4);   // a outra chapa tem a mesma espessura
    const bool outside = c.values.value(QStringLiteral("outside"), 0.0) != 0.0;
    if (outside) {
        // a junta e chapa contra chapa, como na emenda; o pilar (soldado a viga) e verificado a parte, abaixo
        for (const char *key : {"supMember", "supConfirmedSig", "cont", "doubler"}) {
            legacy.values.remove(QString::fromLatin1(key));
        }
        legacy.values["supType"] = 0.0;
        legacy.values["supFy"] = c.values.value(QStringLiteral("plateFy"), 250.0);
        legacy.values["supFu"] = c.values.value(QStringLiteral("plateFu"), 400.0);
    }
    if (outside || c.values.value(QStringLiteral("supMember"), 0.0) < 0.5) {
        // Emenda viga-viga: NAO ha pilar. O "apoio" e a outra chapa de extremidade, modelada de forma equivalente pelos mesmos parametros usados desde
        // sempre nesta tipologia (so a flexao da "mesa" e mantida; todas as verificacoes de pilar sao descartadas abaixo). Declarado e confirmado aqui,
        // e nao por valor padrao escondido em toEndPlate.
        legacy.values["supD"] = 260.0;
        legacy.values["supBf"] = 146.0;
        legacy.values["supTw"] = 7.6;
        legacy.values["supR"] = 10.0;
        legacy.values["supConfirmed"] = 1.0;
    }
    Cat::Evaluation e = ConnectionService::evaluateUngated(legacy, f);
    std::vector<D::Check> kept;
    for (auto &chk : e.checks) {
        if (!columnCheck(chk)) {
            if (chk.name.find("mesa do pilar") != std::string::npos) {
                const auto pos = chk.name.find("mesa do pilar");
                chk.name.replace(pos, 13, "outra chapa");
            }
            kept.push_back(std::move(chk));
        }
    }
    e.checks = std::move(kept);
    e.maxRatio = D::worstRatio(e.checks);
    e.governing.clear();
    if (const auto *g = D::governing(e.checks)) {
        e.governing = QString::fromStdString(g->name);
    }
    e.description = endPlateSpliceDescribe(c);
    // item 6c: a juncao flangeada tem DUAS chapas (uma em cada viga), como diz a descricao; a lista de pecas da avaliacao do pilar (uma chapa) e ajustada
    // para a mesma contagem: chapas, soldas das chapas e parafusos
    {
        const int boltCount = 2 * (static_cast<int>(val(c, "tRows", 0.0) + 0.5) + static_cast<int>(val(c, "sRows", 0.0) + 0.5));
        for (auto &part : e.parts) {
            const QString d = QString::fromStdString(part.description);
            if (d.startsWith(QStringLiteral("Chapa de extremidade")) || d.startsWith(QStringLiteral("Filete de solda"))) {
                part.quantity = 2;
            } else if (d.contains(QStringLiteral("arafuso")) && boltCount > 0) {
                part.quantity = boltCount;
            }
        }
    }
    if (outside) {
        QString columnCase;
        const auto column = ConnectionService::flangedColumnChecks(c, f, &columnCase);
        for (const auto &check : column) {
            e.checks.push_back(check);
        }
        e.maxRatio = D::worstRatio(e.checks);
        e.governing.clear();
        if (const auto *g = D::governing(e.checks)) {
            e.governing = QString::fromStdString(g->name);
            for (const auto &check : column) {
                if (check.name == g->name) {
                    e.governingCase = columnCase;   // quem governa e o pilar: a combinacao e a dele
                }
            }
        }
    }
    catalog::appendSupportWeld(c, f, e);
    return e;
}

QString endPlateSpliceDescribe(const NodeConnection &c)
{
    const auto v = [&c](const char *key) { return val(c, key, 0.0); };
    return QObject::tr("2 chapas de extremidade %1 × %2 mm, %3 parafusos d%4 %5, solda %6/%7 mm")
        .arg(v("plateT"), 0, 'f', 1).arg(v("plateW"), 0, 'f', 0).arg(2 * (static_cast<int>(v("tRows") + 0.5) + static_cast<int>(v("sRows") + 0.5))).arg(v("db"), 0, 'f', 0).arg(c.grade)
        .arg(v("weldF"), 0, 'f', 0).arg(v("weldW"), 0, 'f', 0);
}

void endPlateSpliceSolids(const NodeConnection &c, bool context, std::vector<ConnectionSolids::Primitive> &out)
{
    const double db = val(c, "db", 20.0), d = val(c, "beamD", 300.0), bfl = val(c, "bfl", 150.0), tfl = val(c, "tfl", 10.0), tw = val(c, "tw", 6.0);
    const double tp = val(c, "plateT", 22.4), width = val(c, "plateW", 160.0), gauge = val(c, "gauge", 90.0), pitch = val(c, "pitch", 70.0);
    const double firstRow = val(c, "firstRow", 40.0), edge = val(c, "edgeV", 35.0), wf = val(c, "weldF", 8.0);
    const int tRows = count(c, "tRows", 2.0), sRows = count(c, "sRows", 1.0);
    const double extTop = firstRow + (tRows - 1) * pitch + edge, extBot = firstRow + (sRows - 1) * pitch + edge;
    const double height = d + extTop + extBot, mid = (extTop - extBot) / 2.0;
    const bool outside = val(c, "outside", 0.0) != 0.0;
    const double reach = context ? 420.0 : 120.0;
    // flangeada fora do no: o trecho entre a chapa e a face do pilar mede `outDist` (face do apoio ate o plano da junta) menos a espessura da chapa
    const double leftReach = outside ? std::max(20.0, val(c, "outDist", 220.0) - tp) : reach;
    for (const double side : {-1.0, 1.0}) {
        const double r = side < 0.0 ? leftReach : reach;
        // chapa e trecho de viga de cada lado da junta (junta em s = 0)
        out.push_back(sb::box(Role::Plate, side * tp / 2.0, mid, 0.0, tp, height, width));
        for (const double flange : {-1.0, 1.0}) {
            out.push_back(sb::box(Role::Member, side * (tp + r / 2.0), flange * (d - tfl) / 2.0, 0.0, r, tfl, bfl));
            out.push_back(sb::box(Role::Weld, side * (tp + wf / 2.0), flange * (d / 2.0 - tfl / 2.0), 0.0, wf, tfl + 2.0 * wf, bfl + 2.0 * wf));
        }
        out.push_back(sb::box(Role::Member, side * (tp + r / 2.0), 0.0, 0.0, r, d - 2.0 * tfl, tw));
    }
    if (outside) {
        catalog::addSupportWeldSolids(c, out);
    }
    if (outside && context) {
        // pilar I a esquerda: a viga chega na mesa do pilar
        const double colD = 240.0, colBf = 160.0, colTf = 12.0, colTw = 8.0, colH = height + 200.0;
        const double face = -(tp + leftReach);
        const double cc = face - colD / 2.0;
        for (const double side : {-1.0, 1.0}) {
            out.push_back(sb::box(Role::Concrete, cc + side * (colD - colTf) / 2.0, mid, 0.0, colTf, colH, colBf));
        }
        out.push_back(sb::box(Role::Concrete, cc, mid, 0.0, colD - 2.0 * colTf, colH, colTw));
    }
    for (int i = 0; i < tRows; ++i) {
        for (const double col : {-1.0, 1.0}) {
            sb::addBolt(out, {0.0, d / 2.0 + firstRow + i * pitch, col * gauge / 2.0}, 0, -tp - 2.0, tp + 2.0, db);
        }
    }
    for (int j = 0; j < sRows; ++j) {
        for (const double col : {-1.0, 1.0}) {
            sb::addBolt(out, {0.0, -(d / 2.0 + firstRow + j * pitch), col * gauge / 2.0}, 0, -tp - 2.0, tp + 2.0, db);
        }
    }
}

QPair<QString, QString> endPlateSpliceSteelKeys()
{
    return {QStringLiteral("plateFy"), QStringLiteral("plateFu")};
}

} // namespace Structura::App::Services::catalog
