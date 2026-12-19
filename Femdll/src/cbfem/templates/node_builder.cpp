#include "node_builder.h"

#include <algorithm>
#include <cmath>

namespace cbfem::templates {

NodeBuilder::NodeBuilder(const Criterion &criterion, const MeshSettings &mesh)
{
    m_model.criterion = criterion;
    m_model.mesh = mesh;
    m_model.typology = "node";
    m_model.loadCases.push_back({"node", {}});
}

void NodeBuilder::addMaterial(const JointMaterial &mat)
{
    m_model.materials.push_back(mat);
}

const NodeBuilder::MemberInfo *NodeBuilder::findMember(const std::string &id) const
{
    for (const auto &m : m_members) {
        if (m.spec.id == id) {
            return &m;
        }
    }
    return nullptr;
}

Plate *NodeBuilder::findPlate(const std::string &id)
{
    for (auto &p : m_model.plates) {
        if (p.id == id) {
            return &p;
        }
    }
    return nullptr;
}

const Plate *NodeBuilder::findPlate(const std::string &id) const
{
    for (const auto &p : m_model.plates) {
        if (p.id == id) {
            return &p;
        }
    }
    return nullptr;
}

Plate *NodeBuilder::resolveSupportPlate(const MemberInfo &sup, const fem::Vec3 &beamDir, const std::string &explicitId,
                                        const std::string &opId, const std::string &beamId)
{
    const double dirNorm = beamDir.norm();
    if (dirNorm < 1e-9) {
        m_issues.push_back({Issue::Kind::MethodLimit, opId,
                            "LIMITE DO METODO: direcao indefinida da barra " + beamId + " para escolha da chapa de apoio"});
        return nullptr;
    }
    const fem::Vec3 dir = beamDir / dirNorm;
    const fem::Vec3 supAxis = sup.spec.axisX.normalized();
    const fem::Vec3 supCenter = sup.spec.origin + 0.5 * sup.spec.length * supAxis;

    const auto evaluate = [&](const Plate &pl, bool &parallel, double &side) {
        const fem::Vec3 n = pl.axisU.cross(pl.axisV).normalized();
        parallel = std::abs(n.dot(dir)) >= 0.99;
        const fem::Vec3 center = pl.origin + 0.5 * (*pl.width) * pl.axisU + 0.5 * (*pl.height) * pl.axisV;
        side = (center - supCenter).dot(dir);
    };

    if (!explicitId.empty()) {
        Plate *pl = findPlate(explicitId);
        if (!pl) {
            m_issues.push_back({Issue::Kind::MethodLimit, opId,
                                "LIMITE DO METODO: chapa de apoio '" + explicitId + "' nao encontrada no membro " + sup.spec.id});
            return nullptr;
        }
        bool parallel = false;
        double side = 0.0;
        evaluate(*pl, parallel, side);
        if (!parallel) {
            m_issues.push_back({Issue::Kind::MethodLimit, opId,
                                "LIMITE DO METODO: chapa de apoio '" + explicitId + "' nao tem normal paralela a direcao da barra " + beamId});
            return nullptr;
        }
        if (side <= 1e-3) {
            m_issues.push_back({Issue::Kind::MethodLimit, opId,
                                "LIMITE DO METODO: chapa de apoio '" + explicitId + "' nao fica do lado da barra " + beamId});
            return nullptr;
        }
        return pl;
    }

    Plate *best = nullptr;
    double bestSide = 1e-3;
    Plate *centralWeb = nullptr;
    for (const std::string &pid : sup.allPlates) {
        Plate *pl = findPlate(pid);
        if (!pl) {
            continue;
        }
        bool parallel = false;
        double side = 0.0;
        evaluate(*pl, parallel, side);
        if (parallel && side > bestSide) {
            bestSide = side;
            best = pl;
        } else if (parallel && std::abs(side) <= 1e-3 && pid == sup.webId) {
            centralWeb = pl;
        }
    }
    if (!best && centralWeb) {
        best = centralWeb;
    }
    if (!best) {
        m_issues.push_back({Issue::Kind::MethodLimit, opId,
                            "LIMITE DO METODO: nenhuma chapa da barra de apoio " + sup.spec.id
                                + " tem normal paralela a direcao da barra " + beamId
                                + " e fica do lado dela (chegada obliqua ou na ponta da flange nao suportada)"});
    }
    return best;
}

void NodeBuilder::addMember(const MemberSpec &spec)
{
    MemberInfo info;
    info.spec = spec;
    const fem::Vec3 ex = spec.axisX.normalized();
    const fem::Vec3 ez = (spec.axisZ - spec.axisZ.dot(ex) * ex).normalized();
    const fem::Vec3 ey = ez.cross(ex).normalized();
    info.axisY = ey;

    const SectionSpec &s = spec.section;
    const WeldType jt = s.welded ? WeldType::DoubleFillet : WeldType::Tied;
    const Real jtThroat = s.welded ? Real {s.webFlangeThroat} : Real {};
    const Real jtStr = s.welded ? Real {s.webFlangeStrength} : Real {};

    const auto pushPlate = [&](const std::string &pid, const fem::Vec3 &orig, const fem::Vec3 &u, const fem::Vec3 &v,
                               double w, double h, double t) {
        Plate pl;
        pl.id = pid;
        pl.material = spec.material;
        pl.origin = orig;
        pl.axisU = u;
        pl.axisV = v;
        pl.width = w;
        pl.height = h;
        pl.thickness = t;
        pl.elementSize = spec.elementSize;
        m_model.plates.push_back(std::move(pl));
        info.allPlates.push_back(pid);
    };

    if (s.kind == ProfileKind::Flat) {
        info.webId = spec.id + "_p";
        pushPlate(info.webId, spec.origin - 0.5 * s.depth * ez, ex, ez, spec.length, s.depth, s.flangeThickness);
    } else if (s.kind == ProfileKind::I || s.kind == ProfileKind::Channel) {
        const double hw = std::max(1.0, s.depth - 2.0 * s.flangeThickness);
        const double webOffsetY = (s.kind == ProfileKind::Channel) ? (-0.5 * s.flangeWidth + 0.5 * s.webThickness) : 0.0;
        const double flangeCenterZ = 0.5 * (s.depth - s.flangeThickness);

        info.webId = spec.id + "_web";
        info.topFlangeId = spec.id + "_tf";
        info.bottomFlangeId = spec.id + "_bf";

        pushPlate(info.webId, spec.origin + webOffsetY * ey - 0.5 * hw * ez, ex, ez, spec.length, hw, s.webThickness);
        pushPlate(info.topFlangeId, spec.origin - 0.5 * s.flangeWidth * ey + flangeCenterZ * ez, ex, ey, spec.length, s.flangeWidth, s.flangeThickness);
        pushPlate(info.bottomFlangeId, spec.origin - 0.5 * s.flangeWidth * ey - flangeCenterZ * ez, ex, ey, spec.length, s.flangeWidth, s.flangeThickness);

        Weld wTop;
        wTop.id = spec.id + "_w_tf";
        wTop.base = info.topFlangeId;
        wTop.attached = info.webId;
        wTop.attachedEdge = Edge::V1;
        wTop.type = jt;
        wTop.throat = jtThroat;
        wTop.weldStrength = jtStr;
        m_model.welds.push_back(std::move(wTop));

        Weld wBot;
        wBot.id = spec.id + "_w_bf";
        wBot.base = info.bottomFlangeId;
        wBot.attached = info.webId;
        wBot.attachedEdge = Edge::V0;
        wBot.type = jt;
        wBot.throat = jtThroat;
        wBot.weldStrength = jtStr;
        m_model.welds.push_back(std::move(wBot));
    } else if (s.kind == ProfileKind::Box) {
        const double hw = std::max(1.0, s.depth - 2.0 * s.flangeThickness);
        const double bw = std::max(1.0, s.flangeWidth - s.webThickness);
        const double flangeCenterZ = 0.5 * (s.depth - s.flangeThickness);

        info.topFlangeId = spec.id + "_tf";
        info.bottomFlangeId = spec.id + "_bf";
        info.leftWebId = spec.id + "_lw";
        info.rightWebId = spec.id + "_rw";
        info.webId = info.leftWebId;

        pushPlate(info.topFlangeId, spec.origin - 0.5 * s.flangeWidth * ey + flangeCenterZ * ez, ex, ey, spec.length, s.flangeWidth, s.flangeThickness);
        pushPlate(info.bottomFlangeId, spec.origin - 0.5 * s.flangeWidth * ey - flangeCenterZ * ez, ex, ey, spec.length, s.flangeWidth, s.flangeThickness);
        pushPlate(info.leftWebId, spec.origin - 0.5 * bw * ey - 0.5 * hw * ez, ex, ez, spec.length, hw, s.webThickness);
        pushPlate(info.rightWebId, spec.origin + 0.5 * bw * ey - 0.5 * hw * ez, ex, ez, spec.length, hw, s.webThickness);

        const auto addCorner = [&](const std::string &wid, const std::string &flange, const std::string &web, Edge edge) {
            Weld w;
            w.id = wid;
            w.base = flange;
            w.attached = web;
            w.attachedEdge = edge;
            w.type = jt;
            w.throat = jtThroat;
            w.weldStrength = jtStr;
            m_model.welds.push_back(std::move(w));
        };
        addCorner(spec.id + "_w_lt", info.topFlangeId, info.leftWebId, Edge::V1);
        addCorner(spec.id + "_w_lb", info.bottomFlangeId, info.leftWebId, Edge::V0);
        addCorner(spec.id + "_w_rt", info.topFlangeId, info.rightWebId, Edge::V1);
        addCorner(spec.id + "_w_rb", info.bottomFlangeId, info.rightWebId, Edge::V0);
    }

    m_model.members.push_back({spec.id, info.allPlates});

    if (spec.bearing) {
        for (const std::string &pid : info.allPlates) {
            if (spec.fixFarEndOnly) {
                m_model.supports.push_back({pid + "_sup1", pid, Edge::U1, {true, true, true, true, true, true}});
            } else {
                m_model.supports.push_back({pid + "_sup0", pid, Edge::U0, {true, true, true, true, true, true}});
                if (spec.fixBothEnds) {
                    m_model.supports.push_back({pid + "_sup1", pid, Edge::U1, {true, true, true, true, true, true}});
                }
            }
        }
    } else if (!spec.endForce.isZero() || !spec.endMoment.isZero()) {
        Load load;
        load.id = spec.id + "_load";
        load.plate = info.allPlates.front();
        load.edge = Edge::U1;
        load.force = spec.endForce;
        load.moment = spec.endMoment;
        load.point = spec.origin + spec.length * ex;
        for (std::size_t i = 1; i < info.allPlates.size(); ++i) {
            load.otherPlates.push_back(info.allPlates[i]);
        }
        m_model.loadCases.front().loads.push_back(std::move(load));
    }

    m_members.push_back(std::move(info));
}

void NodeBuilder::addCope(const std::string &memberId, bool topFlange, double cutLength, double cutDepth)
{
    const MemberInfo *m = findMember(memberId);
    if (!m || !(cutLength > 0.0) || !(cutDepth > 0.0)) {
        return;
    }
    if (Plate *web = findPlate(m->webId)) {
        const double H = *web->height;
        if (topFlange) {
            web->cutouts.push_back({0.0, std::max(0.0, H - cutDepth), std::min(*web->width, cutLength), H});
        } else {
            web->cutouts.push_back({0.0, 0.0, std::min(*web->width, cutLength), std::min(H, cutDepth)});
        }
    }
}

void NodeBuilder::addPlateChamfer(const std::string &plateId, std::size_t vertexIndex, double cutA, double cutB)
{
    Plate *pl = findPlate(plateId);
    if (!pl) {
        return;
    }
    if (pl->outline.empty()) {
        pl->outline = {{0.0, 0.0}, {*pl->width, 0.0}, {*pl->width, *pl->height}, {0.0, *pl->height}};
    }
    pl->outline = chamferPolygon(pl->outline, vertexIndex, cutA, cutB);
}

void NodeBuilder::addStiffener(const StiffenerOp &op)
{
    const MemberInfo *m = findMember(op.member);
    if (!m || m->webId.empty() || m->topFlangeId.empty() || m->bottomFlangeId.empty()) {
        return;
    }
    const SectionSpec &s = m->spec.section;
    const fem::Vec3 ex = m->spec.axisX.normalized();
    const fem::Vec3 ez = (m->spec.axisZ - m->spec.axisZ.dot(ex) * ex).normalized();
    const fem::Vec3 ey = m->axisY;
    const double hw = std::max(1.0, s.depth - 2.0 * s.flangeThickness);
    const double stiffW = std::max(1.0, 0.5 * (s.flangeWidth - s.webThickness));

    for (const double side : (op.bothSides ? std::vector<double> {1.0, -1.0} : std::vector<double> {1.0})) {
        const std::string pid = op.id + (side > 0.0 ? "_p" : "_n");
        Plate pl;
        pl.id = pid;
        pl.material = op.material.empty() ? m->spec.material : op.material;
        pl.origin = m->spec.origin + op.positionX * ex + side * (0.5 * s.webThickness) * ey - 0.5 * hw * ez;
        pl.axisU = side * ey;
        pl.axisV = ez;
        pl.width = stiffW;
        pl.height = hw;
        pl.thickness = op.thickness;
        pl.elementSize = m->spec.elementSize;
        if (op.chamfer > 0.0 && op.chamfer < std::min(stiffW, 0.4 * hw)) {
            std::vector<std::array<double, 2>> poly = {{0.0, 0.0}, {stiffW, 0.0}, {stiffW, hw}, {0.0, hw}};
            // chanfra cantos junto a alma: (0, 0) e (0, hw)
            poly = chamferPolygon(poly, 3, op.chamfer, op.chamfer);
            poly = chamferPolygon(poly, 0, op.chamfer, op.chamfer);
            pl.outline = std::move(poly);
        }
        m_model.plates.push_back(std::move(pl));

        const auto addStiffWeld = [&](const std::string &suffix, const std::string &baseId, Edge edge, const std::optional<std::array<double, 4>> &seg) {
            Weld w;
            w.id = pid + suffix;
            w.base = baseId;
            w.attached = pid;
            w.attachedEdge = edge;
            w.attachedSegment = seg;
            w.throat = op.weldThroat;
            w.weldStrength = op.weldStrength;
            w.type = op.weldType;
            m_model.welds.push_back(std::move(w));
        };
        if (op.chamfer > 0.0 && op.chamfer < std::min(stiffW, 0.4 * hw)) {
            addStiffWeld("_w_web", m->webId, Edge::U0, std::array<double, 4> {0.0, op.chamfer, 0.0, hw - op.chamfer});
            addStiffWeld("_w_tf", m->topFlangeId, Edge::V1, std::array<double, 4> {op.chamfer, hw, stiffW, hw});
            addStiffWeld("_w_bf", m->bottomFlangeId, Edge::V0, std::array<double, 4> {op.chamfer, 0.0, stiffW, 0.0});
        } else {
            addStiffWeld("_w_web", m->webId, Edge::U0, std::nullopt);
            addStiffWeld("_w_tf", m->topFlangeId, Edge::V1, std::nullopt);
            addStiffWeld("_w_bf", m->bottomFlangeId, Edge::V0, std::nullopt);
        }
    }
}

void NodeBuilder::addFinPlate(const FinPlateOp &op)
{
    const MemberInfo *sup = findMember(op.supportMember);
    const MemberInfo *beam = findMember(op.beamMember);
    if (!sup || !beam) {
        return;
    }
    const Plate *basePl = resolveSupportPlate(*sup, beam->spec.axisX, op.supportPlate, op.id, op.beamMember);
    Plate *beamWeb = findPlate(beam->webId);
    if (!basePl || !beamWeb) {
        return;
    }
    const std::string baseId = basePl->id;
    const std::string beamWebId = beamWeb->id;

    const fem::Vec3 ex = beam->spec.axisX.normalized();
    const fem::Vec3 ez = (beam->spec.axisZ - beam->spec.axisZ.dot(ex) * ex).normalized();
    const fem::Vec3 ey = beam->axisY;
    const double offsetY = 0.5 * (*beamWeb->thickness + op.thickness);

    // Origem da tala: face da chapa base projetada na linha da alma da viga
    const fem::Vec3 baseNormal = basePl->axisU.cross(basePl->axisV).normalized();
    const double sideSign = (beam->spec.origin - basePl->origin).dot(baseNormal) >= 0.0 ? 1.0 : -1.0;
    const fem::Vec3 onBasePlane = beam->spec.origin - (beam->spec.origin - basePl->origin).dot(baseNormal) * baseNormal;
    const fem::Vec3 weldFace = onBasePlane + sideSign * (0.5 * *basePl->thickness) * baseNormal;

    Plate fin;
    fin.id = op.id;
    fin.material = op.material.empty() ? beam->spec.material : op.material;
    fin.origin = weldFace + offsetY * ey - 0.5 * op.height * ez;
    fin.axisU = ex;
    fin.axisV = ez;
    fin.width = op.length;
    fin.height = op.height;
    fin.thickness = op.thickness;
    fin.elementSize = beam->spec.elementSize;

    // Furos na tala e na alma da viga
    BoltGroup bg;
    bg.id = op.id + "_bolts";
    bg.plate = fin.id;
    bg.otherPlate = beamWeb->id;
    bg.diameter = op.bolt.diameter;
    bg.effectiveArea = op.bolt.effectiveArea;
    bg.shearArea = op.bolt.shearArea;
    bg.shearFactor = op.bolt.shearFactor;
    bg.shearStiffness = op.bolt.shearStiffness;
    bg.fub = op.bolt.fub;
    bg.gripLength = op.thickness + *beamWeb->thickness;
    bg.c1 = op.bolt.c1;
    bg.c2 = op.bolt.c2;
    bg.preload = op.bolt.preload;
    bg.frictionCoeff = op.bolt.frictionCoeff;

    const double vCenter = 0.5 * op.height;
    const double vStart = vCenter - 0.5 * (op.rows - 1) * op.pitchVert;
    const double uStart = op.length - op.edgeEnd - (op.cols - 1) * op.pitchHoriz;
    for (int r = 0; r < op.rows; ++r) {
        for (int c = 0; c < op.cols; ++c) {
            const double u = uStart + c * op.pitchHoriz;
            const double v = vStart + r * op.pitchVert;
            fin.holes.push_back({u, v, op.bolt.holeDiameter});
            bg.positions.emplace_back(u, v);

            const fem::Vec3 gPos = fin.origin + u * fin.axisU + v * fin.axisV;
            const double bu = (gPos - beamWeb->origin).dot(beamWeb->axisU);
            const double bv = (gPos - beamWeb->origin).dot(beamWeb->axisV);
            beamWeb->holes.push_back({bu, bv, op.bolt.holeDiameter});
        }
    }
    m_model.plates.push_back(std::move(fin));
    m_model.boltGroups.push_back(std::move(bg));
    m_model.contacts.push_back({op.id + "_contact", op.id, beamWebId, {}, {}, {}});

    Weld w;
    w.id = op.id + "_weld";
    w.base = baseId;
    w.attached = op.id;
    w.attachedEdge = Edge::U0;
    w.throat = op.weldThroat;
    w.weldStrength = op.weldStrength;
    w.type = op.weldType;
    m_model.welds.push_back(std::move(w));
}

void NodeBuilder::addEndPlate(const EndPlateOp &op)
{
    const MemberInfo *sup = findMember(op.supportMember);
    const MemberInfo *beam = findMember(op.beamMember);
    if (!sup || !beam) {
        return;
    }
    Plate *supPl = resolveSupportPlate(*sup, beam->spec.axisX, op.supportPlate, op.id, op.beamMember);
    if (!supPl) {
        return;
    }
    const std::string supPlateId = supPl->id;

    const fem::Vec3 ex = beam->spec.axisX.normalized();
    const fem::Vec3 ez = (beam->spec.axisZ - beam->spec.axisZ.dot(ex) * ex).normalized();
    const fem::Vec3 ey = beam->axisY;

    Plate ep;
    ep.id = op.id;
    ep.material = op.material.empty() ? beam->spec.material : op.material;
    ep.origin = beam->spec.origin - 0.5 * op.thickness * ex - 0.5 * op.width * ey - 0.5 * op.height * ez;
    ep.axisU = ey;
    ep.axisV = ez;
    ep.width = op.width;
    ep.height = op.height;
    ep.thickness = op.thickness;
    ep.elementSize = beam->spec.elementSize;

    BoltGroup bg;
    bg.id = op.id + "_bolts";
    bg.plate = ep.id;
    bg.otherPlate = supPl->id;
    bg.diameter = op.bolt.diameter;
    bg.effectiveArea = op.bolt.effectiveArea;
    bg.shearArea = op.bolt.shearArea;
    bg.shearFactor = op.bolt.shearFactor;
    bg.shearStiffness = op.bolt.shearStiffness;
    bg.fub = op.bolt.fub;
    bg.gripLength = op.thickness + *supPl->thickness;
    bg.c1 = op.bolt.c1;
    bg.c2 = op.bolt.c2;
    bg.preload = op.bolt.preload;
    bg.frictionCoeff = op.bolt.frictionCoeff;

    for (const double rv : op.boltRowsV) {
        for (const double sign : {-1.0, 1.0}) {
            const double u = 0.5 * op.width + sign * 0.5 * op.boltGauge;
            ep.holes.push_back({u, rv, op.bolt.holeDiameter});
            bg.positions.emplace_back(u, rv);
            const fem::Vec3 gPos = ep.origin + u * ep.axisU + rv * ep.axisV;
            const double su = (gPos - supPl->origin).dot(supPl->axisU);
            const double sv = (gPos - supPl->origin).dot(supPl->axisV);
            supPl->holes.push_back({su, sv, op.bolt.holeDiameter});
        }
    }
    m_model.plates.push_back(std::move(ep));
    m_model.boltGroups.push_back(std::move(bg));
    m_model.contacts.push_back({op.id + "_contact", op.id, supPlateId, {}, {}, {}});

    for (const std::string &pid : beam->allPlates) {
        Weld w;
        w.id = op.id + "_w_" + pid;
        w.base = op.id;
        w.attached = pid;
        w.attachedEdge = Edge::U0;
        w.throat = op.weldThroat;
        w.weldStrength = op.weldStrength;
        w.type = (pid == beam->webId) ? op.webWeldType : op.flangeWeldType;
        m_model.welds.push_back(std::move(w));
    }
}

void NodeBuilder::addSplice(const SpliceOp &op)
{
    Plate *pa = findPlate(op.plateA);
    Plate *pb = findPlate(op.plateB);
    if (!pa || !pb) {
        return;
    }
    const fem::Vec3 ex = pa->axisU.normalized();
    const fem::Vec3 ey = pa->axisV.normalized();
    const fem::Vec3 ez = ex.cross(ey).normalized();
    const fem::Vec3 seamCenter = pa->origin + *pa->width * ex + 0.5 * *pa->height * ey;

    Plate cov;
    cov.id = op.id;
    cov.material = op.material.empty() ? pa->material : op.material;
    cov.origin = seamCenter - 0.5 * op.coverLength * ex - 0.5 * op.coverWidth * ey + 0.5 * (*pa->thickness + op.coverThickness) * ez;
    cov.axisU = ex;
    cov.axisV = ey;
    cov.width = op.coverLength;
    cov.height = op.coverWidth;
    cov.thickness = op.coverThickness;
    cov.elementSize = pa->elementSize;

    const auto addSideBolts = [&](const std::string &suffix, Plate *target, double uCenter) {
        BoltGroup bg;
        bg.id = op.id + suffix;
        bg.plate = cov.id;
        bg.otherPlate = target->id;
        bg.diameter = op.bolt.diameter;
        bg.effectiveArea = op.bolt.effectiveArea;
        bg.shearArea = op.bolt.shearArea;
        bg.shearFactor = op.bolt.shearFactor;
        bg.shearStiffness = op.bolt.shearStiffness;
        bg.fub = op.bolt.fub;
        bg.gripLength = op.coverThickness + *target->thickness;
        bg.c1 = op.bolt.c1;
        bg.c2 = op.bolt.c2;
        bg.preload = op.bolt.preload;
        bg.frictionCoeff = op.bolt.frictionCoeff;

        const double vStart = 0.5 * op.coverWidth - 0.5 * (op.boltsPerSide - 1) * op.boltSpacing;
        for (int i = 0; i < op.boltsPerSide; ++i) {
            const double v = vStart + i * op.boltSpacing;
            cov.holes.push_back({uCenter, v, op.bolt.holeDiameter});
            bg.positions.emplace_back(uCenter, v);
            const fem::Vec3 gPos = cov.origin + uCenter * cov.axisU + v * cov.axisV;
            const double tu = (gPos - target->origin).dot(target->axisU);
            const double tv = (gPos - target->origin).dot(target->axisV);
            target->holes.push_back({tu, tv, op.bolt.holeDiameter});
        }
        m_model.boltGroups.push_back(std::move(bg));
    };

    addSideBolts("_boltsA", pa, op.edgeDist);
    addSideBolts("_boltsB", pb, op.coverLength - op.edgeDist);
    m_model.plates.push_back(std::move(cov));
}

void NodeBuilder::addGusset(const GussetOp &op)
{
    const Plate *sup = nullptr;
    fem::Vec3 origin = op.origin;
    const MemberInfo *beamMem = op.beamMember.empty() ? nullptr : findMember(op.beamMember);
    if (!op.supportMember.empty() && beamMem) {
        const MemberInfo *supMem = findMember(op.supportMember);
        if (!supMem) {
            return;
        }
        sup = resolveSupportPlate(*supMem, beamMem->spec.axisX, op.supportPlate, op.id, op.beamMember);
        if (!sup) {
            return;
        }
        if (origin.isZero()) {
            const fem::Vec3 supNormal = sup->axisU.cross(sup->axisV).normalized();
            const fem::Vec3 beamDir = beamMem->spec.axisX.normalized();
            const double sideSign = supNormal.dot(beamDir) >= 0.0 ? 1.0 : -1.0;
            const fem::Vec3 onPlane = beamMem->spec.origin - (beamMem->spec.origin - sup->origin).dot(supNormal) * supNormal;
            origin = onPlane + sideSign * (0.5 * *sup->thickness) * supNormal;
        }
    } else if (!op.supportPlate.empty()) {
        // Sem barra (beamMember vazio ou desconhecido): usa a chapa explicita como esta, sem validacao por lado.
        sup = findPlate(op.supportPlate);
        if (!sup) {
            return;
        }
    } else {
        return;
    }
    const std::string supPlateId = sup->id;
    Plate g;
    g.id = op.id;
    g.material = op.material.empty() ? sup->material : op.material;
    g.origin = origin;
    g.axisU = op.axisU.normalized();
    g.axisV = op.axisV.normalized();
    g.width = op.width;
    g.height = op.height;
    g.thickness = op.thickness;
    g.elementSize = sup->elementSize;
    if (op.topChamferU > 0.0 && op.topChamferV > 0.0) {
        std::vector<std::array<double, 2>> poly = {{0.0, 0.0}, {op.width, 0.0}, {op.width, op.height}, {0.0, op.height}};
        g.outline = chamferPolygon(poly, 2, op.topChamferV, op.topChamferU);
    }

    if (!op.diagonalWebPlate.empty() && !op.boltPositions.empty()) {
        if (Plate *diag = findPlate(op.diagonalWebPlate)) {
            BoltGroup bg;
            bg.id = op.id + "_bolts";
            bg.plate = g.id;
            bg.otherPlate = diag->id;
            bg.diameter = op.bolt.diameter;
            bg.effectiveArea = op.bolt.effectiveArea;
            bg.shearArea = op.bolt.shearArea;
            bg.shearFactor = op.bolt.shearFactor;
            bg.shearStiffness = op.bolt.shearStiffness;
            bg.fub = op.bolt.fub;
            bg.gripLength = op.thickness + *diag->thickness;
            bg.c1 = op.bolt.c1;
            bg.c2 = op.bolt.c2;
            bg.preload = op.bolt.preload;
            bg.frictionCoeff = op.bolt.frictionCoeff;
            for (const auto &[u, v] : op.boltPositions) {
                g.holes.push_back({u, v, op.bolt.holeDiameter});
                bg.positions.emplace_back(u, v);
                const fem::Vec3 gPos = g.origin + u * g.axisU + v * g.axisV;
                diag->holes.push_back({(gPos - diag->origin).dot(diag->axisU), (gPos - diag->origin).dot(diag->axisV), op.bolt.holeDiameter});
            }
            m_model.boltGroups.push_back(std::move(bg));
        }
    }
    m_model.plates.push_back(std::move(g));

    Weld w;
    w.id = op.id + "_weld";
    w.base = supPlateId;
    w.attached = op.id;
    w.attachedEdge = Edge::V0;
    w.throat = op.weldThroat;
    w.weldStrength = op.weldStrength;
    w.type = op.weldType;
    m_model.welds.push_back(std::move(w));
}

void NodeBuilder::addBasePlate(const BasePlateOp &op)
{
    const MemberInfo *col = findMember(op.columnMember);
    if (!col) {
        m_issues.push_back({Issue::Kind::MethodLimit, op.id,
                            "LIMITE DO METODO: pilar '" + op.columnMember + "' nao encontrado para placa de base"});
        return;
    }
    const fem::Vec3 ex = col->spec.axisX.normalized();
    const fem::Vec3 ez = (col->spec.axisZ - col->spec.axisZ.dot(ex) * ex).normalized();
    const fem::Vec3 ey = col->axisY;

    // Remove apoios fixos na extremidade U0 do pilar: a placa de base + chumbadores + concreto passam a ser o apoio
    m_model.supports.erase(
        std::remove_if(m_model.supports.begin(), m_model.supports.end(),
                       [&](const Support &s) {
                           return std::find(col->allPlates.begin(), col->allPlates.end(), s.plate) != col->allPlates.end();
                       }),
        m_model.supports.end());

    Plate bp;
    bp.id = op.id;
    bp.material = op.material.empty() ? col->spec.material : op.material;
    bp.origin = col->spec.origin - 0.5 * op.width * ey - 0.5 * op.height * ez;
    bp.axisU = ey;
    bp.axisV = ez;
    bp.width = op.width;
    bp.height = op.height;
    bp.thickness = op.thickness;
    bp.elementSize = col->spec.elementSize;

    BoltGroup bg;
    bg.anchor = true;
    bg.id = op.id + "_anchors";
    bg.plate = bp.id;
    bg.diameter = op.anchor.diameter;
    bg.effectiveArea = op.anchor.effectiveArea;
    bg.fub = op.anchor.fub;
    bg.gripLength = op.anchorLength;
    bg.c1 = op.anchor.c1;
    bg.c2 = op.anchor.c2;
    bg.preload = op.anchor.preload;

    std::vector<std::pair<double, double>> pos = op.anchorPositions;
    if (pos.empty()) {
        const double exEdge = std::min(50.0, 0.2 * op.width);
        const double ezEdge = std::min(50.0, 0.2 * op.height);
        pos = {{exEdge, ezEdge}, {op.width - exEdge, ezEdge}, {exEdge, op.height - ezEdge}, {op.width - exEdge, op.height - ezEdge}};
    }
    for (const auto &[u, v] : pos) {
        bp.holes.push_back({u, v, op.anchor.holeDiameter});
        bg.positions.emplace_back(u, v);
    }

    m_model.plates.push_back(std::move(bp));
    m_model.boltGroups.push_back(std::move(bg));
    m_model.contacts.push_back({op.id + "_concrete", op.id, "", {}, {}, op.concreteBearingStrength});

    for (const std::string &pid : col->allPlates) {
        Weld w;
        w.id = op.id + "_w_" + pid;
        w.base = op.id;
        w.attached = pid;
        w.attachedEdge = Edge::U0;
        w.throat = op.weldThroat;
        w.weldStrength = op.weldStrength;
        w.type = op.weldType;
        m_model.welds.push_back(std::move(w));
    }
}

JointModel NodeBuilder::build(std::vector<Issue> &issues) const
{
    issues = m_issues;
    std::vector<Issue> validation = validateJointModel(m_model);
    issues.insert(issues.end(), validation.begin(), validation.end());
    return m_model;
}

} // namespace cbfem::templates
