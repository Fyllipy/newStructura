#include "app/services/BaseStiffnessService.h"

#include "app/services/ConnectionCatalog.h"
#include "design/BasePlate.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Structura::App::Services {

namespace JC = Structura::Design::JointComponents;
namespace D = Structura::Design::Connections;
using Structura::App::ProjectData::NodeConnection;

namespace {

std::string fmt(const char *format, double a = 0, double b = 0, double c = 0, double d = 0, double e = 0)
{
    char buffer[400];
    std::snprintf(buffer, sizeof buffer, format, a, b, c, d, e);
    return buffer;
}

double raw(const NodeConnection &c, const char *key)
{
    return c.values.value(QString::fromLatin1(key), 0.0);   // sem valor padrao: ausente = 0 = dado ausente
}

} // namespace

std::string BaseStiffnessResult::declaration()
{
    return "método simplificado da EN 1993-1-8; rigidez calculada menor que a do MEF em cerca de 22 % a 25 % neste domínio; o requerido pode ser comparado de forma conservadora ou não conservadora dentro dessa faixa";
}

BaseColumnData BaseStiffnessService::columnFromModel(double lengthMm, double areaM2, double izM4, double iyM4, double fyMPa)
{
    BaseColumnData d;
    d.lengthMm = lengthMm > 0.0 ? lengthMm : 0.0;
    d.areaMm2 = areaM2 > 0.0 ? areaM2 * 1e6 : 0.0;
    d.inertiaMm4 = izM4 > 0.0 ? izM4 * 1e12 : 0.0;   // eixo de Mx (Iz do modelo), nao "a maior": a orientacao e verificada abaixo
    d.strongAxisInPlane = izM4 > 0.0 && iyM4 > 0.0 && izM4 >= iyM4;
    d.fyMPa = fyMPa > 0.0 ? fyMPa : 0.0;
    return d;
}

bool BaseStiffnessService::isBase(const NodeConnection &connection)
{
    return ConnectionCatalog::baseType(connection.type) == NodeConnection::kBasePlate;
}

