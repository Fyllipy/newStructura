#include "design/SupportChecks.h"

#include "design/ConnectionHelpers.h"
#include "design/InputValidation.h"

#include <algorithm>
#include <cmath>

namespace Structura::Design::Connections {

using detail::fmtn;
using detail::kModulusE;
using detail::ratioN;

std::vector<Check> checkSupportMember(const SupportInput &in)
{
    std::vector<Check> out;
    if (in.face == SupportInput::None) {
        // NAO APLICAVEL so com justificativa explicita (e nunca para dados invalidos de um apoio que existe)
        out.push_back(notApplicableCheck("Apoio: forças localizadas (5.7.2 a 5.7.5)", "NBR 8800:2024, 5.7",
                                         "nenhum perfil I/H de apoio foi definido para esta ligação (campo \"Chapa soldada na\" = não verificar, ou o apoio não é um perfil I/H): "
                                         "as forças localizadas em mesa e alma não se aplicam"));
        return out;
    }
    if (const auto issues = Validation::validate(in); !issues.empty()) {
        return Validation::toUnverifiableChecks(issues, "NBR 8800:2024, 5.7 (entradas)");
    }
    const double g = in.gammaA1;
    const double k = in.k > 0.0 ? in.k : 1.5 * in.tf;
    const double n = std::max(in.lengthAlong, 1.0);
    const double ft = in.tension, fc = in.compression;
    const double fmax = std::max(ft, fc);

    // instabilidade da alma por compressao (5.7.6): par de forcas opostas em ambas as mesas da mesma secao
    if (in.pairForce > 0.0) {
        const double h = std::max(in.d - 2.0 * k, 1.0);   // entre as faces internas das mesas menos os raios de concordancia
        double rd = 24.0 * in.tw * in.tw * in.tw * std::sqrt(kModulusE * in.fy) / (g * h);
        Check c = ratioN("Apoio: instabilidade da alma por compressao (par de forcas)", "NBR 8800:2024, 5.7.6", in.pairForce, in.atMemberEnd ? 0.5 * rd : rd);
        c.lines.push_back(fmtn("h = d - 2k = %.1f - 2 x %.1f = %.1f mm; F_Rd = 24 tw^3 sqrt(E fy) / (gama_a1 h) = 24 x %.1f^3 x sqrt(%.0f x %.0f) / (%.2f x %.1f) = %.1f kN", in.d, k, h, in.tw, kModulusE, in.fy, g, h, rd / 1e3));
        if (in.atMemberEnd) {
            c.lines.push_back(fmtn("Par de forcas a menos de d/2 da extremidade da barra: F_Rd reduzida a metade (5.7.6.3) = %.1f kN.", 0.5 * rd / 1e3));
        }
        c.lines.push_back("Se a forca solicitante superar a resistente: enrijecedor transversal em um dos lados da alma (5.7.9) ou chapas de reforco de alma (5.7.7.2), 5.7.6.4.");
        out.push_back(std::move(c));
    }

    if (in.face == SupportInput::Flange) {
        // Parte 1C — P9(b): limite de aplicacao adotado pelo programa para mesa esbelta do apoio (referencia: Tabela F.1)
        if (in.bf > 0.0 && in.tf > 0.0 && in.fy > 0.0 && (ft > 0.0 || fc > 0.0)) {
            const double lambda = in.bf / (2.0 * in.tf);
            const double lambdaR = 0.56 * std::sqrt(kModulusE / in.fy);
            if (lambda > lambdaR) {
                Check slender;
                slender.name = "Apoio: esbeltez da mesa (limite de aplicação)";
                slender.clause = "limite de aplicação adotado pelo programa (referência: Tabela F.1)";
                slender.status = CheckStatus::Unverifiable;
                slender.reason = fmtn("mesa do apoio esbelta: bf/(2 tf) = %.2f > 0,56 sqrt(E/fy) = %.2f", lambda, lambdaR);
                slender.lines.push_back(fmtn("bf/(2 tf) = %.1f / (2 × %.1f) = %.2f > λr = 0,56 √(%.0f / %.0f) = %.2f (limite de aplicação adotado pelo programa; referência: Tabela F.1).",
                                             in.bf, in.tf, lambda, kModulusE, in.fy, lambdaR));
                out.push_back(std::move(slender));
            }
        }
        // flexao local da mesa (so para tracao; dispensada se a carga atua em menos de 0,15 bf transversalmente)
        {
            double rd = 6.25 * in.tf * in.tf * in.fy / g;
            if (in.atMemberEnd) {
                rd *= 0.5;   // 5.7.2.3: carga a menos de 10 tf da extremidade
            }
            const bool exempt = in.lengthTransverse < 0.15 * in.bf;
            Check c = ratioN("Apoio: flexão local da mesa", "NBR 8800:2024, 5.7.2", exempt ? 0.0 : ft, rd);
            c.lines.push_back(fmtn("R_d = 6,25 tf² fy/γa1%s = %.1f kN (tf = %.1f mm, fy = %.0f MPa)", in.atMemberEnd ? " × 0,5 (extremidade)" : "", rd / 1e3, in.tf, in.fy));
            c.lines.push_back(exempt ? fmtn("Dispensada (5.7.2.1): a força atua em %.1f mm < 0,15 bf = %.1f mm transversalmente.", in.lengthTransverse, 0.15 * in.bf)
                                     : fmtn("Força de tração normal à mesa = %.1f kN.", ft / 1e3));
            out.push_back(std::move(c));
        }
        // escoamento local da alma (tracao ou compressao)
        {
            const double rd = in.atMemberEnd ? 1.10 * (2.5 * k + n) * in.fy * in.tw / g : 1.10 * (5.0 * k + n) * in.fy * in.tw / g;
            Check c = ratioN("Apoio: escoamento local da alma", "NBR 8800:2024, 5.7.3", fmax, rd);
            c.lines.push_back(fmtn("R_d = 1,10 (%s k + n) fy tw/γa1 = %.1f kN (k = %.1f mm, n = %.0f mm, tw = %.1f mm)", in.atMemberEnd ? "2,5" : "5", rd / 1e3, k, n, in.tw));
            out.push_back(std::move(c));
        }
        // enrugamento da alma (compressao)
        if (fc > 0.0) {
            const double nd = n / in.d;
            const double ratioT = std::pow(in.tw / in.tf, 1.5);
            const double root = std::sqrt(kModulusE * in.fy * in.tf / in.tw);
            double rd;
            if (!in.atMemberEnd) {
                rd = 0.66 * in.tw * in.tw * (1.0 + 3.0 * nd * ratioT) * root / g;
            } else if (nd <= 0.2) {
                rd = 0.33 * in.tw * in.tw * (1.0 + 3.0 * nd * ratioT) * root / g;
            } else {
                rd = 0.33 * in.tw * in.tw * (1.0 + (4.0 * nd - 0.2) * ratioT) * root / g;
            }
            Check c = ratioN("Apoio: enrugamento da alma", "NBR 8800:2024, 5.7.4", fc, rd);
            c.lines.push_back(fmtn("R_d = %.1f kN (n/d = %.2f, tw/tf = %.2f)", rd / 1e3, nd, in.tw / in.tf));
            out.push_back(std::move(c));
        }
        // flambagem lateral da alma (5.7.5): compressao na mesa quando o deslocamento lateral relativo das mesas nao esta impedido
        if (fc > 0.0 && in.unbracedLength > 0.0) {
            const double h = std::max(in.d - 2.0 * k, 1.0);
            const double slender = (h / in.tw) / (in.unbracedLength / in.bf);
            const double cr = 16.0 * kModulusE;   // MSd >= Mr (conservador: o momento do pilar nao e conhecido aqui)
            const double base = cr * std::pow(in.tw, 3.0) * in.tf / (g * h * h);
            // rotacao da mesa carregada nao impedida (conservador): 5.7.5.2-b, valida para (h/tw)/(l/bf) <= 1,70
            Check c;
            if (slender <= 1.70) {
                const double rd = base * 0.37 * std::pow(slender, 3.0);
                c = ratioN("Apoio: flambagem lateral da alma", "NBR 8800:2024, 5.7.5", fc, rd);
                c.lines.push_back(fmtn("R_d = Cr tw³ tf/(γa1 h²) [0,37 ((h/tw)/(ℓ/bf))³] = %.1f kN; Cr = 16E; h = %.0f mm; ℓ = %.0f mm; (h/tw)/(ℓ/bf) = %.2f", rd / 1e3, h, in.unbracedLength, slender));
                c.lines.push_back("Rotação da mesa carregada considerada não impedida (5.7.5.2-b). Se não atender, contenção lateral (4.12) ou enrijecedores (5.7.9).");
            } else {
                c = ratioN("Apoio: flambagem lateral da alma", "NBR 8800:2024, 5.7.5", 0.0, 1.0);
                c.lines.push_back(fmtn("(h/tw)/(ℓ/bf) = %.2f > 1,70: o estado-limite de flambagem lateral da alma não ocorre (5.7.5.3).", slender));
            }
            out.push_back(std::move(c));
        }
        return out;
    }

    // ligacao na alma: a alma, entre as mesas, trabalha como faixa fixa nas mesas (linhas de plastificacao)
    const double h = std::max(in.d - 2.0 * in.tf, 1.0);
    const double width = n + h;   // dispersao a 45 graus na altura da alma
    const double mpPerWidth = in.fy * in.tw * in.tw / 4.0;
    const double rd = 8.0 * mpPerWidth * width / h / g;
    Check c = ratioN("Apoio: flexão transversal da alma", "Linhas de plastificação (estimativa)", fmax, rd);
    c.lines.push_back(fmtn("Faixa de alma fixa nas mesas: R_d = 8 (fy tw²/4) b/h /γa1 = %.1f kN (h = %.0f mm, b = n + h = %.0f mm, tw = %.1f mm)", rd / 1e3, h, width, in.tw));
    c.lines.push_back("Sem enrijecedores na face oposta. Se não atender, enrijeça a alma ou ligue na mesa.");
    out.push_back(std::move(c));
    return out;
}

std::vector<Check> checkColumnPanel(const ColumnPanelInput &in)
{
    std::vector<Check> out;
    if (const auto issues = Validation::validate(in); !issues.empty()) {
        return Validation::toUnverifiableChecks(issues, "NBR 8800:2024, 5.7.7 (entradas)");
    }
    const double h = std::max(in.d - 2.0 * (in.tf + in.radius), 1.0);
    const double tw = in.tw + in.doubler;
    const double ah = in.stiffenerSpacing > 0.0 ? in.stiffenerSpacing / h : 0.0;
    const double kv = (ah > 0.0 && ah <= 3.0) ? 5.0 + 5.0 / (ah * ah) : 5.34;
    const double lambda = h / tw;
    const double lambdaP = 1.10 * std::sqrt(kv * kModulusE / in.fy);
    const double lambdaR = 1.37 * std::sqrt(kv * kModulusE / in.fy);
    const double vpl = 0.60 * in.d * tw * in.fy;
    double vrd;
    if (lambda <= lambdaP) {
        vrd = vpl / in.gammaA1;
    } else if (lambda <= lambdaR) {
        vrd = lambdaP / lambda * vpl / in.gammaA1;
    } else {
        vrd = 1.24 * std::pow(lambdaP / lambda, 2.0) * vpl / in.gammaA1;
    }
    const double r = in.radius;
    const double ag = 2.0 * in.bf * in.tf + (in.d - 2.0 * in.tf) * in.tw + (4.0 - 3.14159265358979) * r * r;
    const double np = ag * in.fy;
    const double nsd = std::abs(in.axial);
    double frd = vrd;
    const bool reduced = nsd > 0.4 * np;
    if (reduced) {
        frd = vrd * std::max(1.4 - nsd / np, 0.0);
    }
    const bool fromNode = in.panelShear >= 0.0;
    const double fsd = fromNode ? in.panelShear : std::max(std::abs(in.beamForce) - std::abs(in.columnShear), 0.0);
    Check c = ratioN("Painel de alma do pilar (cisalhamento)", "NBR 8800:2024, 5.7.7.1", fsd, frd);
    if (fromNode) {
        c.lines.push_back(fmtn("F_Sd = %.1f kN: equilíbrio do nó com os esforços de extremidade das barras (forças nas mesas das vigas somadas algebricamente ao cortante dos pilares)", fsd / 1e3));
    } else {
        c.lines.push_back(fmtn("F_Sd = F_mesas - V_pilar = %.1f - %.1f = %.1f kN", std::abs(in.beamForce) / 1e3, std::abs(in.columnShear) / 1e3, fsd / 1e3));
    }
    c.lines.push_back(fmtn("V_Rd (5.4.3, Aw = dc tw = %.0f x %.1f mm): lambda = h/tw = %.1f; kv = %.2f; lambda_p = %.1f; lambda_r = %.1f; Vpl = %.1f kN -> V_Rd = %.1f kN",
                           in.d, tw, lambda, kv, lambdaP, lambdaR, vpl / 1e3, vrd / 1e3));
    c.lines.push_back(fmtn("N_Sd = %.1f kN %s 0,4 Np = %.1f kN (Np = Ag fy, Ag = %.0f mm2)%s", nsd / 1e3, reduced ? ">" : "<=", 0.4 * np / 1e3, ag, reduced ? ": F_Rd = V_Rd (1,4 - NSd/Np)" : ": F_Rd = V_Rd"));
    if (!fromNode && in.columnShear == 0.0) {
        c.lines.push_back("Cortante já atuante no pilar não informado (desprezado, a favor da segurança). Se não atender: chapas de reforço (5.7.7.2) ou enrijecedores diagonais (5.7.7.3).");
    }
    out.push_back(std::move(c));
    if (in.doubler > 0.0) {
        out.push_back(informationCheck("Reforço de alma: dimensões e solda a definir", "NBR 8800:2024, 5.7.7.2",
                                       {std::string(kIndicativeDoublerNote) + ".",
                                        "A espessura informada entra na resistencia do painel; altura, largura, lado(s) e solda da chapa nao sao dimensionados pelo programa."}));
    }
    return out;
}

} // namespace Structura::Design::Connections
