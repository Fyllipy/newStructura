#include "unstructured_mesh.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <utility>

namespace cbfem {

namespace {

constexpr double kPi = 3.14159265358979323846;

double orient2d(const Eigen::Vector2d &a, const Eigen::Vector2d &b, const Eigen::Vector2d &c)
{
    return (b.x() - a.x()) * (c.y() - a.y()) - (b.y() - a.y()) * (c.x() - a.x());
}

double polygonSignedArea(const std::vector<Eigen::Vector2d> &poly)
{
    double a = 0.0;
    for (std::size_t i = 0; i < poly.size(); ++i) {
        const auto &p = poly[i];
        const auto &q = poly[(i + 1) % poly.size()];
        a += p.x() * q.y() - q.x() * p.y();
    }
    return 0.5 * a;
}

bool pointInPolygon(const Eigen::Vector2d &p, const std::vector<Eigen::Vector2d> &poly)
{
    bool inside = false;
    const std::size_t n = poly.size();
    for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
        const Eigen::Vector2d &a = poly[i], &b = poly[j];
        if (((a.y() > p.y()) != (b.y() > p.y()))
            && (p.x() < (b.x() - a.x()) * (p.y() - a.y()) / (b.y() - a.y()) + a.x())) {
            inside = !inside;
        }
    }
    return inside;
}

double pointToSegmentDist(const Eigen::Vector2d &p, const Eigen::Vector2d &a, const Eigen::Vector2d &b)
{
    const Eigen::Vector2d ab = b - a;
    const double len2 = ab.squaredNorm();
    if (len2 <= 1e-24) {
        return (p - a).norm();
    }
    const double t = std::clamp((p - a).dot(ab) / len2, 0.0, 1.0);
    return (p - (a + t * ab)).norm();
}

bool segmentsProperlyIntersect(const Eigen::Vector2d &a, const Eigen::Vector2d &b,
                               const Eigen::Vector2d &c, const Eigen::Vector2d &d)
{
    const double o1 = orient2d(a, b, c);
    const double o2 = orient2d(a, b, d);
    const double o3 = orient2d(c, d, a);
    const double o4 = orient2d(c, d, b);
    const double eps = 1e-9;
    return ((o1 > eps && o2 < -eps) || (o1 < -eps && o2 > eps))
        && ((o3 > eps && o4 < -eps) || (o3 < -eps && o4 > eps));
}

bool inCircumcircle(const Eigen::Vector2d &a, const Eigen::Vector2d &b, const Eigen::Vector2d &c, const Eigen::Vector2d &p)
{
    const double ax = a.x() - p.x(), ay = a.y() - p.y();
    const double bx = b.x() - p.x(), by = b.y() - p.y();
    const double cx = c.x() - p.x(), cy = c.y() - p.y();
    const double a2 = ax * ax + ay * ay;
    const double b2 = bx * bx + by * by;
    const double c2 = cx * cx + cy * cy;
    const double det = a2 * (bx * cy - cx * by) - b2 * (ax * cy - cx * ay) + c2 * (ax * by - bx * ay);
    const double scale = std::max({a2, b2, c2, 1.0});
    const double eps = 1e-10 * scale * scale;
    return orient2d(a, b, c) > 0.0 ? det > eps : det < -eps;
}

std::pair<int, int> edgeKey(int a, int b)
{
    return a < b ? std::pair {a, b} : std::pair {b, a};
}

/// Ear-clipping triangulation of a simple CCW polygon of vertex indices into `pts`.
std::vector<std::array<int, 3>> earClipPolygon(const std::vector<int> &poly, const std::vector<Eigen::Vector2d> &pts)
{
    std::vector<std::array<int, 3>> tris;
    std::vector<int> v = poly;
    if (v.size() < 3) {
        return tris;
    }
    double area = 0.0;
    for (std::size_t i = 0; i < v.size(); ++i) {
        const auto &p = pts[static_cast<std::size_t>(v[i])];
        const auto &q = pts[static_cast<std::size_t>(v[(i + 1) % v.size()])];
        area += p.x() * q.y() - q.x() * p.y();
    }
    if (area < 0.0) {
        std::reverse(v.begin(), v.end());
    }
    const std::size_t maxSteps = v.size();
    for (std::size_t step = 0; v.size() > 3 && step < maxSteps; ++step) {
        bool clipped = false;
        const std::size_t n = v.size();
        for (std::size_t i = 0; i < n; ++i) {
            const int prev = v[(i + n - 1) % n];
            const int curr = v[i];
            const int next = v[(i + 1) % n];
            const Eigen::Vector2d &a = pts[static_cast<std::size_t>(prev)];
            const Eigen::Vector2d &b = pts[static_cast<std::size_t>(curr)];
            const Eigen::Vector2d &c = pts[static_cast<std::size_t>(next)];
            if (orient2d(a, b, c) <= 1e-11) {
                continue;
            }
            bool containsOther = false;
            for (std::size_t k = 0; k < n; ++k) {
                const int w = v[k];
                if (w == prev || w == curr || w == next) {
                    continue;
                }
                const Eigen::Vector2d &p = pts[static_cast<std::size_t>(w)];
                if (orient2d(a, b, p) >= -1e-11 && orient2d(b, c, p) >= -1e-11 && orient2d(c, a, p) >= -1e-11) {
                    containsOther = true;
                    break;
                }
            }
            if (!containsOther) {
                tris.push_back({prev, curr, next});
                v.erase(v.begin() + static_cast<std::ptrdiff_t>(i));
                clipped = true;
                break;
            }
        }
        if (!clipped) {
            // fallback: clip best positive-area ear
            std::size_t best = 0;
            double bestArea = -1e300;
            for (std::size_t i = 0; i < n; ++i) {
                const double a2 = orient2d(pts[static_cast<std::size_t>(v[(i + n - 1) % n])],
                                           pts[static_cast<std::size_t>(v[i])],
                                           pts[static_cast<std::size_t>(v[(i + 1) % n])]);
                if (a2 > bestArea) {
                    bestArea = a2;
                    best = i;
                }
            }
            tris.push_back({v[(best + n - 1) % n], v[best], v[(best + 1) % n]});
            v.erase(v.begin() + static_cast<std::ptrdiff_t>(best));
        }
    }
    if (v.size() == 3) {
        if (orient2d(pts[static_cast<std::size_t>(v[0])], pts[static_cast<std::size_t>(v[1])], pts[static_cast<std::size_t>(v[2])]) < 0.0) {
            std::swap(v[1], v[2]);
        }
        tris.push_back({v[0], v[1], v[2]});
    }
    return tris;
}

/// Verdadeiro se o quadrilatero CCW e estritamente convexo (Jacobiano positivo nos 4 cantos, sem corte heuristico de angulo).
bool isValidConvexQuad(const Eigen::Vector2d &p0, const Eigen::Vector2d &p1, const Eigen::Vector2d &p2, const Eigen::Vector2d &p3)
{
    const Eigen::Vector2d p[4] = {p0, p1, p2, p3};
    for (int i = 0; i < 4; ++i) {
        const Eigen::Vector2d e1 = p[(i + 1) % 4] - p[i];
        const Eigen::Vector2d e2 = p[(i + 3) % 4] - p[i];
        const double l1 = e1.norm(), l2 = e2.norm();
        if (!(l1 > 1e-12) || !(l2 > 1e-12)) {
            return false;
        }
        const double cr = e1.x() * e2.y() - e1.y() * e2.x();
        if (!(cr > 1e-12 * l1 * l2)) {
            return false;
        }
    }
    return true;
}

/// Qualidade angular minima de um quadrilatero CCW (em radianos); retorna -1 se nao for estritamente convexo.
double quadMinAngle(const Eigen::Vector2d &p0, const Eigen::Vector2d &p1, const Eigen::Vector2d &p2, const Eigen::Vector2d &p3)
{
    const Eigen::Vector2d p[4] = {p0, p1, p2, p3};
    double minAng = kPi;
    for (int i = 0; i < 4; ++i) {
        const Eigen::Vector2d &prev = p[(i + 3) % 4];
        const Eigen::Vector2d &curr = p[i];
        const Eigen::Vector2d &next = p[(i + 1) % 4];
        const Eigen::Vector2d e1 = next - curr;
        const Eigen::Vector2d e2 = prev - curr;
        const double cr = e1.x() * e2.y() - e1.y() * e2.x();
        const double l1 = e1.norm(), l2 = e2.norm();
        if (!(cr > 1e-9 * l1 * l2) || !(l1 > 1e-12) || !(l2 > 1e-12)) {
            return -1.0;
        }
        const double cosA = std::clamp(e1.dot(e2) / (l1 * l2), -1.0, 1.0);
        const double ang = std::acos(cosA);
        if (ang > 2.65) {   // > ~152 graus: evita quad degenerado
            return -1.0;
        }
        minAng = std::min(minAng, ang);
    }
    return minAng;
}

} // namespace

