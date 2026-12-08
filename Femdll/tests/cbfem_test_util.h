// Auxiliares dos testes do cbfem. "[ok]/[FALHA]" sao criterios de aprovacao; "[medida]" e numero registrado, sem criterio.
#pragma once

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace testutil {

inline int failures = 0;

inline void check(bool ok, const std::string &what, double value = 0.0, double expected = 0.0)
{
    std::printf("%s  %s  (obtido %.8g, esperado %.8g)\n", ok ? "[ok]   " : "[FALHA]", what.c_str(), value, expected);
    if (!ok) {
        ++failures;
    }
}

inline void near(double value, double expected, double relTol, const std::string &what)
{
    const double err = std::abs(value - expected) / std::max(std::abs(expected), 1e-30);
    check(err <= relTol, what + " [erro " + std::to_string(100.0 * err) + " %]", value, expected);
}

inline void below(double value, double limit, const std::string &what)
{
    check(value <= limit, what, value, limit);
}

inline void measure(const std::string &what, double value)
{
    std::printf("[medida] %s = %.8g\n", what.c_str(), value);
}

/// Sem argumento roda todos os grupos; com um nome, so aquele.
inline int runGroups(const std::vector<std::pair<const char *, void (*)()>> &groups, int argc, char **argv)
{
    bool found = argc <= 1;
    for (const auto &[name, run] : groups) {
        if (argc > 1 && std::strcmp(argv[1], name) != 0) {
            continue;
        }
        found = true;
        const auto begin = std::chrono::steady_clock::now();
        run();
        std::printf("[tempo]  grupo %s: %.1f s\n", name, std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count());
        std::fflush(stdout);
    }
    if (!found) {
        std::printf("[FALHA]  grupo desconhecido\n");
        ++failures;
    }
    std::printf("\n%d falha(s)\n", failures);
    return failures ? 1 : 0;
}

} // namespace testutil
