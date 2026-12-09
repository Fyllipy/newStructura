#include "mesher.h"
#include "plate_mesh.h"

#include <algorithm>
#include <cmath>

namespace cbfem {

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
        std::vector<double> lines;
        for (const auto &w : model.welds) {
            if (w.base == plate.id) {
                lines.push_back(*w.lineV);
            }
        }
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
            holes.push_back({{hole.u, hole.v}, 0.5 * hole.diameter, half});
        }
        const double target = plate.holes.empty() ? secondary : size;
        const PlateMesh m = meshPlate(*plate.width, *plate.height, holes, {target, model.mesh.holeDivisions, model.mesh.radialDivisions, lines});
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
        if (!plate.holes.empty()) {
            limit("plates." + plate.id, "chapa soldada com furos");
            return out;
        }
        std::vector<std::pair<double, int>> line;   // (u na base, no)
        for (std::size_t i = 0; i < out.local[b].size(); ++i) {
            if (std::abs(out.local[b][i].y() - *w.lineV) < 1e-6) {
                line.emplace_back(out.local[b][i].x(), out.plateNodes[b][i]);
            }
        }
        std::sort(line.begin(), line.end());
        if (line.size() < 2 || std::abs(plate.axisU.dot(base.axisU) - 1.0) > 1e-9 || std::abs(*plate.width - (line.back().first - line.front().first)) > 1e-6
            || std::abs((plate.origin - base.origin).dot(base.axisU) - line.front().first) > 1e-6) {
            limit("welds." + w.id, "a chapa soldada precisa acompanhar a linha inteira de solda, paralela ao eixo u da base");
            return out;
        }
        const int columns = static_cast<int>(line.size());
        const int rows = std::max(2, static_cast<int>(std::ceil(*plate.height / secondary - 1e-9)));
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