BaseStiffnessResult BaseStiffnessService::evaluate(const NodeConnection &c, const std::optional<ConnectionService::Forces> &forces, const BaseColumnData &column, int bracing,
                                                   double steelModulusMPa)
{
    BaseStiffnessResult out;
    if (!isBase(c)) {
        return out;
    }
    out.applicable = true;
    auto indeterminate = [&](const std::string &why) {
        out.available = false;
        out.reason = "⁇ indeterminado: " + why;
        return out;
    };

    // ---- Ec (NBR 6118:2023, 8.2.8): informado pelo usuario, ou derivado do fck com o agregado declarado
    const double fck = raw(c, "fck");
    const double userEc = raw(c, "concEc");
    const int aggregate = static_cast<int>(raw(c, "concAgg") + 0.5);
    double ec = 0.0;
    if (userEc > 0.0) {
        ec = userEc;
        out.lines.push_back(fmt("Ec = %.0f MPa (informado pelo usuário)", userEc));
        if (fck > 0.0 && JC::aggregateAlphaE(aggregate) > 0.0) {
            const JC::ConcreteModulus ref = JC::concreteModulusNbr6118(fck, JC::aggregateAlphaE(aggregate));
            out.lines.push_back(fmt("  (referência da NBR 6118, 8.2.8: Ecs = %.0f MPa)", ref.ecs));
        }
    } else if (JC::aggregateAlphaE(aggregate) <= 0.0) {
        return indeterminate("Falta informar: o agregado do concreto ou o módulo Ec (aba Geometria, grupo Concreto e argamassa). Sem eles o módulo de elasticidade do concreto não pode ser obtido (NBR 6118, 8.2.8) e a rigidez da base fica indeterminada.");
    } else if (!(fck > 0.0)) {
        return indeterminate("Falta informar: fck do concreto (aba Geometria, grupo Concreto e argamassa). Sem ele o módulo de elasticidade do concreto não pode ser obtido e a rigidez da base fica indeterminada.");
    } else {
        const JC::ConcreteModulus cm = JC::concreteModulusNbr6118(fck, JC::aggregateAlphaE(aggregate));
        ec = cm.ecs;
        out.lines.push_back(std::string("Ec (NBR 6118:2023, 8.2.8; agregado: ") + JC::aggregateName(aggregate) + ")");
        out.lines.push_back(fmt("  Eci = αE 5600 raiz(fck) = %.2f x 5600 x raiz(%.0f) = %.0f MPa (fck <= 50 MPa; acima: 21,5e3 αE (fck/10 + 1,25)^(1/3))", cm.alphaE, fck, cm.eci));
        out.lines.push_back(fmt("  αi = 0,8 + 0,2 fck/80 = %.4f (<= 1,0); Ecs = αi Eci = %.0f MPa (o secante, adotado)", cm.alphaI, cm.ecs));
    }
    out.concreteModulusMPa = ec;

    // ---- geometria (a placa e o bloco pela Tabela 18, como na verificacao)
    D::BasePlateInput bp;
    bp.d = raw(c, "colD");
    bp.bf = raw(c, "colBf");
    bp.tw = raw(c, "colTw");
    bp.tf = raw(c, "colTf");
    bp.anchorDiameter = raw(c, "anchorD");
    bp.anchors = static_cast<int>(raw(c, "anchors") + 0.5);
    bp.plateThickness = raw(c, "plateT");
    bp.fck = fck;
    bp.blockN = raw(c, "blockN");
    bp.blockB = raw(c, "blockB");
    JC::BaseCompressionInput in;
    in.columnDepth = bp.d;
    in.flangeWidth = bp.bf;
    in.flangeThickness = bp.tf;
    in.plateThickness = bp.plateThickness;
    if (bp.d > 0.0 && bp.bf > 0.0 && bp.anchorDiameter > 0.0 && bp.anchors >= 4) {
        const D::BasePlateGeometry g = D::basePlateGeometry(bp);
        in.plateLength = g.lx;
        in.plateWidth = g.ly;
    }
    in.concreteModulus = ec;
    in.steelModulus = steelModulusMPa;

    // ---- guarda do dominio: TODAS as combinacoes sem tracao nos chumbadores
    if (!forces) {
        return indeterminate("sem esforços da análise: não há como confirmar a ausência de tração nos chumbadores (a rigidez só é dada sem tração)");
    }
    std::vector<std::pair<std::string, std::pair<double, double>>> cases;   // nome, {N, M}
    if (forces->cases.isEmpty()) {
        cases.push_back({"esforço dominante", {forces->axial, forces->moment}});
    } else {
        for (const ConnectionService::ForceCase &fc : forces->cases) {
            cases.push_back({fc.name.isEmpty() ? std::string("combinação") : fc.name.toStdString(), {fc.axial, fc.moment}});
        }
    }
    JC::BaseCompressionResult first;
    bool haveFirst = false;
    for (const auto &[name, nm] : cases) {
        in.axial = nm.first;
        in.moment = nm.second;
        const JC::BaseCompressionResult r = JC::baseStiffnessWithoutAnchorTension(in);
        if (r.status == JC::BaseStatus::MissingData) {
            std::string what;
            for (const std::string &m : r.missing) {
                what += (what.empty() ? "" : ", ") + m;
            }
            return indeterminate("Falta informar, para a rigidez da base: " + what + " (aba Geometria). Sem esses dados a rigidez da base fica indeterminada. Nenhum valor é presumido.");
        }
        if (r.status == JC::BaseStatus::AnchorTension) {
            return indeterminate("a combinação \"" + name + "\" pode tracionar os chumbadores (N = " + fmt("%.1f", nm.first / 1000.0) + " kN, M = " + fmt("%.1f", nm.second / 1e6)
                                 + " kN·m): com tração e alavanca o método simplificado desvia +57 % do MEF e a rigidez não é dada");
        }
        if (!haveFirst) {
            first = r;
            haveFirst = true;
        }
    }
    if (!haveFirst) {
        return indeterminate("sem combinação de esforços");
    }
    out.available = true;
    out.sjIniKnm = first.stiffness / 1e6;
    out.lines.push_back("Rigidez inicial (EN 1993-1-8:2005, 6.3.4, Tabela 6.12 com os dois lados comprimidos; sem tração nos chumbadores em nenhuma combinação)");
    out.lines.push_back(fmt("  c = 1,25 tp = %.1f mm (Tabela 6.11, nota 1); beff = tf + c + min(c ; balanço da placa) = %.1f mm; leff = min(bf + 2c ; largura da placa) = %.1f mm", 1.25 * in.plateThickness, first.beff, first.leff));
    out.lines.push_back(fmt("  k13 = Ec raiz(beff leff)/(1,275 E) = %.1f mm; z = d - tf = %.1f mm", first.k13, first.leverArm));
    out.lines.push_back(fmt("  Sj,ini = E z² / (2/k13) = %.0f kN·m/rad", out.sjIniKnm));
    out.lines.push_back("  " + BaseStiffnessResult::declaration());
    out.lines.push_back("  Sem curva M–θ nem Mj,Rd (a Tabela 6.7 não está validada); a ancoragem dos chumbadores no concreto continua não verificada.");

    // ---- classificacao 5.2.2.5(2): so com pilar do modelo e contraventamento declarado
    // plano de flexao do pilar: a EN pede a inercia do pilar NO PLANO da ligacao. O modelo da Mx (eixo de Iz) e My por combinacao; a base so e classificada se o
    // eixo de Mx e o forte da secao e a flexao e praticamente uniaxial (|My| <= 5 % |Mx| em todas as combinacoes). Do contrario, ⁇.
    std::string planeProblem;
    if (!column.strongAxisInPlane) {
        planeProblem = "o eixo de flexão Mx do modelo não é o eixo forte da seção do pilar (ou a orientação não consta do modelo)";
    } else {
        for (const auto &fc : forces->cases) {
            if (fc.momentMajor < 0.0 || fc.momentMinor < 0.0) {
                planeProblem = "o modelo não informou os momentos por eixo (Mx, My) de cada combinação";
                break;
            }
            if (fc.momentMinor > BaseStiffnessService::kMinorMomentTolerance * fc.momentMajor) {
                planeProblem = "a combinação \"" + (fc.name.isEmpty() ? std::string("combinação") : fc.name.toStdString()) + "\" tem flexão fora do eixo forte (|My| > 5 % |Mx|)";
                break;
            }
        }
        if (forces->cases.isEmpty()) {
            planeProblem = "o modelo não informou os momentos por eixo (Mx, My) de cada combinação";
        }
    }
    out.lines.push_back("  Plano de flexão do pilar (EN 5.2.2.5): inércia do pilar em torno do eixo de Mx do modelo, aceita só se for o eixo forte da seção e se |My| <= 5 % |Mx| em todas as combinações.");
    JC::ColumnBaseClassInput ci;
    ci.sjIni = first.stiffness;
    ci.columnLength = column.lengthMm;
    ci.inertia = column.inertiaMm4;
    ci.area = column.areaMm2;
    ci.fy = column.fyMPa;
    ci.steelModulus = steelModulusMPa;
    ci.bracing = bracing;
    const JC::ColumnBaseClassResult cr = planeProblem.empty() ? JC::classifyColumnBase(ci) : JC::ColumnBaseClassResult {};
    out.classKind = cr.kind;
    if (!planeProblem.empty()) {
        out.classification = "classificação ⁇ (não concluída): plano de flexão do pilar não determinado (" + planeProblem + "). Mostrado só o Sj,ini; o requerido fica ⁇.";
    } else if (cr.kind == JC::ColumnBaseClass::Undetermined) {
        std::string what;
        for (const std::string &m : cr.missing) {
            what += (what.empty() ? "" : "; ") + m;
        }
        out.classification = "classificação ⁇ (não concluída): falta " + what + ". Mostrado só o Sj,ini; o requerido fica ⁇.";
    } else {
        out.requiredKnm = cr.required / 1e6;
        const std::string branch = bracing == 1 ? fmt("λ0 = %.2f; ", cr.lambda0) : std::string();
        const std::string limit = cr.required > 0.0 ? fmt("limite %.0f kN·m/rad", out.requiredKnm) : std::string("sem exigência de rigidez");
        out.classification = std::string("EN 1993-1-8, 5.2.2.5(2), eq. ") + cr.clause + " (" + (bracing == 1 ? "contraventada, declaração do projeto" : "não contraventada, declaração do projeto") + "): " + branch + limit + " — "
                             + (cr.kind == JC::ColumnBaseClass::Rigid ? "atende ao critério de base RÍGIDA" : "NÃO atende ao critério de base rígida (a EN não define limite de rigidez para base rotulada)")
                             + ". A condição \"sistema de contraventamento reduz o deslocamento horizontal em pelo menos 80 %\" e a de poder desprezar os efeitos da deformação são do projetista. A NBR 8800:2024, 6.1.2, trata só de ligações viga–pilar e não traz limite para bases.";
    }
    return out;
}

} // namespace Structura::App::Services
