#include "strain_measure.h"

#include <algorithm>
#include <cmath>

namespace cbfem {

void StrainField::add(const ShellElement *shell, const std::array<fem::Vec3, 4> &x, int region)
{
    const double g = 0.57735026918962576451;
    const int index = static_cast<int>(m_shells.size());
    m_shells.push_back(shell);
    int point = 0;
    // mesma ordem dos pontos de Gauss de shellEpEvaluate: r por fora, s por dentro
    for (const double r : {-g, g}) {
        for (const double s : {-g, g}) {
            const double N[4] = {0.25 * (1 - r) * (1 - s), 0.25 * (1 + r) * (1 - s), 0.25 * (1 + r) * (1 + s), 0.25 * (1 - r) * (1 + s)};
            const double dr[4] = {-0.25 * (1 - s), 0.25 * (1 - s), 0.25 * (1 + s), -0.25 * (1 + s)};
            const double ds[4] = {-0.25 * (1 - r), -0.25 * (1 + r), 0.25 * (1 + r), 0.25 * (1 - r)};
            fem::Vec3 position = fem::Vec3::Zero(), tr = fem::Vec3::Zero(), ts = fem::Vec3::Zero();
            for (int i = 0; i < 4; ++i) {
                position += N[i] * x[i];
                tr += dr[i] * x[i];
                ts += ds[i] * x[i];
            }
            m_samples.push_back({position, tr.cross(ts).norm(), index, point++, region, false, {}});
        }
    }
}

void StrainField::prepare(double radius, const std::function<bool(const fem::Vec3 &)> &excluded)
{
    for (Sample &s : m_samples) {
        s.excluded = excluded && excluded(s.position);
        s.neighbours.clear();
    }
    // varredura ordenada em x para nao comparar todos com todos
    std::vector<int> order(m_samples.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        order[i] = static_cast<int>(i);
    }
    std::sort(order.begin(), order.end(), [&](int a, int b) { return m_samples[a].position.x() < m_samples[b].position.x(); });
    for (std::size_t i = 0; i < order.size(); ++i) {
        Sample &a = m_samples[order[i]];
        if (a.excluded) {
            continue;
        }
        a.neighbours.push_back(order[i]);
        for (std::size_t j = i + 1; j < order.size(); ++j) {
            Sample &b = m_samples[order[j]];
            if (b.position.x() - a.position.x() > radius) {
                break;
            }
            if (!b.excluded && b.region == a.region && (b.position - a.position).norm() <= radius) {
                a.neighbours.push_back(order[j]);
                b.neighbours.push_back(order[i]);
            }
        }
    }
}

double StrainField::value(const Sample &sample, int layer) const
{
    const ShellElement &shell = *m_shells[sample.shell];
    return shell.state().points[static_cast<std::size_t>(sample.point * shell.section().layers + layer)].equivalentPlasticStrain;
}

double StrainField::pointPeak() const
{
    double peak = 0.0;
    for (const Sample &s : m_samples) {
        for (int l = 0; l < m_shells[s.shell]->section().layers; ++l) {
            peak = std::max(peak, value(s, l));
        }
    }
    return peak;
}

double StrainField::nonlocalPeak() const
{
    double peak = 0.0;
    for (const Sample &s : m_samples) {
        if (s.excluded) {
            continue;
        }
        for (int l = 0; l < m_shells[s.shell]->section().layers; ++l) {
            double sum = 0.0, area = 0.0;
            for (const int n : s.neighbours) {
                sum += m_samples[n].area * value(m_samples[n], l);
                area += m_samples[n].area;
            }
            peak = std::max(peak, sum / area);
        }
    }
    return peak;
}

double StrainField::elementAveragePeak() const
{
    double peak = 0.0, sum = 0.0, area = 0.0;
    std::vector<double> points, weights;
    for (std::size_t i = 0; i < m_samples.size(); ++i) {
        const Sample &s = m_samples[i];
        const ShellEpSection &section = m_shells[s.shell]->section();
        thicknessRule(section.rule, section.layers, points, weights);
        double through = 0.0;
        for (int l = 0; l < section.layers; ++l) {
            through += 0.5 * weights[l] * value(s, l);   // pesos somam 2
        }
        sum += s.area * through;
        area += s.area;
        if (s.point == 3) {
            peak = std::max(peak, sum / area);
            sum = area = 0.0;
        }
    }
    return peak;
}

} // namespace cbfem
