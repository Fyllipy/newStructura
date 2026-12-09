#include "plate_mesh.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace cbfem {

namespace {

/// Linhas da grade numa direcao: os limites dos blocos e os centros sao linhas obrigatorias.
std::vector<double> gridLines(double length, const std::vector<PlateHole> &holes, int axis, const PlateMeshSettings &s)
{
    const double eps = 1e-9 * length;
    std::vector<double> breaks {0.0, length};
    for (const auto &h : holes) {
        for (const double x : {h.center(axis) - h.halfBlock, h.center(axis), h.center(axis) + h.halfBlock}) {
            if (x > eps && x < length - eps) {
                breaks.push_back(x);
            }
        }
    }
    for (const auto &c : s.cutouts) {
        for (const double x : {c[axis], c[axis + 2]}) {
            if (x > eps && x < length - eps) {
                breaks.push_back(x);
            }
        }
    }
    for (const double x : axis == 1 ? s.linesY : s.linesX) {
        if (x > eps && x < length - eps) {
            breaks.push_back(x);
        }
    }
    std::sort(breaks.begin(), breaks.end());
    breaks.erase(std::unique(breaks.begin(), breaks.end(), [&](double a, double b) { return b - a <= eps; }), breaks.end());
    std::vector<double> lines {breaks.front()};
    for (std::size_t i = 1; i < breaks.size(); ++i) {
        const double a = breaks[i - 1], b = breaks[i], mid = 0.5 * (a + b);
        double target = s.elementSize;
        for (const auto &h : holes) {
            if (std::abs(mid - h.center(axis)) < h.halfBlock) {
                target = std::min(target, h.halfBlock / s.holeDivisions);
            }
        }
        const int n = std::max(1, static_cast<int>(std::ceil((b - a) / target - 1e-9)));
        for (int k = 1; k <= n; ++k) {
            lines.push_back(a + (b - a) * k / n);
        }
    }
    return lines;
}

} // namespace

