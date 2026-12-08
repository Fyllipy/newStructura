#include <QRegularExpression>
#include <QSet>
#include "ConnectionService.h"
#include "BaseResistanceService.h"
#include "ConnectionRequiredKeys.h"
#include "design/InputValidation.h"
#include "ConnectionCatalog.h"
#include "TypologyCapabilityService.h"
#include "ConnectionCatalogInternal.h"

#include "design/ConnectionHelpers.h"
#include "design/PinConnection.h"
#include "design/EndPlateConnection.h"
#include "design/SupportChecks.h"
#include "design/BasePlate.h"
#include "design/ColdFormedConnections.h"
#include "design/TrussConnections.h"
#include "design/TubularJoints.h"

#include <QObject>
#include <QPair>

#include <algorithm>
#include <cmath>
#include <optional>

namespace Structura::App::Services {

namespace D = Structura::Design::Connections;
using Structura::App::ProjectData::NodeConnection;

namespace {

D::BoltGrade gradeByName(const QString &name)
{
    for (const auto &g : D::boltGrades()) {
        if (QString::fromStdString(g.name) == name) {
            return g;
        }
    }
    return D::boltGrades()[2];   // A325
}

double value(const NodeConnection &c, const char *key, double fallback = 0.0)
{
    return c.values.value(QString::fromLatin1(key), fallback);
}

int count(const NodeConnection &c, const char *key, int fallback)
{
    return static_cast<int>(value(c, key, fallback) + 0.5);
}

D::ShearTabInput toShearTab(const NodeConnection &c, const ConnectionService::Forces &f)
{
    D::ShearTabInput in;
    in.grade = gradeByName(c.grade);
    in.db = value(c, "db", 20.0);
    in.threadInShearPlane = value(c, "thread", 1.0) != 0.0;
    in.rows = count(c, "rows", 3);
    in.pitch = value(c, "pitch", 70.0);
    in.edgeV = value(c, "edgeV", 35.0);
    in.edgeH = value(c, "edgeH", 35.0);
    in.boltLineToWeld = value(c, "a", 60.0);
    in.beamSetback = value(c, "setback", 12.0);
    in.plate = {value(c, "plateFy", 250.0), value(c, "plateFu", 400.0)};
    in.plateThickness = value(c, "plateT", 9.5);
    in.web = {value(c, "webFy", 250.0), value(c, "webFu", 400.0)};
    in.webThickness = value(c, "webT", 6.0);
    in.beamDepth = value(c, "beamDepth", 0.0);
    in.weldLeg = value(c, "weldLeg", 6.0);
    in.weldFw = value(c, "weldFw", 485.0);
    in.supportThickness = value(c, "supT", 12.0);
    in.support = {value(c, "supFy", 250.0), value(c, "supFu", 400.0)};
    in.shear = f.shear;
    in.axial = f.axial;
    return in;
}

void fromShearTab(NodeConnection &c, const D::ShearTabInput &in)
{
    c.values["db"] = in.db;
    c.values["rows"] = in.rows;
    c.values["pitch"] = in.pitch;
    c.values["edgeV"] = in.edgeV;
    c.values["edgeH"] = in.edgeH;
    c.values["a"] = in.boltLineToWeld;
    c.values["plateT"] = in.plateThickness;
    c.values["weldLeg"] = in.weldLeg;
}

D::DoubleAngleInput toDoubleAngle(const NodeConnection &c, const ConnectionService::Forces &f)
{
    D::DoubleAngleInput in;
    in.grade = gradeByName(c.grade);
    in.db = value(c, "db", 20.0);
    in.threadInShearPlane = value(c, "thread", 1.0) != 0.0;
    in.rows = count(c, "rows", 3);
    in.pitch = value(c, "pitch", 70.0);
    in.edgeV = value(c, "edgeV", 35.0);
    in.gaugeWeb = value(c, "gaugeWeb", 50.0);
    in.gaugeSupport = value(c, "gaugeSupport", 50.0);
    in.webEndDistance = value(c, "webEnd", 30.0);
    in.supportEdgeDistance = value(c, "supEdge", 35.0);
    in.angle = {value(c, "angleFy", 250.0), value(c, "angleFu", 400.0)};
    in.angleThickness = value(c, "angleT", 9.5);
    in.web = {value(c, "webFy", 250.0), value(c, "webFu", 400.0)};
    in.webThickness = value(c, "webT", 6.0);
    in.support = {value(c, "supFy", 250.0), value(c, "supFu", 400.0)};
    in.supportThickness = value(c, "supT", 12.0);
    in.beamDepth = value(c, "beamDepth", 0.0);
    in.shear = f.shear;
    in.axial = f.axial;
    return in;
}

void fromDoubleAngle(NodeConnection &c, const D::DoubleAngleInput &in)
{
    c.values["db"] = in.db;
    c.values["rows"] = in.rows;
    c.values["pitch"] = in.pitch;
    c.values["edgeV"] = in.edgeV;
    c.values["gaugeWeb"] = in.gaugeWeb;
    c.values["gaugeSupport"] = in.gaugeSupport;
    c.values["webEnd"] = in.webEndDistance;
    c.values["supEdge"] = in.supportEdgeDistance;
    c.values["angleT"] = in.angleThickness;
}

// ---- perfil formado a frio ------------------------------------------------------------------------------------------

D::ColdFormedInput toColdFormed(const NodeConnection &c, const ConnectionService::Forces &f)
{
    D::ColdFormedInput in;
    in.mode = static_cast<int>(value(c, "mode", 0.0) + 0.5);
    in.force = std::max({f.tension, f.compression, f.shear, std::abs(f.axial)});
    in.memberResistance = value(c, "memberNRd", 0.0) * 1000.0;
    in.t1 = value(c, "t1", 2.0);
    in.fy1 = value(c, "fy1", 345.0);
    in.fu1 = value(c, "fu1", 450.0);
    in.t2 = value(c, "t2", 4.75);
    in.fy2 = value(c, "fy2", 250.0);
    in.fu2 = value(c, "fu2", 400.0);
    in.d = value(c, "d", 12.0);
    in.n = count(c, "n", 2);
    in.lines = count(c, "lines", 1);
    in.pitch = value(c, "pitch", 40.0);
    in.gauge = value(c, "gauge", 40.0);
    in.end1 = value(c, "end1", 30.0);
    in.end2 = value(c, "end2", 30.0);
    in.edge = value(c, "edge", 25.0);
    in.fub = value(c, "fub", 400.0);
    in.thread = value(c, "thread", 1.0) != 0.0;
    in.planes = count(c, "planes", 1);
    in.leg = value(c, "leg", 3.0);
    in.lengthLong = value(c, "lLong", 0.0);
    in.lengthTrans = value(c, "lTrans", 0.0);
    in.fw = value(c, "fw", 485.0);
    in.curvedRe = value(c, "cRe", 6.0);
    in.curvedTwoSurfaces = value(c, "cTwo", 0.0) != 0.0;
    in.curvedSalient = value(c, "cSalient", 0.0) != 0.0;
    in.curvedW1 = value(c, "cW1", 3.0);
    in.curvedW2 = value(c, "cW2", 3.0);
    in.curvedStiffenerHeight = value(c, "cH", 0.0);
    in.curvedParallel = value(c, "cParallel", 1.0) != 0.0;
    in.fssRk = value(c, "fss", 0.0) * 1000.0;
    in.ftsRk = value(c, "fts", 0.0) * 1000.0;
    in.headDiameter = value(c, "dh", 8.0);
    in.washerDiameter = value(c, "dw", 0.0);
    in.washerThickness = value(c, "tw", 0.0);
    in.tension = value(c, "tens", 0.0) * 1000.0;
    return in;
}

// ---- chapa de no ---------------------------------------------------------------------------------------------------

D::GussetInput toGusset(const NodeConnection &c, const ConnectionService::Forces &f)
{
    D::GussetInput in;
    in.grade = gradeByName(c.grade);
    in.db = value(c, "db", 20.0);
    in.threadInShearPlane = value(c, "thread", 1.0) != 0.0;
    in.rows = count(c, "rows", 3);
    in.lines = count(c, "lines", 1);
    in.pitch = value(c, "pitch", 70.0);
    in.gauge = value(c, "gauge", 60.0);
    in.endDistLeg = value(c, "endLeg", 35.0);
    in.edgeDistLeg = value(c, "edgeLeg", 30.0);
    in.endDistGusset = value(c, "endG", 35.0);
    in.edgeDistGusset = value(c, "edgeG", 40.0);
    in.bars = count(c, "bars", 2);
    in.barArea = value(c, "barArea", 0.0);
    in.barLegThickness = value(c, "legT", 6.35);
    in.barEccentricity = value(c, "ec", 20.0);
    in.bar = {value(c, "barFy", 250.0), value(c, "barFu", 400.0)};
    in.gussetThickness = value(c, "gT", 9.5);
    in.gussetWidth = value(c, "gWidth", 200.0);
    in.freeLength = value(c, "freeL", 80.0);
    in.gusset = {value(c, "gFy", 250.0), value(c, "gFu", 400.0)};
    in.weldLeg = value(c, "weldLeg", 6.0);
    in.weldFw = value(c, "weldFw", 485.0);
    // diagonal/banzo inclinado em relacao a normal da face: a forca faz 90 - skew com o eixo da solda (0 = paralela)
    in.weldAngleDeg = value(c, "skew", 0.0) > 0.5 ? 90.0 - value(c, "skew", 0.0) : value(c, "weldAngle", 90.0);
    in.supportThickness = value(c, "supT", 12.0);
    in.support = {value(c, "supFy", 250.0), value(c, "supFu", 400.0)};
    in.tension = f.tension;
    in.compression = f.compression;
    return in;
}

void fromGusset(NodeConnection &c, const D::GussetInput &in)
{
    c.values["db"] = in.db;
    c.values["rows"] = in.rows;
    c.values["lines"] = in.lines;
    c.values["pitch"] = in.pitch;
    c.values["gauge"] = in.gauge;
    c.values["endLeg"] = in.endDistLeg;
    c.values["edgeLeg"] = in.edgeDistLeg;
    c.values["endG"] = in.endDistGusset;
    c.values["edgeG"] = in.edgeDistGusset;
    c.values["gT"] = in.gussetThickness;
    c.values["gWidth"] = in.gussetWidth;
    c.values["weldLeg"] = in.weldLeg;
}

// ---- emenda de viga ------------------------------------------------------------------------------------------------

D::SpliceInput toSplice(const NodeConnection &c, double shear, double axial, double moment)
{
    D::SpliceInput in;
    in.grade = gradeByName(c.grade);
    in.db = value(c, "db", 20.0);
    in.threadInShearPlane = value(c, "thread", 1.0) != 0.0;
    in.beamDepth = value(c, "beamD", 300.0);
    in.flangeWidth = value(c, "bfl", 150.0);
    in.flangeThickness = value(c, "tfl", 10.0);
    in.webThickness = value(c, "tw", 6.0);
    in.beamArea = value(c, "beamArea", 0.0);
    in.beam = {value(c, "beamFy", 250.0), value(c, "beamFu", 400.0)};
    in.gap = value(c, "gap", 10.0);
    in.flangeRows = count(c, "fRows", 3);
    in.flangeLines = count(c, "fLines", 2);
    in.flangePitch = value(c, "fPitch", 70.0);
    in.flangeGauge = value(c, "fGauge", 80.0);
    in.flangeEnd = value(c, "fEnd", 40.0);
    in.flangeEdge = value(c, "fEdge", 35.0);
    in.outerPlateWidth = value(c, "opW", 150.0);
    in.outerPlateThickness = value(c, "opT", 12.5);
    in.innerPlateThickness = value(c, "ipT", 0.0);
    in.innerPlateWidth = value(c, "ipW", 55.0);
    in.plates = {value(c, "plateFy", 250.0), value(c, "plateFu", 400.0)};
    in.webRows = count(c, "wRows", 3);
    in.webCols = count(c, "wCols", 1);
    in.webPitch = value(c, "wPitch", 70.0);
    in.webGauge = value(c, "wGauge", 60.0);
    in.webEdgeH = value(c, "wEdgeH", 40.0);
    in.webEdgeV = value(c, "wEdgeV", 35.0);
    in.webPlateThickness = value(c, "wpT", 6.3);
    in.webPlates = std::clamp(static_cast<int>(value(c, "wN", 2.0) + 0.5), 1, 2);
    in.shear = shear;
    in.axial = axial;
    in.moment = moment;
    return in;
}

void fromSplice(NodeConnection &c, const D::SpliceInput &in)
{
    c.values["db"] = in.db;
    c.values["fRows"] = in.flangeRows;
    c.values["fPitch"] = in.flangePitch;
    c.values["fGauge"] = in.flangeGauge;
    c.values["fEnd"] = in.flangeEnd;
    c.values["fEdge"] = in.flangeEdge;
    c.values["opW"] = in.outerPlateWidth;
    c.values["opT"] = in.outerPlateThickness;
    c.values["ipT"] = in.innerPlateThickness;
    c.values["wRows"] = in.webRows;
    c.values["wPitch"] = in.webPitch;
    c.values["wGauge"] = in.webGauge;
    c.values["wEdgeH"] = in.webEdgeH;
    c.values["wEdgeV"] = in.webEdgeV;
    c.values["wpT"] = in.webPlateThickness;
}

// ---- base de pilar -------------------------------------------------------------------------------------------------

D::BasePlateInput toBasePlate(const NodeConnection &c, double shear, double axial, double moment)
{
    D::BasePlateInput in;
    in.d = value(c, "colD", 300.0);
    in.bf = value(c, "colBf", 150.0);
    in.tw = value(c, "colTw", 6.0);
    in.tf = value(c, "colTf", 10.0);
    in.column = {value(c, "colFy", 345.0), value(c, "colFu", 450.0)};
    in.anchorDiameter = value(c, "anchorD", 25.0);
    in.anchors = count(c, "anchors", 4);
    in.anchorFub = value(c, "anchorFub", 400.0);
    in.plateThickness = value(c, "plateT", 25.0);
    in.plate = {value(c, "plateFy", 250.0), value(c, "plateFu", 400.0)};
    in.fck = value(c, "fck", 25.0);
    in.gammaC = value(c, "gammaC", 1.4);
    in.blockN = value(c, "blockN", 0.0);
    in.blockB = value(c, "blockB", 0.0);
    in.frictionCoefficient = value(c, "mu", 0.45);
    in.anchorEmbed = value(c, "anchorEmbed", 0.0);   // ancoragem por aderencia: sem valor presumido (0 = nao informado)
    in.anchorHook = static_cast<int>(value(c, "anchorHook", 0.0) + 0.5);
    in.anchorBond = static_cast<int>(value(c, "anchorBond", 0.0) + 0.5);
    in.anchorSurface = static_cast<int>(value(c, "anchorSurface", 0.0) + 0.5);
    in.anchorFy = value(c, "anchorFy", 0.0);
    in.weldLeg = value(c, "weldLeg", 6.0);
    in.weldFw = value(c, "weldFw", 485.0);
    in.ribs = static_cast<int>(value(c, "ribs", 0.0) + 0.5);
    in.ribThickness = value(c, "ribT", 12.5);
    in.ribHeight = value(c, "ribH", 150.0);
    in.ribLength = value(c, "ribL", 100.0);
    in.ribWeldLeg = value(c, "ribW", 6.0);
    in.shear = shear;
    in.axial = axial;
    in.moment = moment;
    return in;
}

void fromBasePlate(NodeConnection &c, const D::BasePlateInput &in)
{
    c.values["anchorD"] = in.anchorDiameter;
    c.values["anchors"] = in.anchors;
    c.values["plateT"] = in.plateThickness;
    c.values["weldLeg"] = in.weldLeg;
}

// ---- ligacao tubular -----------------------------------------------------------------------------------------------

D::TubularJointInput toTubular(const NodeConnection &c, const ConnectionService::ForceCase &fc)
{
    D::TubularJointInput in;
    in.kind = count(c, "kindT", D::TubularJointInput::KGap);
    in.braceKind = count(c, "braceKind", 0);
    in.d0 = value(c, "d0", 114.3);
    in.t0 = value(c, "t0", 6.0);
    in.fy0 = value(c, "fy0", 355.0);
    in.fu0 = value(c, "fu0", 490.0);
    in.d1 = value(c, "d1", 60.3);
    in.t1 = value(c, "t1", 4.0);
    in.fy1 = value(c, "fy1", 355.0);
    in.theta1 = value(c, "th1", 45.0);
    in.d2 = value(c, "d2", 60.3);
    in.t2 = value(c, "t2", 4.0);
    in.fy2 = value(c, "fy2", 355.0);
    in.theta2 = value(c, "th2", 45.0);
    in.gap = value(c, "gap", 20.0);
    in.overlap = value(c, "overlap", 50.0);
    in.hiddenToeWelded = count(c, "hidden", 0) != 0;
    in.eccentricity = value(c, "ecc", 0.0);
    in.chordAxial = fc.axial;
    in.chordMoment = fc.moment;
    in.n1 = fc.braceAxial.size() > 0 ? fc.braceAxial[0] : 0.0;
    in.n2 = fc.braceAxial.size() > 1 ? fc.braceAxial[1] : 0.0;
    return in;
}

/// Chaves GEOMETRICAS exigidas pela ligacao tubular e ausentes (.dat antigo/editado ou criada por outro caminho): `toTubular` presumiria 114,3x6 etc.
/// Diagonal 2 so nos tipos K; afastamento so no K com afastamento; sobreposicao so no K com sobreposicao. Aco (fy/fu) fica de fora: nao e geometria.
QStringList tubularMissingKeys(const NodeConnection &c)
{
    QStringList missing;
    if (ConnectionCatalog::baseType(c.type) != NodeConnection::kTubular) {
        return missing;
    }
    auto need = [&](const char *key) {
        if (!c.values.contains(QString::fromLatin1(key))) {
            missing << QString::fromLatin1(key);
        }
    };
    need("kindT");
    need("d0");
    need("t0");
    need("fy0");   // aco do banzo: nao e presumido (antes 355/490)
    need("fu0");
    need("d1");
    need("t1");
    need("fy1");
    need("th1");
    const int kind = static_cast<int>(c.values.value(QStringLiteral("kindT"), 0.0) + 0.5);
    if (kind == D::TubularJointInput::KGap || kind == D::TubularJointInput::KOverlap) {
        need("d2");
        need("t2");
        need("fy2");
        need("th2");
    }
    if (kind == D::TubularJointInput::KGap) {
        need("gap");
    }
    if (kind == D::TubularJointInput::KOverlap) {
        need("overlap");
    }
    return missing;
}

// ---- ligacao rigida por chapa de extremidade ------------------------------------------------------------------------

double signatureOf(const NodeConnection &c)
{
    double sig = 0.0, weight = 1.0;
    for (const char *key : {"supD", "supBf", "supTf", "supTw", "supR", "supFy", "supFu"}) {
        sig += weight * std::round(value(c, key, 0.0) * 1.0e4) / 1.0e4;
        weight += 2.0;
    }
    return sig;
}

D::EndPlateInput toEndPlate(const NodeConnection &c, double shear, double axial, double moment, double panelShear = -1.0, double columnAxial = 0.0)
{
    D::EndPlateInput in;
    in.grade = gradeByName(c.grade);
    in.db = value(c, "db", 20.0);
    in.threadInShearPlane = value(c, "thread", 1.0) != 0.0;
    in.beamDepth = value(c, "beamD", 300.0);
    in.flangeWidth = value(c, "bfl", 150.0);
    in.flangeThickness = value(c, "tfl", 10.0);
    in.webThickness = value(c, "tw", 6.0);
    in.beam = {value(c, "beamFy", 250.0), value(c, "beamFu", 400.0)};
    in.plateWidth = value(c, "plateW", 160.0);
    in.plateThickness = value(c, "plateT", 19.0);
    in.plate = {value(c, "plateFy", 250.0), value(c, "plateFu", 400.0)};
    in.tensionRows = count(c, "tRows", 2);
    in.shearRows = count(c, "sRows", 1);
    in.pitch = value(c, "pitch", 70.0);
    in.gauge = value(c, "gauge", 90.0);
    in.firstRow = value(c, "firstRow", 40.0);
    in.edgeVertical = value(c, "edgeV", 35.0);
    in.weldFlangeLeg = value(c, "weldF", 8.0);
    in.weldWebLeg = value(c, "weldW", 6.0);
    in.weldFw = value(c, "weldFw", 485.0);
    // GEOMETRIA DO PILAR: nunca ha valor padrao. A secao vem (a) da barra de apoio vinculada (secao efetiva do modelo) ou (b) da geometria
    // informada manualmente e CONFIRMADA ("supConfirmed"). Sem isso as dimensoes ficam em zero e a verificacao e declarada NAO VERIFICAVEL
    // (checkEndPlate valida as entradas), com a origem registrada em `columnSource`.
    {
        const int linkedBar = static_cast<int>(value(c, "supMember", 0.0) + 0.5);
        const bool numbers = value(c, "supD", 0.0) != 0.0 || value(c, "supBf", 0.0) != 0.0 || value(c, "supTf", 0.0) != 0.0 || value(c, "supTw", 0.0) != 0.0;
        bool available = false;
        if (linkedBar > 0) {
            if (value(c, "supType", 0.0) >= 0.5) {
                in.columnSource = "barra " + std::to_string(linkedBar) + " (seção efetiva do modelo)";
                available = true;
            } else {
                in.columnSource = "barra " + std::to_string(linkedBar) + " vinculada, mas o perfil de apoio não é I/H (seção sem mesa e alma): informe e confirme a geometria do pilar manualmente";
            }
        } else if (numbers) {
            if (value(c, "supConfirmed", 0.0) < 0.5) {
                in.columnSource = "geometria informada manualmente, NÃO CONFIRMADA (escolha \"Confirmada pelo projetista\" no campo \"Geometria do pilar informada à mão\")";
            } else if (c.values.contains(QStringLiteral("supConfirmedSig")) && std::abs(value(c, "supConfirmedSig", 0.0) - signatureOf(c)) > 1.0e-6) {
                in.columnSource = "geometria do pilar ALTERADA após a confirmação: confirme novamente";
            } else {
                in.columnSource = "informada manualmente e confirmada pelo projetista";
                available = true;
            }
        } else {
            in.columnSource = "nenhuma barra de apoio vinculada e nenhuma geometria do pilar informada";
        }
        if (available) {
            in.colDepth = value(c, "supD", 0.0);
            in.colFlangeWidth = value(c, "supBf", 0.0);
            in.colFlangeThickness = value(c, "supTf", 0.0);
            in.colWebThickness = value(c, "supTw", 0.0);
            in.colRadius = value(c, "supR", 0.0);
            in.column = {value(c, "supFy", 0.0), value(c, "supFu", 0.0)};
        } else {
            in.colDepth = in.colFlangeWidth = in.colFlangeThickness = in.colWebThickness = in.colRadius = 0.0;
            in.column = {0.0, 0.0};
        }
    }
    in.colUnbraced = value(c, "supLb", 0.0);
    in.atMemberEnd = value(c, "supEnd", 1.0) != 0.0;   // ausente = extremidade (lado conservador, como nas chapas soldadas ao apoio), com aviso
    in.memberEndInformed = c.values.contains(QStringLiteral("supEnd"));
    in.continuityPlates = value(c, "cont", 0.0) != 0.0;
    in.beamOnBothSides = value(c, "bothSides", 0.0) != 0.0;
    in.stiffenerThickness = value(c, "contT", 9.5);
    in.stiffenerWidth = value(c, "contW", 60.0);
    in.stiffenerWeldFlange = value(c, "contWeldF", 0.0);   // sem valor presumido
    in.stiffenerWeldWeb = value(c, "contWeldW", 0.0);
    in.doublerThickness = value(c, "doubler", 0.0);
    in.shear = shear;
    in.axial = axial;
    in.moment = moment;
    in.panelShear = panelShear;
    in.colAxial = panelShear >= 0.0 ? columnAxial : value(c, "colN", 0.0) * 1000.0;
    return in;
}

}

double ConnectionService::columnSignature(const NodeConnection &connection)
{
    return signatureOf(connection);
}

Structura::Design::Connections::EndPlateInput ConnectionService::endPlateInput(const NodeConnection &c)
{
    return toEndPlate(c, 0.0, 0.0, 0.0);
}

namespace {
// ---- avaliacao por combinacao ---------------------------------------------------------------------------------------

QVector<ConnectionService::ForceCase> casesOf(const ConnectionService::Forces &f)
{
    if (!f.cases.isEmpty()) {
        return f.cases;
    }
    ConnectionService::ForceCase single;
    single.name = QObject::tr("envoltória");
    single.shear = f.shear;
    single.axial = f.axial;
    single.moment = f.moment;
    return {single};
}

using catalog::caseSeverity;

std::vector<D::Check> checksOf(const NodeConnection &c, const ConnectionService::ForceCase &fc)
{
    switch (c.type) {
    case NodeConnection::kEndPlate:
        return D::checkEndPlate(toEndPlate(c, fc.shear, fc.axial, fc.moment, fc.panelShear, fc.columnAxial));
    case NodeConnection::kSplice: {
        const auto in = toSplice(c, fc.shear, fc.axial, fc.moment);
        auto checks = D::checkSplice(in);
        const int slip = static_cast<int>(value(c, "slip", 0.0) + 0.5);
        if (slip > 0) {
            // atrito (6.3.4): mesas com a forca M/(d - tf) + parte do axial; alma com o cortante, duas talas (dois planos)
            const double flangeShare = in.beamArea > 0.0 ? in.flangeWidth * in.flangeThickness / in.beamArea : 0.5;
            D::SlipInput flange;
            flange.grade = in.grade;
            flange.db = in.db;
            flange.surfaceClass = static_cast<int>(value(c, "slipClass", 0.0) + 0.5);
            flange.fillers = value(c, "fillers", 0.0) != 0.0;
            flange.oversized = slip == 2;
            flange.bolts = in.flangeRows * in.flangeLines;
            flange.planes = in.innerPlateThickness > 0.0 ? 2 : 1;
            flange.shear = std::abs(in.moment) / std::max(in.beamDepth - in.flangeThickness, 1.0) + std::abs(in.axial) * flangeShare;
            for (auto check : D::checkSlip(flange)) {
                check.name += QObject::tr(" - talas das mesas").toStdString();
                checks.push_back(std::move(check));
            }
            D::SlipInput web = flange;
            web.bolts = in.webRows * in.webCols;
            web.planes = 2;
            web.shear = std::abs(in.shear);
            for (auto check : D::checkSlip(web)) {
                check.name += QObject::tr(" - talas da alma").toStdString();
                checks.push_back(std::move(check));
            }
        }
        return checks;
    }
    case NodeConnection::kBasePlate: {
        auto checks = D::checkBasePlate(toBasePlate(c, fc.shear, fc.axial, fc.moment));
        // a aderencia sem os dados do usuario (NAO VERIFICAVEL por dados ausentes) nao e calculo por combinacao: entra depois, no portao da ancoragem (appendAnchorageLimit),
        // para nao mudar a verificacao/combinacao governantes nem a proposta; com dados, e calculada por combinacao e participa normalmente
        checks.erase(std::remove_if(checks.begin(), checks.end(), [](const D::Check &k) { return k.name == D::kAnchorageBondCheckName && k.status == D::CheckStatus::Unverifiable; }), checks.end());
        return checks;
    }
    default:
        return D::checkTubularJoint(toTubular(c, fc));
    }
}

QString kindName(int kind)
{
    switch (kind) {
    case D::TubularJointInput::TY: return QObject::tr("T/Y");
    case D::TubularJointInput::X: return QObject::tr("X");
    case D::TubularJointInput::KGap: return QObject::tr("K com afastamento");
    default: return QObject::tr("K com sobreposição");
    }
}

} // namespace

QString ConnectionService::typeName(int type)
{
    if (const auto *entry = ConnectionCatalog::find(type)) {
        return entry->name;
    }
    switch (type) {
    case NodeConnection::kDoubleAngle: return QObject::tr("Cantoneira dupla");
    case NodeConnection::kGusset: return QObject::tr("Chapa de nó (gusset)");
    case NodeConnection::kSplice: return QObject::tr("Emenda de viga");
    case NodeConnection::kBasePlate: return QObject::tr("Base de pilar");
    case NodeConnection::kTubular: return QObject::tr("Ligação tubular (CHS)");
    case NodeConnection::kColdFormed: return QObject::tr("Perfil formado a frio (NBR 14762)");
    case NodeConnection::kEndPlate: return QObject::tr("Ligação rígida viga–pilar (chapa de extremidade)");
    default: return QObject::tr("Chapa de cisalhamento");
    }
}

QString ConnectionService::typeSummary(int type)
{
    if (const auto *entry = ConnectionCatalog::find(type)) {
        return entry->summary;
    }
    switch (type) {
    case NodeConnection::kShearTab: return QObject::tr("Viga apoiada em pilar ou viga principal por chapa soldada ao apoio e parafusada na alma (ligação flexível).");
    case NodeConnection::kDoubleAngle: return QObject::tr("Viga apoiada por duas cantoneiras parafusadas na alma e no apoio.");
    case NodeConnection::kGusset: return QObject::tr("Diagonal, montante ou contraventamento (cantoneira simples/dupla ou chapa) parafusado em chapa de nó soldada ao banzo ou pilar: parafusos, diagonal, secção de Whitmore e solda.");
    case NodeConnection::kSplice: return QObject::tr("Continuidade de viga I/H com talas de mesa e de alma parafusadas: transmite momento, cortante e axial.");
    case NodeConnection::kBasePlate: return QObject::tr("Pilar I/H sobre bloco de concreto com chumbadores (NBR 8800:2024, 6.7): placa de base, chumbadores, pressão no concreto e atrito.");
    case NodeConnection::kEndPlate: return QObject::tr("Viga I/H soldada a chapa de extremidade parafusada na mesa do pilar: transmite momento e cortante (ligação rígida). Parafusos tracionados com efeito de alavanca, parafusos de cortante, soldas, mesa e alma do pilar (NBR 8800:2024, 5.7 e 6.3), enrijecedores e painel de alma.");
    case NodeConnection::kColdFormed: return QObject::tr("Perfil formado a frio (t ≤ 4,75 mm) ligado a chapa por parafusos, solda de filete ou parafusos autoatarraxantes (NBR 14762:2010, seção 10): rasgamento, pressão de contato, cisalhamento, solda e colapso por rasgamento.");
    default: return QObject::tr("Diagonais de seção circular soldadas ao banzo tubular (T, Y, X, K, N), ou chapa transversal: plastificação do banzo, punção e esmagamento (CIDECT DG1).");
    }
}

bool ConnectionService::usesBolts(int type)
{
    if (const auto *entry = ConnectionCatalog::find(type)) {
        return entry->usesBolts;
    }
    return type != NodeConnection::kTubular && type != NodeConnection::kBasePlate && type != NodeConnection::kColdFormed;
}

QPair<QString, QString> ConnectionService::steelKeys(int type)
{
    if (ConnectionCatalog::isCatalog(type)) {
        return ConnectionCatalog::steelKeys(type);
    }
    switch (type) {
    case NodeConnection::kDoubleAngle: return {QStringLiteral("angleFy"), QStringLiteral("angleFu")};
    case NodeConnection::kGusset: return {QStringLiteral("gFy"), QStringLiteral("gFu")};
    case NodeConnection::kColdFormed: return {QStringLiteral("fy2"), QStringLiteral("fu2")};
    case NodeConnection::kEndPlate:
    case NodeConnection::kSplice:
    case NodeConnection::kBasePlate:
    case NodeConnection::kShearTab: return {QStringLiteral("plateFy"), QStringLiteral("plateFu")};
    default: return {};
    }
}

bool ConnectionService::hasProposal(int type)
{
    if (ConnectionCatalog::isCatalog(type)) {
        return ConnectionCatalog::hasProposal(type);
    }
    return type != NodeConnection::kTubular && type != NodeConnection::kColdFormed;
}

QVector<ConnectionService::FieldDef> ConnectionService::fatigueFields()
{
    QVector<FieldDef> list;
    const QString group = QObject::tr("Fadiga (Anexo H)");
    auto add = [&](const char *key, const QString &label, double min, double max, int decimals, const QString &suffix, const QStringList &options = {}, const QString &tip = {}) {
        list.append({QString::fromLatin1(key), label, min, max, decimals, suffix, group, options, tip});
    };
    add("fatOn", QObject::tr("Verificar fadiga"), 0, 1, 0, QString(), {QObject::tr("Não"), QObject::tr("Sim")},
        QObject::tr("NBR 8800:2024, Anexo H: parafusos e barras rosqueadas tracionados (H.5-b, categoria G), metal-base de ligações parafusadas (H.5-a, Tabela H.1 casos 2.1 a 2.4) e chapas ligadas por pino (caso 2.4). "
                    "Os requisitos de fabricação e montagem (H.6) aparecem no memorial."));
    add("fatCycles", QObject::tr("Número de ciclos N (0 = vida infinita)"), 0, 1e10, 0, QString());
    add("fatRange", QObject::tr("Faixa de variação da força axial na ligação"), 0, 1e6, 1, QObject::tr(" kN"), {},
        QObject::tr("Tração dos parafusos (com efeito de alavanca, H.3.2) ou tração da chapa ligada por pino. 0 = alternativa de H.5: 20 % da força da combinação, com protensão inicial."));
    add("fatBolts", QObject::tr("Parafusos que dividem a faixa de força (0 = automático)"), 0, 200, 0, QString());
    add("fatPitch", QObject::tr("Passo da rosca (0 = série grossa ISO)"), 0, 8, 2, QObject::tr(" mm"));
    add("fatPreload", QObject::tr("Parafusos com protensão inicial (Tabela 19) e só aço na pega"), 0, 1, 0, QString(), {QObject::tr("Não"), QObject::tr("Sim")});
    add("fatStress", QObject::tr("Faixa de tensões no metal-base ligado (0 = não verificar)"), 0, 2000, 1, QObject::tr(" MPa"), {}, QObject::tr("H.5-a: seção líquida ou bruta do elemento ligado, junta parafusada com corte nos parafusos."));
    add("fatCase", QObject::tr("Categoria do metal-base ligado"), 0, 1, 0, QString(), {QObject::tr("B: junta por atrito ou contato com fabricação de atrito (casos 2.1/2.2)"), QObject::tr("C: demais ligações parafusadas (caso 2.3)")});
    return list;
}

QVector<ConnectionService::FieldDef> ConnectionService::fields(int type)
{
    if (ConnectionCatalog::isCatalog(type)) {
        QVector<FieldDef> catalogFields = ConnectionCatalog::fields(type);
        const auto *entry = ConnectionCatalog::find(type);
        if (entry && entry->legacyType < 0 && (entry->usesBolts || entry->family == ConnectionCatalog::Family::Pin)) {
            catalogFields += fatigueFields();
        }
        return catalogFields;
    }
    QVector<FieldDef> list;
    QString group;
    auto section = [&group](const QString &title) { group = title; };
    auto add = [&](const char *key, const QString &label, double min, double max, int decimals, const QString &suffix, const QStringList &options = {}, const QString &tip = {}) {
        FieldDef def {QString::fromLatin1(key), label, min, max, decimals, suffix, group, options, tip};
        list.append(def);
    };
    const QString mm = QObject::tr(" mm"), mpa = QObject::tr(" MPa"), deg = QObject::tr(" °"), mm2 = QObject::tr(" mm²");
    auto supportMember = [&]() {
        section(QObject::tr("Perfil de apoio (verificação local da mesa/alma)"));
        add("supType", QObject::tr("Chapa soldada na"), 0, 2, 0, QString(), {QObject::tr("(não verificar)"), QObject::tr("Face da mesa"), QObject::tr("Face da alma")},
            QObject::tr("Pilar ou viga principal de perfil I/H onde a chapa está soldada. Verifica flexão local da mesa, escoamento local e enrugamento da alma (NBR 8800, 5.7)."));
        add("supD", QObject::tr("Altura do perfil de apoio d"), 0, 2000, 1, mm);
        add("supBf", QObject::tr("Largura da mesa bf"), 0, 1000, 1, mm);
        add("supTf", QObject::tr("Espessura da mesa tf"), 0, 100, 2, mm);
        add("supTw", QObject::tr("Espessura da alma tw"), 0, 60, 2, mm);
        add("supR", QObject::tr("Raio de concordância mesa–alma"), 0, 60, 1, mm);
        add("supEnd", QObject::tr("Posição da ligação no perfil de apoio"), 0, 1, 0, QString(), {QObject::tr("Intermediária (apoio contínuo)"), QObject::tr("Extremidade do perfil")});
        add("skew", QObject::tr("Inclinação da barra em relação à normal da face do apoio"), 0, 80, 1, deg,
            {}, QObject::tr("0° = barra perpendicular à face (viga ortogonal ao pilar). Banzo de tesoura ou viga inclinada sobre o pilar: informe a inclinação (preenchida automaticamente a partir da geometria ao escolher o apoio). "
                            "As verificações do lado do apoio usam os esforços resolvidos no plano da face: N_n = N cos α + V sen α e V_p = N sen α + V (soma em módulo, conservador); em chapa de nó a solda recebe o ângulo 90° − α."));
        add("supLb", QObject::tr("Comprimento destravado do apoio ℓ (0 = mesas contidas)"), 0, 20000, 0, mm, {},
            QObject::tr("NBR 8800:2024, 5.7.5: flambagem lateral da alma sob compressão localizada. Informe o maior comprimento destravado das mesas na seção da força; 0 dispensa a verificação."));
    };
    switch (type) {
    case NodeConnection::kGusset: {
        section(QObject::tr("Parafusos"));
        add("db", QObject::tr("Diâmetro do parafuso"), 10, 40, 1, mm);
        add("rows", QObject::tr("Parafusos ao longo da força"), 1, 12, 0, QString());
        add("lines", QObject::tr("Linhas de parafusos"), 1, 2, 0, QString());
        add("slip", QObject::tr("Ligação por atrito (6.3.4)"), 0, 2, 0, QString(),
            {QObject::tr("Não (contato)"), QObject::tr("Sim – furos-padrão (ELS)"), QObject::tr("Sim – furos alargados/alongados (ELU)")},
            QObject::tr("Exige parafusos ASTM F3125 A325/A490 com protensão (Tabela 19). A verificação de deslizamento acrescenta-se às de contato."));
        add("slipClass", QObject::tr("Superfície de contato (μ)"), 0, 2, 0, QString(), {QObject::tr("Classe A (0,30)"), QObject::tr("Classe B – jateada (0,50)"), QObject::tr("Galvanizada (0,20)")});
        add("fillers", QObject::tr("Chapas de enchimento (Ce)"), 0, 1, 0, QString(), {QObject::tr("Nenhuma ou uma"), QObject::tr("Duas ou mais (0,85)")});
        add("pitch", QObject::tr("Espaçamento ao longo da força"), 30, 300, 1, mm);
        add("gauge", QObject::tr("Espaçamento entre linhas"), 30, 300, 1, mm);
        add("endLeg", QObject::tr("Furo extremo – extremidade da diagonal"), 15, 150, 1, mm);
        add("edgeLeg", QObject::tr("Linha de furos – borda da aba da diagonal"), 15, 150, 1, mm);
        add("endG", QObject::tr("Furo extremo – ponta da chapa"), 15, 150, 1, mm);
        add("edgeG", QObject::tr("Linha extrema – borda lateral da chapa"), 15, 150, 1, mm);
        section(QObject::tr("Diagonal"));
        add("bars", QObject::tr("Peças da diagonal (1 simples, 2 com a chapa entre elas)"), 1, 2, 0, QString());
        add("barArea", QObject::tr("Área bruta de uma peça"), 10, 100000, 0, mm2);
        add("legT", QObject::tr("Espessura da aba ligada"), 2, 40, 2, mm);
        add("ec", QObject::tr("Excentricidade da ligação ec (centroide – face)"), 0, 200, 1, mm);
        add("barFy", QObject::tr("fy da diagonal"), 150, 800, 0, mpa);
        add("barFu", QObject::tr("fu da diagonal"), 250, 1000, 0, mpa);
        section(QObject::tr("Chapa de nó"));
        add("gT", QObject::tr("Espessura da chapa"), 3, 50, 1, mm);
        add("gWidth", QObject::tr("Largura da chapa na solda ao apoio"), 30, 2000, 0, mm);
        add("freeL", QObject::tr("Distância do apoio aos parafusos mais próximos"), 10, 1000, 0, mm);
        add("gFy", QObject::tr("fy da chapa"), 150, 800, 0, mpa);
        add("gFu", QObject::tr("fu da chapa"), 250, 1000, 0, mpa);
        section(QObject::tr("Solda ao apoio"));
        add("weldLeg", QObject::tr("Perna do filete"), 3, 25, 1, mm);
        add("weldFw", QObject::tr("fw do metal da solda"), 415, 550, 0, mpa);
        add("weldAngle", QObject::tr("Ângulo entre a força e a solda (90° = perpendicular)"), 0, 90, 0, deg);
        add("supT", QObject::tr("Espessura do apoio (banzo/pilar)"), 3, 60, 1, mm);
        add("supFy", QObject::tr("fy do apoio"), 150, 800, 0, mpa);
        add("supFu", QObject::tr("fu do apoio"), 250, 1000, 0, mpa);
        supportMember();
        break;
    }
    case NodeConnection::kSplice: {
        section(QObject::tr("Parafusos"));
        add("db", QObject::tr("Diâmetro do parafuso"), 10, 40, 1, mm);
        add("slip", QObject::tr("Ligação por atrito (6.3.4)"), 0, 2, 0, QString(),
            {QObject::tr("Não (contato)"), QObject::tr("Sim – furos-padrão (ELS)"), QObject::tr("Sim – furos alargados/alongados (ELU)")},
            QObject::tr("Exige parafusos ASTM F3125 A325/A490 com protensão (Tabela 19). O deslizamento é verificado nas talas das mesas (M/(d−tf) + parcela do axial) e da alma (cortante)."));
        add("slipClass", QObject::tr("Superfície de contato (μ)"), 0, 2, 0, QString(), {QObject::tr("Classe A (0,30)"), QObject::tr("Classe B – jateada (0,50)"), QObject::tr("Galvanizada (0,20)")});
        add("fillers", QObject::tr("Chapas de enchimento (Ce)"), 0, 1, 0, QString(), {QObject::tr("Nenhuma ou uma"), QObject::tr("Duas ou mais (0,85)")});
        section(QObject::tr("Viga"));
        add("beamD", QObject::tr("Altura da viga"), 50, 2000, 1, mm);
        add("bfl", QObject::tr("Largura da mesa"), 30, 600, 1, mm);
        add("tfl", QObject::tr("Espessura da mesa"), 3, 60, 1, mm);
        add("tw", QObject::tr("Espessura da alma"), 2, 40, 2, mm);
        add("beamArea", QObject::tr("Área bruta da viga"), 100, 200000, 0, mm2);
        add("beamFy", QObject::tr("fy da viga"), 150, 800, 0, mpa);
        add("beamFu", QObject::tr("fu da viga"), 250, 1000, 0, mpa);
        add("gap", QObject::tr("Folga entre as extremidades"), 0, 40, 1, mm);
        section(QObject::tr("Talas de mesa"));
        add("fRows", QObject::tr("Parafusos ao longo da viga (cada lado)"), 1, 10, 0, QString());
        add("fLines", QObject::tr("Parafusos na largura"), 1, 4, 0, QString());
        add("fPitch", QObject::tr("Espaçamento ao longo da viga"), 30, 300, 1, mm);
        add("fGauge", QObject::tr("Espaçamento na largura"), 30, 400, 1, mm);
        add("fEnd", QObject::tr("Furo extremo – extremidade da tala"), 15, 150, 1, mm);
        add("fEdge", QObject::tr("Furo – borda lateral"), 15, 150, 1, mm);
        add("opW", QObject::tr("Largura da tala externa"), 30, 600, 1, mm);
        add("opT", QObject::tr("Espessura da tala externa"), 3, 50, 1, mm);
        add("ipT", QObject::tr("Espessura das talas internas (0 = sem)"), 0, 50, 1, mm);
        add("ipW", QObject::tr("Largura de cada tala interna"), 20, 300, 1, mm);
        add("plateFy", QObject::tr("fy das talas"), 150, 800, 0, mpa);
        add("plateFu", QObject::tr("fu das talas"), 250, 1000, 0, mpa);
        section(QObject::tr("Talas de alma (duas)"));
        add("wRows", QObject::tr("Parafusos na vertical"), 1, 12, 0, QString());
        add("wCols", QObject::tr("Colunas de parafusos (cada lado)"), 1, 3, 0, QString());
        add("wPitch", QObject::tr("Espaçamento vertical"), 30, 300, 1, mm);
        add("wGauge", QObject::tr("Espaçamento entre colunas"), 30, 300, 1, mm);
        add("wEdgeH", QObject::tr("Coluna extrema – borda da tala"), 15, 150, 1, mm);
        add("wEdgeV", QObject::tr("Furo extremo – borda superior/inferior"), 15, 150, 1, mm);
        add("wpT", QObject::tr("Espessura de cada tala de alma"), 3, 40, 1, mm);
        break;
    }
    case NodeConnection::kBasePlate: {
        section(QObject::tr("Pilar"));
        add("colD", QObject::tr("Altura do perfil d"), 50, 1200, 1, mm);
        add("colBf", QObject::tr("Largura da mesa bf"), 30, 600, 1, mm);
        add("colTw", QObject::tr("Espessura da alma tw"), 2, 40, 2, mm);
        add("colTf", QObject::tr("Espessura da mesa tf"), 3, 60, 1, mm);
        add("colFy", QObject::tr("fy do pilar"), 150, 800, 0, mpa);
        add("colFu", QObject::tr("fu do pilar"), 250, 1000, 0, mpa);
        section(QObject::tr("Chumbadores (ASTM A36, Tabela 18)"));
        add("anchorD", QObject::tr("Diâmetro do chumbador"), 19, 50, 1, mm, {}, QObject::tr("Os demais dados (a1, a2, ancoragem, arruelas) vêm da Tabela 18 da NBR 8800."));
        add("anchors", QObject::tr("Número de chumbadores (4 a 8)"), 4, 8, 0, QString());
        add("anchorFub", QObject::tr("fub do chumbador"), 300, 1000, 0, mpa);
        add("anchorFy", QObject::tr("fy do chumbador (para a ancoragem por aderência; 0 = não informado)"), 0, 1000, 0, mpa,
            {}, QObject::tr("NBR 6118:2023, Tabela 12.1: fyd = fyk/1,15. Só entra na ancoragem por aderência; sem valor, essa verificação fica não verificável por dados ausentes."));
        add("anchorSurface", QObject::tr("Categoria do aço do chumbador para a aderência (η1)"), 0, 3, 0, QString(),
            {QObject::tr("(não informado)"), QObject::tr("CA-25 / barra lisa (η1 = 1,00)"), QObject::tr("CA-50 (η1 = 2,25)"), QObject::tr("CA-60 (η1 = 1,00)")},
            QObject::tr("NBR 6118:2023, Tabela 8.2. A tabela não traz barra rosqueada: a categoria é declaração do projetista."));
        add("anchorEmbed", QObject::tr("Comprimento embutido disponível do chumbador (0 = não informado)"), 0, 5000, 0, mm,
            {}, QObject::tr("Comprimento disponível para a ancoragem por aderência, comparado ao comprimento necessário da NBR 6118:2023, 9.4.2.5."));
        add("anchorHook", QObject::tr("Extremidade do chumbador"), 0, 2, 0, QString(),
            {QObject::tr("(não informado)"), QObject::tr("Reta (α = 1,0)"), QObject::tr("Gancho, cobrimento ≥ 3 φ no plano normal ao do gancho (α = 0,7)")},
            QObject::tr("NBR 6118:2023, 9.4.2.5. Gancho com cobrimento menor que 3 φ: use Reta."));
        add("anchorBond", QObject::tr("Condição de aderência"), 0, 2, 0, QString(),
            {QObject::tr("(não informado)"), QObject::tr("Boa aderência (η2 = 1,0)"), QObject::tr("Má aderência (η2 = 0,7)")},
            QObject::tr("NBR 6118:2023, 9.3.1: posição da barra durante a concretagem."));
        add("anchorsPerRow", QObject::tr("Chumbadores por fileira tracionada (0 = não informado)"), 0, 8, 0, QString(),
            {}, QObject::tr("Só para o Mj,Rd da base com tração (EN 1993-1-8, método complementar). Só 2 por fileira, 4 chumbadores no total, tem nb definido pela Tabela 6.2; com 3 ou mais o resultado é LIMITE DO MÉTODO."));
        add("groutT", QObject::tr("Espessura do graute sob a placa (0 = não informado)"), 0, 200, 1, mm,
            {}, QObject::tr("Entra no comprimento de alongamento do chumbador Lb (EN 1993-1-8, Tabela 6.2) do Mj,Rd com tração."));
        add("nutHeight", QObject::tr("Altura da porca (0 = não informado)"), 0, 100, 1, mm,
            {}, QObject::tr("Entra em Lb (0,5 da altura da porca) do Mj,Rd com tração."));
        section(QObject::tr("Placa de base"));
        add("plateT", QObject::tr("Espessura da placa"), 6, 100, 1, mm);
        add("plateFy", QObject::tr("fy da placa"), 150, 800, 0, mpa);
        add("plateFu", QObject::tr("fu da placa"), 250, 1000, 0, mpa);
        section(QObject::tr("Concreto e argamassa (NBR 6118)"));
        add("fck", QObject::tr("fck do concreto"), 15, 90, 0, mpa);
        add("concAgg", QObject::tr("Agregado do concreto (só para a rigidez)"), 0, 4, 0, QString(),
            {QObject::tr("(não informado)"), QObject::tr("Granito e gnaisse (αE = 1,0)"), QObject::tr("Basalto e diabásio (αE = 1,2)"), QObject::tr("Calcário (αE = 0,9)"), QObject::tr("Arenito (αE = 0,7)")},
            QObject::tr("NBR 6118:2023, 8.2.8: Eci = αE · 5600 √fck (fck ≤ 50 MPa) e Ecs = αi · Eci, αi = 0,8 + 0,2 fck/80 ≤ 1,0. O agregado não é presumido: sem ele (e sem Ec informado) a rigidez inicial da base fica indeterminada. Não afeta nenhuma verificação de resistência."));
        add("concEc", QObject::tr("Ec do concreto (0 = derivar do fck e do agregado)"), 0, 100000, 0, mpa,
            {}, QObject::tr("Opcional: informe o módulo medido ou de projeto. Com 0, o programa usa o Ecs da NBR 6118:2023, 8.2.8, a partir do fck e do agregado. Só entra na rigidez inicial da base."));
        add("gammaC", QObject::tr("γc"), 1.0, 2.0, 2, QString());
        add("blockN", QObject::tr("Comprimento do bloco Nb (0 = mínimo da Tabela 18)"), 0, 5000, 0, mm);
        add("blockB", QObject::tr("Largura do bloco Bb (0 = mínimo)"), 0, 5000, 0, mm);
        add("mu", QObject::tr("Coeficiente de atrito placa–argamassa"), 0, 1, 2, QString());
        section(QObject::tr("Solda pilar–placa"));
        add("weldLeg", QObject::tr("Perna do filete"), 3, 25, 1, mm);
        add("weldFw", QObject::tr("fw do metal da solda"), 415, 550, 0, mpa);
        break;
    }
    case NodeConnection::kEndPlate: {
        section(QObject::tr("Parafusos"));
        add("db", QObject::tr("Diâmetro do parafuso"), 12, 40, 1, mm);
        add("tRows", QObject::tr("Fileiras tracionadas (2 parafusos cada)"), 1, 3, 0, QString());
        add("sRows", QObject::tr("Fileiras de cortante, zona comprimida (2 parafusos cada)"), 1, 3, 0, QString());
        add("pitch", QObject::tr("Espaçamento entre fileiras"), 30, 300, 1, mm);
        add("gauge", QObject::tr("Gabarito entre as colunas de parafusos"), 40, 400, 1, mm);
        add("firstRow", QObject::tr("Face externa da mesa – 1ª fileira (b + solda)"), 20, 200, 1, mm);
        add("edgeV", QObject::tr("Última fileira – borda da chapa"), 15, 150, 1, mm);
        section(QObject::tr("Chapa de extremidade"));
        add("plateW", QObject::tr("Largura da chapa"), 60, 600, 1, mm);
        add("plateT", QObject::tr("Espessura da chapa"), 6, 63, 1, mm);
        add("plateFy", QObject::tr("fy da chapa"), 150, 800, 0, mpa);
        add("plateFu", QObject::tr("fu da chapa"), 250, 1000, 0, mpa);
        section(QObject::tr("Viga"));
        add("beamD", QObject::tr("Altura da viga"), 100, 2000, 1, mm);
        add("bfl", QObject::tr("Largura da mesa"), 50, 600, 1, mm);
        add("tfl", QObject::tr("Espessura da mesa"), 4, 60, 1, mm);
        add("tw", QObject::tr("Espessura da alma"), 3, 40, 2, mm);
        add("beamFy", QObject::tr("fy da viga"), 150, 800, 0, mpa);
        add("beamFu", QObject::tr("fu da viga"), 250, 1000, 0, mpa);
        section(QObject::tr("Soldas viga–chapa"));
        add("weldF", QObject::tr("Perna do filete das mesas"), 3, 25, 1, mm);
        add("weldW", QObject::tr("Perna do filete da alma"), 3, 25, 1, mm);
        add("weldFw", QObject::tr("fw do metal da solda"), 415, 550, 0, mpa);
        section(QObject::tr("Pilar: enrijecedores e reforço (5.7.7 e 5.7.9)"));
        add("cont", QObject::tr("Enrijecedores horizontais alinhados com as mesas da viga"), 0, 1, 0, QString(), {QObject::tr("Não"), QObject::tr("Sim")},
            QObject::tr("Com enrijecedores, as verificações locais da mesa e da alma (5.7.2 a 5.7.5) são substituídas pelo dimensionamento dos enrijecedores (5.7.9)."));
        add("bothSides", QObject::tr("Viga também do outro lado do pilar (momentos de mesmo sentido)"), 0, 1, 0, QString(), {QObject::tr("Não"), QObject::tr("Sim")},
            QObject::tr("Par de forças de compressão opostas nas duas mesas do pilar: verifica a instabilidade da alma por compressão (NBR 8800:2024, 5.7.6)."));
        add("contT", QObject::tr("Espessura do enrijecedor"), 4, 40, 1, mm);
        add("contW", QObject::tr("Largura de cada enrijecedor"), 20, 300, 1, mm);
        add("contWeldF", QObject::tr("Perna do filete enrijecedor–mesa do pilar (0 = não informada)"), 0, 25, 1, mm);
        add("contWeldW", QObject::tr("Perna do filete enrijecedor–alma do pilar (0 = não informada)"), 0, 25, 1, mm);
        add("doubler", QObject::tr("Chapa de reforço da alma do pilar (0 = nenhuma)"), 0, 30, 1, mm);
        add("supFy", QObject::tr("fy do pilar"), 150, 800, 0, mpa);
        add("supFu", QObject::tr("fu do pilar"), 250, 1000, 0, mpa);
        supportMember();
        add("supConfirmed", QObject::tr("Geometria do pilar informada à mão (sem barra de apoio vinculada)"), 0, 1, 0, QString(),
            {QObject::tr("Não confirmada"), QObject::tr("Confirmada pelo projetista")},
            QObject::tr("Sem barra de apoio vinculada, a verificação exige a geometria do pilar (altura, mesa, alma, raio e aço) informada nos campos acima E confirmada aqui. "
                        "Não existem valores padrão: sem a confirmação a ligação fica NÃO VERIFICÁVEL. Com barra de apoio vinculada a seção do modelo é usada e este campo é ignorado."));
        break;
    }
    case NodeConnection::kColdFormed: {
        const QString kn = QObject::tr(" kN");
        section(QObject::tr("Meio de ligação"));
        add("mode", QObject::tr("Meio de ligação"), 0, 3, 0, QString(), {QObject::tr("Parafusos comuns (10.3)"), QObject::tr("Solda de filete (10.2)"), QObject::tr("Parafusos autoatarraxantes (10.5)"), QObject::tr("Filete em superfície curva (10.2.4)")},
            QObject::tr("Perfil formado a frio sobreposto a uma chapa de ligação (t ≤ 4,75 mm). As distâncias são medidas a partir do centro do furo."));
        add("memberNRd", QObject::tr("Resistência de cálculo da barra (0 = sem mínimo de 50 %)"), 0, 100000, 1, kn, {},
            QObject::tr("10.1-a: a ligação de barra axialmente solicitada é dimensionada no mínimo para 50 % da força axial resistente de cálculo."));
        section(QObject::tr("Perfil formado a frio"));
        add("t1", QObject::tr("Espessura do perfil t1"), 0.5, 4.75, 2, mm);
        add("fy1", QObject::tr("fy do perfil"), 150, 800, 0, mpa);
        add("fu1", QObject::tr("fu do perfil"), 250, 1000, 0, mpa);
        section(QObject::tr("Chapa de ligação"));
        add("t2", QObject::tr("Espessura da chapa t2"), 0.5, 4.75, 2, mm);
        add("fy2", QObject::tr("fy da chapa"), 150, 800, 0, mpa);
        add("fu2", QObject::tr("fu da chapa"), 250, 1000, 0, mpa);
        section(QObject::tr("Parafusos (comuns ou autoatarraxantes)"));
        add("d", QObject::tr("Diâmetro nominal d"), 2, 36, 2, mm);
        add("n", QObject::tr("Parafusos ao longo da força"), 1, 20, 0, QString());
        add("lines", QObject::tr("Linhas de parafusos"), 1, 4, 0, QString());
        add("pitch", QObject::tr("Espaçamento ao longo da força"), 6, 300, 1, mm);
        add("gauge", QObject::tr("Espaçamento entre linhas"), 6, 300, 1, mm);
        add("end1", QObject::tr("Furo extremo – extremidade do perfil"), 5, 200, 1, mm);
        add("end2", QObject::tr("Furo extremo – extremidade da chapa"), 5, 200, 1, mm);
        add("edge", QObject::tr("Furo – borda transversal"), 5, 200, 1, mm);
        add("fub", QObject::tr("fub do parafuso comum (Tabela 16)"), 300, 1100, 0, mpa);
        add("thread", QObject::tr("Plano de corte do parafuso comum"), 0, 1, 0, QString(), {QObject::tr("Fora da rosca (0,5)"), QObject::tr("Pela rosca (0,4)")});
        add("planes", QObject::tr("Planos de corte do parafuso comum"), 1, 2, 0, QString());
        add("fss", QObject::tr("F_ss,Rk do autoatarraxante (fabricante; 0 = não informado)"), 0, 100, 2, kn);
        add("fts", QObject::tr("F_ts,Rk do autoatarraxante (fabricante; 0 = não informado)"), 0, 100, 2, kn);
        add("dh", QObject::tr("Diâmetro da cabeça dh (autoatarraxante)"), 4, 30, 1, mm);
        add("dw", QObject::tr("Diâmetro da arruela dw (0 = sem)"), 0, 30, 1, mm);
        add("tw", QObject::tr("Espessura da arruela"), 0, 6, 2, mm);
        add("tens", QObject::tr("Tração total nos parafusos"), 0, 10000, 1, kn);
        section(QObject::tr("Solda de filete"));
        add("leg", QObject::tr("Perna do filete"), 1.5, 10, 1, mm);
        add("lLong", QObject::tr("Comprimento de filetes paralelos à força"), 0, 2000, 0, mm);
        add("lTrans", QObject::tr("Comprimento de filetes normais à força"), 0, 2000, 0, mm);
        add("fw", QObject::tr("fw do metal da solda"), 415, 550, 0, mpa);
        section(QObject::tr("Filete em superfície curva (10.2.4; usa L// ou L⟂ acima)"));
        add("cParallel", QObject::tr("Solicitação em relação ao eixo da solda"), 0, 1, 0, QString(), {QObject::tr("Normal ao eixo (Fig. 7a)"), QObject::tr("Paralela ao eixo (Fig. 7b a 7g)")});
        add("cRe", QObject::tr("Raio externo de dobramento re"), 0.5, 40, 1, mm);
        add("cTwo", QObject::tr("Superfícies curvas ligadas"), 0, 1, 0, QString(), {QObject::tr("Uma"), QObject::tr("Duas")});
        add("cSalient", QObject::tr("Face externa do filete"), 0, 1, 0, QString(), {QObject::tr("Rente ao metal-base (tef = 0,3 re ou 0,5 re)"), QObject::tr("Saliente (tef = 0,7 w)")});
        add("cW1", QObject::tr("Perna w1 (face saliente)"), 1, 20, 1, mm);
        add("cW2", QObject::tr("Perna w2 (face saliente)"), 1, 20, 1, mm);
        add("cH", QObject::tr("Altura h do enrijecedor (0 = menor que L)"), 0, 500, 0, mm);
        break;
    }
    case NodeConnection::kTubular: {
        section(QObject::tr("Tipologia"));
        add("kindT", QObject::tr("Tipo de ligação"), 0, 3, 0, QString(),
            {QObject::tr("T / Y"), QObject::tr("X"), QObject::tr("K / N com afastamento"), QObject::tr("K / N com sobreposição")});
        add("braceKind", QObject::tr("Elemento ligado ao banzo"), 0, 1, 0, QString(), {QObject::tr("Tubo circular"), QObject::tr("Chapa transversal (T/X)")});
        section(QObject::tr("Banzo (CHS)"));
        add("d0", QObject::tr("Diâmetro externo d0"), 20, 1000, 1, mm);
        add("t0", QObject::tr("Espessura t0"), 1, 60, 2, mm);
        add("fy0", QObject::tr("fy do banzo"), 150, 800, 0, mpa);
        add("fu0", QObject::tr("fu do banzo"), 250, 1000, 0, mpa);
        section(QObject::tr("Diagonal 1 (a que se sobrepõe, em K com sobreposição)"));
        add("d1", QObject::tr("Diâmetro d1 (ou largura da chapa)"), 10, 1000, 1, mm);
        add("t1", QObject::tr("Espessura t1"), 1, 60, 2, mm);
        add("fy1", QObject::tr("fy da diagonal 1"), 150, 800, 0, mpa);
        add("th1", QObject::tr("Ângulo θ1 com o banzo"), 5, 90, 1, deg);
        section(QObject::tr("Diagonal 2 (K / N)"));
        add("d2", QObject::tr("Diâmetro d2"), 10, 1000, 1, mm);
        add("t2", QObject::tr("Espessura t2"), 1, 60, 2, mm);
        add("fy2", QObject::tr("fy da diagonal 2"), 150, 800, 0, mpa);
        add("th2", QObject::tr("Ângulo θ2 com o banzo"), 5, 90, 1, deg);
        section(QObject::tr("Geometria do nó"));
        add("gap", QObject::tr("Afastamento g (K com afastamento)"), -500, 500, 1, mm);
        add("overlap", QObject::tr("Sobreposição Ov (K com sobreposição)"), 0, 100, 0, QObject::tr(" %"));
        add("hidden", QObject::tr("Pé oculto da diagonal sobreposta soldado"), 0, 1, 0, QString(), {QObject::tr("Não (Ov,limite 60%)"), QObject::tr("Sim (Ov,limite 80%)")});
        add("ecc", QObject::tr("Excentricidade e do nó"), -500, 500, 1, mm);
        break;
    }
    default: {
        section(QObject::tr("Parafusos"));
        add("db", QObject::tr("Diâmetro do parafuso"), 10, 40, 1, mm);
        add("rows", QObject::tr("Parafusos na coluna"), 1, 12, 0, QString());
        add("slip", QObject::tr("Ligação por atrito (6.3.4)"), 0, 2, 0, QString(),
            {QObject::tr("Não (contato)"), QObject::tr("Sim – furos-padrão (ELS)"), QObject::tr("Sim – furos alargados/alongados (ELU)")},
            QObject::tr("Exige parafusos ASTM F3125 A325/A490 com protensão (Tabela 19). A verificação de deslizamento acrescenta-se às de contato."));
        add("slipClass", QObject::tr("Superfície de contato (μ)"), 0, 2, 0, QString(), {QObject::tr("Classe A (0,30)"), QObject::tr("Classe B – jateada (0,50)"), QObject::tr("Galvanizada (0,20)")});
        add("fillers", QObject::tr("Chapas de enchimento (Ce)"), 0, 1, 0, QString(), {QObject::tr("Nenhuma ou uma"), QObject::tr("Duas ou mais (0,85)")});
        add("pitch", QObject::tr("Espaçamento vertical"), 30, 300, 1, mm);
        add("edgeV", QObject::tr("Furo extremo – extremidade (vertical)"), 15, 150, 1, mm);
        if (type == NodeConnection::kDoubleAngle) {
            section(QObject::tr("Cantoneiras"));
            add("gaugeWeb", QObject::tr("Linha de furos – aresta, aba da alma"), 20, 150, 1, mm);
            add("gaugeSupport", QObject::tr("Linha de furos – aresta, aba do apoio"), 20, 150, 1, mm);
            add("webEnd", QObject::tr("Linha de furos da alma – extremidade da viga"), 15, 150, 1, mm);
            add("supEdge", QObject::tr("Linha de furos do apoio – borda da aba"), 15, 150, 1, mm);
            add("angleT", QObject::tr("Espessura da cantoneira"), 3, 32, 1, mm);
            add("angleFy", QObject::tr("fy da cantoneira"), 150, 800, 0, mpa);
            add("angleFu", QObject::tr("fu da cantoneira"), 250, 1000, 0, mpa);
        } else {
            section(QObject::tr("Chapa e solda"));
            add("edgeH", QObject::tr("Linha de furos – borda livre da chapa"), 15, 150, 1, mm);
            add("a", QObject::tr("Linha de furos – face do apoio (excentricidade)"), 20, 250, 1, mm);
            add("setback", QObject::tr("Folga da extremidade da viga"), 0, 40, 1, mm);
            add("plateT", QObject::tr("Espessura da chapa"), 3, 40, 1, mm);
            add("plateFy", QObject::tr("fy da chapa"), 150, 800, 0, mpa);
            add("plateFu", QObject::tr("fu da chapa"), 250, 1000, 0, mpa);
            add("weldLeg", QObject::tr("Perna do filete de solda"), 3, 25, 1, mm);
            add("weldFw", QObject::tr("fw do metal da solda"), 415, 550, 0, mpa);
        }
        section(QObject::tr("Viga e apoio"));
        add("webT", QObject::tr("Espessura da alma da viga"), 3, 40, 2, mm);
        add("webFy", QObject::tr("fy da viga"), 150, 800, 0, mpa);
        add("webFu", QObject::tr("fu da viga"), 250, 1000, 0, mpa);
        add("beamDepth", QObject::tr("Altura da viga (0 = não verifica)"), 0, 2000, 0, mm);
        add("supT", QObject::tr("Espessura da peça de apoio no ponto da ligação"), 3, 60, 1, mm);
        add("supFy", QObject::tr("fy do apoio"), 150, 800, 0, mpa);
        add("supFu", QObject::tr("fu do apoio"), 250, 1000, 0, mpa);
        supportMember();
        break;
    }
    }
    if (usesBolts(type)) {
        list += fatigueFields();
    }
    return list;
}

NodeConnection ConnectionService::makeDefault(int type, const BeamInfo &beam, double plateFy, double plateFu)
{
    NodeConnection c = makeDefaultRaw(type, beam, plateFy, plateFu);
    // P1: a ligacao CRIADA pelo programa declara explicitamente as escolhas que a lista aprovada torna obrigatorias (o valor e o que sempre valeu: nada muda no calculo);
    // so um arquivo que nao as traz cai em "Dados ausentes"
    if (const auto it = requiredKeySets().constFind(type); requiredKeysEnforced(type) && it != requiredKeySets().constEnd()) {
        for (const char *key : {"fillers", "bothSides", "supLb", "skew", "supType", "supEnd"}) {
            const QString k = QString::fromLatin1(key);
            if (!c.values.contains(k) && (it->file.contains(k) || it->model.contains(k))) {
                c.values[k] = 0.0;
            }
        }
    }
    return c;
}

NodeConnection ConnectionService::interactiveDefaults(int type, const BeamInfo &beam, double plateFy, double plateFu)
{
    NodeConnection c = makeDefault(type, beam, plateFy, plateFu);
    if (c.type == NodeConnection::kEndPlate && c.values.value(QStringLiteral("tRows"), 0.0) > 1.0) {
        c.values[QStringLiteral("tRows")] = 1.0;
    }
    return c;
}

NodeConnection ConnectionService::makeDefaultRaw(int type, const BeamInfo &beam, double plateFy, double plateFu)
{
    if (ConnectionCatalog::isCatalog(type)) {
        return ConnectionCatalog::makeDefault(type, beam, plateFy, plateFu);
    }
    NodeConnection c;
    c.type = type;
    c.grade = QString::fromStdString(D::boltGrades()[2].name);
    if (type == NodeConnection::kGusset) {
        const bool doubleAngle = beam.family == QLatin1String("Dupla Cantoneira T");   // duas cantoneiras com a chapa de no entre elas (corte duplo)
        const bool angle = beam.family.startsWith(QLatin1String("L ")) || doubleAngle;
        // B1 (I-4, I-5): sem t/tf ou sem b/bf/d na secao, a chave fica ausente (nunca presumir legT=6.35 ou b=60.0)
        const double legT = beam.geometry.value(QStringLiteral("t"), beam.tf > 0 ? beam.tf : 0.0);
        double ec = 0.0;
        bool hasEc = false;
        if (angle) {
            const double b = beam.geometry.value(QStringLiteral("b"), beam.geometry.value(QStringLiteral("bf"), beam.geometry.value(QStringLiteral("d"), 0.0)));
            if (b > 0.0 && legT > 0.0) {
                ec = (b * b + b * legT - legT * legT) / (2.0 * (2.0 * b - legT));
                hasEc = true;
            }
        } else {
            const double span = std::max(beam.depth, beam.geometry.value(QStringLiteral("b"), beam.bf));
            if (span > 0.0) {
                ec = 0.25 * span;
                hasEc = true;
            }
        }
        c.values = {{"db", 20.0}, {"thread", 1.0}, {"rows", 3.0}, {"lines", 1.0}, {"pitch", 70.0}, {"gauge", 60.0}, {"endLeg", 35.0}, {"edgeLeg", 30.0},
                    {"endG", 35.0}, {"edgeG", 40.0}, {"bars", angle ? 2.0 : 1.0}, {"barArea", doubleAngle ? 0.5 * beam.area : beam.area}, {"barFy", beam.fy},
                    {"barFu", beam.fu}, {"gT", 9.5}, {"gWidth", 200.0}, {"freeL", 80.0}, {"gFy", plateFy}, {"gFu", plateFu}, {"weldLeg", 6.0}, {"weldFw", 485.0},
                    {"weldAngle", 90.0}, {"supT", 12.0}, {"supFy", plateFy}, {"supFu", plateFu}};
        if (legT > 0.0) {
            c.values[QStringLiteral("legT")] = legT;
        }
        if (hasEc) {
            c.values[QStringLiteral("ec")] = ec;
        }
        return c;
    }
    if (type == NodeConnection::kSplice) {
        // B1 (I-6): sem bf na secao, bfl/opW/fGauge/ipW ficam ausentes (nunca presumir 150 mm)
        c.values = {{"db", 20.0}, {"thread", 1.0}, {"beamD", beam.depth}, {"tfl", beam.tf}, {"tw", beam.tw}, {"beamArea", beam.area},
                    {"beamFy", beam.fy}, {"beamFu", beam.fu}, {"gap", 10.0}, {"fRows", 3.0}, {"fLines", 2.0}, {"fPitch", 70.0},
                    {"fEnd", 40.0}, {"fEdge", 35.0}, {"opT", 12.5}, {"ipT", 0.0},
                    {"plateFy", plateFy}, {"plateFu", plateFu}, {"wRows", 3.0}, {"wCols", 1.0}, {"wPitch", 70.0}, {"wGauge", 60.0}, {"wEdgeH", 40.0}, {"wEdgeV", 35.0},
                    {"wpT", 6.3}};
        if (beam.bf > 0.0) {
            c.values[QStringLiteral("bfl")] = beam.bf;
            c.values[QStringLiteral("fGauge")] = std::max(60.0, beam.bf * 0.5);
            c.values[QStringLiteral("opW")] = beam.bf;
            c.values[QStringLiteral("ipW")] = std::max(20.0, (beam.bf - beam.tw) / 2.0 - 15.0);
        }
        return c;
    }
    if (type == NodeConnection::kEndPlate) {
        // B1 (I-7): sem bf na secao, bfl/plateW/gauge ficam ausentes (nunca presumir 150 mm)
        const double tfl = beam.tf;   // sem tf informado: 0 (NAO VERIFICAVEL), nunca 10 mm presumido
        const double db = 20.0;
        c.values = {{"db", db}, {"thread", 1.0}, {"tRows", 2.0}, {"sRows", 1.0}, {"pitch", 70.0}, {"firstRow", 40.0}, {"edgeV", 35.0},
                    {"plateT", 22.4}, {"plateFy", plateFy}, {"plateFu", plateFu},
                    {"beamD", beam.depth}, {"tfl", tfl}, {"tw", beam.tw}, {"beamFy", beam.fy}, {"beamFu", beam.fu},
                    {"weldF", std::min(12.0, std::max(5.0, std::round(tfl * 0.8)))}, {"weldW", 6.0}, {"weldFw", 485.0},
                    {"cont", 0.0}, {"contT", 9.5}, {"contW", 60.0}, {"doubler", 0.0},
                    {"supFy", plateFy}, {"supFu", plateFu}};
        if (beam.bf > 0.0) {
            c.values[QStringLiteral("bfl")] = beam.bf;
            c.values[QStringLiteral("gauge")] = std::max(3.0 * db, std::round(beam.bf * 0.6));
            c.values[QStringLiteral("plateW")] = std::round(beam.bf + 20.0);
        }
        return c;
    }
    if (type == NodeConnection::kColdFormed) {
        // B1 (I-8): sem t/tw na secao, t1 fica ausente (nunca presumir 2.0 mm)
        const double rawT = beam.geometry.value(QStringLiteral("t"), beam.tw > 0 ? beam.tw : 0.0);
        c.values = {{"mode", 0.0}, {"memberNRd", std::round(beam.area * beam.fy / 1.20 / 100.0) / 10.0}, {"fy1", beam.fy}, {"fu1", beam.fu}, {"t2", 4.75},
                    {"fy2", plateFy}, {"fu2", plateFu}, {"d", 12.0}, {"n", 2.0}, {"lines", 1.0}, {"pitch", 40.0}, {"gauge", 40.0}, {"end1", 30.0}, {"end2", 30.0},
                    {"edge", 25.0}, {"fub", 400.0}, {"thread", 1.0}, {"planes", 1.0}, {"fss", 0.0}, {"fts", 0.0}, {"dh", 8.0}, {"dw", 0.0}, {"tw", 0.0}, {"tens", 0.0},
                    {"lLong", 80.0}, {"lTrans", 0.0}, {"fw", 485.0}, {"cParallel", 1.0}, {"cRe", 6.0}, {"cTwo", 0.0}, {"cSalient", 0.0}, {"cW1", 3.0}, {"cW2", 3.0}, {"cH", 0.0}};
        if (rawT > 0.0) {
            const double t = std::min(4.75, rawT);
            c.values[QStringLiteral("t1")] = t;
            c.values[QStringLiteral("leg")] = std::min(t, 3.0);
        }
        return c;
    }
    if (type == NodeConnection::kBasePlate) {
        // B1 (I-9): sem bf na secao, colBf fica ausente (nunca presumir 150 mm)
        c.values = {{"colD", beam.depth}, {"colTw", beam.tw}, {"colTf", beam.tf}, {"colFy", beam.fy}, {"colFu", beam.fu},
                    {"anchorD", 25.0}, {"anchors", 4.0}, {"anchorFub", 400.0}, {"plateT", 25.0}, {"plateFy", plateFy}, {"plateFu", plateFu}, {"fck", 25.0},
                    {"concAgg", 0.0}, {"concEc", 0.0}, {"anchorFy", 0.0}, {"anchorSurface", 0.0}, {"anchorEmbed", 0.0}, {"anchorHook", 0.0}, {"anchorBond", 0.0}, {"gammaC", 1.4}, {"blockN", 0.0}, {"blockB", 0.0}, {"mu", 0.45}, {"weldLeg", 6.0}, {"weldFw", 485.0}};
        if (beam.bf > 0.0) {
            c.values[QStringLiteral("colBf")] = beam.bf;
        }
        return c;
    }
    c.values = {{"db", 20.0}, {"rows", 3.0}, {"pitch", 70.0}, {"edgeV", 35.0}, {"thread", 1.0},
                {"webT", beam.tw}, {"webFy", beam.fy}, {"webFu", beam.fu}, {"beamDepth", beam.depth},
                {"supT", 12.0}, {"supFy", plateFy}, {"supFu", plateFu}};
    if (type == NodeConnection::kDoubleAngle) {
        c.values.insert("gaugeWeb", 50.0);
        c.values.insert("gaugeSupport", 50.0);
        c.values.insert("webEnd", 35.0);
        c.values.insert("supEdge", 35.0);
        c.values.insert("angleT", 9.5);
        c.values.insert("angleFy", plateFy);
        c.values.insert("angleFu", plateFu);
    } else {
        c.values.insert("edgeH", 35.0);
        c.values.insert("a", 60.0);
        c.values.insert("setback", 12.0);
        c.values.insert("plateT", 9.5);
        c.values.insert("plateFy", plateFy);
        c.values.insert("plateFu", plateFu);
        c.values.insert("weldLeg", 6.0);
        c.values.insert("weldFw", 485.0);
    }
    return c;
}

NodeConnection ConnectionService::makeTubular(const BeamInfo &chord, const QVector<BraceInfo> &braces)
{
    NodeConnection c;
    c.type = NodeConnection::kTubular;
    // NADA e inventado: so entra o que o modelo informa. Chave ausente = NAO VERIFICAVEL (`tubularMissingKeys`).
    //  - banzo: D e t da propria secao (tubular circular); sem "t" ou sem "D" a chave nao e gravada (nao ha 6 mm nem o "d" de um perfil I como diametro);
    //  - diagonais: so as que vem do modelo, de familia tubular circular (a leitura do modelo nunca produz diagonal-chapa: braceKind=1 e escolha manual);
    //    sem diagonal, ou com diagonal que nao e tubo circular, as chaves dela ficam ausentes; a 1a diagonal NUNCA e copiada na 2a.
    auto circularBrace = [](const BraceInfo &b) { return b.d > 0.0 && b.t > 0.0 && sectionClass(b.family, {}) == SectionClass::RoundTube; };
    const bool circularChord = sectionClass(chord.family, chord.geometry) == SectionClass::RoundTube;
    const double d0 = circularChord ? chord.geometry.value(QStringLiteral("D"), 0.0) : 0.0;
    const double t0 = circularChord ? chord.geometry.value(QStringLiteral("t"), 0.0) : 0.0;
    int kind = D::TubularJointInput::TY;
    if (braces.size() >= 2) {
        kind = braces[1].sameSideAsFirst ? D::TubularJointInput::KGap : D::TubularJointInput::X;
    }
    const bool have1 = braces.size() >= 1 && circularBrace(braces[0]);
    const bool have2 = braces.size() >= 2 && circularBrace(braces[1]);
    c.values = {{"kindT", kind}, {"braceKind", 0.0}, {"overlap", 50.0}, {"hidden", 0.0}, {"ecc", 0.0}};   // opcoes do formulario (nao sao dimensoes do modelo)
    if (d0 > 0.0) {
        c.values["d0"] = d0;
    }
    if (t0 > 0.0) {
        c.values["t0"] = t0;
    }
    if (circularChord && chord.fy > 0.0 && chord.fu > 0.0) {
        c.values["fy0"] = chord.fy;
        c.values["fu0"] = chord.fu;
    }
    if (have1) {
        c.values["d1"] = braces[0].d;
        c.values["t1"] = braces[0].t;
        if (braces[0].fy > 0.0) {
            c.values["fy1"] = braces[0].fy;   // aco nao informado: chave ausente (NAO VERIFICAVEL), nunca 355
        }
        c.values["th1"] = braces[0].angleDeg;
    }
    if (have2) {
        c.values["d2"] = braces[1].d;
        c.values["t2"] = braces[1].t;
        if (braces[1].fy > 0.0) {
            c.values["fy2"] = braces[1].fy;
        }
        c.values["th2"] = braces[1].angleDeg;
    }
    if (kind == D::TubularJointInput::KGap && have1 && have2 && d0 > 0.0) {
        const BraceInfo &b1 = braces[0], &b2 = braces[1];
        const double s1 = std::sin(b1.angleDeg * 3.14159265358979 / 180.0), s2 = std::sin(b2.angleDeg * 3.14159265358979 / 180.0);
        const double s12 = std::sin((b1.angleDeg + b2.angleDeg) * 3.14159265358979 / 180.0);
        const double gap = (d0 / 2.0) * s1 * s2 / std::max(1e-6, s12) - b1.d / (2.0 * s1) - b2.d / (2.0 * s2);
        if (gap < b1.t + b2.t) {
            c.values["kindT"] = D::TubularJointInput::KOverlap;
        } else {
            c.values["gap"] = gap;
        }
    }
    return c;
}

std::pair<double, double> ConnectionService::supportDemand(const NodeConnection &c, const Forces &f)
{
    if (c.type == NodeConnection::kGusset) {
        // componente da forca da diagonal normal a face: F cos(skew) (sem inclinacao, a forca inteira)
        const double normalPart = std::cos(value(c, "skew", 0.0) * 3.14159265358979 / 180.0);
        return {std::max(f.tension, std::max(f.axial, 0.0)) * normalPart, std::max(f.compression, std::max(-f.axial, 0.0)) * normalPart};
    }
    if (c.type != NodeConnection::kShearTab && c.type != NodeConnection::kDoubleAngle) {
        return {0.0, 0.0};
    }
    const double height = (count(c, "rows", 3) - 1) * value(c, "pitch", 70.0) + 2.0 * value(c, "edgeV", 35.0);
    const double eccentricity = c.type == NodeConnection::kDoubleAngle ? value(c, "gaugeWeb", 40.0) : value(c, "a", 60.0);
    const double couple = height > 0.0 ? 1.5 * f.shear * eccentricity / height : 0.0;   // resultante da zona tracionada/comprimida pelo momento V.e
    return {std::max(f.axial, 0.0) + couple, std::max(-f.axial, 0.0) + couple};
}

/// Verificacao local do perfil de apoio (mesa ou alma onde a chapa esta soldada), quando a ligacao informa o perfil.
std::vector<D::Check> ConnectionService::flangedColumnChecks(const NodeConnection &connection, const Forces &forces, QString *governingCase)
{
    NodeConnection c = connection;
    c.type = NodeConnection::kEndPlate;
    // arquivos antigos guardam em supTf a espessura da outra chapa: sem nenhuma outra dimensao do pilar, nao ha pilar informado
    if (value(c, "supD", 0.0) == 0.0 && value(c, "supBf", 0.0) == 0.0 && value(c, "supTw", 0.0) == 0.0) {
        c.values.remove(QStringLiteral("supTf"));
    }
    const bool fullPenetration = value(c, "supWeldKind", 0.0) < 0.5;
    // mesma regra da chapa de extremidade (tipo 7): cada combinacao com o seu cortante de painel e N do pilar; fica a mais desfavoravel
    std::vector<D::Check> out;
    catalog::CaseSeverity worst {-1, 0.0, 0};
    for (const ForceCase &fc : casesOf(forces)) {
        const D::EndPlateInput in = toEndPlate(c, fc.shear, fc.axial, fc.moment, fc.panelShear, fc.columnAxial);
        auto checks = D::checkColumnBehindBeam(in, in.flangeThickness + (fullPenetration ? 0.0 : 2.0 * value(c, "supWeldLegF", 8.0)));
        const auto severity = caseSeverity(checks);
        if (severity > worst) {
            worst = severity;
            out = std::move(checks);
            if (governingCase) {
                *governingCase = fc.name;
            }
        }
    }
    return out;
}

static void appendSupportChecks(ConnectionService::Evaluation &e, const NodeConnection &c, const ConnectionService::Forces &f)
{
    double along = 0.0, transverse = 0.0;
    if (c.type == NodeConnection::kGusset) {
        along = value(c, "gWidth", 200.0);
        transverse = value(c, "gT", 9.5) + 2.0 * value(c, "weldLeg", 6.0);
    } else {
        const double height = (count(c, "rows", 3) - 1) * value(c, "pitch", 70.0) + 2.0 * value(c, "edgeV", 35.0);
        along = std::max(0.5 * height, 1.0);
        const double plate = c.type == NodeConnection::kDoubleAngle ? 2.0 * value(c, "angleT", 9.5) : value(c, "plateT", 9.5);
        transverse = plate + 2.0 * value(c, "weldLeg", 6.0);
    }
    const auto own = ConnectionService::supportDemand(c, f);
    ConnectionService::appendSupportLocal(e, c, f, along, transverse, own.first, own.second);
}

void ConnectionService::appendSupportLocal(Evaluation &e, const NodeConnection &c, const Forces &f, double lengthAlong, double lengthTransverse, double tension, double compression)
{
    const int face = static_cast<int>(value(c, "supType", 0.0) + 0.5);
    if (face != 1 && face != 2) {
        // a verificacao nao some em silencio: fica registrada como NAO APLICAVEL, com a justificativa
        D::SupportInput none;
        none.face = D::SupportInput::None;
        for (auto &check : D::checkSupportMember(none)) {
            e.checks.push_back(std::move(check));
        }
        return;
    }
    D::SupportInput in;
    in.face = face;
    in.d = value(c, "supD", 0.0);
    in.bf = value(c, "supBf", 0.0);
    in.tf = value(c, "supTf", 0.0);
    in.tw = value(c, "supTw", 0.0);
    in.k = value(c, "supTf", 0.0) + value(c, "supR", 0.0);
    in.fy = value(c, "supFy", 0.0);   // sem aco do apoio informado a verificacao e NAO VERIFICAVEL (nao ha valor padrao)
    in.fu = value(c, "supFu", 0.0);
    in.atMemberEnd = value(c, "supEnd", 1.0) != 0.0;
    in.unbracedLength = value(c, "supLb", 0.0);
    in.lengthAlong = lengthAlong;
    in.lengthTransverse = lengthTransverse;
    // as demais ligacoes que chegam a mesma barra de apoio no mesmo no carregam o mesmo perfil: somam-se (conservador)
    in.tension = tension + f.hostTension;
    in.compression = compression + f.hostCompression;
    for (auto &check : D::checkSupportMember(in)) {
        if (f.hostConnections > 0) {
            check.name += QObject::tr(" (com mais %1 ligação(ões) na barra de apoio)").arg(f.hostConnections).toStdString();
        }
        e.checks.push_back(std::move(check));
    }
}

bool ConnectionService::minimumForceApplies(const NodeConnection &c)
{
    if (const auto *entry = ConnectionCatalog::find(c.type); entry && entry->family == ConnectionCatalog::Family::Pin) {
        return false;   // tirante de chapa ligada por pino: dimensionado pela tracao atuante (5.2.6)
    }
    const int base = ConnectionCatalog::baseType(c.type);
    // 6.1.5.2 exclui diagonais e montantes de travejamento, tirantes de barra redonda, travessas e tercas; nos de trelica e ligacoes tubulares (diagonais) e as de
    // perfis formados a frio (NBR 14762, 10.1) tem regra propria
    if (base == NodeConnection::kGusset || base == NodeConnection::kTubular || base == NodeConnection::kColdFormed || ConnectionCatalog::usesBraces(c.type)) {
        return false;
    }
    return true;
}

QString ConnectionService::DomainViolation::message() const
{
    auto num = [this](double v) { return QString::number(v, 'f', std::abs(v - std::round(v)) < 1e-9 ? 0 : 2).replace(QLatin1Char('.'), QLatin1Char(',')); };
    return QObject::tr("%1 = %2%5 está fora do domínio [%3; %4]%5 do formulário desta tipologia (limite da ferramenta, não da norma). O valor gravado foi preservado e a verificação não foi executada: "
                       "revise o dado (seção da barra no modelo) ou escolha a tipologia adequada.")
        .arg(label, num(value), num(min), num(max), suffix);
}

QString ConnectionService::ModelDivergence::message() const
{
    auto num = [](double v) { return QString::number(v, 'f', std::abs(v - std::round(v)) < 1e-9 ? 0 : 1).replace(QLatin1Char('.'), QLatin1Char(',')); };
    return QObject::tr("%1 da barra %2%3: ligação grava %4 %6, o modelo tem %5 %6").arg(label).arg(memberId).arg(support ? QObject::tr(" (apoio)") : QObject::tr(" (viga)"), num(stored), num(model), unit);
}

namespace {

/// Dimensao da secao de uma barra que a ligacao grava: chaves de gravacao (variam entre familias) e chaves da secao no modelo.
struct ModelDim {
    int memberId {0};
    bool support {false};
    QStringList keys;
    QStringList sectionKeys;
    QString label;
    int steel {0};   // 0 = dimensao da secao; 1 = fy e 2 = fu da barra (aco do modelo, MPa)
    bool fillOnly {false};   // so ENTREGA o valor quando a chave falta (nunca compara nem sinaliza divergencia): grandezas que nao eram do modelo antes da Fase 9
};

QList<ModelDim> modelDims(const NodeConnection &c)
{
    const QString d = QStringLiteral("d"), D = QStringLiteral("D"), bf = QStringLiteral("bf"), b = QStringLiteral("b"), tf = QStringLiteral("tf"), tw = QStringLiteral("tw");
    QList<ModelDim> out;
    if (c.memberId > 0) {
        out.append({c.memberId, false, {QStringLiteral("beamD"), QStringLiteral("beamDepth")}, {d, D}, QObject::tr("Altura")});
        out.append({c.memberId, false, {QStringLiteral("bfl"), QStringLiteral("beamBf")}, {bf, b}, QObject::tr("Largura da mesa")});
        out.append({c.memberId, false, {QStringLiteral("tfl"), QStringLiteral("beamTf")}, {tf}, QObject::tr("Espessura da mesa")});
        out.append({c.memberId, false, {QStringLiteral("tw"), QStringLiteral("webT")}, {tw}, QObject::tr("Espessura da alma")});
        // aco da viga: o fy/fu gravado vem do aco da barra no modelo (mesma regra das dimensoes: igual = travado e "do modelo"; diferente = sinalizado e NAO VERIFICAVEL)
        out.append({c.memberId, false, {QStringLiteral("beamFy"), QStringLiteral("webFy")}, {}, QObject::tr("fy da viga"), 1});
        out.append({c.memberId, false, {QStringLiteral("beamFu"), QStringLiteral("webFu")}, {}, QObject::tr("fu da viga"), 2});
        out.append({c.memberId, false, {QStringLiteral("beamR")}, {QStringLiteral("r")}, QObject::tr("Raio de concordância mesa–alma"), 0, true});
        if (ConnectionCatalog::baseType(c.type) == NodeConnection::kBasePlate) {   // base de pilar: a barra da ligacao e o pilar
            out.append({c.memberId, false, {QStringLiteral("colD")}, {d, D}, QObject::tr("Altura do pilar"), 0, true});
            out.append({c.memberId, false, {QStringLiteral("colBf")}, {bf, b}, QObject::tr("Largura da mesa do pilar"), 0, true});
            out.append({c.memberId, false, {QStringLiteral("colTf")}, {tf}, QObject::tr("Espessura da mesa do pilar"), 0, true});
            out.append({c.memberId, false, {QStringLiteral("colTw")}, {tw}, QObject::tr("Espessura da alma do pilar"), 0, true});
            out.append({c.memberId, false, {QStringLiteral("colFy")}, {}, QObject::tr("fy do pilar"), 1, true});
            out.append({c.memberId, false, {QStringLiteral("colFu")}, {}, QObject::tr("fu do pilar"), 2, true});
        }
    }
    const int supportMember = static_cast<int>(value(c, "supMember", 0.0) + 0.5);
    if (supportMember > 0) {
        out.append({supportMember, true, {QStringLiteral("supD")}, {d, D}, QObject::tr("Altura")});
        out.append({supportMember, true, {QStringLiteral("supBf")}, {bf, b}, QObject::tr("Largura da mesa")});
        out.append({supportMember, true, {QStringLiteral("supTf")}, {tf}, QObject::tr("Espessura da mesa")});
        out.append({supportMember, true, {QStringLiteral("supTw")}, {tw}, QObject::tr("Espessura da alma")});
        out.append({supportMember, true, {QStringLiteral("supFy")}, {}, QObject::tr("fy do apoio"), 1});
        out.append({supportMember, true, {QStringLiteral("supFu")}, {}, QObject::tr("fu do apoio"), 2});
        out.append({supportMember, true, {QStringLiteral("supR")}, {QStringLiteral("r")}, QObject::tr("Raio de concordância mesa–alma"), 0, true});
    }
    return out;
}

/// Valor da dimensao na secao do modelo (a primeira chave presente); vazio se a secao nao a informa (nenhum valor e presumido).
std::optional<double> sectionValue(const ConnectionService::BeamInfo &info, const ModelDim &dim)
{
    if (dim.steel != 0) {
        const double v = dim.steel == 1 ? info.fy : info.fu;
        return v > 0.0 ? std::optional<double>(v) : std::nullopt;   // aco nao informado no modelo: nada e comparado (o bloqueio proprio ja cobre)
    }
    for (const QString &sk : dim.sectionKeys) {
        if (info.geometry.contains(sk)) {
            return info.geometry.value(sk);
        }
    }
    return std::nullopt;
}

/// Inclinacao do banzo pelo modelo (geometria do no), para a ligacao com apoio vinculado; vazio se o modelo nao a entrega (no inexistente, sem apoio).
std::optional<double> modelSkew(const NodeConnection &c, const ConnectionService::MemberLookup &lookup)
{
    if (!lookup || c.memberId <= 0) {
        return std::nullopt;
    }
    const int supportId = static_cast<int>(c.values.value(QStringLiteral("supMember"), 0.0) + 0.5);
    if (supportId <= 0) {
        return std::nullopt;
    }
    const auto info = lookup(c.memberId);
    if (!info || !info->skewToSupport) {
        return std::nullopt;
    }
    return info->skewToSupport(c.nodeId, supportId);
}

} // namespace

std::optional<ConnectionService::ModelDimension> ConnectionService::modelDimension(const NodeConnection &c, const QString &key, const MemberLookup &lookup)
{
    if (!lookup) {
        return std::nullopt;
    }
    if (key == QLatin1String("skew") && !c.values.contains(key)) {
        if (const auto v = modelSkew(c, lookup)) {
            return ModelDimension {c.memberId, false, QObject::tr("Inclinação da barra em relação à normal da face do apoio"), *v, QStringLiteral("°"), QString()};
        }
        return std::nullopt;
    }
    for (const ModelDim &dim : modelDims(c)) {
        if (!dim.keys.contains(key)) {
            continue;
        }
        const auto info = lookup(dim.memberId);
        if (!info) {
            return std::nullopt;
        }
        if (const auto v = sectionValue(*info, dim)) {
            return ModelDimension {dim.memberId, dim.support, dim.label, *v, dim.steel != 0 ? QStringLiteral("MPa") : QStringLiteral("mm"), dim.steel != 0 ? info->steelOrigin : QString()};
        }
        return std::nullopt;
    }
    return std::nullopt;
}

QVector<ConnectionService::ModelDivergence> ConnectionService::modelDivergences(const NodeConnection &c, const MemberLookup &lookup)
{
    QVector<ModelDivergence> out;
    if (!lookup) {
        return out;
    }
    for (const ModelDim &dim : modelDims(c)) {
        if (dim.fillOnly) {
            continue;   // so preenche o que falta; o que esta gravado nao e comparado
        }
        const auto info = lookup(dim.memberId);
        const auto modelValue = info ? sectionValue(*info, dim) : std::nullopt;
        if (!modelValue) {
            continue;
        }
        for (const QString &key : dim.keys) {
            if (!c.values.contains(key)) {
                continue;
            }
            const double stored = c.values.value(key);
            if (std::abs(stored - *modelValue) > std::max(0.05, 0.005 * std::abs(*modelValue))) {
                out.append({c.id, dim.memberId, dim.support, key, dim.label, stored, *modelValue, dim.steel != 0 ? QStringLiteral("MPa") : QStringLiteral("mm")});
            }
            break;   // uma chave de gravacao por grandeza
        }
    }
    return out;
}

QStringList ConnectionService::requiredMissingKeys(const NodeConnection &c, const MemberLookup &lookup)
{
    QStringList missing;
    if (!requiredKeysEnforced(c.type)) {
        return missing;
    }
    const auto it = requiredKeySets().constFind(c.type);
    if (it == requiredKeySets().constEnd()) {
        return missing;
    }
    QSet<QString> supplied;   // o modelo entrega: usa o modelo (origem visivel), nao e ausencia
    if (lookup && !isModelDeclaredAbsent(lookup)) {
        for (const ModelDim &dim : modelDims(c)) {
            const auto info = lookup(dim.memberId);
            if (info && sectionValue(*info, dim)) {
                for (const QString &key : dim.keys) {
                    supplied.insert(key);
                }
            }
        }
    }
    // dimensoes do perfil de apoio so valem quando a chapa esta soldada no apoio (supType != 0, "nao verificar" dispensa)
    const bool supportOff = c.values.contains(QStringLiteral("supType")) && static_cast<int>(c.values.value(QStringLiteral("supType")) + 0.5) == 0;
    static const QStringList supportDims {QStringLiteral("supD"), QStringLiteral("supBf"), QStringLiteral("supTf"), QStringLiteral("supTw"), QStringLiteral("supR"), QStringLiteral("supT"),
                                          QStringLiteral("supOffset"), QStringLiteral("supLb"), QStringLiteral("supFy"), QStringLiteral("supFu"), QStringLiteral("supEnd")};
    for (const QStringList *list : {&it->file, &it->model}) {
        for (const QString &key : *list) {
            if (supportOff && supportDims.contains(key)) {
                continue;
            }
            if (key == QLatin1String("skew") && !c.values.contains(key) && modelSkew(c, lookup)) {
                continue;   // a inclinacao vem da geometria do no (nao gravada)
            }
            if (!c.values.contains(key) && !supplied.contains(key) && !missing.contains(key)) {
                missing << key;
            }
        }
    }
    return missing;
}

NodeConnection ConnectionService::withModelFill(const NodeConnection &c, const MemberLookup &lookup, QStringList *filled)
{
    NodeConnection copy = c;
    if (!requiredKeysEnforced(c.type) || !lookup || isModelDeclaredAbsent(lookup)) {
        return copy;
    }
    const auto it = requiredKeySets().constFind(c.type);
    if (it == requiredKeySets().constEnd()) {
        return copy;
    }
    for (const ModelDim &dim : modelDims(c)) {
        const auto info = lookup(dim.memberId);
        const auto modelValue = info ? sectionValue(*info, dim) : std::nullopt;
        if (!modelValue) {
            continue;
        }
        for (const QString &key : dim.keys) {
            if (!copy.values.contains(key) && (it->file.contains(key) || it->model.contains(key))) {
                copy.values[key] = *modelValue;
                if (filled) {
                    *filled << key;
                }
            }
        }
    }
    if ((it->file.contains(QStringLiteral("skew")) || it->model.contains(QStringLiteral("skew"))) && !copy.values.contains(QStringLiteral("skew"))) {
        if (const auto v = modelSkew(c, lookup)) {
            copy.values[QStringLiteral("skew")] = std::round(*v * 10.0) / 10.0;
            if (filled) {
                *filled << QStringLiteral("skew");
            }
        }
    }
    return copy;
}

QStringList ConnectionService::fillMissingWithDefaults(NodeConnection &c, const MemberLookup &lookup)
{
    QStringList filled;
    const QStringList missing = requiredMissingKeys(c, lookup);
    if (missing.isEmpty()) {
        return filled;
    }
    BeamInfo beam;
    if (lookup && !isModelDeclaredAbsent(lookup)) {
        if (const auto info = lookup(c.memberId)) {
            beam = *info;
        }
    }
    const NodeConnection defaults = makeDefault(c.type, beam, 250.0, 400.0);
    for (const QString &key : missing) {
        if (defaults.values.contains(key)) {
            c.values[key] = defaults.values.value(key);
            c.values[QStringLiteral("pad_") + key] = 1.0;   // origem "padrao (revisar)": ate o usuario editar o campo
            filled << key;
        }
    }
    if (!filled.isEmpty()) {
        c.verified = false;
    }
    return filled;
}

QStringList ConnectionService::pendingDefaultKeys(const NodeConnection &c)
{
    QStringList keys;
    for (auto it = c.values.constBegin(); it != c.values.constEnd(); ++it) {
        if (it.key().startsWith(QLatin1String("pad_")) && it.value() != 0.0) {
            keys << it.key().mid(4);
        }
    }
    keys.sort();
    return keys;
}

QStringList ConnectionService::presumedWarnings(const NodeConnection &c)
{
    QStringList out;
    for (const QString &key : warnedPresumedKeys(c)) {
        if (key == QLatin1String("weldFw")) {
            out << QObject::tr("Resistência do eletrodo fw: não consta na ligação; vale 485 MPa (padrão do projeto). Informe o eletrodo no formulário se for outro.");
        } else if (key == QLatin1String("thread")) {
            out << QObject::tr("Plano de corte do parafuso: não consta; vale pela rosca (0,4), o caso conservador.");
        } else if (key == QLatin1String("cFour")) {
            out << QObject::tr("Filetes da chapa de nó: não consta; vale 3 lados (menor comprimento de solda, conservador).");
        } else if (key == QLatin1String("panelStiff")) {
            out << QObject::tr("Enrijecedores transversais do painel: não consta; vale sem enrijecedores (conservador).");
        } else {
            out << QObject::tr("Valor presumido para \"%1\" (não consta na ligação).").arg(key);
        }
    }
    const QStringList pending = pendingDefaultKeys(c);
    if (!pending.isEmpty()) {
        out << QObject::tr("Valores padrão aguardando a sua revisão: %1.").arg(pending.join(QStringLiteral(", ")));
    }
    return out;
}

QStringList ConnectionService::materialSteelWarnings(const NodeConnection &c, const MemberLookup &lookup)
{
    QStringList out;
    if (!lookup) {
        return out;
    }
    const QVector<QPair<QString, int>> bars {{QObject::tr("Viga"), c.memberId},
                                            {QObject::tr("Apoio"), static_cast<int>(c.values.value(QStringLiteral("supMember"), 0.0) + 0.5)}};
    for (const auto &[role, id] : bars) {
        const auto info = id > 0 ? lookup(id) : std::nullopt;
        if (!info) {
            continue;
        }
        const bool fyDiffers = info->materialFy > 0.0 && std::abs(info->materialFy - info->fy) > 0.5;
        const bool fuDiffers = info->materialFu > 0.0 && std::abs(info->materialFu - info->fu) > 0.5;
        if (fyDiffers || fuDiffers) {
            out << QObject::tr("%1 (barra %2): o material \"%3\" informa fy = %4 / fu = %5 MPa, mas a ligação usa fy = %6 / fu = %7 MPa (%8). "
                              "Os resultados NÃO usam o material; atribua o aço da barra se o material estiver certo.")
                       .arg(role)
                       .arg(id)
                       .arg(info->materialName)
                       .arg(info->materialFy)
                       .arg(info->materialFu)
                       .arg(info->fy)
                       .arg(info->fu)
                       .arg(info->steelOrigin.isEmpty() ? QObject::tr("aço do projeto") : info->steelOrigin);
        }
    }
    return out;
}

QStringList ConnectionService::warnedPresumedKeys(const NodeConnection &c)
{
    QStringList keys;
    if (!requiredKeysEnforced(c.type)) {
        return keys;
    }
    const auto it = requiredKeySets().constFind(c.type);
    if (it == requiredKeySets().constEnd()) {
        return keys;
    }
    for (const QString &key : it->warn) {
        if (!c.values.contains(key)) {
            keys << key;
        }
    }
    return keys;
}

QString ConnectionService::fieldPlace(int type, const QString &key)
{
    for (const FieldDef &def : fields(type)) {
        if (def.key == key) {
            return def.group.isEmpty() ? QObject::tr("%1 (aba Geometria)").arg(def.label) : QObject::tr("%1 (aba Geometria, grupo %2)").arg(def.label, def.group);
        }
    }
    for (const FieldDef &def : fatigueFields()) {
        if (def.key == key) {
            return QObject::tr("%1 (aba Geometria, grupo %2)").arg(def.label, def.group);
        }
    }
    return QObject::tr("dado da ligação (aba Geometria)");
}

QString ConnectionService::missingDataMessage(int type, const QStringList &keys)
{
    if (keys.isEmpty()) {
        return {};
    }
    QStringList places;
    for (const QString &key : keys) {
        places << fieldPlace(type, key);
    }
    places.removeDuplicates();
    QString why;
    if (keys.size() == 1) {
        const QString k = keys.first();
        if (k == QLatin1String("anchorEmbed") || k == QLatin1String("anchorFy") || k == QLatin1String("anchorSurface") || k == QLatin1String("anchorHook") || k == QLatin1String("anchorBond")) {
            why = QObject::tr("Sem ele a aderência do chumbador não pode ser verificada.");
        } else if (k == QLatin1String("fck")) {
            why = QObject::tr("Sem ele a pressão de contato e a aderência no concreto não podem ser verificadas.");
        } else if (k.endsWith(QLatin1String("Fy")) || k.endsWith(QLatin1String("Fu")) || k.startsWith(QLatin1String("fy")) || k.startsWith(QLatin1String("fu"))) {
            why = QObject::tr("Sem ele a resistência do aço do componente não pode ser calculada.");
        } else {
            why = QObject::tr("Sem ele a verificação que depende desse dado não pode ser feita.");
        }
    } else {
        why = QObject::tr("Sem esses dados as verificações que dependem deles não podem ser feitas.");
    }
    return QObject::tr("Falta informar: %1. %2 Nenhum valor é presumido.").arg(places.join(QStringLiteral("; ")), why);
}

QStringList ConnectionService::missingKeysOf(const NodeConnection &c, const MemberLookup &lookup)
{
    QStringList keys = requiredMissingKeys(c, lookup);
    for (const QString &key : tubularMissingKeys(c)) {
        if (!keys.contains(key)) {
            keys << key;
        }
    }
    return keys;
}

QStringList ConnectionService::contextViolations(const NodeConnection &c, const MemberLookup &lookup)
{
    QStringList out;
    if (const QStringList missing = requiredMissingKeys(c, lookup); !missing.isEmpty()) {
        out << missingDataMessage(c.type, missing);
    }
    // Tubular: chave geometrica ausente nao vira valor presumido; vale mesmo sem modelo (e dado da propria ligacao)
    for (const QString &key : tubularMissingKeys(c)) {   // uma mensagem por dado (cada uma vira uma verificacao NAO VERIFICAVEL propria, como sempre)
        out << missingDataMessage(c.type, {key});
    }
    // Consulta de barras NAO informada (std::function vazia, por esquecimento): nada do contexto pode ser verificado => NAO VERIFICAVEL.
    // Quem calcula sem modelo de proposito declara `withoutModel()` (nenhum bloqueio de contexto).
    if (!lookup) {
        out << QObject::tr("Modelo indisponível: a consulta das barras do modelo não foi informada a esta verificação; a ligação não pode ser verificada contra as seções. "
                           "(Quem calcula sem modelo deve declarar isso explicitamente.)");
        return out;
    }
    if (isModelDeclaredAbsent(lookup)) {
        return out;
    }
    // Com o modelo presente, viga ou apoio vinculado que nao existem nele nao podem ser verificados contra nada (antes passavam sem aviso).
    if (c.memberId > 0 && !lookup(c.memberId)) {
        out << QObject::tr("Viga: barra %1 não encontrada no modelo; a ligação não pode ser verificada contra a seção ligada.").arg(c.memberId);
    }
    const int supportMember = static_cast<int>(value(c, "supMember", 0.0) + 0.5);
    if (supportMember > 0 && !lookup(supportMember)) {
        out << QObject::tr("Apoio: barra %1 não encontrada no modelo; a ligação não pode ser verificada contra a seção do apoio.").arg(supportMember);
    }
    // Aco e espessuras da secao: o modelo sem aco informado nao vira 250/400, nem a secao I/H sem tw/tf vira 6/10 (nenhum valor e presumido)
    auto presumption = [&](int memberId, const QString &role) {
        const auto info = lookup(memberId);
        if (!info) {
            return;
        }
        if (info->fy <= 0.0 || info->fu <= 0.0) {
            out << QObject::tr("%1, barra %2: aço não informado no modelo (fy/fu); nenhum valor é presumido. Defina o aço da barra.").arg(role).arg(memberId);
        }
        const SectionClass cls = sectionClass(info->family, info->geometry);
        if (cls == SectionClass::IHSymmetric || cls == SectionClass::IRolled) {
            if (info->tw <= 0.0) {
                out << QObject::tr("%1, barra %2: espessura da alma não informada na seção; nenhum valor é presumido.").arg(role).arg(memberId);
            }
            if (info->tf <= 0.0) {
                out << QObject::tr("%1, barra %2: espessura da mesa não informada na seção; nenhum valor é presumido.").arg(role).arg(memberId);
            }
        }
    };
    if (c.memberId > 0) {
        presumption(c.memberId, QObject::tr("Viga"));
    }
    if (supportMember > 0) {
        presumption(supportMember, QObject::tr("Apoio"));
    }
    out << profileViolations(c, lookup);
    // DECISAO 5 (politica 2): dimensao gravada que difere da secao do modelo e NAO VERIFICAVEL ate o usuario acionar "Usar as dimensoes do modelo".
    // Vale para qualquer tipologia que grave dimensoes da viga/apoio (chaves de `modelDims`); sem `lookup` nada e presumido.
    for (const ModelDivergence &d : modelDivergences(c, lookup)) {
        out << QObject::tr("Dimensões gravadas diferem do modelo: %1. Use \"Usar as dimensões do modelo\" para aplicar as da seção; até lá a ligação não é verificável.").arg(d.message());
    }
    return out;
}

int ConnectionService::applyModelDimensions(NodeConnection &c, const MemberLookup &lookup)
{
    int changed = 0;
    bool supportChanged = false;
    // A2: quando ha barra de apoio vinculada (supMember > 0) sem geometria/supType preenchidos ainda, popula a partir da secao do apoio no modelo
    const int linkedSupport = static_cast<int>(value(c, "supMember", 0.0) + 0.5);
    if (linkedSupport > 0 && lookup && value(c, "supType", 0.0) < 0.5) {
        if (const auto sup = lookup(linkedSupport)) {
            const double d = sup->geometry.value(QStringLiteral("d"), sup->depth);
            const double bf = sup->geometry.value(QStringLiteral("bf"), sup->bf);
            const double tf = sup->geometry.value(QStringLiteral("tf"), sup->tf);
            const double tw = sup->geometry.value(QStringLiteral("tw"), sup->tw);
            if (d > 0.0 && bf > 0.0 && tf > 0.0 && tw > 0.0) {
                c.values[QStringLiteral("supType")] = 1.0;
                c.values[QStringLiteral("supD")] = d;
                c.values[QStringLiteral("supBf")] = bf;
                c.values[QStringLiteral("supTf")] = tf;
                c.values[QStringLiteral("supTw")] = tw;
                if (const double r = sup->geometry.value(QStringLiteral("r"), 0.0); r > 0.0) {
                    c.values[QStringLiteral("supR")] = r;
                }
                if (sup->fy > 0.0) {
                    c.values[QStringLiteral("supFy")] = sup->fy;
                }
                if (sup->fu > 0.0) {
                    c.values[QStringLiteral("supFu")] = sup->fu;
                }
                c.values[QStringLiteral("supOffset")] = d / 2.0;
                c.values[QStringLiteral("supT")] = tf;
                ++changed;
                supportChanged = true;
            }
        }
    }
    for (const ModelDivergence &d : modelDivergences(c, lookup)) {
        c.values[d.key] = d.model;
        ++changed;
        supportChanged = supportChanged || d.support;
    }
    if (supportChanged && c.values.contains(QStringLiteral("supType"))) {
        // derivados do apoio, como em attachConnectionToSupport: offset do plano da chapa e espessura da peca de apoio
        const int face = static_cast<int>(value(c, "supType", 0.0) + 0.5);
        if (face == 1) {
            c.values[QStringLiteral("supOffset")] = value(c, "supD", 0.0) / 2.0;
            c.values[QStringLiteral("supT")] = value(c, "supTf", 0.0);
        } else if (face == 2) {
            c.values[QStringLiteral("supOffset")] = value(c, "supTw", 0.0) / 2.0;
            c.values[QStringLiteral("supT")] = value(c, "supTw", 0.0);
        }
    }
    // "Usar as dimensoes do modelo" tambem grava o que o arquivo nao traz e o modelo entrega (mesmo valor que a verificacao ja usava): a ligacao fica completa e sincronizada
    if (lookup) {
        QStringList filled;
        const NodeConnection withModel = withModelFill(c, lookup, &filled);
        for (const QString &key : filled) {
            c.values[key] = withModel.values.value(key);
            ++changed;
        }
    }
    if (changed > 0) {
        c.verified = false;   // o resultado guardado era das dimensoes antigas
    }
    return changed;
}

QVector<ConnectionService::DomainViolation> ConnectionService::domainViolations(const NodeConnection &c)
{
    QVector<DomainViolation> out;
    for (const FieldDef &def : fields(c.type)) {
        if (!def.options.isEmpty() || !c.values.contains(def.key)) {
            continue;
        }
        const double v = c.values.value(def.key);
        const double tol = 1e-9 * std::max(1.0, std::abs(v));
        if (!std::isfinite(v) || v < def.min - tol || v > def.max + tol) {
            out.append({def.key, def.label, def.suffix, v, def.min, def.max});
        }
    }
    return out;
}

ConnectionService::ResistanceState ConnectionService::resistanceState(const NodeConnection &c)
{
    if (!c.verified) {
        return ResistanceState::NotRun;
    }
    if (c.eta >= D::kUnverifiableEtaFloor) {
        return ResistanceState::Unverifiable;
    }
    return c.eta <= 1.0 + 1e-9 ? ResistanceState::Passes : ResistanceState::Fails;
}

QString ConnectionService::resistanceStateText(ResistanceState state)
{
    switch (state) {
    case ResistanceState::NotRun: return QObject::tr("não verificada");
    case ResistanceState::Unverifiable: return QObject::tr("NÃO VERIFICÁVEL — dados insuficientes ou geometria inválida");
    case ResistanceState::Passes: return QObject::tr("atende");
    case ResistanceState::Fails: return QObject::tr("NÃO atende");
    }
    return {};
}

ConnectionService::Evaluation ConnectionService::evaluate(const NodeConnection &c, const Forces &forces, const MemberLookup &lookup)
{
    Evaluation e = applyGates(c, evaluateUngated(withModelFill(c, lookup), forces), lookup);   // P1: chave ausente que o modelo entrega usa o modelo
    // IM-11: valor padrao ainda nao revisado nunca conta como verificado (os numeros calculados continuam visiveis)
    if (const QStringList pending = pendingDefaultKeys(c); !pending.isEmpty()) {
        e.checks.push_back(D::unverifiableCheck("Valores padrão aguardando revisão", "preenchimento com o padrão da tipologia (a confirmar pelo projetista)",
                                                QObject::tr("Revise e confirme: %1.").arg(pending.join(QStringLiteral(", "))).toStdString()));
    }
    return e;
}

ConnectionService::Evaluation ConnectionService::evaluateExactGated(const NodeConnection &c, const Forces &forces, const MemberLookup &lookup)
{
    return applyGates(c, evaluateExact(withModelFill(c, lookup), forces), lookup);
}

namespace {
const char *const kAnchorageCheckName = "Ancoragem dos chumbadores no concreto";

/// BL-2: a ancoragem dos chumbadores no concreto (arrancamento, aderencia e ruptura do concreto) nao e calculada. A base entra como NAO VERIFICAVEL
/// DEPOIS da escolha do caso e da verificacao governantes, para nao interferir neles nem nas razoes calculadas.
void appendAnchorageLimit(const Structura::App::ProjectData::NodeConnection &c, ConnectionService::Evaluation &e)
{
    if (ConnectionCatalog::baseType(c.type) != Structura::App::ProjectData::NodeConnection::kBasePlate || e.checks.empty()) {
        return;
    }
    // (i) aderencia (NBR 6118:2023, 9.4.2) e calculada em checkBasePlate; sem os dados do usuario ela e NAO VERIFICAVEL por dados ausentes e vai para DEPOIS de (ii), para
    // que a causa da ficha continue sendo o limite do metodo (o veredito das bases antigas nao muda). (ii) arrancamento/cone, ruptura do concreto e cisalhamento: limite do metodo.
    auto bondIt = std::find_if(e.checks.begin(), e.checks.end(), [](const D::Check &k) { return k.name == D::kAnchorageBondCheckName; });
    if (bondIt == e.checks.end()) {   // dados ausentes (nao foi calculada por combinacao): entra aqui como NAO VERIFICAVEL, sem esforcos
        e.checks.push_back(D::anchorageBondCheck(toBasePlate(c, 0.0, 0.0, 0.0), 0.0));
        bondIt = std::prev(e.checks.end());
    }
    const bool bondEvaluated = bondIt->status == D::CheckStatus::Evaluated;
    D::Check anchorage = D::unverifiableCheck(kAnchorageCheckName, "NBR 6118:2023 (não implementado)",
                                              bondEvaluated ? "ancoragem dos chumbadores no concreto não verificada pelo programa (arrancamento do cone de concreto, ruptura do concreto por tração e cisalhamento do concreto: breakout e pryout): "
                                                              "a aderência é verificada na linha própria; verifique à parte os demais modos"
                                                            : "ancoragem dos chumbadores no concreto não verificada pelo programa (arrancamento, aderência e ruptura do concreto): verifique à parte");
    anchorage.unverifiableKind = "LIMITE DO MÉTODO";   // nao falta dado: a verificacao nao esta implementada (mesma categoria da ficha)
    anchorage.lines.front() = anchorage.statusLabel() + ": " + anchorage.reason;
    std::optional<D::Check> bond;
    if (bondIt != e.checks.end()) {
        bond = *bondIt;
        e.checks.erase(bondIt);
    }
    e.checks.push_back(std::move(anchorage));
    if (bond) {
        e.checks.push_back(std::move(*bond));
    }
    e.maxRatio = D::reportedRatio(e.checks);   // sem reprovacao: sentinela de nao verificavel; com reprovacao: a maior razao calculada
}
}

ConnectionService::Evaluation ConnectionService::applyGates(const NodeConnection &c, Evaluation e, const MemberLookup &lookup)
{
    // resistencia negativa/nao finita = geometria invalida, nunca reprovacao com numero (F3)
    const int converted = D::normalizeInvalidResistances(e.checks);
    const auto summary = D::summarize(e.checks);
    if (summary.failed > 0 && e.maxRatio >= D::kUnverifiableEtaFloor) {
        // REPROVACAO TEM PRECEDENCIA (como em summarize): summarize() grava o sentinela de nao verificavel em worstRatio mesmo com falhas; o eta guardado
        // (unico dado de resistencia do .dat) precisa continuar dizendo "reprovada" (A)
        e.maxRatio = D::reportedRatio(e.checks);
        const QString previous = e.governing;
        double worst = -1.0;
        for (const auto &check : e.checks) {
            if (check.status == D::CheckStatus::Evaluated && check.ratio() > worst) {
                worst = check.ratio();
                e.governing = QString::fromStdString(check.name);
            }
        }
        if (e.governing != previous) {
            e.governingCase.clear();   // a combinacao que governava era de outra verificacao
        }
    } else if (converted > 0) {
        e.maxRatio = summary.worstRatio;
        for (const auto &check : e.checks) {
            if (check.status == D::CheckStatus::Unverifiable) {
                e.governing = QString::fromStdString(check.name);
                break;
            }
        }
        e.governingCase.clear();
    }
    const auto violations = domainViolations(c);
    const QStringList context = contextViolations(c, lookup);
    if (violations.isEmpty() && context.isEmpty()) {
        appendAnchorageLimit(c, e);
        return e;
    }
    // BLOQUEIO: nenhuma razao, resistencia ou aprovacao parcial sai de uma geometria fora do dominio nem de um perfil incompativel com a tipologia (F6).
    // `parts` (desenho) e `description` sao mantidos.
    e.checks.clear();
    for (const DomainViolation &v : violations) {
        e.checks.push_back(D::unverifiableCheck("Geometria fora do domínio da tipologia", "dominio dos campos do modulo de ligacoes (nao e limite normativo)", v.message().toStdString()));
    }
    for (const QString &cause : context) {
        // o nome diz a causa real (antes todas apareciam como "Perfil incompatível")
        bool incomplete = false;
        for (const QString &key : tubularMissingKeys(c)) {
            incomplete = incomplete || cause == missingDataMessage(c.type, {key});
        }
        const bool missingKeys = !incomplete && cause.startsWith(QStringLiteral("Falta informar"));
        const bool absent = cause.contains(QStringLiteral("não encontrada no modelo"));
        const bool unavailable = cause.startsWith(QStringLiteral("Modelo indisponível"));
        const bool divergence = cause.startsWith(QStringLiteral("Dimensões gravadas diferem"));
        const bool modelData = cause.contains(QStringLiteral("não informad"));   // aço ou espessura da seção ausentes no modelo
        const char *name = missingKeys ? "Dados ausentes" : incomplete ? "Dados da ligação tubular incompletos" : absent ? "Barra da ligação não encontrada no modelo" : unavailable ? "Modelo indisponível" : divergence ? "Divergência com o modelo" : modelData ? "Dados do modelo ausentes" : "Perfil incompatível com a tipologia";
        const char *clause = missingKeys ? "chaves obrigatorias da tipologia ausentes no arquivo e no modelo (nenhum valor presumido)" : incomplete ? "grandezas geometricas da ligacao tubular (nenhum valor presumido)" : absent ? "barra citada pela ligacao x modelo" : unavailable ? "consulta das barras do modelo nao informada" : divergence ? "dimensoes gravadas na ligacao x secao da barra no modelo" : modelData ? "aco e espessuras da secao no modelo (nenhum valor presumido)" : "familia da secao no modelo x uso do perfil pela tipologia";
        e.checks.push_back(D::unverifiableCheck(name, clause, cause.toStdString()));
    }
    e.maxRatio = D::kUnverifiableRatio;
    e.governing = !violations.isEmpty() ? QStringLiteral("Geometria fora do domínio da tipologia") : QString::fromStdString(e.checks.empty() ? std::string() : e.checks.front().name);
    e.governingCase.clear();
    return e;
}

ConnectionService::SectionClass ConnectionService::sectionClass(const QString &family, const QMap<QString, double> &geometry)
{
    if (family == QLatin1String("W Laminado")) {
        return SectionClass::IHSymmetric;
    }
    if (family == QLatin1String("I Laminado")) {
        return SectionClass::IRolled;
    }
    if (family == QLatin1String("I Alma Variavel")) {
        return SectionClass::IVariableWeb;
    }
    if (family == QLatin1String("I Soldado")) {
        auto same = [&](const char *second, const char *first) {
            const double v2 = geometry.value(QLatin1String(second), 0.0), v1 = geometry.value(QLatin1String(first), 0.0);
            return v2 <= 0.0 || std::abs(v2 - v1) <= 1e-6 * std::max(1.0, std::abs(v1));
        };
        return same("bfi", "bf") && same("tfi", "tf") ? SectionClass::IHSymmetric : SectionClass::IMonosymmetric;
    }
    if (family == QLatin1String("U Laminado") || family == QLatin1String("U Inclinado Laminado")) {
        return SectionClass::Channel;
    }
    if (family == QLatin1String("Tubular Circular") || family == QLatin1String("Tubo Soldado")) {
        return SectionClass::RoundTube;   // mesmas familias do SectionKind::RoundTube (DesignSection)
    }
    return family.isEmpty() ? SectionClass::Unknown : SectionClass::Other;
}

QString ConnectionService::sectionClassName(SectionClass sectionClass)
{
    switch (sectionClass) {
    case SectionClass::IHSymmetric: return QObject::tr("perfil I/H simétrico");
    case SectionClass::IRolled: return QObject::tr("perfil I laminado");
    case SectionClass::IVariableWeb: return QObject::tr("perfil I de alma variável");
    case SectionClass::IMonosymmetric: return QObject::tr("perfil I soldado monossimétrico");
    case SectionClass::Channel: return QObject::tr("perfil U");
    case SectionClass::RoundTube: return QObject::tr("tubo circular");
    case SectionClass::Other: return QObject::tr("perfil que não é I/H");
    case SectionClass::Unknown: return QObject::tr("perfil sem família definida");
    }
    return {};
}

ConnectionService::ProfileUse ConnectionService::beamProfileUse(int type)
{
    const auto *entry = ConnectionCatalog::find(type);
    if (entry && entry->legacyType < 0) {
        switch (entry->family) {
        case ConnectionCatalog::Family::WebShear:
        case ConnectionCatalog::Family::FlexEndPlate: return ProfileUse::WebOnly;
        case ConnectionCatalog::Family::Moment:
        case ConnectionCatalog::Family::EndPlateSplice:
        case ConnectionCatalog::Family::Composite: return ProfileUse::Flanged;
        default: return ProfileUse::Any;   // cobrejuntas, tubo, no de trelica, pino: nao dependem de I/H (comportamento inalterado)
        }
    }
    switch (ConnectionCatalog::baseType(type)) {
    case NodeConnection::kTubular: return ProfileUse::RoundTube;   // inclui os aliases 181-186
    case NodeConnection::kShearTab:
    case NodeConnection::kDoubleAngle: return ProfileUse::WebOnly;
    case NodeConnection::kEndPlate:
    case NodeConnection::kSplice:
    case NodeConnection::kBasePlate: return ProfileUse::Flanged;
    default: return ProfileUse::Any;   // gusset, tubular, formado a frio
    }
}

double ConnectionService::channelShearCenterOffset(const QMap<QString, double> &g)
{
    // perfil U de paredes finas (linha de centro): e0 = 3 b^2 tf / (h tw + 6 b tf), medida do plano da alma, para fora da alma
    const double d = g.value(QStringLiteral("d"), 0.0), bf = g.value(QStringLiteral("bf"), 0.0), tf = g.value(QStringLiteral("tf"), 0.0), tw = g.value(QStringLiteral("tw"), 0.0);
    const double h = d - tf, b = bf - tw / 2.0;
    const double den = h * tw + 6.0 * b * tf;
    return d > 0.0 && bf > 0.0 && tf > 0.0 && tw > 0.0 && den > 0.0 ? 3.0 * b * b * tf / den : 0.0;
}

QStringList ConnectionService::profileViolations(const NodeConnection &c, const MemberLookup &lookup)
{
    QStringList out;
    if (!lookup) {
        return out;
    }
    const ProfileUse use = beamProfileUse(c.type);
    if (use == ProfileUse::RoundTube) {
        // ligacao tubular: o BANZO e a barra ligada; so familia tubular circular (os valores d0/t0 da ligacao descrevem o banzo, nao um perfil I/H ou U)
        if (const auto chord = c.memberId > 0 ? lookup(c.memberId) : std::nullopt) {
            const SectionClass cls = sectionClass(chord->family, chord->geometry);
            if (cls != SectionClass::RoundTube) {
                out << QObject::tr("Banzo, barra %1 (%2, %3): a ligação tubular só se aplica a banzo de perfil tubular circular (Tubular Circular ou Tubo Soldado).")
                           .arg(c.memberId).arg(chord->family.isEmpty() ? QObject::tr("sem família") : chord->family, sectionClassName(cls));
            }
        }
        return out;
    }
    if (use == ProfileUse::Any) {
        return out;   // a tipologia nao depende de I/H
    }
    auto num = [](double v) { return QString::number(v, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(',')); };
    // ---- viga ligada
    if (const auto beam = c.memberId > 0 ? lookup(c.memberId) : std::nullopt) {
        const SectionClass cls = sectionClass(beam->family, beam->geometry);
        const QString who = QObject::tr("Viga %1 (%2, %3)").arg(c.memberId).arg(beam->family.isEmpty() ? QObject::tr("sem família") : beam->family, sectionClassName(cls));
        const bool channelAllowed = c.type == 131;   // "Emenda entre perfis U"
        if (cls == SectionClass::IHSymmetric || (cls == SectionClass::Channel && channelAllowed)) {
            // aceita
        } else if (cls == SectionClass::IRolled && use == ProfileUse::WebOnly) {
            // I laminado: so a alma e usada
        } else if (cls == SectionClass::Channel && use == ProfileUse::WebOnly) {
            const double e0 = channelShearCenterOffset(beam->geometry);
            out << QObject::tr("%1 em ligação de alma: a carga não passa pelo centro de cisalhamento (e0 ≈ %2 mm da linha média da alma); a torção na viga e na ligação não é verificada.")
                       .arg(who, num(e0));
        } else if (cls == SectionClass::IRolled) {
            out << QObject::tr("%1: esta tipologia depende das mesas da viga e o perfil I laminado ainda não é verificável por ela (somente ligações de alma o aceitam).").arg(who);
        } else {
            out << QObject::tr("%1: esta tipologia é exclusiva de perfil I/H (usa mesas e alma); este perfil não é aceito.").arg(who);
        }
    }
    // ---- barra de apoio VINCULADA: geometria manual so vale sem barra vinculada
    const int supportMember = static_cast<int>(value(c, "supMember", 0.0) + 0.5);
    if (supportMember > 0) {
        if (const auto support = lookup(supportMember)) {
            const SectionClass cls = sectionClass(support->family, support->geometry);
            const bool onWeb = static_cast<int>(value(c, "supType", 0.0) + 0.5) == 2;
            const QString who = QObject::tr("Apoio, barra %1 (%2, %3)").arg(supportMember).arg(support->family.isEmpty() ? QObject::tr("sem família") : support->family, sectionClassName(cls));
            if (cls == SectionClass::IHSymmetric || (cls == SectionClass::IRolled && onWeb)) {
                // aceita (I laminado so na face da alma)
            } else if (cls == SectionClass::IRolled) {
                out << QObject::tr("%1: a verificação local da mesa do apoio ainda não é verificável para perfil I laminado (somente na face da alma).").arg(who);
            } else {
                out << QObject::tr("%1: a barra de apoio vinculada não é perfil I/H; as verificações locais de mesa e alma do apoio não se aplicam e a geometria manual não vale com barra vinculada. "
                                   "Desvincule a barra e informe a geometria do apoio, ou use outra tipologia.").arg(who);
            }
        }
    }
    return out;
}

ConnectionService::Evaluation ConnectionService::evaluateUngated(const NodeConnection &c, const Forces &forces)
{
    if (!minimumForceApplies(c)) {
        return evaluateExact(c, forces);
    }
    auto raise = [](double &shear, double &axial) {
        const double resultant = std::hypot(shear, axial);
        if (resultant >= kMinimumDesignForce) {
            return false;
        }
        if (resultant <= 0.0) {
            shear = kMinimumDesignForce;   // sem esforco: a norma manda a forca minima; adota a direcao do cortante
        } else {
            const double k = kMinimumDesignForce / resultant;
            shear *= k;
            axial *= k;
        }
        return true;
    };
    Forces adjusted = forces;
    const double original = std::hypot(forces.shear, forces.axial);
    const bool raised = raise(adjusted.shear, adjusted.axial);
    for (ForceCase &fc : adjusted.cases) {
        raise(fc.shear, fc.axial);
    }
    Evaluation e = evaluateExact(c, adjusted);
    if (raised) {
        D::Check note;
        note.name = "Forca minima de calculo da ligacao";
        note.clause = "NBR 8800:2024, 6.1.5.2";
        note.demand = 0.0;
        note.resistance = kMinimumDesignForce / 1000.0;
        note.unit = "kN";
        note.lines.push_back(Structura::Design::Connections::detail::fmtn("Forca solicitante resultante %.2f kN < 45 kN: a ligacao e dimensionada para 45 kN, com a direcao e o sentido da forca atuante (6.1.5.2).", original / 1000.0));
        e.checks.push_back(std::move(note));
    }
    return e;
}

std::optional<double> ConnectionService::modelSkewDegrees(int beamId, int supportId, const std::optional<std::array<double, 3>> &beamAxis,
                                                          const std::optional<std::array<std::array<double, 3>, 3>> &supportAxes)
{
    if (supportId <= 0 || supportId == beamId || !beamAxis || !supportAxes) {
        return std::nullopt;
    }
    const auto &b = *beamAxis;
    const double l = std::sqrt(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]);
    if (l <= 1e-12) {
        return std::nullopt;
    }
    const std::array<double, 3> s {b[0] / l, b[1] / l, b[2] / l};
    const auto &y = (*supportAxes)[1], &z = (*supportAxes)[2];
    const double ay = std::abs(s[0] * y[0] + s[1] * y[1] + s[2] * y[2]);
    const double az = std::abs(s[0] * z[0] + s[1] * z[1] + s[2] * z[2]);
    return skewDegrees(s, ay >= az ? y : z);
}

