#include "design/TubularEn.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Structura::Design::TubularEn {

namespace {
constexpr double kPi = 3.14159265358979323846;
std::string fmt(const char *f, double a = 0, double b = 0, double c = 0)
{
    char buf[256];
    std::snprintf(buf, sizeof buf, f, a, b, c);
    return buf;
}
double rad(double deg) { return deg * kPi / 180.0; }
} // namespace

ChsJointResult chsJoint(const ChsJointInput &in)
{
    ChsJointResult r;
    const bool isK = in.kind == ChsJointInput::KGap;
    std::string note;   // com bypassRange: so registra o motivo e segue (comparacao entre metodos; NAO e uso do produto)
    auto outside = [&](const std::string &why) {
        r.valid = false;
        r.limit = "LIMITE DO MÉTODO: " + why;
        return r;
    };
    auto reject = [&](const std::string &why) {
        if (in.bypassRange) {
            if (note.empty()) note = why;
            return false;
        }
        return true;
    };
    if (in.d0 <= 0 || in.t0 <= 0 || in.fy0 <= 0 || in.d1 <= 0 || in.t1 <= 0 || (isK && (in.d2 <= 0 || in.t2 <= 0))) {
        return outside("dados do banzo ou das diagonais ausentes");
    }
    // Tabela 7.1
    r.beta1 = in.d1 / in.d0;
    r.gamma = in.d0 / (2.0 * in.t0);
    if (r.beta1 < 0.2 || r.beta1 > 1.0 || (isK && (in.d2 / in.d0 < 0.2 || in.d2 / in.d0 > 1.0))) {
        if (!reject("d_i/d0 fora de 0,2 a 1,0 (EN 1993-1-8, Tabela 7.1)")) {} else return outside("d_i/d0 fora de 0,2 a 1,0 (EN 1993-1-8, Tabela 7.1)");
    }
    if (in.d0 / in.t0 < 10.0 || in.d0 / in.t0 > 50.0) {
        if (!reject(fmt("d0/t0 = %.1f fora de 10 a 50 (EN 1993-1-8, Tabela 7.1)", in.d0 / in.t0))) {} else return outside(fmt("d0/t0 = %.1f fora de 10 a 50 (EN 1993-1-8, Tabela 7.1)", in.d0 / in.t0));
    }
    if (in.d1 / in.t1 > 50.0 || (isK && in.d2 / in.t2 > 50.0)) {
        if (!reject("d_i/t_i > 50 (EN 1993-1-8, Tabela 7.1); a classe 1 ou 2 das diagonais comprimidas NÃO é verificada aqui")) {} else return outside("d_i/t_i > 50 (EN 1993-1-8, Tabela 7.1); a classe 1 ou 2 das diagonais comprimidas NÃO é verificada aqui");
    }
    if (in.theta1 < 5.0 || (isK && in.theta2 < 5.0)) {
        return outside("ângulo da diagonal inválido");
    }
    if (isK && in.gap < in.t1 + in.t2) {
        if (!reject(fmt("afastamento g = %.1f < t1 + t2 = %.1f (EN 1993-1-8, Tabela 7.1)", in.gap, in.t1 + in.t2))) {} else return outside(fmt("afastamento g = %.1f < t1 + t2 = %.1f (EN 1993-1-8, Tabela 7.1)", in.gap, in.t1 + in.t2));
    }
    r.valid = true;
    if (!note.empty()) r.limit = "FORA DA TABELA 7.1 (só comparação): " + note;

    // kp (Tabela 7.2): np > 0 compressao: kp = 1 - 0,3 np (1 + np) <= 1; tracao: 1,0
    const double np = in.sigmaP / in.fy0;
    r.kp = np > 0.0 ? std::min(1.0, 1.0 - 0.3 * np * (1.0 + np)) : 1.0;
    const double s1 = std::sin(rad(in.theta1)), s2 = isK ? std::sin(rad(in.theta2)) : 1.0;
    const double base = r.kp * in.fy0 * in.t0 * in.t0;
    if (in.kind == ChsJointInput::TY) {
        r.chordFace1 = std::pow(r.gamma, 0.2) * base / s1 * (2.8 + 14.2 * r.beta1 * r.beta1) / in.gammaM5;
        r.lines.push_back("T/Y: N1,Rd = gamma^0,2 kp fy0 t0^2 (2,8 + 14,2 beta^2) / (sin theta1 gammaM5) (Tabela 7.2)");
    } else if (in.kind == ChsJointInput::X) {
        r.chordFace1 = base / s1 * 5.2 / (1.0 - 0.81 * r.beta1) / in.gammaM5;
        r.lines.push_back("X: N1,Rd = kp fy0 t0^2 5,2 / ((1 - 0,81 beta) sin theta1 gammaM5) (Tabela 7.2)");
    } else {
        r.kg = std::pow(r.gamma, 0.2) * (1.0 + 0.024 * std::pow(r.gamma, 1.2) / (1.0 + std::exp(0.5 * in.gap / in.t0 - 1.33)));
        r.chordFace1 = r.kg * base / s1 * (1.8 + 10.2 * in.d1 / in.d0) / in.gammaM5;
        r.chordFace2 = s1 / s2 * r.chordFace1;
        r.lines.push_back("K/N com afastamento: N1,Rd = kg kp fy0 t0^2 (1,8 + 10,2 d1/d0) / (sin theta1 gammaM5); N2,Rd = sin theta1/sin theta2 N1,Rd (Tabela 7.2)");
        r.lines.push_back(fmt("kg = gamma^0,2 [1 + 0,024 gamma^1,2 / (1 + exp(0,5 g/t0 - 1,33))] = %.3f", r.kg));
    }
    r.lines.push_back(fmt("gamma = d0/(2 t0) = %.2f; beta = %.3f; np = %.3f; kp = %.3f", r.gamma, r.beta1, np));
    // puncionamento (d_i <= d0 - 2 t0): fy0/raiz(3) t0 pi d_i (1 + sin theta_i)/(2 sin^2 theta_i) / gammaM5
    auto punch = [&](double d, double s) { return in.fy0 / std::sqrt(3.0) * in.t0 * kPi * d * (1.0 + s) / (2.0 * s * s) / in.gammaM5; };
    if (in.d1 <= in.d0 - 2.0 * in.t0) {
        r.punching1 = punch(in.d1, s1);
    }
    if (isK && in.d2 <= in.d0 - 2.0 * in.t0) {
        r.punching2 = punch(in.d2, s2);
    }
    r.n1Rd = r.punching1 > 0.0 ? std::min(r.chordFace1, r.punching1) : r.chordFace1;
    r.n2Rd = isK ? (r.punching2 > 0.0 ? std::min(r.chordFace2, r.punching2) : r.chordFace2) : 0.0;
    return r;
}


