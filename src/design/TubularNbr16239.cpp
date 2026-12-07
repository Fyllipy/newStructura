#include "design/TubularNbr16239.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Structura::Design::TubularNbr16239 {

namespace {
constexpr double kPi = 3.14159265358979323846;
double rad(double deg) { return deg * kPi / 180.0; }
std::string fmt(const char *f, double a, double b = 0.0)
{
    char buf[256];
    std::snprintf(buf, sizeof buf, f, a, b);
    return buf;
}
} // namespace

Result chsJoint(const Input &in)
{
    Result r;
    const bool isK = in.kind == Input::K;
    if (in.d0 <= 0 || in.t0 <= 0 || in.fy0 <= 0 || in.d1 <= 0 || in.t1 <= 0 || in.gammaA1 <= 0 || (isK && (in.d2 <= 0 || in.t2 <= 0))) {
        r.limit = "LIMITE DO MÉTODO: dados ausentes";
        return r;
    }
    std::vector<std::string> out;   // 6.2.1
    auto check = [&](double d, double t) {
        if (d / in.d0 < 0.2 || d / in.d0 > 1.0) {
            out.push_back(fmt("d_i/d0 = %.3f fora de 0,2 a 1,0 (NBR 16239, 6.2.1 a))", d / in.d0));
        }
        if (d / t < 10.0 || d / t > 50.0) {
            out.push_back(fmt("d_i/t_i = %.1f fora de 10 a 50 (NBR 16239, 6.2.1 d))", d / t));
        }
    };
    check(in.d1, in.t1);
    if (isK) {
        check(in.d2, in.t2);
    }
    const double slend = in.d0 / in.t0;
    const double top = in.kind == Input::X ? 40.0 : 50.0;
    if (slend < 10.0 || slend > top) {
        out.push_back(fmt("d0/t0 = %.1f fora de 10 a %.0f (NBR 16239, 6.2.1 b) e c))", slend, top));
    }
    if (!out.empty()) {
        r.limit = "LIMITE DO MÉTODO: " + out.front();
        return r;
    }
    r.valid = true;
    r.beta = (isK ? in.d1 : in.d1) / in.d0;
    r.gamma = in.d0 / (2.0 * in.t0);
    const double np = in.sigma0pSd / in.fy0;
    r.kp = np < 0.0 ? 1.0 + 0.3 * np - 0.3 * np * np : 1.0;
    const double s1 = std::sin(rad(in.theta1));
    const double common = r.kp * in.fy0 * in.t0 * in.t0 / s1;
    if (in.kind == Input::TY) {
        r.modeA1 = std::pow(r.gamma, 0.2) * common * (3.08 + 15.62 * r.beta * r.beta) / in.gammaA1;
    } else if (in.kind == Input::X) {
        r.modeA1 = common * 5.72 / (1.0 - 0.81 * r.beta) / in.gammaA1;
    } else {
        const double arg = in.overlap > 0.0 ? (-0.5 * in.overlap / in.t0 - 1.33) : (0.5 * in.gap / in.t0 - 1.33);
        r.kg = std::pow(r.gamma, 0.2) * (1.0 + 0.024 * std::pow(r.gamma, 1.2) / (1.0 + std::exp(arg)));
        r.modeA1 = r.kg * common * (1.98 + 11.22 * in.d1 / in.d0) / in.gammaA1;
        r.modeA2 = s1 / std::sin(rad(in.theta2)) * r.modeA1;
    }
    auto punching = [&](double d, double theta) {
        if (d > in.d0 - 2.0 * in.t0) {
            return 0.0;
        }
        const double s = std::sin(rad(theta));
        return 0.66 * in.fy0 * in.t0 * kPi * d * (1.0 + s) / (2.0 * s * s) / in.gammaA1;
    };
    r.modeD1 = punching(in.d1, in.theta1);
    r.n1Rd = r.modeD1 > 0.0 ? std::min(r.modeA1, r.modeD1) : r.modeA1;
    if (isK) {
        r.modeD2 = punching(in.d2, in.theta2);
        r.n2Rd = r.modeD2 > 0.0 ? std::min(r.modeA2, r.modeD2) : r.modeA2;
    }
    r.lines.push_back(fmt("NBR 16239, Tabela 2: beta %.3f; gamma %.2f", r.beta, r.gamma));
    r.lines.push_back(fmt("kp %.4f; kg %.4f", r.kp, r.kg));
    r.lines.push_back(fmt("modo A: N1,Rd %.0f N", r.modeA1));
    r.lines.push_back(fmt("modo D (puncionamento): N1,Rd %.0f N", r.modeD1));
    return r;
}

} // namespace Structura::Design::TubularNbr16239