double ConnectionService::skewDegrees(const std::array<double, 3> &beamAxis, const std::array<double, 3> &faceNormal)
{
    auto norm = [](const std::array<double, 3> &v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); };
    const double lb = norm(beamAxis), ln = norm(faceNormal);
    if (lb <= 0.0 || ln <= 0.0) {
        return 0.0;
    }
    const double cosine = std::abs(beamAxis[0] * faceNormal[0] + beamAxis[1] * faceNormal[1] + beamAxis[2] * faceNormal[2]) / (lb * ln);
    return std::acos(std::min(1.0, cosine)) * 180.0 / 3.14159265358979;
}

ConnectionService::Forces ConnectionService::interfaceForces(const Forces &f, double skewDeg)
{
    const double ca = std::cos(skewDeg * 3.14159265358979 / 180.0), sa = std::sin(skewDeg * 3.14159265358979 / 180.0);
    Forces out = f;
    const double axialAbs = std::max(f.tension, f.compression);
    out.shear = f.shear + axialAbs * sa;
    out.tension = f.tension * ca + f.shear * sa;
    out.compression = f.compression * ca + f.shear * sa;
    out.axial = out.tension >= out.compression ? out.tension : -out.compression;
    for (ForceCase &fc : out.cases) {
        const double n = std::abs(fc.axial);
        const double normal = n * ca + fc.shear * sa;
        fc.shear = fc.shear + n * sa;
        fc.axial = fc.axial >= 0.0 ? normal : -normal;
    }
    return out;
}

