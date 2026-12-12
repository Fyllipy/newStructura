#include "tstub_template.h"
#include "generator_stamp.h"

#include <cmath>

namespace cbfem::templates {

const char *const kTStubMeshBias = "vies medido de cerca de +7 % (contra a seguranca) em relacao a malha de 2 mm";

JointModel buildTStub(const TStubParameters &p, std::vector<Issue> &issues)
{
    JointModel model;
    const auto need = [&](const Real &value, const char *name) {
        if (!value) {
            issues.push_back({Issue::Kind::Missing, std::string("tstub.") + name, "FALTA INFORMAR"});
        } else if (!(*value > 0.0) || !std::isfinite(*value)) {
            issues.push_back({Issue::Kind::Invalid, std::string("tstub.") + name, "DADO INVALIDO: deve ser positivo"});
        }
    };
    need(p.flangeThickness, "flangeThickness");
    need(p.webThickness, "webThickness");
    need(p.flangeWidth, "flangeWidth");
    need(p.length, "length");
    need(p.boltSpacing, "boltSpacing");
    need(p.weldThroat, "weldThroat");
    need(p.webHeight, "webHeight");
    need(p.holeDiameter, "holeDiameter");
    need(p.tension, "tension");
    if (!p.mode) {
        issues.push_back({Issue::Kind::Missing, "tstub.mode", "FALTA INFORMAR"});
    }
    if (!issues.empty()) {
        return model;
    }
    const double tf = *p.flangeThickness, tw = *p.webThickness, half = 0.5 * *p.length, side = 0.5 * *p.flangeWidth;
    const double boltV = 0.5 * *p.boltSpacing;
    // ponto do cordao a 0,8 raiz(2) a da face da alma (EN 1993-1-8, definicao de m)
    const double weldV = 0.5 * tw + 0.8 * std::sqrt(2.0) * *p.weldThroat;
    if (!(boltV - weldV > 0.5 * *p.holeDiameter && side - boltV > 0.5 * *p.holeDiameter && half > 0.5 * *p.holeDiameter)) {
        issues.push_back({Issue::Kind::MethodLimit, "tstub.boltSpacing", "LIMITE DO METODO: furo encosta na solda ou na borda da mesa"});
        return model;
    }

    model.materials = {{"aco", p.fy, p.fu, p.E, p.nu, {}}};
    Plate flange;
    flange.id = "mesa";
    flange.material = "aco";
    flange.width = half;
    flange.height = side;
    flange.thickness = tf;
    flange.holes = {{0.0, boltV, *p.holeDiameter}};
    Plate web;
    web.id = "alma";
    web.material = "aco";
    web.origin = {0.0, 0.0, 0.5 * tf};
    web.axisV = fem::Vec3::UnitZ();
    web.width = half;
    web.height = p.webHeight;
    web.thickness = 0.5 * tw;
    model.plates = {flange, web};
    model.members = {{"t", {"mesa", "alma"}}};

    BoltGroup bolts;
    bolts.id = "parafusos";
    bolts.plate = "mesa";
    bolts.positions = {{0.0, boltV}};
    bolts.diameter = p.boltDiameter;
    bolts.effectiveArea = p.boltEffectiveArea;
    bolts.fub = p.boltUltimate;
    bolts.gripLength = p.boltGripLength;
    bolts.c1 = p.boltC1;
    bolts.c2 = p.boltC2;
    bolts.headCouplingDiameter = p.headCouplingDiameter;
    model.boltGroups = {bolts};
    model.welds = {{"cordao", "mesa", "alma", weldV, p.weldThroat, p.weldStrength, WeldType::SingleFillet}};
    model.contacts = {{"apoio", "mesa", "", {}, {}}};

    // simetrias
    model.supports = {
        {"meio-comprimento-mesa", "mesa", Edge::U0, {true, false, false, false, true, false}},
        {"meio-comprimento-alma", "alma", Edge::U0, {true, false, false, false, true, false}},
        {"plano-da-alma", "mesa", Edge::V0, {false, true, false, true, false, false}},
        {"alma-no-plano", "alma", Edge::All, {false, true, false, true, false, true}},
    };
    Load load;
    load.id = "tracao";
    load.plate = "alma";
    load.edge = Edge::V1;
    load.force = {0.0, 0.0, 0.25 * *p.tension};   // um quarto do T-stub
    model.loadCases = {{"tracao", {load}}};

    model.criterion.strainLimit = p.strainLimit;
    model.criterion.strainMeasure = kDefaultStrainMeasure;
    model.criterion.provisional = true;
    model.criterion.gammaPlate = p.gammaPlate;
    model.criterion.gammaConnector = p.gammaConnector;
    model.criterion.gammaWeld = p.gammaWeld;
    model.criterion.betaWeld = p.betaWeld;
    model.criterion.mode = p.mode;

    model.meshRule = {kTStubMaximumFlangeElement, kTStubMeshBias, true};
    model.mesh.elementSize = p.elementSize ? p.elementSize : Real(kTStubMaximumFlangeElement);
    model.mesh.secondaryElementSize = 2.0 * *model.mesh.elementSize;
    model.mesh.holeDivisions = model.mesh.radialDivisions = 4;
    model.assumptions = {"T-stub: um quarto por simetria; a forca do caso e a de um quarto",
                         "T-stub: ponto do cordao a 0,8 raiz(2) a da face da alma"};
    stampGenerated(model, "tstub");
    return model;
}

} // namespace cbfem::templates
