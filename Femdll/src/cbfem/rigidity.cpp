#include "rigidity.h"

#include <algorithm>
#include <cmath>

namespace cbfem {

namespace {

/// Rotacao no momento `moment` por interpolacao linear; segue a curva ate achar o primeiro trecho que o contem.
double rotationAt(const std::vector<RotationPoint> &points, double moment)
{
    for (std::size_t i = 1; i < points.size(); ++i) {
        if (moment <= points[i].moment) {
            const double span = points[i].moment - points[i - 1].moment;
            const double t = span > 0.0 ? (moment - points[i - 1].moment) / span : 1.0;
            return points[i - 1].rotation + t * (points[i].rotation - points[i - 1].rotation);
        }
    }
    return points.back().rotation;
}

} // namespace

RigidityResult analyzeMomentRotation(const std::vector<RotationPoint> &points, double limitMoment, double designMoment)
{
    RigidityResult r;
    const auto reject = [&](const std::string &why) {
        r.reason = why;
        return r;
    };
    if (points.size() < 2) {
        return reject("curva com menos de dois pontos");
    }
    if (!(limitMoment > 0.0) || !(designMoment >= 0.0)) {
        return reject("momento resistente ou de calculo invalido");
    }
    for (std::size_t i = 1; i < points.size(); ++i) {
        if (!(points[i].moment >= points[i - 1].moment)) {
            return reject("momentos nao crescentes");
        }
    }
    if (points.back().moment < limitMoment * (1.0 - 1e-9)) {
        return reject("a curva nao chega ao momento resistente");
    }
    double initial = 0.0;
    for (const auto &p : points) {
        if (p.rotation > 0.0 && p.moment > 0.0) {
            initial = p.moment / p.rotation;
            break;
        }
    }
    if (!(initial > 0.0)) {
        return reject("sem rotacao na curva");
    }
    r.points = points;
    r.mjRd = limitMoment;
    r.sjIni = initial;
    r.phiCd = rotationAt(points, limitMoment);
    const double twoThirds = limitMoment * 2.0 / 3.0;
    const double phiTwoThirds = rotationAt(points, twoThirds);
    r.secantTwoThirds = phiTwoThirds > 0.0 ? twoThirds / phiTwoThirds : initial;
    r.med = designMoment;
    r.medReached = designMoment <= limitMoment * (1.0 + 1e-12);
    r.aboveTwoThirds = designMoment > twoThirds * (1.0 + 1e-12);
    if (r.medReached) {
        r.phiEd = rotationAt(points, designMoment);
        r.secantEd = r.phiEd > 0.0 ? designMoment / r.phiEd : initial;
    }
    r.valid = true;
    return r;
}

std::optional<double> defaultEta(ConnectionKind kind, bool beamToColumn)
{
    // EN 1993-1-8:2005, Tab. 5.2. A celula "cantoneira de mesa, outras ligacoes" nao e legivel na copia disponivel: sem valor.
    switch (kind) {
    case ConnectionKind::Welded:
    case ConnectionKind::BoltedEndPlate:
        return beamToColumn ? 2.0 : 3.0;
    case ConnectionKind::BoltedAngleCleats:
        return beamToColumn ? std::optional<double>(2.0) : std::nullopt;
    case ConnectionKind::BasePlate:
        return beamToColumn ? std::nullopt : std::optional<double>(3.0);
    }
    return std::nullopt;
}

const char *jointClassName(JointClass kind)
{
    switch (kind) {
    case JointClass::Pinned:
        return "pinned";
    case JointClass::Rigid:
        return "rigid";
    default:
        return "semiRigid";
    }
}

Classification classifyJoint(const RigidityResult &rigidity, const ClassificationInput &input)
{
    Classification c;
    if (!rigidity.valid) {
        c.valid = false;
        c.reason = "sem curva momento-rotacao valida";
        return c;
    }
    if (!(input.beamStiffness > 0.0)) {
        c.valid = false;
        c.reason = "FALTA INFORMAR: E Iv / Lv da viga ligada";
        return c;
    }
    const bool nbr = input.norm == StiffnessNorm::Nbr8800;
    c.stiffnessUsed = nbr ? rigidity.secantTwoThirds : rigidity.sjIni;
    c.pinnedLimit = 0.5 * input.beamStiffness;
    // NBR 8800:2024, 6.1.2.1: rigida se Si >= 25 E Iv/Lv. EN 1993-1-8, 5.2.2.5: kb = 8 (contraventado) ou 25
    const double kb = nbr ? 25.0 : (input.braced ? 8.0 : 25.0);
    c.rigidLimit = kb * input.beamStiffness;
    c.rule = nbr ? "NBR 8800:2024, 6.1.2.1: Si = rigidez em 2/3 de Mj,Rd; rotulada <= 0,5 E Iv/Lv, rigida >= 25 E Iv/Lv (6.1.2.2)"
                 : std::string("EN 1993-1-8:2005, 5.2.2.5: Sj,ini; nominalmente rotulada <= 0,5 E Ib/Lb, rigida >= ") + (input.braced ? "8" : "25") + " E Ib/Lb";
    if (c.stiffnessUsed <= c.pinnedLimit) {
        c.kind = JointClass::Pinned;
    } else if (c.stiffnessUsed >= c.rigidLimit) {
        const bool conditional = nbr || !input.braced;   // a condicao Kb/Kc >= 0,1 vale para o limite de 25
        if (conditional && !input.storeyRatioOk) {
            c.kind = JointClass::SemiRigid;
            c.notes.push_back("Kv/Kp < 0,1 no andar: ligacao com rigidez de rigida e considerada semirrigida");
        } else {
            c.kind = JointClass::Rigid;
        }
    } else {
        c.kind = JointClass::SemiRigid;
    }
    // rigidez para a analise elastica global
    if (nbr) {
        c.hasGlobalStiffness = true;
        c.globalStiffness = rigidity.secantTwoThirds;   // 6.1.2.1: Si constante durante todo o carregamento
    } else if (!rigidity.aboveTwoThirds) {
        c.hasGlobalStiffness = true;
        c.globalStiffness = rigidity.sjIni;   // 5.1.2(3): MEd <= 2/3 Mj,Rd
    } else {
        std::optional<double> eta = input.eta;
        bool fromTable = false;
        if (!(eta && *eta > 0.0) && input.connection) {
            eta = defaultEta(*input.connection, input.beamToColumn);
            fromTable = eta.has_value();
        }
        if (eta && *eta > 0.0) {
            c.hasGlobalStiffness = true;
            c.globalStiffness = rigidity.sjIni / *eta;   // 5.1.2(4)
            if (fromTable) {
                c.notes.push_back("PROVISORIO: eta = " + std::to_string(*eta).substr(0, 4) + " da Tab. 5.2 da EN 1993-1-8 (tipologia informada); o eta do chamador prevalece");
            }
        } else {
            c.notes.push_back("FALTA INFORMAR: eta (EN 1993-1-8, Tab. 5.2) para MEd acima de 2/3 de Mj,Rd");
        }
    }
    return c;
}

} // namespace cbfem