/// Passo da rosca da serie grossa ISO (mm) para o diametro nominal.
static double coarsePitch(double db)
{
    static const std::pair<double, double> table[] = {{8, 1.25}, {10, 1.5}, {12, 1.75}, {14, 2.0}, {16, 2.0}, {18, 2.5}, {20, 2.5}, {22, 2.5}, {24, 3.0}, {27, 3.0}, {30, 3.5}, {33, 3.5}, {36, 4.0}, {42, 4.5}};
    double pitch = 4.5;
    for (const auto &row : table) {
        if (db <= row.first + 0.01) {
            pitch = row.second;
            break;
        }
    }
    return pitch;
}

/// Fadiga (Anexo H): parafusos tracionados (H.5-b), metal-base ligado (H.5-a) e chapa ligada por pino (caso 2.4), mais os requisitos de H.6.
static void appendFatigue(ConnectionService::Evaluation &e, const NodeConnection &c, const ConnectionService::Forces &f)
{
    if (static_cast<int>(value(c, "fatOn", 0.0) + 0.5) == 0) {
        return;
    }
    // B2 (I-10): fadiga ligada sem fatCycles -> NAO VERIFICAVEL "número de ciclos não informado" (sem presumir 2e6)
    if (!c.values.contains(QStringLiteral("fatCycles")) || value(c, "fatCycles", 0.0) <= 0.0) {
        D::Check unv;
        unv.name = "Fadiga";
        unv.clause = "NBR 8800:2024, Anexo H";
        unv.status = D::CheckStatus::Unverifiable;
        unv.reason = "número de ciclos não informado";
        e.checks.push_back(std::move(unv));
        return;
    }
    const double cycles = value(c, "fatCycles", 0.0);
    const double range = value(c, "fatRange", 0.0) * 1000.0;   // N
    const auto *entry = ConnectionCatalog::find(c.type);
    const bool pin = entry && entry->family == ConnectionCatalog::Family::Pin;
    if (pin) {
        // Fase 5.1 (I-1): nao presumir plateB=120, holeD=40.5, plateT=19 quando ausentes
        const bool hasPinDims = c.values.contains(QStringLiteral("plateB")) && c.values.contains(QStringLiteral("holeD"))
            && c.values.contains(QStringLiteral("plateT")) && value(c, "plateB", 0.0) > 0.0 && value(c, "plateT", 0.0) > 0.0;
        if (!hasPinDims) {
            D::Check unv;
            unv.name = "Fadiga (chapa ligada por pino)";
            unv.clause = "NBR 8800:2024, Anexo H";
            unv.status = D::CheckStatus::Unverifiable;
            unv.reason = ConnectionService::missingDataMessage(c.type, {QStringLiteral("plateB"), QStringLiteral("holeD"), QStringLiteral("plateT")}).toStdString();
            e.checks.push_back(std::move(unv));
        } else {
            const double net = std::max(1.0, (value(c, "plateB", 0.0) - value(c, "holeD", 0.0)) * value(c, "plateT", 0.0));
            D::MaterialFatigueInput in;
            in.tableCase = 3;
            in.cycles = cycles;
            in.stressRange = range / net;
            for (auto check : D::checkMaterialFatigue(in)) {
                check.lines.push_back(Structura::Design::Connections::detail::fmtn("Faixa de forca %.2f kN sobre a secao liquida (b - dh) t = %.0f mm2 (chapas ligadas por pino: caso 2.4, categoria E).", range / 1000.0, net));
                e.checks.push_back(std::move(check));
            }
        }
    } else {
        if (range > 0.0 || value(c, "fatPreload", 0.0) != 0.0) {
            // Fase 5.1 (I-2): nao presumir db=20 mm quando ausente
            if (!c.values.contains(QStringLiteral("db")) || value(c, "db", 0.0) <= 0.0) {
                D::Check unv;
                unv.name = "Fadiga (parafusos)";
                unv.clause = "NBR 8800:2024, Anexo H";
                unv.status = D::CheckStatus::Unverifiable;
                unv.reason = "diâmetro db ausente";
                e.checks.push_back(std::move(unv));
            } else {
                D::BoltFatigueInput in;
                in.db = value(c, "db", 0.0);
                in.pitch = value(c, "fatPitch", 0.0) > 0.0 ? value(c, "fatPitch", 0.0) : coarsePitch(in.db);
                const int automatic = std::max(1, count(c, "rows", 1) * count(c, "lines", 1));
                in.bolts = value(c, "fatBolts", 0.0) >= 1.0 ? static_cast<int>(value(c, "fatBolts", 0.0) + 0.5) : automatic;
                in.forceRange = range;
                in.cycles = cycles;
                in.preloaded = value(c, "fatPreload", 0.0) != 0.0;
                in.staticDesignForce = std::max(f.tension, std::max(f.axial, 0.0));
                for (auto &check : D::checkBoltFatigue(in)) {
                    e.checks.push_back(std::move(check));
                }
            }
        }
        if (value(c, "fatStress", 0.0) > 0.0) {
            D::MaterialFatigueInput in;
            in.tableCase = static_cast<int>(value(c, "fatCase", 0.0) + 0.5) == 0 ? 1 : 2;
            in.cycles = cycles;
            in.stressRange = value(c, "fatStress", 0.0);
            for (auto &check : D::checkMaterialFatigue(in)) {
                e.checks.push_back(std::move(check));
            }
        }
    }
    e.checks.push_back(D::fatigueFabricationRequirements());
    e.maxRatio = D::worstRatio(e.checks);
    if (const auto *g = D::governing(e.checks)) {
        e.governing = QString::fromStdString(g->name);
    }
}