// ---- prEN 1993-1-8:2020, cap. 9 (FMM), como o CBFEM book 7.1.1 o transcreve (eq. 7.1.1 a 7.1.5; Tabela 7.1.2) --------------------------------------------------
Fmm2020Result chsFmm2020(const Fmm2020Input &in)
{
    Fmm2020Result r;
    const bool isK = in.kind == ChsJointInput::KGap;
    if (in.d0 <= 0 || in.t0 <= 0 || in.fy0 <= 0 || in.d1 <= 0 || in.t1 <= 0 || (isK && (in.d2 <= 0 || in.t2 <= 0))) {
        r.limit = "LIMITE DO MÉTODO: dados ausentes";
        return r;
    }
    std::vector<std::string> out;   // Tabela 7.1.2
    const double beta = isK ? 0.5 * (in.d1 + in.d2) / in.d0 : in.d1 / in.d0;
    if (beta < 0.2 || beta > 1.0) out.push_back("d_i/d0 fora de 0,2 a 1,0");
    if (in.theta1 < 30.0 || (isK && in.theta2 < 30.0)) out.push_back("theta_i < 30 graus");
    if (in.eccentricity / in.d0 < -0.55 || in.eccentricity / in.d0 > 0.25) out.push_back("e/d0 fora de -0,55 a 0,25");
    if (isK && in.gap < in.t1 + in.t2) out.push_back("g < t1 + t2");
    if (in.fy1 > in.fy0 || (isK && in.fy2 > in.fy0)) out.push_back("fy,i > fy0");
    if (in.t1 > in.t0 || (isK && in.t2 > in.t0)) out.push_back("t_i > t0");
    const double slend = in.d0 / in.t0;
    if (slend < 10.0 || slend > (in.kind == ChsJointInput::X ? 40.0 : 50.0)) out.push_back("d0/t0 fora de 10 a 50 (X: 40)");
    if (in.d1 / in.t1 > 50.0 || (isK && in.d2 / in.t2 > 50.0)) out.push_back("d_i/t_i > 50");
    for (const auto &w : out) r.limit += (r.limit.empty() ? "" : "; ") + w;
    if (!out.empty() && !in.bypassRange) {
        r.limit = "LIMITE DO MÉTODO: fora da Tabela 7.1.2 da prEN 1993-1-8:2020 (" + r.limit + ")";
        return r;
    }
    if (!out.empty()) r.limit = "FORA DA TABELA 7.1.2 (só comparação): " + r.limit;
    r.valid = true;
    const double gam = in.d0 / (2.0 * in.t0);
    const double s1 = std::sin(rad(in.theta1));
    const double base = in.cf * in.fy0 * in.t0 * in.t0 / s1;
    if (in.kind == ChsJointInput::TY) {
        r.plastification = base * (2.6 + 17.7 * beta * beta) * std::pow(gam, 0.2) * in.qf / in.gammaM5;
    } else if (in.kind == ChsJointInput::X) {
        r.plastification = base * ((2.6 + 2.6 * beta) / (1.0 - 0.7 * beta)) * std::pow(gam, 0.15) * in.qf / in.gammaM5;
    } else {
        r.plastification = base * (1.65 + 13.2 * std::pow(beta, 1.6)) * std::pow(gam, 0.3) * (1.0 + 1.0 / (1.2 + std::pow(in.gap / in.t0, 0.8))) * in.qf / in.gammaM5;
    }
    if (in.d1 <= in.d0 - 2.0 * in.t0) {
        r.punching = in.cf * in.fy0 / std::sqrt(3.0) * in.t0 * kPi * in.d1 * (1.0 + s1) / (2.0 * s1 * s1) / in.gammaM5;
    }
    r.nRd = r.punching > 0.0 ? std::min(r.plastification, r.punching) : r.plastification;
    if (in.kind == ChsJointInput::X && std::cos(rad(in.theta1)) > beta) {
        const double a0 = kPi / 4.0 * (in.d0 * in.d0 - (in.d0 - 2.0 * in.t0) * (in.d0 - 2.0 * in.t0));
        r.chordShear = in.fy0 / std::sqrt(3.0) * (2.0 / kPi) * a0 / s1 / in.gammaM5;   // eq. 7.1.5
        r.nRd = std::min(r.nRd, r.chordShear);
    }
    return r;
}

} // namespace Structura::Design::TubularEn
