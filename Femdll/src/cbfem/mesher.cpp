#include "mesher.h"
#include "plate_mesh.h"

#include <algorithm>
#include <cmath>

namespace cbfem {

namespace {

/// Menor largura continua de material, em u ou em v, na grade dos vertices do contorno (envolvente menos recortes efetivos).
double narrowestStrip(const Plate &plate)
{
    const std::vector<JointCutout> removed = plateCutouts(plate);
    double narrowest = 1e300;
    for (int axis = 0; axis < 2; ++axis) {
        std::vector<double> lines[2] = {{0.0, *plate.width}, {0.0, *plate.height}};
        for (const auto &c : removed) {
            lines[0].insert(lines[0].end(), {c.u0, c.u1});
            lines[1].insert(lines[1].end(), {c.v0, c.v1});
        }
        for (auto &l : lines) {
            std::sort(l.begin(), l.end());
            l.erase(std::unique(l.begin(), l.end()), l.end());
        }
        const auto &along = lines[axis], &across = lines[1 - axis];
        for (std::size_t j = 0; j + 1 < across.size(); ++j) {
            double run = 0.0;
            for (std::size_t i = 0; i + 1 < along.size(); ++i) {
                const double c[2] = {0.5 * (along[i] + along[i + 1]), 0.5 * (across[j] + across[j + 1])};
                const double u = c[axis], v = c[1 - axis];
                const bool solid = std::none_of(removed.begin(), removed.end(), [&](const JointCutout &r) { return u > r.u0 && u < r.u1 && v > r.v0 && v < r.v1; });
                if (solid) {
                    run += along[i + 1] - along[i];
                }
                if ((!solid || i + 2 == along.size()) && run > 0.0) {
                    narrowest = std::min(narrowest, run);
                    run = 0.0;
                }
            }
        }
    }
    return narrowest;
}

} // namespace

namespace {

/// Semilado do bloco em volta do furo: ate o raio + 4 mm ou o diametro, sem invadir bordas, linhas de solda ou outros blocos.
double blockSize(const Plate &plate, const JointHole &hole, const std::vector<double> &lines, double coupling)
{
    const double radius = 0.5 * hole.diameter;
    double half = std::max(hole.diameter, 0.5 * coupling + 4.0);
    for (const double y : lines) {
        half = std::min(half, 0.9 * std::abs(hole.v - y));
    }
    for (const auto &[c, length] : {std::pair {hole.u, *plate.width}, std::pair {hole.v, *plate.height}}) {
        for (const double distance : {c, length - c}) {
            if (distance > 1e-9) {   // borda que nao passa pelo centro
                half = std::min(half, 0.9 * distance);
            }
        }
    }
    for (const auto &other : plate.holes) {
        const double distance = std::max(std::abs(other.u - hole.u), std::abs(other.v - hole.v));
        if (distance > 1e-9) {
            half = std::min(half, 0.45 * distance);
        }
    }
    return half > radius * 1.05 ? half : 0.0;
}

} // namespace

MeshResult ParametricMesher::mesh(const JointModel &model) const
{
    MeshResult out;
    out.issues = validateJointModel(model);
    if (!out.issues.empty()) {
        return out;
    }
    const auto limit = [&](const std::string &path, const std::string &message) {
        out.issues.push_back({Issue::Kind::MethodLimit, path, "LIMITE DO METODO: " + message});
    };
    const double size = *model.mesh.elementSize;
    const double secondary = model.mesh.secondaryElementSize.value_or(size);
    out.plateNodes.resize(model.plates.size());
    out.local.resize(model.plates.size());
    out.weldPairs.resize(model.welds.size());
    out.weldLengths.resize(model.welds.size());

    const auto indexOf = [&](const std::string &id) {
        for (std::size_t i = 0; i < model.plates.size(); ++i) {
            if (model.plates[i].id == id) {
                return i;
            }
        }
        return model.plates.size();
    };
    std::vector<bool> attached(model.plates.size(), false);
    for (const auto &w : model.welds) {
        const std::size_t a = indexOf(w.attached);
        if (attached[a]) {
            limit("welds", "chapa soldada por mais de uma solda");
            return out;
        }
        attached[a] = true;
    }
    // trechos de solda: a chapa soldada pode ser mais estreita que a base; trechos da mesma linha nao se sobrepoem
    // solda nao paralela ao eixo u da base (Adendo 7, 2.2): a linha e a borda V0 da chapa soldada, em qualquer direcao no plano da base
    std::vector<double> weldStart(model.welds.size(), 0.0), weldEnd(model.welds.size(), 0.0);
    std::vector<bool> oblique(model.welds.size(), false);
    std::vector<std::array<double, 4>> weldLine(model.welds.size(), {0.0, 0.0, 0.0, 0.0});   // (u0, v0, u1, v1) na base
    for (std::size_t k = 0; k < model.welds.size(); ++k) {
        const Weld &w = model.welds[k];
        const Plate &base = model.plates[indexOf(w.base)], &plate = model.plates[indexOf(w.attached)];
        oblique[k] = std::abs(plate.axisU.dot(base.axisU) - 1.0) > 1e-9;
        if (oblique[k]) {
            const fem::Vec3 normal = base.axisU.cross(base.axisV);
            const fem::Vec3 from = plate.origin - base.origin, to = from + *plate.width * plate.axisU;
            if (std::abs(plate.axisU.dot(normal)) > 1e-6) {
                limit("welds." + w.id, "a borda soldada precisa ser paralela ao plano da chapa base");
                return out;
            }
            weldLine[k] = {from.dot(base.axisU), from.dot(base.axisV), to.dot(base.axisU), to.dot(base.axisV)};
            const double eps = 1e-6;
            if (std::min(weldLine[k][0], weldLine[k][2]) < -eps || std::max(weldLine[k][0], weldLine[k][2]) > *base.width + eps || std::min(weldLine[k][1], weldLine[k][3]) < -eps
                || std::max(weldLine[k][1], weldLine[k][3]) > *base.height + eps) {
                limit("welds." + w.id, "o trecho de solda sai da chapa base");
                return out;
            }
            weldStart[k] = std::min(weldLine[k][0], weldLine[k][2]);
            weldEnd[k] = std::max(weldLine[k][0], weldLine[k][2]);
            continue;
        }
        weldStart[k] = (plate.origin - base.origin).dot(base.axisU);
        weldEnd[k] = weldStart[k] + *plate.width;
        if (weldStart[k] < -1e-6 || weldEnd[k] > *base.width + 1e-6) {
            limit("welds." + w.id, "o trecho de solda sai da largura da chapa base");
            return out;
        }
        for (std::size_t j = 0; j < k; ++j) {
            if (!oblique[j] && model.welds[j].base == w.base && std::abs(*model.welds[j].lineV - *w.lineV) < 1e-6 && weldStart[k] < weldEnd[j] - 1e-6 && weldStart[j] < weldEnd[k] - 1e-6) {
                limit("welds", "trechos de solda sobrepostos na mesma linha");
                return out;
            }
        }
    }
    for (const auto &w : model.welds) {
        if (attached[indexOf(w.base)]) {
            limit("welds", "chapa que e base e soldada ao mesmo tempo");
            return out;
        }
    }
    const auto place = [&](std::size_t p, const Eigen::Vector2d &uv) {
        const Plate &plate = model.plates[p];
        out.plateNodes[p].push_back(static_cast<int>(out.nodes.size()));
        out.local[p].push_back(uv);
        out.nodes.push_back(plate.origin + uv.x() * plate.axisU + uv.y() * plate.axisV);
    };

    // 1. chapas que nao sao soldadas por borda: grade com furos e linhas de solda impostas
    for (std::size_t p = 0; p < model.plates.size(); ++p) {
        if (attached[p]) {
            continue;
        }
        const Plate &plate = model.plates[p];
        std::vector<double> lines, linesU;
        for (std::size_t k = 0; k < model.welds.size(); ++k) {
            if (model.welds[k].base == plate.id && oblique[k]) {
                // linha em v (90 graus): impoe a linha para os nos da base ficarem sobre ela; as demais direcoes usam o no mais proximo
                if (std::abs(weldLine[k][0] - weldLine[k][2]) < 1e-9) {
                    linesU.push_back(weldLine[k][0]);
                    lines.push_back(std::min(weldLine[k][1], weldLine[k][3]));
                    lines.push_back(std::max(weldLine[k][1], weldLine[k][3]));
                }
            } else if (model.welds[k].base == plate.id) {
                lines.push_back(*model.welds[k].lineV);
                linesU.push_back(weldStart[k]);
                linesU.push_back(weldEnd[k]);
            }
        }
        const std::vector<JointCutout> removed = plateCutouts(plate);
        std::vector<PlateHole> holes;
        for (const auto &hole : plate.holes) {
            double coupling = 0.0;
            for (const auto &g : model.boltGroups) {
                if (g.plate == plate.id) {
                    coupling = std::max(coupling, g.headCouplingDiameter.value_or(0.0));
                }
            }
            const double half = blockSize(plate, hole, lines, coupling);
            if (half <= 0.0) {
                limit("plates." + plate.id + ".holes", "furo perto demais de borda, solda ou outro furo para a malha em anel");
                return out;
            }
            for (const auto &c : removed) {
                if (hole.u + half > c.u0 + 1e-9 && hole.u - half < c.u1 - 1e-9 && hole.v + half > c.v0 + 1e-9 && hole.v - half < c.v1 - 1e-9) {
                    limit("plates." + plate.id + ".cutouts", "o bloco de um furo toca o recorte");
                    return out;
                }
            }
            holes.push_back({{hole.u, hole.v}, 0.5 * hole.diameter, half});
        }
        for (std::size_t k = 0; k < model.welds.size(); ++k) {
            const Weld &w = model.welds[k];
            for (const auto &c : removed) {
                if (w.base == plate.id && !oblique[k] && *w.lineV > c.v0 + 1e-9 && *w.lineV < c.v1 - 1e-9 && weldStart[k] < c.u1 - 1e-9 && weldEnd[k] > c.u0 + 1e-9) {
                    limit("welds." + w.id, "a linha de solda atravessa um recorte da chapa base");
                    return out;
                }
            }
        }
        std::vector<std::array<double, 4>> cuts;
        for (const auto &c : removed) {
            cuts.push_back({c.u0, c.v0, c.u1, c.v1});
        }
        const double target = plate.elementSize ? *plate.elementSize : (plate.holes.empty() ? secondary : size);
        if (!plate.outline.empty() && narrowestStrip(plate) < target - 1e-9) {
            limit("plates." + plate.id + ".outline", "faixa do contorno mais estreita que um elemento");
            return out;
        }
        const PlateMesh m = meshPlate(*plate.width, *plate.height, holes, {target, model.mesh.holeDivisions, model.mesh.radialDivisions, lines, cuts, linesU});
        if (!m.error.empty()) {
            limit("plates." + plate.id, m.error);
            return out;
        }
        const int first = static_cast<int>(out.nodes.size());
        for (const auto &uv : m.nodes) {
            place(p, uv);
        }
        for (const auto &q : m.quads) {
            out.quads.push_back({first + q[0], first + q[1], first + q[2], first + q[3]});
            out.quadPlate.push_back(static_cast<int>(p));
        }
    }

    // 2. chapas soldadas: as linhas u saem dos nos da linha de solda na base
    for (std::size_t k = 0; k < model.welds.size(); ++k) {
        const Weld &w = model.welds[k];
        const std::size_t b = indexOf(w.base), a = indexOf(w.attached);
        const Plate &base = model.plates[b];
        const Plate &plate = model.plates[a];
        if (!plateCutouts(plate).empty()) {
            limit("plates." + plate.id, "chapa soldada com recortes");
            return out;
        }
        if (!plate.holes.empty()) {
            limit("plates." + plate.id, "chapa soldada com furos");
            return out;
        }
        if (oblique[k]) {
            // nos da chapa soldada ao longo da borda V0; cada um liga ao no da base mais proximo por braco rigido (erro da ordem da malha)
            const double lineSize = plate.elementSize.value_or(secondary);
            const int columns = std::max(2, static_cast<int>(std::ceil(*plate.width / lineSize - 1e-9)) + 1);
            const int rows = std::max(2, static_cast<int>(std::ceil(*plate.height / lineSize - 1e-9)));
            const int first = static_cast<int>(out.nodes.size());
            for (int j = 0; j <= rows; ++j) {
                for (int i = 0; i < columns; ++i) {
                    place(a, {*plate.width * i / (columns - 1), *plate.height * j / rows});
                }
            }
            for (int j = 0; j < rows; ++j) {
                for (int i = 0; i + 1 < columns; ++i) {
                    const int n = first + j * columns + i;
                    out.quads.push_back({n, n + 1, n + columns + 1, n + columns});
                    out.quadPlate.push_back(static_cast<int>(a));
                }
            }
            const double step = *plate.width / (columns - 1);
            for (int i = 0; i < columns; ++i) {
                int nearest = -1;
                double best = 1e300;
                for (const int candidate : out.plateNodes[b]) {
                    const double distance = (out.nodes[candidate] - out.nodes[first + i]).norm();
                    if (distance < best) {
                        best = distance;
                        nearest = candidate;
                    }
                }
                out.weldPairs[k].emplace_back(nearest, first + i);
                out.weldLengths[k].push_back((i == 0 || i == columns - 1) ? 0.5 * step : step);
            }
            continue;
        }
        std::vector<std::pair<double, int>> line;   // (u na base, no)
        for (std::size_t i = 0; i < out.local[b].size(); ++i) {
            if (std::abs(out.local[b][i].y() - *w.lineV) < 1e-6 && out.local[b][i].x() > weldStart[k] - 1e-6 && out.local[b][i].x() < weldEnd[k] + 1e-6) {
                line.emplace_back(out.local[b][i].x(), out.plateNodes[b][i]);
            }
        }
        std::sort(line.begin(), line.end());
        if (line.size() < 2 || std::abs(plate.axisU.dot(base.axisU) - 1.0) > 1e-9 || std::abs(*plate.width - (line.back().first - line.front().first)) > 1e-6
            || std::abs(weldStart[k] - line.front().first) > 1e-6) {
            limit("welds." + w.id, "a chapa soldada precisa acompanhar o trecho de solda, paralela ao eixo u da base");
            return out;
        }
        const int columns = static_cast<int>(line.size());
        const int rows = std::max(2, static_cast<int>(std::ceil(*plate.height / plate.elementSize.value_or(secondary) - 1e-9)));
        const int first = static_cast<int>(out.nodes.size());
        for (int j = 0; j <= rows; ++j) {
            for (int i = 0; i < columns; ++i) {
                place(a, {line[i].first - line.front().first, *plate.height * j / rows});
            }
        }
        for (int j = 0; j < rows; ++j) {
            for (int i = 0; i + 1 < columns; ++i) {
                const int n = first + j * columns + i;
                out.quads.push_back({n, n + 1, n + columns + 1, n + columns});
                out.quadPlate.push_back(static_cast<int>(a));
            }
        }
        for (int i = 0; i < columns; ++i) {
            const double left = i > 0 ? line[i].first - line[i - 1].first : 0.0;
            const double right = i + 1 < columns ? line[i + 1].first - line[i].first : 0.0;
            out.weldPairs[k].emplace_back(line[i].second, first + i);
            out.weldLengths[k].push_back(0.5 * (left + right));
        }
    }
    return out;
}

} // namespace cbfem