namespace {
/// X2(b): tipologia cuja resistencia depende do grau do parafuso. Grau ausente ou desconhecido NUNCA vira A325: a ligacao fica NAO VERIFICAVEL (FALTA INFORMAR / DADO INVALIDO).
bool usesBoltGrade(const NodeConnection &c)
{
    if (ConnectionCatalog::isCatalog(c.type)) {
        const auto *entry = ConnectionCatalog::find(c.type);
        return entry && entry->usesBolts && entry->family != ConnectionCatalog::Family::Pin;
    }
    return c.type == NodeConnection::kShearTab || c.type == NodeConnection::kDoubleAngle || c.type == NodeConnection::kGusset || c.type == NodeConnection::kSplice
           || c.type == NodeConnection::kEndPlate;
}

bool boltGradeKnown(const QString &name)
{
    for (const auto &g : D::boltGrades()) {
        if (QString::fromStdString(g.name) == name) {
            return true;
        }
    }
    return false;
}
} // namespace

ConnectionService::Evaluation ConnectionService::evaluateExact(const NodeConnection &c, const Forces &f)
{
    if (usesBoltGrade(c) && !boltGradeKnown(c.grade)) {
        Evaluation bad;
        D::Check g = D::unverifiableCheck("Grau do parafuso", "NBR 8800:2024, 6.3.3",
                                          c.grade.isEmpty() ? "FALTA INFORMAR: o grau do parafuso não foi informado; o programa não assume um grau (nem A325)."
                                                            : ("DADO INVÁLIDO: grau do parafuso '" + c.grade.toStdString() + "' desconhecido; o programa não assume A325. Escolha um grau da lista."));
        bad.checks.push_back(g);
        bad.maxRatio = 1e9;
        bad.governing = QStringLiteral("Grau do parafuso");
        return bad;
    }
    Evaluation e = evaluateExactBeamFrame(c, f);
    const double skew = value(c, "skew", 0.0);
    const int base = ConnectionCatalog::baseType(c.type);
    const bool supportSide = base != NodeConnection::kGusset && base != NodeConnection::kSplice && base != NodeConnection::kBasePlate && base != NodeConnection::kTubular &&
                             base != NodeConnection::kColdFormed && !ConnectionCatalog::usesBraces(c.type);
    if (skew <= 0.5 || !supportSide) {
        appendFatigue(e, c, f);
        return e;
    }
    // esforcos resolvidos no plano do apoio: cada verificacao fica com a mais desfavoravel (nunca contra a seguranca; as do lado da barra podem ficar conservadoras)
    const Forces resolved = interfaceForces(f, skew);
    const Evaluation other = evaluateExactBeamFrame(c, resolved);
    for (auto &check : e.checks) {
        for (const auto &candidate : other.checks) {
            if (candidate.name == check.name && candidate.clause == check.clause && candidate.ratio() > check.ratio()) {
                check = candidate;
                check.lines.push_back(Structura::Design::Connections::detail::fmtn("Esforcos resolvidos no plano do apoio (barra inclinada %.1f graus da normal da face): prevalece sobre os esforcos nos eixos da barra.", skew));
                break;
            }
        }
    }
    D::Check note;
    note.name = "Ligacao com barra inclinada: esforcos no plano do apoio";
    note.clause = "equilibrio da ligacao (estatica)";
    note.demand = 0.0;
    note.resistance = 1.0;
    note.unit = "";
    const double axialAbs = std::max(f.tension, f.compression);
    note.lines.push_back(Structura::Design::Connections::detail::fmtn("Inclinacao da barra em relacao a normal da face do apoio: a = %.1f graus (a = 0: barra perpendicular a face).", skew));
    note.lines.push_back(Structura::Design::Connections::detail::fmtn("N_n = |N| cos a + |V| sen a = %.2f x %.3f + %.2f x %.3f = %.2f kN (esforco normal a face: tracao dos parafusos, solda, apoio)", axialAbs / 1000.0,
                                                                      std::cos(skew * 3.14159265358979 / 180.0), f.shear / 1000.0, std::sin(skew * 3.14159265358979 / 180.0), std::max(resolved.tension, resolved.compression) / 1000.0));
    note.lines.push_back(Structura::Design::Connections::detail::fmtn("V_p = |N| sen a + |V| = %.2f x %.3f + %.2f = %.2f kN (cortante paralelo a face). Soma em modulo: o sentido do cortante no plano da ligacao nao e conhecido (envoltoria conservadora).",
                                                                      axialAbs / 1000.0, std::sin(skew * 3.14159265358979 / 180.0), f.shear / 1000.0, resolved.shear / 1000.0));
    e.checks.push_back(std::move(note));
    e.maxRatio = D::worstRatio(e.checks);
    if (const auto *g = D::governing(e.checks)) {
        e.governing = QString::fromStdString(g->name);
    }
    appendFatigue(e, c, f);
    return e;
}

