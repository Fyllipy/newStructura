#include "app/services/BaseResistanceService.h"

#include "app/services/ConnectionCatalog.h"
#include "design/BasePlate.h"
#include "design/JointComponents.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Structura::App::Services {

namespace JC = Structura::Design::JointComponents;
namespace D = Structura::Design::Connections;
using Structura::App::ProjectData::NodeConnection;
using Cause = ConnectionService::UnverifiableCause;

namespace {

std::string fmt(const char *format, double a = 0, double b = 0, double c = 0, double d = 0, double e = 0, double f = 0)
{
    char buffer[500];
    std::snprintf(buffer, sizeof buffer, format, a, b, c, d, e, f);
    return buffer;
}

double raw(const NodeConnection &c, const char *key)
{
    return c.values.value(QString::fromLatin1(key), 0.0);   // sem valor padrao: ausente = 0 = dado ausente
}

constexpr double kGammaA1 = 1.10, kGammaA2 = 1.35;   // NBR 8800:2024, Tabela 3

} // namespace

std::string BaseResistanceResult::declaration()
{
    return "Mj,Rd e resistência dos componentes pela EN 1993-1-8:2005 (6.2.6.11-12, 6.2.8, Tabela 6.7), método COMPLEMENTAR à NBR 8800:2024, que não traz o método dos componentes; "
           "as verificações da NBR da base não mudam. Evidência: JRC 2.3.7, SCI P398 E.1, PBE do manual Gerdau (W250x73: de -11 % a +3 %; em outros 5 perfis, 12 de 19 pontos ficam contra a segurança, até +58,8 %: NÃO LIBERADO) e Oliveira 2015 (nb = 3 reproduz; a leitura literal nb = 1,5 dá -31,6 % e -16,2 % em duas espessuras, conservador). Fontes acadêmicas e oficiais distintas. "
           "Sj,ini e curva M–θ com tração continuam desligados.";
}

std::string BaseResistanceService::geometryLimit(int anchors, int anchorsPerRow)
{
    if (anchorsPerRow >= 3) {
        return fmt("a fileira tracionada tem %.0f chumbadores: o texto da EN 1993-1-8 (Tabela 6.2, AC2) fixa nb só para fileiras de 2 parafusos; com 3 ou mais a condição de alavanca fica ambígua (nb = 1,5 ou nb = nº de chumbadores mudam o modo de ruptura) e o Mj,Rd não é calculado.", anchorsPerRow);
    }
    if (anchorsPerRow != 2 || anchors != 4) {
        return fmt("a base tem %.0f chumbadores com %.0f por fileira: só a configuração de 4 chumbadores, uma fileira de 2 por lado, tem evidência e nb definido; mais fileiras por lado exigem o método de fileiras múltiplas (6.2.7), não implementado.", anchors, anchorsPerRow);
    }
    return {};
}

BaseComponentsResult BaseResistanceService::components(const BaseComponentsInput &in)
{
    BaseComponentsResult r;
    r.leff = in.leffOverride > 0.0 ? in.leffOverride : JC::baseAnchorRowEffectiveLength(in.m, in.ex, in.e, in.w, in.plateWidth);
    r.tension = JC::baseTensionTStubResistance(r.leff, in.plateThickness, in.plateFy, in.m, in.ex, in.anchorFtRd, in.anchorsPerRow, in.elongationLength, in.anchorStressArea, in.gammaM0, in.rowsForPrying);
    r.compression = JC::baseCompressionTStubResistance(in.fjd, in.plateThickness, in.plateFy, in.flangeThickness, in.flangeWidth, in.plateWidth, in.gammaM0);
    r.ok = r.tension.ok && r.compression.ok;
    return r;
}

BaseResistanceCase BaseResistanceService::atAxial(const BaseComponentsInput &in, const BaseComponentsResult &parts, const std::string &name, double axialN, double momentNmm, bool gated)
{
    BaseResistanceCase rc;
    rc.name = name;
    rc.axialKn = axialN / 1e3;
    rc.momentKnm = std::abs(momentNmm) / 1e6;
    if (gated && axialN > 0.0) {
        rc.reason = "esforço axial de tração: sem evidência (PBE, P398 e JRC cobrem compressão ou N = 0)";
        return rc;
    }
    const JC::BaseMomentAtAxial r = JC::baseMomentResistanceAtAxial(parts.tension.resistance, parts.compression.resistance, in.zT, in.zC, axialN);
    rc.concreteUtilization = r.ok ? r.compressionForce / parts.compression.resistance : 0.0;
    if (!r.ok) {
        rc.reason = "fora da Tabela 6.7 implementada (sem tração nos chumbadores ou ambos os lados comprimidos)";
    } else if (gated && rc.concreteUtilization > kMaxConcreteUtilization) {
        rc.reason = fmt("concreto a %.0f %% de FC,Rd no estado resistente (limite com evidência: %.0f %%): o PBE do manual Gerdau fica abaixo da EN nessa região, sem evidência", 100.0 * rc.concreteUtilization, 100.0 * kMaxConcreteUtilization);
    } else {
        rc.inDomain = true;
        rc.tensionGoverns = r.tensionGoverns;
        rc.mjRdKnm = r.moment / 1e6;
        rc.eta = rc.mjRdKnm > 0.0 ? rc.momentKnm / rc.mjRdKnm : 0.0;
    }
    return rc;
}