PlateMesh meshUnstructuredPlate(const std::vector<Eigen::Vector2d> &outerIn,
                                const std::vector<std::vector<Eigen::Vector2d>> &cutoutsIn,
                                const std::vector<UnstructuredHole> &holes,
                                const UnstructuredMeshSettings &settings)
{
    PlateMesh out;
    if (outerIn.size() < 3 || !(settings.elementSize > 0.0)) {
        out.error = "geometria invalida para o malhador nao estruturado";
        return out;
    }

    std::vector<Eigen::Vector2d> outer = outerIn;
    if (polygonSignedArea(outer) < 0.0) {
        std::reverse(outer.begin(), outer.end());
    }
    if (polygonSignedArea(outer) <= 1e-9) {
        out.error = "contorno externo sem area";
        return out;
    }

    std::vector<std::vector<Eigen::Vector2d>> cutouts;
    for (auto c : cutoutsIn) {
        if (c.size() < 3 || std::abs(polygonSignedArea(c)) <= 1e-9) {
            continue;
        }
        if (polygonSignedArea(c) > 0.0) {
            std::reverse(c.begin(), c.end());   // recortes internos em sentido horario
        }
        cutouts.push_back(std::move(c));
    }

    // Como faremos uma subdivisao conforme (1->3 triangulos, 1->4 quads), amostramos a malha base em ~1,8 * h
    const double targetH = settings.elementSize;
    const double coarseH = 1.8 * targetH;

    std::vector<Eigen::Vector2d> pts;
    std::vector<std::pair<int, int>> constrainedEdges;
    std::map<std::pair<int, int>, int> edgeHoleIndex;   // >= 0 se a aresta pertence ao contorno de um furo circular

    const auto addPoint = [&](const Eigen::Vector2d &p) {
        for (std::size_t i = 0; i < pts.size(); ++i) {
            if ((pts[i] - p).norm() < 1e-7) {
                return static_cast<int>(i);
            }
        }
        pts.push_back(p);
        return static_cast<int>(pts.size() - 1);
    };

    const auto sampleLoop = [&](const std::vector<Eigen::Vector2d> &poly) {
        std::vector<int> loopIdx;
        for (std::size_t i = 0; i < poly.size(); ++i) {
            const Eigen::Vector2d &a = poly[i];
            const Eigen::Vector2d &b = poly[(i + 1) % poly.size()];
            const double len = (b - a).norm();
            const int divs = std::max(1, static_cast<int>(std::round(len / coarseH)));
            for (int k = 0; k < divs; ++k) {
                const double t = static_cast<double>(k) / static_cast<double>(divs);
                loopIdx.push_back(addPoint((1.0 - t) * a + t * b));
            }
        }
        for (std::size_t i = 0; i < loopIdx.size(); ++i) {
            const int u = loopIdx[i], v = loopIdx[(i + 1) % loopIdx.size()];
            if (u != v) {
                constrainedEdges.emplace_back(u, v);
            }
        }
    };

    sampleLoop(outer);
    for (const auto &c : cutouts) {
        sampleLoop(c);
    }

    // Furos circulares: M segmentos na malha base -> 2*M nos exatos no circulo apos a subdivisao conforme
    const int holeSegsBase = std::max(4, 2 * settings.holeDivisions);
    for (std::size_t hi = 0; hi < holes.size(); ++hi) {
        const auto &h = holes[hi];
        if (!(h.radius > 0.0)) {
            continue;
        }
        // valida se o centro do furo esta dentro do dominio (permitindo furo sobre borda de simetria)
        std::vector<int> ring;
        for (int k = 0; k < holeSegsBase; ++k) {
            const double ang = -2.0 * kPi * static_cast<double>(k) / static_cast<double>(holeSegsBase);
            const Eigen::Vector2d p = h.center + h.radius * Eigen::Vector2d(std::cos(ang), std::sin(ang));
            if (pointInPolygon(p, outer)
                || std::any_of(outer.begin(), outer.end(), [&](const Eigen::Vector2d &v) { return (v - p).norm() < 1e-6; })) {
                ring.push_back(addPoint(p));
            }
        }
        if (ring.size() < 3) {
            out.error = "furo fora do contorno da chapa";
            return out;
        }
        for (std::size_t i = 0; i < ring.size(); ++i) {
            const int u = ring[i], v = ring[(i + 1) % ring.size()];
            if (u != v) {
                constrainedEdges.emplace_back(u, v);
                edgeHoleIndex[edgeKey(u, v)] = static_cast<int>(hi);
            }
        }
    }

    const std::size_t boundaryCount = pts.size();

    // Pontos internos em grade escalonada (hexagonal) com folga das bordas e furos
    Eigen::Vector2d bbMin(1e300, 1e300), bbMax(-1e300, -1e300);
    for (const auto &p : outer) {
        bbMin = bbMin.cwiseMin(p);
        bbMax = bbMax.cwiseMax(p);
    }
    const double dy = coarseH * 0.8660254037844386;
    const double clearance = 0.52 * coarseH;
    int row = 0;
    for (double y = bbMin.y() + 0.5 * dy; y < bbMax.y() - 1e-6; y += dy, ++row) {
        const double xOff = (row % 2 == 0) ? 0.5 * coarseH : coarseH;
        for (double x = bbMin.x() + xOff; x < bbMax.x() - 1e-6; x += coarseH) {
            const Eigen::Vector2d p(x, y);
            if (!pointInPolygon(p, outer)) {
                continue;
            }
            bool insideCut = false;
            for (const auto &c : cutouts) {
                if (pointInPolygon(p, c)) {
                    insideCut = true;
                    break;
                }
            }
            if (insideCut) {
                continue;
            }
            bool tooClose = false;
            for (const auto &h : holes) {
                if ((p - h.center).norm() < h.radius + 0.55 * coarseH) {
                    tooClose = true;
                    break;
                }
            }
            if (tooClose) {
                continue;
            }
            for (const auto &[u, v] : constrainedEdges) {
                if (pointToSegmentDist(p, pts[static_cast<std::size_t>(u)], pts[static_cast<std::size_t>(v)]) < clearance) {
                    tooClose = true;
                    break;
                }
            }
            if (!tooClose) {
                pts.push_back(p);
            }
        }
    }

    // Triangulacao incremental de Lawson (divisao de triangulo + trocas de aresta Delaunay):
    // preserva estritamente a topologia de variedade mesmo com pontos cocirculares (arcos finos)
    const double diag = (bbMax - bbMin).norm();
    const Eigen::Vector2d mid = 0.5 * (bbMin + bbMax);
    const double R = std::max(diag, 1.0) * 10.0;
    const int super0 = static_cast<int>(pts.size());
    pts.push_back(mid + Eigen::Vector2d(-R, -R));
    pts.push_back(mid + Eigen::Vector2d(3.0 * R, -R));
    pts.push_back(mid + Eigen::Vector2d(-R, 3.0 * R));

    std::vector<std::array<int, 3>> tris;
    tris.push_back({super0, super0 + 1, super0 + 2});

    const auto findPair = [&](int u, int v, std::size_t &t1, std::size_t &t2, int &opp1, int &opp2) {
        int found = 0;
        for (std::size_t ti = 0; ti < tris.size(); ++ti) {
            const auto &t = tris[ti];
            for (int e = 0; e < 3; ++e) {
                const int a = t[static_cast<std::size_t>(e)], b = t[static_cast<std::size_t>((e + 1) % 3)];
                const int c = t[static_cast<std::size_t>((e + 2) % 3)];
                if (a == u && b == v) {
                    t1 = ti;
                    opp1 = c;
                    ++found;
                } else if (a == v && b == u) {
                    t2 = ti;
                    opp2 = c;
                    ++found;
                }
            }
        }
        return found == 2;
    };

    for (int pi = 0; pi < super0; ++pi) {
        const Eigen::Vector2d &p = pts[static_cast<std::size_t>(pi)];
        std::size_t host = tris.size();
        int onEdge = -1;
        for (std::size_t ti = 0; ti < tris.size(); ++ti) {
            const auto &t = tris[ti];
            const Eigen::Vector2d &a = pts[static_cast<std::size_t>(t[0])];
            const Eigen::Vector2d &b = pts[static_cast<std::size_t>(t[1])];
            const Eigen::Vector2d &c = pts[static_cast<std::size_t>(t[2])];
            const double area2 = orient2d(a, b, c);
            const double eps = 1e-10 * std::max(std::abs(area2), 1.0);
            const double o0 = orient2d(a, b, p);
            const double o1 = orient2d(b, c, p);
            const double o2 = orient2d(c, a, p);
            if (o0 >= -eps && o1 >= -eps && o2 >= -eps) {
                host = ti;
                if (std::abs(o0) <= eps) {
                    onEdge = 0;
                } else if (std::abs(o1) <= eps) {
                    onEdge = 1;
                } else if (std::abs(o2) <= eps) {
                    onEdge = 2;
                }
                break;
            }
        }
        if (host == tris.size()) {
            out.error = "falha ao localizar ponto na triangulacao";
            return out;
        }

        std::vector<std::pair<int, int>> flipStack;
        if (onEdge >= 0) {
            const auto t = tris[host];
            const int u = t[static_cast<std::size_t>(onEdge)];
            const int v = t[static_cast<std::size_t>((onEdge + 1) % 3)];
            const int c = t[static_cast<std::size_t>((onEdge + 2) % 3)];
            std::size_t t1 = 0, t2 = 0;
            int opp1 = -1, opp2 = -1;
            if (findPair(u, v, t1, t2, opp1, opp2)) {
                tris[t1] = {u, pi, opp1};
                tris[t2] = {v, pi, opp2};
                tris.push_back({pi, v, opp1});
                tris.push_back({pi, u, opp2});
                flipStack.emplace_back(u, opp1);
                flipStack.emplace_back(opp1, v);
                flipStack.emplace_back(v, opp2);
                flipStack.emplace_back(opp2, u);
            } else {
                tris[host] = {u, pi, c};
                tris.push_back({pi, v, c});
                flipStack.emplace_back(v, c);
                flipStack.emplace_back(c, u);
            }
        } else {
            const auto t = tris[host];
            tris[host] = {t[0], t[1], pi};
            tris.push_back({t[1], t[2], pi});
            tris.push_back({t[2], t[0], pi});
            flipStack.emplace_back(t[0], t[1]);
            flipStack.emplace_back(t[1], t[2]);
            flipStack.emplace_back(t[2], t[0]);
        }

        int flips = 0;
        const int maxFlips = 4 * static_cast<int>(tris.size()) + 32;
        while (!flipStack.empty() && flips < maxFlips) {
            const auto [u, v] = flipStack.back();
            flipStack.pop_back();
            std::size_t t1 = 0, t2 = 0;
            int c = -1, d = -1;
            if (!findPair(u, v, t1, t2, c, d)) {
                continue;
            }
            const double scale = std::max((pts[static_cast<std::size_t>(u)] - pts[static_cast<std::size_t>(v)]).squaredNorm(), 1.0);
            const double epsQ = 1e-10 * scale;
            // t1 = (u, v, c) CCW e t2 = (v, u, d) CCW => quad CCW e (u, d, v, c); nova diagonal (c, d) gera (u, d, c) e (v, c, d)
            if (orient2d(pts[static_cast<std::size_t>(d)], pts[static_cast<std::size_t>(c)], pts[static_cast<std::size_t>(u)]) <= epsQ
                || orient2d(pts[static_cast<std::size_t>(c)], pts[static_cast<std::size_t>(d)], pts[static_cast<std::size_t>(v)]) <= epsQ) {
                continue;   // quadrilatero nao estritamente convexo
            }
            if (inCircumcircle(pts[static_cast<std::size_t>(u)], pts[static_cast<std::size_t>(v)], pts[static_cast<std::size_t>(c)], pts[static_cast<std::size_t>(d)])) {
                tris[t1] = {u, d, c};
                tris[t2] = {v, c, d};
                ++flips;
                flipStack.emplace_back(u, d);
                flipStack.emplace_back(d, v);
                flipStack.emplace_back(v, c);
                flipStack.emplace_back(c, u);
            }
        }
    }

    // Recuperacao exata das arestas restritas (contorno, recortes, furos)
    for (const auto &[u, v] : constrainedEdges) {
        bool present = false;
        for (const auto &t : tris) {
            for (int e = 0; e < 3; ++e) {
                if (edgeKey(t[static_cast<std::size_t>(e)], t[static_cast<std::size_t>((e + 1) % 3)]) == edgeKey(u, v)) {
                    present = true;
                    break;
                }
            }
            if (present) {
                break;
            }
        }
        if (present) {
            continue;
        }
        const Eigen::Vector2d &pu = pts[static_cast<std::size_t>(u)];
        const Eigen::Vector2d &pv = pts[static_cast<std::size_t>(v)];
        std::vector<std::array<int, 3>> crossed, kept;
        for (const auto &t : tris) {
            bool hits = false;
            for (int e = 0; e < 3; ++e) {
                const int a = t[static_cast<std::size_t>(e)], b = t[static_cast<std::size_t>((e + 1) % 3)];
                if (a == u || a == v || b == u || b == v) {
                    continue;
                }
                if (segmentsProperlyIntersect(pu, pv, pts[static_cast<std::size_t>(a)], pts[static_cast<std::size_t>(b)])) {
                    hits = true;
                    break;
                }
            }
            if (hits) {
                crossed.push_back(t);
            } else {
                kept.push_back(t);
            }
        }
        if (crossed.empty()) {
            continue;
        }
        // Extrai poligono de fronteira da cavidade e divide em lado esquerdo e direito de (u, v)
        std::map<std::pair<int, int>, std::pair<int, std::pair<int, int>>> cavEdges;
        for (const auto &t : crossed) {
            for (int e = 0; e < 3; ++e) {
                const int a = t[static_cast<std::size_t>(e)], b = t[static_cast<std::size_t>((e + 1) % 3)];
                auto &entry = cavEdges[edgeKey(a, b)];
                entry.first += 1;
                entry.second = {a, b};
            }
        }
        std::map<int, int> nextVert;
        for (const auto &[k, val] : cavEdges) {
            if (val.first == 1) {
                nextVert[val.second.first] = val.second.second;
            }
        }
        std::vector<int> loop;
        if (nextVert.count(u)) {
            int cur = u;
            std::size_t guard = nextVert.size() + 2;
            while (guard-- > 0) {
                loop.push_back(cur);
                if (!nextVert.count(cur)) {
                    break;
                }
                cur = nextVert[cur];
                if (cur == u) {
                    break;
                }
            }
        }
        auto itV = std::find(loop.begin(), loop.end(), v);
        if (itV != loop.end() && loop.size() >= 4) {
            std::vector<int> sideA(loop.begin(), itV + 1);
            std::vector<int> sideB(itV, loop.end());
            sideB.push_back(u);
            const auto tA = earClipPolygon(sideA, pts);
            const auto tB = earClipPolygon(sideB, pts);
            kept.insert(kept.end(), tA.begin(), tA.end());
            kept.insert(kept.end(), tB.begin(), tB.end());
            tris = std::move(kept);
        }
    }

    // Remove triangulos do super-triangulo e filtra pelo dominio efetivo
    std::vector<std::array<int, 3>> domainTris;
    domainTris.reserve(tris.size());
    for (auto t : tris) {
        if (t[0] >= super0 || t[1] >= super0 || t[2] >= super0) {
            continue;
        }
        const Eigen::Vector2d &a = pts[static_cast<std::size_t>(t[0])];
        const Eigen::Vector2d &b = pts[static_cast<std::size_t>(t[1])];
        const Eigen::Vector2d &c = pts[static_cast<std::size_t>(t[2])];
        if (std::abs(orient2d(a, b, c)) <= 1e-10) {
            continue;
        }
        if (orient2d(a, b, c) < 0.0) {
            std::swap(t[1], t[2]);
        }
        const Eigen::Vector2d cen = (a + b + c) / 3.0;
        if (!pointInPolygon(cen, outer)) {
            continue;
        }
        bool excluded = false;
        for (const auto &cut : cutouts) {
            if (pointInPolygon(cen, cut)) {
                excluded = true;
                break;
            }
        }
        if (excluded) {
            continue;
        }
        for (const auto &h : holes) {
            if ((cen - h.center).norm() < h.radius - 1e-7) {
                excluded = true;
                break;
            }
        }
        if (!excluded) {
            domainTris.push_back(t);
        }
    }
    pts.resize(static_cast<std::size_t>(super0));

    if (domainTris.empty()) {
        out.error = "nenhum elemento gerado no dominio da chapa";
        return out;
    }

    // Emparelhamento guloso de triangulos adjacentes em quadrilateros convexos de boa qualidade
    std::set<std::pair<int, int>> constrainedSet;
    for (const auto &[u, v] : constrainedEdges) {
        constrainedSet.insert(edgeKey(u, v));
    }
    std::map<std::pair<int, int>, std::vector<std::size_t>> edgeToTris;
    for (std::size_t ti = 0; ti < domainTris.size(); ++ti) {
        for (int e = 0; e < 3; ++e) {
            edgeToTris[edgeKey(domainTris[ti][static_cast<std::size_t>(e)], domainTris[ti][static_cast<std::size_t>((e + 1) % 3)])].push_back(ti);
        }
    }
    struct PairCandidate {
        double score;
        std::size_t t0, t1;
        std::array<int, 4> quad;
    };
    std::vector<PairCandidate> candidates;
    for (const auto &[ek, list] : edgeToTris) {
        if (list.size() != 2 || constrainedSet.count(ek)) {
            continue;
        }
        const auto &ta = domainTris[list[0]];
        const auto &tb = domainTris[list[1]];
        int a = ek.first, b = ek.second, oppA = -1, oppB = -1;
        for (int k = 0; k < 3; ++k) {
            if (ta[static_cast<std::size_t>(k)] != a && ta[static_cast<std::size_t>(k)] != b) {
                oppA = ta[static_cast<std::size_t>(k)];
            }
            if (tb[static_cast<std::size_t>(k)] != a && tb[static_cast<std::size_t>(k)] != b) {
                oppB = tb[static_cast<std::size_t>(k)];
            }
        }
        if (oppA < 0 || oppB < 0 || oppA == oppB) {
            continue;
        }
        std::array<int, 4> q = {a, oppA, b, oppB};
        if (orient2d(pts[static_cast<std::size_t>(q[0])], pts[static_cast<std::size_t>(q[1])], pts[static_cast<std::size_t>(q[2])]) < 0.0) {
            std::reverse(q.begin(), q.end());
        }
        const double sc = quadMinAngle(pts[static_cast<std::size_t>(q[0])], pts[static_cast<std::size_t>(q[1])],
                                       pts[static_cast<std::size_t>(q[2])], pts[static_cast<std::size_t>(q[3])]);
        if (sc >= 0.55) {   // >= ~31,5 graus
            candidates.push_back({sc, list[0], list[1], q});
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](const PairCandidate &x, const PairCandidate &y) { return x.score > y.score; });

    std::vector<bool> triUsed(domainTris.size(), false);
    std::vector<std::array<int, 4>> coarseQuads;
    for (const auto &c : candidates) {
        if (!triUsed[c.t0] && !triUsed[c.t1]) {
            triUsed[c.t0] = triUsed[c.t1] = true;
            coarseQuads.push_back(c.quad);
        }
    }

    // Subdivisao conforme (1->4 para quads, 1->3 para triangulos restantes): 100 % Q4 sem nos pendentes
    out.nodes = pts;
    std::vector<bool> fixedNode(out.nodes.size(), false);
    for (std::size_t i = 0; i < boundaryCount && i < fixedNode.size(); ++i) {
        fixedNode[i] = true;
    }

    std::map<std::pair<int, int>, int> edgeMid;
    const auto midpoint = [&](int a, int b) {
        const auto k = edgeKey(a, b);
        auto it = edgeMid.find(k);
        if (it != edgeMid.end()) {
            return it->second;
        }
        Eigen::Vector2d m = 0.5 * (out.nodes[static_cast<std::size_t>(a)] + out.nodes[static_cast<std::size_t>(b)]);
        bool onBoundary = constrainedSet.count(k) > 0;
        if (auto hit = edgeHoleIndex.find(k); hit != edgeHoleIndex.end()) {
            const auto &h = holes[static_cast<std::size_t>(hit->second)];
            const Eigen::Vector2d dir = m - h.center;
            if (dir.norm() > 1e-12) {
                m = h.center + h.radius * dir.normalized();
            }
            onBoundary = true;
        }
        const int id = static_cast<int>(out.nodes.size());
        out.nodes.push_back(m);
        fixedNode.push_back(onBoundary);
        edgeMid[k] = id;
        return id;
    };

    for (const auto &q : coarseQuads) {
        const int m01 = midpoint(q[0], q[1]);
        const int m12 = midpoint(q[1], q[2]);
        const int m23 = midpoint(q[2], q[3]);
        const int m30 = midpoint(q[3], q[0]);
        const Eigen::Vector2d cen = 0.25 * (out.nodes[static_cast<std::size_t>(q[0])] + out.nodes[static_cast<std::size_t>(q[1])]
                                          + out.nodes[static_cast<std::size_t>(q[2])] + out.nodes[static_cast<std::size_t>(q[3])]);
        const int c = static_cast<int>(out.nodes.size());
        out.nodes.push_back(cen);
        fixedNode.push_back(false);
        out.quads.push_back({q[0], m01, c, m30});
        out.quads.push_back({q[1], m12, c, m01});
        out.quads.push_back({q[2], m23, c, m12});
        out.quads.push_back({q[3], m30, c, m23});
    }
    for (std::size_t ti = 0; ti < domainTris.size(); ++ti) {
        if (triUsed[ti]) {
            continue;
        }
        const auto &t = domainTris[ti];
        const int m01 = midpoint(t[0], t[1]);
        const int m12 = midpoint(t[1], t[2]);
        const int m20 = midpoint(t[2], t[0]);
        const Eigen::Vector2d cen = (out.nodes[static_cast<std::size_t>(t[0])] + out.nodes[static_cast<std::size_t>(t[1])]
                                   + out.nodes[static_cast<std::size_t>(t[2])]) / 3.0;
        const int c = static_cast<int>(out.nodes.size());
        out.nodes.push_back(cen);
        fixedNode.push_back(false);
        out.quads.push_back({t[0], m01, c, m20});
        out.quads.push_back({t[1], m12, c, m01});
        out.quads.push_back({t[2], m20, c, m12});
    }

    // Suavizacao Laplaciana protegida por qualidade angular minima dos quads incidentes
    std::vector<std::vector<int>> nodeNeighbors(out.nodes.size());
    std::vector<std::vector<std::size_t>> nodeQuads(out.nodes.size());
    for (std::size_t qi = 0; qi < out.quads.size(); ++qi) {
        const auto &q = out.quads[qi];
        for (int e = 0; e < 4; ++e) {
            const int a = q[static_cast<std::size_t>(e)], b = q[static_cast<std::size_t>((e + 1) % 4)];
            nodeNeighbors[static_cast<std::size_t>(a)].push_back(b);
            nodeNeighbors[static_cast<std::size_t>(b)].push_back(a);
            nodeQuads[static_cast<std::size_t>(a)].push_back(qi);
        }
    }
    for (int iter = 0; iter < 6; ++iter) {
        for (std::size_t ni = 0; ni < out.nodes.size(); ++ni) {
            if (fixedNode[ni] || nodeNeighbors[ni].empty()) {
                continue;
            }
            Eigen::Vector2d avg = Eigen::Vector2d::Zero();
            for (const int nb : nodeNeighbors[ni]) {
                avg += out.nodes[static_cast<std::size_t>(nb)];
            }
            avg /= static_cast<double>(nodeNeighbors[ni].size());
            const Eigen::Vector2d oldP = out.nodes[ni];
            double oldMin = kPi;
            for (const std::size_t qi : nodeQuads[ni]) {
                const auto &q = out.quads[qi];
                oldMin = std::min(oldMin, quadMinAngle(out.nodes[static_cast<std::size_t>(q[0])], out.nodes[static_cast<std::size_t>(q[1])],
                                                       out.nodes[static_cast<std::size_t>(q[2])], out.nodes[static_cast<std::size_t>(q[3])]));
            }
            out.nodes[ni] = 0.5 * oldP + 0.5 * avg;
            double newMin = kPi;
            for (const std::size_t qi : nodeQuads[ni]) {
                const auto &q = out.quads[qi];
                newMin = std::min(newMin, quadMinAngle(out.nodes[static_cast<std::size_t>(q[0])], out.nodes[static_cast<std::size_t>(q[1])],
                                                       out.nodes[static_cast<std::size_t>(q[2])], out.nodes[static_cast<std::size_t>(q[3])]));
            }
            if (newMin < oldMin || newMin < 0.35) {
                out.nodes[ni] = oldP;
            }
        }
    }

    // Compacta nos nao referenciados (se houver) e monta holeRings
    std::vector<int> remap(out.nodes.size(), -1);
    std::vector<Eigen::Vector2d> usedNodes;
    usedNodes.reserve(out.nodes.size());
    for (auto &q : out.quads) {
        for (int &vi : q) {
            if (remap[static_cast<std::size_t>(vi)] < 0) {
                remap[static_cast<std::size_t>(vi)] = static_cast<int>(usedNodes.size());
                usedNodes.push_back(out.nodes[static_cast<std::size_t>(vi)]);
            }
            vi = remap[static_cast<std::size_t>(vi)];
        }
    }
    out.nodes = std::move(usedNodes);

    out.holeRings.resize(holes.size());
    for (std::size_t hi = 0; hi < holes.size(); ++hi) {
        const auto &h = holes[hi];
        std::vector<std::pair<double, int>> ring;
        for (std::size_t ni = 0; ni < out.nodes.size(); ++ni) {
            const Eigen::Vector2d d = out.nodes[ni] - h.center;
            if (std::abs(d.norm() - h.radius) < 1e-5) {
                ring.emplace_back(std::atan2(d.y(), d.x()), static_cast<int>(ni));
            }
        }
        std::sort(ring.begin(), ring.end());
        for (const auto &[ang, ni] : ring) {
            out.holeRings[hi].push_back(ni);
        }
    }

    // Verificacao obrigatoria de integridade da malha (nunca devolve malha degenerada, nao conforme ou com area errada em silencio)
    std::map<std::pair<int, int>, int> quadEdgeUse;
    double totalQuadArea = 0.0;
    for (auto &q : out.quads) {
        Eigen::Vector2d p0 = out.nodes[static_cast<std::size_t>(q[0])];
        Eigen::Vector2d p1 = out.nodes[static_cast<std::size_t>(q[1])];
        Eigen::Vector2d p2 = out.nodes[static_cast<std::size_t>(q[2])];
        Eigen::Vector2d p3 = out.nodes[static_cast<std::size_t>(q[3])];
        double area = 0.5 * (orient2d(p0, p1, p2) + orient2d(p0, p2, p3));
        if (area < 0.0) {
            std::reverse(q.begin(), q.end());
            std::swap(p0, p3);
            std::swap(p1, p2);
            area = -area;
        }
        if (!isValidConvexQuad(p0, p1, p2, p3)) {
            out.quads.clear();
            out.error = "elemento degenerado ou nao convexo na malha nao estruturada";
            return out;
        }
        totalQuadArea += area;
        for (int e = 0; e < 4; ++e) {
            if (++quadEdgeUse[edgeKey(q[static_cast<std::size_t>(e)], q[static_cast<std::size_t>((e + 1) % 4)])] > 2) {
                out.quads.clear();
                out.error = "malha nao estruturada nao conforme (aresta compartilhada por mais de dois elementos)";
                return out;
            }
        }
    }
    double expectedArea = polygonSignedArea(outer);
    for (const auto &c : cutouts) {
        expectedArea -= std::abs(polygonSignedArea(c));
    }
    for (std::size_t hi = 0; hi < holes.size(); ++hi) {
        if (out.holeRings[hi].size() >= 3) {
            std::vector<Eigen::Vector2d> ringPts;
            ringPts.reserve(out.holeRings[hi].size());
            for (const int ni : out.holeRings[hi]) {
                ringPts.push_back(out.nodes[static_cast<std::size_t>(ni)]);
            }
            expectedArea -= std::abs(polygonSignedArea(ringPts));
        }
    }
    if (expectedArea > 0.0 && std::abs(totalQuadArea - expectedArea) > 0.01 * expectedArea + 1e-3) {
        out.quads.clear();
        out.error = "area da malha nao estruturada diverge da geometria do contorno";
        return out;
    }
    return out;
}

} // namespace cbfem