ConnectionService::Evaluation ConnectionService::evaluateExactBeamFrame(const NodeConnection &c, const Forces &f)
{
    // Barra inclinada (skew = a): a viga e cortada na face do apoio, e as dimensoes medidas na altura da viga (altura, mesa, raio de concordancia) projetam-se
    // sobre a face divididas por cos a. O comprimento das soldas da alma, a altura minima da chapa e o recorte das mesas passam a usar essas dimensoes.
    const double skewDeg = value(c, "skew", 0.0);
    if (skewDeg > 0.5 && skewDeg < 85.0 && c.values.value(QStringLiteral("skewGeometry"), 0.0) == 0.0) {
        const int base = ConnectionCatalog::baseType(c.type);
        const bool supportSide = base != NodeConnection::kGusset && base != NodeConnection::kSplice && base != NodeConnection::kBasePlate && base != NodeConnection::kTubular &&
                                 base != NodeConnection::kColdFormed && !ConnectionCatalog::usesBraces(c.type);
        if (supportSide) {
            NodeConnection projected = c;
            const double factor = 1.0 / std::cos(skewDeg * 3.14159265358979 / 180.0);
            for (const char *key : {"beamDepth", "beamD", "beamTf", "tfl", "beamR"}) {
                const auto it = projected.values.find(QString::fromLatin1(key));
                if (it != projected.values.end()) {
                    it.value() *= factor;
                }
            }
            projected.values[QStringLiteral("skewGeometry")] = 1.0;
            Evaluation e = evaluateExactBeamFrame(projected, f);
            e.checks.push_back(D::Check {});
            D::Check &note = e.checks.back();
            note.name = "Ligacao com barra inclinada: geometria projetada na face do apoio";
            note.clause = "detalhamento";
            note.demand = 0.0;
            note.resistance = 1.0;
            note.lines.push_back(Structura::Design::Connections::detail::fmtn("A viga e cortada na face do apoio (inclinacao a = %.1f graus da normal): altura da viga, espessura e raio da mesa projetam-se divididos por cos a = %.3f (fator %.3f).",
                                                                              skewDeg, std::cos(skewDeg * 3.14159265358979 / 180.0), factor));
            note.lines.push_back("Comprimento das soldas da alma, altura minima da chapa/tala e recorte das mesas usam as dimensoes projetadas; as das mesas (largura) nao mudam. A cota da peca e a vista 3D mostram a geometria ortogonal.");
            e.maxRatio = D::worstRatio(e.checks);
            if (const auto *g = D::governing(e.checks)) {
                e.governing = QString::fromStdString(g->name);
            }
            return e;
        }
    }
    if (ConnectionCatalog::isCatalog(c.type)) {
        return ConnectionCatalog::evaluate(c, f);
    }
    Evaluation e;
    switch (c.type) {
    case NodeConnection::kDoubleAngle: {
        const auto in = toDoubleAngle(c, f);
        e.checks = D::checkDoubleAngle(in);
        e.parts = D::partsDoubleAngle(in);
        break;
    }
    case NodeConnection::kGusset: {
        const auto in = toGusset(c, f);
        e.checks = D::checkGusset(in);
        e.parts = D::partsGusset(in);
        break;
    }
    case NodeConnection::kColdFormed: {
        const auto in = toColdFormed(c, f);
        e.checks = D::checkColdFormed(in);
        e.parts = D::partsColdFormed(in);
        break;
    }
    case NodeConnection::kEndPlate:
    case NodeConnection::kSplice:
    case NodeConnection::kBasePlate:
    case NodeConnection::kTubular: {
        // avalia cada combinacao e fica com a mais desfavoravel
        catalog::CaseSeverity worst {-1, 0.0, 0};
        for (const ForceCase &fc : casesOf(f)) {
            auto checks = checksOf(c, fc);
            const auto severity = caseSeverity(checks);
            if (severity > worst) {
                worst = severity;
                e.checks = std::move(checks);
                e.governingCase = fc.name;
            }
        }
        if (c.type == NodeConnection::kEndPlate) {
            const auto partsInput = toEndPlate(c, 0, 0, 0);
            if (Structura::Design::Validation::validate(partsInput).empty()) {   // sem geometria valida do pilar nao ha lista de pecas
                e.parts = D::partsEndPlate(partsInput);
            }
        } else if (c.type == NodeConnection::kSplice) {
            e.parts = D::partsSplice(toSplice(c, 0, 0, 0));
        } else if (c.type == NodeConnection::kBasePlate) {
            e.parts = D::partsBasePlate(toBasePlate(c, 0, 0, 0));
        } else {
            e.parts = D::partsTubularJoint(toTubular(c, ForceCase {}));
        }
        break;
    }
    default: {
        const auto in = toShearTab(c, f);
        e.checks = D::checkShearTab(in);
        e.parts = D::partsShearTab(in);
        break;
    }
    }
    if (c.type == NodeConnection::kShearTab || c.type == NodeConnection::kDoubleAngle || c.type == NodeConnection::kGusset) {
        appendSupportChecks(e, c, f);
        const int slip = static_cast<int>(value(c, "slip", 0.0) + 0.5);
        if (slip > 0) {
            // Fase 5.1 (I-3): nao presumir db=20 mm quando ausente
            if (!c.values.contains(QStringLiteral("db")) || value(c, "db", 0.0) <= 0.0) {
                D::Check unv;
                unv.name = "Ligação por atrito";
                unv.clause = "NBR 8800:2024, 6.3.3.4";
                unv.status = D::CheckStatus::Unverifiable;
                unv.reason = "diâmetro db ausente";
                e.checks.push_back(std::move(unv));
            } else {
                D::SlipInput in;
                in.grade = gradeByName(c.grade);
                in.db = value(c, "db", 0.0);
                in.surfaceClass = static_cast<int>(value(c, "slipClass", 0.0) + 0.5);
                in.fillers = value(c, "fillers", 0.0) != 0.0;
                in.oversized = slip == 2;
                if (c.type == NodeConnection::kGusset) {
                    in.bolts = count(c, "rows", 3) * count(c, "lines", 1);
                    in.planes = count(c, "bars", 1);
                    in.shear = std::max(f.tension, f.compression);
                } else {
                    in.bolts = count(c, "rows", 3);
                    in.planes = c.type == NodeConnection::kDoubleAngle ? 2 : 1;
                    in.shear = f.shear;
                    in.tension = std::max(f.axial, 0.0);
                }
                for (auto &check : D::checkSlip(in)) {
                    e.checks.push_back(std::move(check));
                }
            }
        }
    }
    e.maxRatio = D::worstRatio(e.checks);
    if (const auto *g = D::governing(e.checks)) {
        e.governing = QString::fromStdString(g->name);
    }
    e.description = describe(c);
    return e;
}