BaseResistanceResult BaseResistanceService::evaluate(const NodeConnection &c, const std::optional<ConnectionService::Forces> &forces)
{
    BaseResistanceResult out;
    if (ConnectionCatalog::baseType(c.type) != NodeConnection::kBasePlate) {
        return out;
    }
    out.applicable = true;
    auto fail = [&](Cause cause, const std::string &why) {
        out.available = false;
        out.cause = cause;
        out.reason = why;
        return out;
    };

    if (!releasedToUser) {
        return fail(Cause::MethodLimit, "Mj,Rd da base com tração NÃO liberado: no PBE do manual Gerdau (NBR 8800:2008), 12 de 19 pontos de 5 perfis ficam contra a segurança (até +58,8 %) e o limite de tração do manual não está impresso; o cálculo segue em validação e nenhum valor é apresentado. A verificação da NBR 8800:2024 da base não muda.");
    }

    // ---- dados da ficha (nada presumido)
    std::string missing;
    auto need = [&](bool ok, const char *what) {
        if (!ok) {
            missing += (missing.empty() ? "" : ", ") + std::string(what);
        }
    };
    const int anchorsPerRow = static_cast<int>(raw(c, "anchorsPerRow") + 0.5);
    need(anchorsPerRow >= 1, "número de chumbadores por fileira tracionada");
    need(raw(c, "groutT") > 0.0, "espessura do graute");
    need(raw(c, "nutHeight") > 0.0, "altura da porca");
    need(raw(c, "anchorEmbed") > 0.0, "comprimento embutido do chumbador");
    need(raw(c, "colD") > 0.0 && raw(c, "colBf") > 0.0 && raw(c, "colTf") > 0.0, "dimensões do pilar (d, bf, tf)");
    need(raw(c, "anchorD") > 0.0 && raw(c, "plateT") > 0.0 && raw(c, "plateFy") > 0.0 && raw(c, "anchorFub") > 0.0 && raw(c, "fck") > 0.0, "chumbador, placa e concreto (diâmetro, fub, espessura, fy, fck)");
    if (!missing.empty()) {
        return fail(Cause::MissingInput, "Falta informar: " + missing + " (aba Geometria, grupos Pilar, Chumbadores, Placa de base e Concreto). Sem esses dados o Mj,Rd da base com tração não é calculado. Nenhum valor é presumido.");
    }

    // ---- dominio da geometria: 4 chumbadores, 2 por fileira, uma fileira por lado (nb = 1)
    const int anchors = static_cast<int>(raw(c, "anchors") + 0.5);
    if (const std::string limit = geometryLimit(anchors, anchorsPerRow); !limit.empty()) {
        return fail(Cause::MethodLimit, limit);
    }

    // ---- geometria e componentes (as dimensoes da placa e dos chumbadores vem da Tabela 18, como na verificacao da NBR)
    D::BasePlateInput bp;
    bp.d = raw(c, "colD");
    bp.bf = raw(c, "colBf");
    bp.tf = raw(c, "colTf");
    bp.anchorDiameter = raw(c, "anchorD");
    bp.anchors = anchors;
    bp.plateThickness = raw(c, "plateT");
    bp.fck = raw(c, "fck");
    bp.gammaC = raw(c, "gammaC") > 0.0 ? raw(c, "gammaC") : 1.4;
    bp.blockN = raw(c, "blockN");
    bp.blockB = raw(c, "blockB");
    const D::BasePlateGeometry g = D::basePlateGeometry(bp);
    const D::AnchorDetail &t = D::anchorFor(bp.anchorDiameter);
    const double tp = bp.plateThickness, fy = raw(c, "plateFy"), fub = raw(c, "anchorFub"), d = bp.anchorDiameter;
    const double weld = raw(c, "weldLeg") > 0.0 ? raw(c, "weldLeg") : 0.0;
    const double ab = 3.14159265358979 * d * d / 4.0, abe = 0.75 * ab, ftRd = abe * fub / kGammaA2;
    const double zT = g.a, zC = (bp.d - bp.tf) / 2.0;
    const double mx = JC::baseAnchorRowM(g.a - bp.d / 2.0, weld);   // m = distancia chumbador-face da mesa - 0,8 x perna do filete (EN 6.2.6.11)
    if (!(mx > 0.0)) {
        return fail(Cause::InvalidInput, fmt("m = %.1f mm não é positivo (chumbador muito próximo da mesa ou perna de solda grande demais): o T-stub não se define.", mx));
    }
    BaseComponentsInput in;
    in.plateThickness = tp;
    in.plateFy = fy;
    in.fjd = g.sigmaCRd;
    in.flangeThickness = bp.tf;
    in.flangeWidth = bp.bf;
    in.plateWidth = g.ly;
    in.m = mx;
    in.ex = t.a1;
    in.w = t.a2;
    in.e = t.a1;
    in.zT = zT;
    in.zC = zC;
    in.anchorFtRd = ftRd;
    in.anchorStressArea = abe;
    in.elongationLength = std::min(8.0 * d, raw(c, "anchorEmbed")) + raw(c, "groutT") + tp + t.washerThickness + 0.5 * raw(c, "nutHeight");
    in.anchorsPerRow = anchorsPerRow;
    in.rowsForPrying = 1.0;
    const BaseComponentsResult parts = components(in);
    if (!parts.ok) {
        return fail(Cause::InvalidInput, "componentes do T-stub não se definem com os dados informados.");
    }
    const JC::BaseTensionTStub &ts = parts.tension;
    const JC::BaseCompressionTStub &cs = parts.compression;
    const double leff = parts.leff, lb = in.elongationLength;
    out.lines.push_back("Mj,Rd da base com tração nos chumbadores (EN 1993-1-8:2005, 6.2.6.11-12, 6.2.8 e Tabela 6.7) — método complementar à NBR 8800:2024");
    out.lines.push_back(fmt("  Chumbador: Ft,Rd = Abe fub/γa2 = 0,75 x %.1f x %.0f / 1,35 = %.1f kN (NBR 8800:2024, 6.3.2.2 e 6.3.3.1); 2 por fileira, nb = 1 (Tabela 6.2)", ab, fub, ftRd / 1e3));
    out.lines.push_back(fmt("  T-stub tracionado: m = %.1f mm, leff,1 = %.1f mm (Tabela 6.6, fileira externa), Lb = %.0f mm (8 d + graute + placa + arruela + 0,5 porca)", mx, leff, lb));
    out.lines.push_back(fmt("  FT,Rd = %.1f kN, modo ", ts.resistance / 1e3) + (ts.mode == 3 ? "3 (chumbadores)" : (ts.mode == 2 ? "2" : (ts.mode == 12 ? "1-2 (sem alavanca)" : "1"))) + (ts.prying ? " (com alavanca)" : ""));
    out.lines.push_back(fmt("  Concreto sob a mesa comprimida (6.2.6.9): fjd = σc,Rd = %.2f MPa; c = %.1f mm; beff = %.1f mm; leff = %.1f mm; FC,Rd = %.1f kN", g.sigmaCRd, cs.c, cs.beff, cs.leff, cs.resistance / 1e3));
    out.lines.push_back(fmt("  zT = %.1f mm, zC = %.1f mm; Mj,Rd(N) = min(FT z - N zC ; FC z + N zT), N + tração", zT, zC));

    if (!forces) {
        return fail(Cause::Other, "sem esforços da análise: o domínio (compressão axial, concreto a até 55 % de FC,Rd) não pode ser confirmado.");
    }
    std::vector<std::pair<std::string, std::pair<double, double>>> list;
    if (forces->cases.isEmpty()) {
        list.push_back({"esforço dominante", {forces->axial, forces->moment}});
    } else {
        for (const ConnectionService::ForceCase &fc : forces->cases) {
            list.push_back({fc.name.isEmpty() ? std::string("combinação") : fc.name.toStdString(), {fc.axial, fc.moment}});
        }
    }
    double minMj = 0.0;
    bool haveMin = false, all = true;
    std::string firstReason;
    for (const auto &[name, nm] : list) {
        BaseResistanceCase rc = atAxial(in, parts, name, nm.first, nm.second, true);
        all = all && rc.inDomain;
        if (!rc.inDomain && firstReason.empty()) {
            firstReason = "combinação \"" + name + "\": " + rc.reason;
        }
        if (rc.inDomain) {
            minMj = haveMin ? std::min(minMj, rc.mjRdKnm) : rc.mjRdKnm;
            haveMin = true;
        }
        out.cases.push_back(rc);
    }
    // memoria por combinacao
    for (const BaseResistanceCase &rc : out.cases) {
        if (rc.inDomain) {
            char buf[400];
            std::snprintf(buf, sizeof buf, "  combinação %s: N = %.1f kN, M = %.1f kN·m → Mj,Rd = %.1f kN·m (concreto a %.0f %% de FC,Rd; governa %s); MEd/Mj,Rd = %.2f (informativo, não altera o veredito da NBR)",
                          rc.name.c_str(), rc.axialKn, rc.momentKnm, rc.mjRdKnm, 100.0 * rc.concreteUtilization, rc.tensionGoverns ? "a tração" : "o concreto", rc.eta);
            out.lines.push_back(buf);
        } else {
            out.lines.push_back("  combinação " + rc.name + ": ⊘ " + rc.reason);
        }
    }
    out.lines.push_back("  " + BaseResistanceResult::declaration());
    out.lines.push_back("  A ancoragem do chumbador pelo cone de concreto (NBR 8800:2024 e NBR 6118:2023 não cobrem) continua ⊘ LIMITE DO MÉTODO: a base não fica ✔ por esta resistência.");
    if (!all) {
        return fail(Cause::MethodLimit, firstReason);
    }
    out.available = true;
    out.cause = Cause::None;
    out.mjRdKnm = minMj;
    return out;
}

} // namespace Structura::App::Services