PlateMesh meshPlate(double width, double height, const std::vector<PlateHole> &holes, const PlateMeshSettings &s)
{
    PlateMesh mesh;
    const double eps = 1e-9 * std::max(width, height);
    if (!(width > 0.0) || !(height > 0.0) || !(s.elementSize > 0.0) || s.holeDivisions < 1 || s.radialDivisions < 1) {
        mesh.error = "dimensoes ou parametros de malha invalidos";
        return mesh;
    }
    const double size[2] = {width, height};
    for (std::size_t i = 0; i < holes.size(); ++i) {
        const auto &h = holes[i];
        if (!(h.radius > 0.0) || !(h.halfBlock > h.radius)) {
            mesh.error = "furo com raio ou bloco invalido";
            return mesh;
        }
        for (int axis = 0; axis < 2; ++axis) {
            const double c = h.center(axis), low = c, high = size[axis] - c;
            const bool onEdge = std::abs(low) <= eps || std::abs(high) <= eps;
            if (low < -eps || high < -eps || (!onEdge && (low < h.halfBlock - eps || high < h.halfBlock - eps))) {
                mesh.error = "LIMITE DO METODO: bloco do furo atravessa a borda sem o centro sobre ela";
                return mesh;
            }
        }
        for (std::size_t j = 0; j < i; ++j) {
            const Eigen::Vector2d d = (h.center - holes[j].center).cwiseAbs();
            if (d.x() < h.halfBlock + holes[j].halfBlock - eps && d.y() < h.halfBlock + holes[j].halfBlock - eps) {
                mesh.error = "LIMITE DO METODO: blocos de furos sobrepostos";
                return mesh;
            }
        }
    }
    const std::vector<double> xs = gridLines(width, holes, 0, s), ys = gridLines(height, holes, 1, s);
    const int nx = static_cast<int>(xs.size()), ny = static_cast<int>(ys.size());
    std::map<std::pair<int, int>, int> index;
    const auto node = [&](int i, int j) {
        const auto key = std::make_pair(i, j);
        const auto found = index.find(key);
        if (found != index.end()) {
            return found->second;
        }
        const int n = static_cast<int>(mesh.nodes.size());
        mesh.nodes.emplace_back(xs[i], ys[j]);
        index[key] = n;
        return n;
    };
    const auto insideBlock = [&](double x, double y) {
        for (const auto &h : holes) {
            if (std::abs(x - h.center.x()) < h.halfBlock && std::abs(y - h.center.y()) < h.halfBlock) {
                return true;
            }
        }
        return false;
    };
    for (int j = 0; j + 1 < ny; ++j) {
        for (int i = 0; i + 1 < nx; ++i) {
            const double cx = 0.5 * (xs[i] + xs[i + 1]), cy = 0.5 * (ys[j] + ys[j + 1]);
            bool cut = false;
            for (const auto &c : s.cutouts) {
                cut = cut || (cx > c[0] && cx < c[2] && cy > c[1] && cy < c[3]);
            }
            if (!cut && !insideBlock(cx, cy)) {
                mesh.quads.push_back({node(i, j), node(i + 1, j), node(i + 1, j + 1), node(i, j + 1)});
            }
        }
    }
    for (const auto &h : holes) {
        const double x0 = std::max(0.0, h.center.x() - h.halfBlock), x1 = std::min(width, h.center.x() + h.halfBlock);
        const double y0 = std::max(0.0, h.center.y() - h.halfBlock), y1 = std::min(height, h.center.y() + h.halfBlock);
        // lados do bloco que existem: os cortados pela borda da chapa ficam de fora
        const bool left = h.center.x() - h.halfBlock > -eps, right = h.center.x() + h.halfBlock < width + eps;
        const bool bottom = h.center.y() - h.halfBlock > -eps, top = h.center.y() + h.halfBlock < height + eps;
        std::vector<std::pair<double, std::pair<int, int>>> perimeter;   // (angulo, indices da grade)
        for (int j = 0; j < ny; ++j) {
            for (int i = 0; i < nx; ++i) {
                const bool inX = xs[i] >= x0 - eps && xs[i] <= x1 + eps, inY = ys[j] >= y0 - eps && ys[j] <= y1 + eps;
                const bool onSide = (inY && ((left && std::abs(xs[i] - x0) <= eps) || (right && std::abs(xs[i] - x1) <= eps)))
                    || (inX && ((bottom && std::abs(ys[j] - y0) <= eps) || (top && std::abs(ys[j] - y1) <= eps)));
                if (onSide) {
                    perimeter.push_back({std::atan2(ys[j] - h.center.y(), xs[i] - h.center.x()), {i, j}});
                }
            }
        }
        std::sort(perimeter.begin(), perimeter.end());
        const bool closed = left && right && bottom && top;
        if (!closed) {
            // comeca depois da maior lacuna angular, que e a borda da chapa
            const double turn = 2.0 * std::acos(-1.0);
            std::size_t start = 0;
            double largest = perimeter.front().first + turn - perimeter.back().first;
            for (std::size_t k = 1; k < perimeter.size(); ++k) {
                if (perimeter[k].first - perimeter[k - 1].first > largest + 1e-12) {
                    largest = perimeter[k].first - perimeter[k - 1].first;
                    start = k;
                }
            }
            std::rotate(perimeter.begin(), perimeter.begin() + start, perimeter.end());
        }
        std::vector<std::vector<int>> rays;
        std::vector<int> ring;
        for (const auto &[angle, ij] : perimeter) {
            const int outer = node(ij.first, ij.second);
            const Eigen::Vector2d to = mesh.nodes[outer] - h.center;
            const Eigen::Vector2d inner = h.center + h.radius * to.normalized();
            std::vector<int> ray;
            for (int k = 0; k < s.radialDivisions; ++k) {
                ray.push_back(static_cast<int>(mesh.nodes.size()));
                const double t = static_cast<double>(k) / s.radialDivisions;
                mesh.nodes.push_back(inner + t * (h.center + to - inner));
            }
            ray.push_back(outer);
            ring.push_back(ray.front());
            rays.push_back(std::move(ray));
        }
        const std::size_t segments = closed ? rays.size() : rays.size() - 1;
        for (std::size_t j = 0; j < segments; ++j) {
            const auto &a = rays[j], &b = rays[(j + 1) % rays.size()];
            for (int k = 0; k < s.radialDivisions; ++k) {
                mesh.quads.push_back({a[k], a[k + 1], b[k + 1], b[k]});
            }
        }
        mesh.holeRings.push_back(std::move(ring));
    }
    return mesh;
}

} // namespace cbfem