bool ConnectionService::proposeEndPlate(NodeConnection &c, const Forces &f)
{
    // Com 2 ou mais fileiras tracionadas o efeito de alavanca e NAO VERIFICAVEL: nenhuma candidata poderia atender, e as fileiras nao sao alteradas para contornar.
    // O mesmo vale quando a ligacao atual ja tem verificacao nao verificavel (dado ausente ou limite do metodo): trocar espessura ou parafuso nao resolve.
    if (count(c, "tRows", 2) > 1 || evaluateUngated(c, f).summary().unverifiable > 0) {
        return false;
    }
    static const double diameters[] = {16.0, 20.0, 22.0, 24.0, 27.0};
    static const double thicknesses[] = {9.5, 12.5, 16.0, 19.0, 22.4, 25.0, 31.5, 37.5};
    static const double flangeLegs[] = {5.0, 6.0, 8.0, 10.0, 12.0, 14.0, 16.0};
    static const double webLegs[] = {5.0, 6.0, 8.0, 10.0};
    // massa relativa (so para ordenar): chapa + parafusos + filetes
    const double width = std::max(1.0, value(c, "plateW", 160.0));
    const double depth = std::max(1.0, value(c, "beamD", 300.0));
    const double bolts = 2.0 * (count(c, "tRows", 2) + count(c, "sRows", 1));
    const double flange = std::max(1.0, value(c, "bfl", width));
    struct Candidate {
        double cost, db, t, wf, ww;
    };
    std::vector<Candidate> candidates;
    for (const double db : diameters) {
        for (const double t : thicknesses) {
            for (const double wf : flangeLegs) {
                for (const double ww : webLegs) {
                    const double plate = width * (depth + 200.0) * t;
                    const double fasteners = bolts * 0.7854 * db * db * (2.0 * t + 40.0);
                    const double welds = 0.5 * (wf * wf * 4.0 * flange + ww * ww * 2.0 * depth);
                    candidates.push_back({plate + fasteners + welds, db, t, wf, ww});
                }
            }
        }
    }
    std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate &a, const Candidate &b) { return a.cost < b.cost; });
    for (const Candidate &k : candidates) {
        NodeConnection trial = c;
        trial.values[QStringLiteral("db")] = k.db;
        trial.values[QStringLiteral("plateT")] = k.t;
        trial.values[QStringLiteral("weldF")] = k.wf;
        trial.values[QStringLiteral("weldW")] = k.ww;
        const Evaluation e = evaluateUngated(trial, f);
        if (e.approved()) {
            c = trial;
            return true;
        }
    }
    return false;
}

bool ConnectionService::propose(NodeConnection &c, const Forces &f)
{
    if (ConnectionCatalog::isCatalog(c.type)) {
        return ConnectionCatalog::propose(c, f);
    }
    switch (c.type) {
    case NodeConnection::kDoubleAngle: {
        const auto result = D::proposeDoubleAngle(toDoubleAngle(c, f));
        if (!result.found) {
            return false;
        }
        fromDoubleAngle(c, result.input);
        return true;
    }
    case NodeConnection::kGusset: {
        const auto result = D::proposeGusset(toGusset(c, f));
        if (!result.found) {
            return false;
        }
        fromGusset(c, result.input);
        return true;
    }
    case NodeConnection::kSplice:
    case NodeConnection::kBasePlate: {
        // cada combinacao pode governar: propoe para a mais desfavoravel e reavalia ate todas atenderem
        for (int iteration = 0; iteration < 6; ++iteration) {
            const QVector<ForceCase> cases = casesOf(f);
            const ForceCase *worstCase = nullptr;
            catalog::CaseSeverity worst {-1, 0.0, 0};
            for (const ForceCase &fc : cases) {
                const auto severity = caseSeverity(checksOf(c, fc));
                if (severity > worst) {
                    worst = severity;
                    worstCase = &fc;
                }
            }
            // para quando nada reprova: de saida, so se tudo atende (uma verificacao nao verificavel pode ser de geometria que a proposta resolve);
            // depois de propor, a que sobrar nao verificavel nao muda mais e insistir alternaria entre as combinacoes
            if (!worstCase || std::get<0>(worst) == 0 || (iteration > 0 && std::get<0>(worst) == 1)) {
                return worstCase != nullptr && std::get<0>(worst) == 0;
            }
            if (c.type == NodeConnection::kSplice) {
                const auto result = D::proposeSplice(toSplice(c, worstCase->shear, worstCase->axial, worstCase->moment));
                if (!result.found) {
                    return false;
                }
                fromSplice(c, result.input);
            } else {
                const auto result = D::proposeBasePlate(toBasePlate(c, worstCase->shear, worstCase->axial, worstCase->moment));
                if (!result.found) {
                    return false;
                }
                fromBasePlate(c, result.input);
            }
        }
        return false;
    }
    case NodeConnection::kEndPlate:
        return proposeEndPlate(c, f);
    case NodeConnection::kTubular:
    case NodeConnection::kColdFormed:
        return false;
    default: {
        const auto result = D::proposeShearTab(toShearTab(c, f));
        if (!result.found) {
            return false;
        }
        fromShearTab(c, result.input);
        return true;
    }
    }
}

QString ConnectionService::describe(const NodeConnection &c)
{
    if (ConnectionCatalog::isCatalog(c.type)) {
        return ConnectionCatalog::describe(c);
    }
    const int rows = static_cast<int>(c.values.value(QStringLiteral("rows"), 0.0) + 0.5);
    const QString bolts = QObject::tr("%1 parafuso(s) d%2 %3").arg(rows).arg(c.values.value(QStringLiteral("db")), 0, 'f', 0).arg(c.grade);
    auto v = [&c](const char *key) { return c.values.value(QString::fromLatin1(key), 0.0); };
    switch (c.type) {
    case NodeConnection::kDoubleAngle:
        return QObject::tr("2 cantoneiras t = %1 mm, %2").arg(v("angleT"), 0, 'f', 1).arg(bolts);
    case NodeConnection::kGusset: {
        const int lines = std::max(1, static_cast<int>(v("lines") + 0.5));
        return QObject::tr("Chapa de nó t = %1 mm, %2 parafusos d%3 %4, solda %5 mm").arg(v("gT"), 0, 'f', 1).arg(rows * lines).arg(v("db"), 0, 'f', 0).arg(c.grade).arg(v("weldLeg"), 0, 'f', 0);
    }
    case NodeConnection::kSplice: {
        const int fr = static_cast<int>(v("fRows") + 0.5), fl = static_cast<int>(v("fLines") + 0.5), wr = static_cast<int>(v("wRows") + 0.5), wc = static_cast<int>(v("wCols") + 0.5);
        return QObject::tr("Talas de mesa t = %1 mm%2 (%3 parafusos por lado), 2 talas de alma t = %4 mm (%5 parafusos por lado), d%6 %7")
            .arg(v("opT"), 0, 'f', 1).arg(v("ipT") > 0 ? QObject::tr(" + internas") : QString()).arg(fr * fl).arg(v("wpT"), 0, 'f', 1).arg(wr * wc).arg(v("db"), 0, 'f', 0).arg(c.grade);
    }
    case NodeConnection::kBasePlate:
        return QObject::tr("Placa %1 mm, %2 chumbadores d%3 mm, fck %4 MPa").arg(v("plateT"), 0, 'f', 1).arg(static_cast<int>(v("anchors") + 0.5)).arg(v("anchorD"), 0, 'f', 0).arg(v("fck"), 0, 'f', 0);
    case NodeConnection::kEndPlate:
        return QObject::tr("Chapa %1 × %2 mm, %3 parafusos d%4 %5, solda %6/%7 mm%8").arg(v("plateT"), 0, 'f', 1).arg(v("plateW"), 0, 'f', 0)
            .arg(2 * (static_cast<int>(v("tRows") + 0.5) + static_cast<int>(v("sRows") + 0.5))).arg(v("db"), 0, 'f', 0).arg(c.grade)
            .arg(v("weldF"), 0, 'f', 0).arg(v("weldW"), 0, 'f', 0).arg(v("cont") != 0.0 ? QObject::tr(", enrijecedores no pilar") : QString());
    case NodeConnection::kColdFormed: {
        const int mode = static_cast<int>(v("mode") + 0.5);
        const int total = static_cast<int>(v("n") + 0.5) * std::max(1, static_cast<int>(v("lines") + 0.5));
        if (mode == 3) {
            return QObject::tr("Perfil t = %1 mm, filete em superfície curva re = %2 mm").arg(v("t1"), 0, 'f', 2).arg(v("cRe"), 0, 'f', 1);
        }
        if (mode == 1) {
            return QObject::tr("Perfil t = %1 mm soldado à chapa t = %2 mm, filete %3 mm").arg(v("t1"), 0, 'f', 2).arg(v("t2"), 0, 'f', 2).arg(v("leg"), 0, 'f', 1);
        }
        return QObject::tr("Perfil t = %1 mm e chapa t = %2 mm, %3 %4 d%5").arg(v("t1"), 0, 'f', 2).arg(v("t2"), 0, 'f', 2).arg(total)
            .arg(mode == 2 ? QObject::tr("parafusos autoatarraxantes") : QObject::tr("parafusos comuns")).arg(v("d"), 0, 'f', 1);
    }
    case NodeConnection::kTubular: {
        // mostra o que o calculo USA: grandeza ausente aparece como "nao informada" (nunca como 0, nem como o valor presumido que o calculo nao usa mais)
        auto dim = [&c](const char *key) {
            const QString k = QString::fromLatin1(key);
            return c.values.contains(k) ? QString::number(c.values.value(k), 'f', 1) : QObject::tr("(%1 não informado)").arg(k);
        };
        const QString kind = c.values.contains(QStringLiteral("kindT")) ? kindName(static_cast<int>(v("kindT") + 0.5)) : QObject::tr("tipo não informado");
        return QObject::tr("%1: banzo Ø%2×%3, diagonal Ø%4×%5").arg(kind, dim("d0"), dim("t0"), dim("d1"), dim("t1"));
    }
    default:
        return QObject::tr("Chapa t = %1 mm, %2, solda %3 mm").arg(v("plateT"), 0, 'f', 1).arg(bolts).arg(v("weldLeg"), 0, 'f', 0);
    }
}

bool ConnectionService::gateBlocked(const Evaluation &evaluation)
{
    static const QStringList names {QStringLiteral("Perfil incompatível com a tipologia"), QStringLiteral("Divergência com o modelo"), QStringLiteral("Geometria fora do domínio da tipologia"),
                                    QStringLiteral("Dados da ligação tubular incompletos"), QStringLiteral("Dados ausentes"), QStringLiteral("Dados do modelo ausentes"), QStringLiteral("Barra da ligação não encontrada no modelo"),
                                    QStringLiteral("Modelo indisponível")};
    for (const D::Check &check : evaluation.checks) {
        if (check.status == D::CheckStatus::Unverifiable && names.contains(QString::fromStdString(check.name))) {
            return true;
        }
    }
    return false;
}

QString ConnectionService::Evaluation::statusText() const
{
    const auto s = summary();
    if (s.status == D::Summary::Approved) {
        return QObject::tr("APROVADA");
    }
    if (s.status == D::Summary::Failed) {
        return s.unverifiable > 0 ? QObject::tr("REPROVADA (+%1 NÃO VERIFICÁVEL)").arg(s.unverifiable) : QObject::tr("REPROVADA");
    }
    const QString category = ConnectionService::unverifiableCategory(*this);
    const auto cause = ConnectionService::unverifiableCause(*this);
    if (cause == UnverifiableCause::MissingInput || cause == UnverifiableCause::InvalidInput) {
        const QString extra = category.contains(QLatin1Char('+')) ? QStringLiteral(" ") + category.mid(category.lastIndexOf(QLatin1Char('+'))) : QString();
        QString item;
        for (const D::Check &check : checks) {
            if (check.status == D::CheckStatus::Unverifiable) {
                item = ConnectionService::missingItemOfCheck(check);
                break;
            }
        }
        return QObject::tr("NÃO VERIFICÁVEL — %1").arg(ConnectionService::unverifiableCauseLabel(cause)) + (item.isEmpty() ? QString() : QStringLiteral(": ") + item) + extra;
    }
    return category.isEmpty() ? QString::fromStdString(s.label()) : QObject::tr("NÃO VERIFICÁVEL — %1").arg(category);
}

QString ConnectionService::Evaluation::resistanceLabel() const
{
    const auto s = summary();
    if (s.status == D::Summary::Approved) {
        return QObject::tr("ATENDE");
    }
    if (s.status == D::Summary::Failed) {
        return s.unverifiable > 0 ? QObject::tr("NÃO ATENDE (+%1 NÃO VERIFICÁVEL)").arg(s.unverifiable) : QObject::tr("NÃO ATENDE");
    }
    return statusText();
}

QString ConnectionService::unverifiableCategoryForCheck(const D::Check &check)
{
    const QString name = QString::fromStdString(check.name), reason = QString::fromStdString(check.reason);
    if (name == QStringLiteral("Valores padrão aguardando revisão")) {
        return QObject::tr("PADRÃO A REVISAR");
    }
    if (name == QString::fromUtf8(kAnchorageCheckName)) {
        return QObject::tr("LIMITE DO MÉTODO");
    }
    if (name == QStringLiteral("Perfil incompatível com a tipologia")) {
        return QObject::tr("PERFIL INCOMPATÍVEL");
    }
    if (name == QStringLiteral("Divergência com o modelo")) {
        return QObject::tr("DIVERGÊNCIA COM O MODELO");
    }
    if (name == QStringLiteral("Geometria fora do domínio da tipologia")) {
        return QObject::tr("FORA DO DOMÍNIO");
    }
    if (reason.contains(QStringLiteral("a peça não cabe")) || reason.contains(QStringLiteral("o furo não cabe"))) {
        return QObject::tr("PEÇA QUE NÃO CABE");
    }
    if (reason.contains(QStringLiteral("ainda nao foi validada")) || reason.contains(QStringLiteral("ainda não foi validada")) || reason.contains(QStringLiteral("metodologia aprovada"))) {
        return QObject::tr("LIMITE DO MÉTODO");   // metodo ainda nao liberado para esta configuracao (nao e dado ausente)
    }
    return QObject::tr("DADOS AUSENTES");   // tubular incompleto, barra ausente, modelo indisponivel, aco/espessura, entradas invalidas
}

ConnectionService::UnverifiableCause ConnectionService::unverifiableCauseForCheck(const D::Check &check)
{
    if (check.status != D::CheckStatus::Unverifiable) {
        return UnverifiableCause::None;
    }
    const QString category = unverifiableCategoryForCheck(check);
    if (category == QObject::tr("LIMITE DO MÉTODO")) {
        return UnverifiableCause::MethodLimit;
    }
    if (category != QObject::tr("DADOS AUSENTES")) {
        return UnverifiableCause::Other;   // perfil incompativel, divergencia, fora do dominio, padrao a revisar...
    }
    return check.unverifiableKind == "DADO INVÁLIDO" ? UnverifiableCause::InvalidInput : UnverifiableCause::MissingInput;
}

QString ConnectionService::unverifiableCauseLabel(UnverifiableCause cause)
{
    switch (cause) {
    case UnverifiableCause::MissingInput: return QObject::tr("FALTA INFORMAR");
    case UnverifiableCause::InvalidInput: return QObject::tr("DADO INVÁLIDO");
    case UnverifiableCause::MethodLimit: return QObject::tr("LIMITE DO MÉTODO");
    case UnverifiableCause::None:
    case UnverifiableCause::Other: break;
    }
    return {};
}

QString ConnectionService::missingItemOfCheck(const D::Check &check)
{
    const QString reason = QString::fromStdString(check.reason);
    const QString prefix = QStringLiteral("Falta informar: ");
    if (!reason.startsWith(prefix)) {
        return {};
    }
    QString item = reason.mid(prefix.size());
    const int cut = item.indexOf(QRegularExpression(QStringLiteral("[.;]\s")));
    return cut > 0 ? item.left(cut) : item;
}

ConnectionService::UnverifiableCause ConnectionService::unverifiableCause(const Evaluation &evaluation)
{
    for (const D::Check &check : evaluation.checks) {
        if (check.status == D::CheckStatus::Unverifiable) {
            return unverifiableCauseForCheck(check);
        }
    }
    return UnverifiableCause::None;
}

QString ConnectionService::unverifiableCategory(const Evaluation &evaluation)
{
    int total = 0;
    const D::Check *first = nullptr;
    for (const D::Check &check : evaluation.checks) {
        if (check.status == D::CheckStatus::Unverifiable) {
            if (!first) {
                first = &check;
            }
            ++total;
        }
    }
    if (!first) {
        return evaluation.checks.empty() ? QObject::tr("NENHUMA VERIFICAÇÃO EXECUTADA") : QString();
    }
    const QString category = unverifiableCategoryForCheck(*first);
    return total > 1 ? category + QStringLiteral(" +%1").arg(total - 1) : category;
}

int ConnectionService::duplicateOf(const QVector<NodeConnection> &connections, int nodeId, int memberId)
{
    for (const auto &c : connections) {
        if (c.nodeId == nodeId && c.memberId == memberId) {
            return c.id;
        }
    }
    return 0;
}

QString ConnectionService::partsText(const Evaluation &e)
{
    QStringList parts;
    double mass = 0.0;
    for (const auto &p : e.parts) {
        parts << QStringLiteral("%1 × %2").arg(p.quantity).arg(QString::fromStdString(p.description));
        mass += p.totalMass();
    }
    return QObject::tr("Peças: %1. Massa aproximada: %2 kg.").arg(parts.join(QStringLiteral("; ")), QString::number(mass, 'f', 1));
}

QString ConnectionService::flexibleAgainstRigidWarning(int type)
{
    const auto *entry = ConnectionCatalog::find(type);
    const bool flexible = entry ? (entry->family == ConnectionCatalog::Family::WebShear || entry->family == ConnectionCatalog::Family::FlexEndPlate)
                                : (type == NodeConnection::kShearTab || type == NodeConnection::kDoubleAngle);
    if (!flexible) {
        return {};
    }
    return QObject::tr("Atenção: esta tipologia é flexível (transmite cortante, não momento) e o nó exige ligação RÍGIDA. Como proceder: escolha uma ligação rígida "
                       "(chapa de extremidade ou mesas soldadas) ou, se a viga deve ser rotulada, libere a rotação da extremidade da barra no modelo e rode a análise de novo.");
}

ConnectionService::SplitUtilization ConnectionService::splitUtilization(const Evaluation &evaluation)
{
    SplitUtilization out;
    for (const auto &check : evaluation.checks) {
        if (check.status != D::CheckStatus::Evaluated) {
            continue;
        }
        const double r = check.ratio();
        if (check.minimumRule || check.rangeRule) {
            if (r > out.detailingEta) {
                out.detailingEta = r;
                out.detailingGoverning = QString::fromStdString(check.name);
            }
        } else if (r > out.resistanceEta) {
            out.resistanceEta = r;
            out.resistanceGoverning = QString::fromStdString(check.name);
        }
    }
    return out;
}

QStringList ConnectionService::assumedPremises(const NodeConnection &c)
{
    QStringList list;
    const int base = ConnectionCatalog::baseType(c.type);
    const bool bolts = usesBolts(c.type) && usesBoltGrade(c);
    const bool blockShear = bolts || base == NodeConnection::kGusset || base == NodeConnection::kSplice || base == NodeConnection::kShearTab
                            || base == NodeConnection::kDoubleAngle || base == NodeConnection::kEndPlate;
    if (bolts) {
        list << QObject::tr("Furos padrão (Tabela 14, NBR 8800:2024): o programa nunca considera furo alargado ou alongado; a opção não existe.");
        list << QObject::tr("Pressão de contato com a deformação do furo em serviço como limite (6.3.3.3-a: 1,2·lf·t·fu e 2,4·db·t·fu), com o menor lf aplicado a todos os parafusos.");
        list << QObject::tr("Parafusos sem protensão inicial no cisalhamento (6.3.7: pega longa reduz Fv,Rd).");
    }
    if (blockShear) {
        list << QObject::tr("Colapso por rasgamento (6.5.6): são verificados os caminhos de falha modelados para cada geometria e adotado o menor; Cts = 1,0 quando o plano de tração cruza uma única linha de parafusos e 0,5 quando cruza mais de uma (valor conservador adotado: a distribuição das tensões não é modelada).");
    }
    if (base == NodeConnection::kShearTab && c.values.contains(QStringLiteral("a"))) {
        const double a = c.values.value(QStringLiteral("a")), setback = c.values.value(QStringLiteral("setback"), 12.0), edgeV = c.values.value(QStringLiteral("edgeV"), 35.0);
        list << QObject::tr("Borda da alma da viga: não é informada; derivada de a − folga = %1 mm (horizontal) e igual à da chapa na vertical (%2 mm).").arg(std::max(1.0, a - setback), 0, 'f', 1).arg(edgeV, 0, 'f', 1);
    }
    // aco inicial 250/400 MPa: pares xxxFy/xxxFu iguais ao valor inicial do programa
    const auto defs = fields(c.type);
    for (auto it = c.values.constBegin(); it != c.values.constEnd(); ++it) {
        if (!it.key().endsWith(QLatin1String("Fy")) || it.value() != 250.0) {
            continue;
        }
        const QString prefix = it.key().left(it.key().size() - 2);
        if (c.values.value(prefix + QStringLiteral("Fu")) != 400.0) {
            continue;
        }
        QString label = prefix;
        for (const auto &def : defs) {
            if (def.key == it.key()) {
                label = def.label;
            }
        }
        list << QObject::tr("Aço (%1): 250/400 MPa é igual ao valor padrão do programa, que não registra se o valor foi informado; confirme com o aço real (campo %2).").arg(label, it.key());
    }
    if (bolts || base == NodeConnection::kBasePlate || base == NodeConnection::kGusset || base == NodeConnection::kSplice) {
        list << QObject::tr("Coeficientes γa1 = 1,10, γa2 = 1,35 e γw2 = 1,35 (combinações normais, Tabela 3 da NBR 8800:2024): não são lidos do tipo da combinação.");
    }
    if (base == NodeConnection::kGusset) {
        list << QObject::tr("Chapa de nó: largura de Whitmore a 30° e Ct limitado a 0,9 (o texto da 5.2.5-c não limita; é conservador).");
    }
    if (base == NodeConnection::kSplice && c.values.value(QStringLiteral("beamArea"), 0.0) <= 0.0) {
        list << QObject::tr("Emenda: área bruta da viga não informada; usada 2·bf·tf + (d − 2·tf)·tw, sem os raios de concordância.");
    }
    const auto *entry = ConnectionCatalog::find(c.type);
    if (entry && entry->family == ConnectionCatalog::Family::EndPlateSplice) {
        list << QObject::tr("Emenda por chapas de extremidade: a outra chapa tem a mesma espessura e o mesmo aço da informada.");
    }
    return list;
}

QString ConnectionService::memorialText(const NodeConnection &c, const std::optional<Forces> &forces, const Evaluation &evaluation, RequirementVerdict requirement)
{
    QString text = QObject::tr("LIGAÇÃO – %1\nNó %2, viga %3 (%4)\n%5\n").arg(ConnectionService::typeName(c.type)).arg(c.nodeId).arg(c.memberId)
                       .arg(c.atEnd ? QObject::tr("extremidade final") : QObject::tr("extremidade inicial")).arg(ConnectionService::describe(c));
    if (forces) {
        text += QObject::tr("Esforços de cálculo: V = %1 kN, N = %2 kN, M = %3 kN·m\n").arg(forces->shear / 1000.0, 0, 'f', 2).arg(forces->axial / 1000.0, 0, 'f', 2).arg(forces->moment / 1.0e6, 0, 'f', 2);
    }
    text += QLatin1Char('\n');
    // RESISTENCIA e COMPORTAMENTO REQUERIDO sao eixos separados; "APROVADA" so quando os dois atendem
    const QString requirementText = requirement == RequirementVerdict::Meets ? QObject::tr("atende")
                                  : requirement == RequirementVerdict::NotApplicable ? QObject::tr("não se aplica")
                                  : requirement == RequirementVerdict::DoesNotMeet ? QObject::tr("NÃO atende")
                                  : requirement == RequirementVerdict::Indeterminate ? QObject::tr("indeterminado") : QObject::tr("não calculado");
    const bool requirementOk = requirement == RequirementVerdict::Meets || requirement == RequirementVerdict::NotApplicable;
    text += QObject::tr("RESISTÊNCIA (NBR 8800:2024): %1\n").arg(evaluation.resistanceLabel());
    // U2: tipologia sem modelo mecanico validado: sem comportamento requerido (rigidez/classe); a situacao e so a da RESISTENCIA
    const bool mechanical = TypologyCapabilityService::mechanicalModelValidated(c.type);
    if (!mechanical) {
        text += QObject::tr("Modelo mecânico (rigidez e curva M–θ): não disponível para esta ligação\n");
        text += evaluation.approved() ? QObject::tr("SITUAÇÃO DA RESISTÊNCIA: APROVADA\n")
                                      : QObject::tr("SITUAÇÃO DA RESISTÊNCIA: NÃO APROVADA — a resistência não está aprovada (%1)\n").arg(evaluation.statusText());
    } else {
        text += QObject::tr("COMPORTAMENTO REQUERIDO (NBR 8800:2024, 6.1.2): %1\n").arg(requirementText);
    }
    if (!mechanical) {
        // a situacao ja foi escrita acima
    } else if (evaluation.approved() && requirementOk) {
        text += QObject::tr("SITUAÇÃO GERAL: APROVADA (resistência e comportamento requerido atendem)\n");
    } else {
        QString why;
        if (!evaluation.approved()) {
            why = QObject::tr("a resistência não está aprovada (%1)").arg(evaluation.statusText());
        } else if (requirement == RequirementVerdict::DoesNotMeet) {
            why = QObject::tr("não atende ao comportamento requerido");
        } else if (requirement == RequirementVerdict::Indeterminate) {
            why = QObject::tr("comportamento requerido indeterminado");
        } else {
            why = QObject::tr("comportamento requerido não calculado");
        }
        text += QObject::tr("SITUAÇÃO GERAL: NÃO APROVADA — %1\n").arg(why);
    }
    for (const QString &problem : evaluation.problems()) {
        text += QStringLiteral("  ! %1\n").arg(problem);
    }
    text += QLatin1Char('\n');
    if (const QStringList premises = assumedPremises(c); !premises.isEmpty()) {
        text += QObject::tr("PREMISSAS ADOTADAS (não informadas pelo usuário):\n");
        for (const QString &p : premises) {
            text += QStringLiteral("  - %1\n").arg(p);
        }
        text += QObject::tr("  - Método de cálculo versão 3: resultados salvos antes podem mudar por mudança de método (caminhos do bloco de cisalhamento e largura do furo, 6.5.6 e 5.2.4.1).\n");
        text += QLatin1Char('\n');
    }
    for (const auto &check : evaluation.checks) {
        if (check.status != D::CheckStatus::Evaluated) {
            text += QStringLiteral("%1 [%2]  %3\n").arg(QString::fromStdString(check.name), QString::fromStdString(check.clause), QString::fromStdString(check.statusLabel()));
            for (const auto &line : check.lines) {
                text += QStringLiteral("    %1\n").arg(QString::fromStdString(line));
            }
            continue;
        }
        text += QStringLiteral("%1 [%2]  %3 / %4 %5 = %6  %7\n")
                    .arg(QString::fromStdString(check.name), QString::fromStdString(check.clause))
                    .arg(check.demand, 0, 'f', 2).arg(check.resistance, 0, 'f', 2).arg(QString::fromStdString(check.unit))
                    .arg(check.ratio(), 0, 'f', 3).arg(check.ok() ? QStringLiteral("OK") : QStringLiteral("NAO ATENDE"));
        for (const auto &line : check.lines) {
            text += QStringLiteral("    %1\n").arg(QString::fromStdString(line));
        }
    }
    {
        // base de pilar: Mj,Rd com tracao (EN 1993-1-8, complementar a NBR) ou o motivo do ⊘; nao muda o veredito
        const BaseResistanceResult br = BaseResistanceService::evaluate(c, forces);
        if (br.applicable) {
            text += QLatin1Char('\n');
            if (!br.available) {
                text += QObject::tr("Mj,Rd da base com tração (EN 1993-1-8, complementar): ⊘ %1 — %2\n").arg(unverifiableCauseLabel(br.cause), QString::fromStdString(br.reason));
            }
            for (const std::string &line : br.lines) {
                text += QString::fromStdString(line) + QLatin1Char('\n');
            }
        }
    }
    return text;
}


} // namespace Structura::App::Services
