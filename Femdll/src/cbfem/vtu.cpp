#include "vtu.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace cbfem {

namespace {

/// Acumula o bloco anexado (cabecalho UInt64 com o tamanho de cada vetor) e as declaracoes dos DataArray.
struct Appended {
    std::string data;

    template <class T>
    std::string array(const char *type, const std::string &name, int components, const std::vector<T> &values)
    {
        std::ostringstream tag;
        tag << "<DataArray type=\"" << type << "\" Name=\"" << name << "\" NumberOfComponents=\"" << components << "\" format=\"appended\" offset=\""
            << data.size() << "\"/>\n";
        const std::uint64_t bytes = values.size() * sizeof(T);
        data.append(reinterpret_cast<const char *>(&bytes), sizeof bytes);
        data.append(reinterpret_cast<const char *>(values.data()), static_cast<std::size_t>(bytes));
        return tag.str();
    }
};

/// Componente: 0 chapa, 1 parafuso, 2 solda.
enum Kind { PlateCell = 0, BoltCell = 1, WeldCell = 2 };

} // namespace

bool writeVtu(const std::string &path, const JointModel &model, const JointFe &fe, const Eigen::VectorXd &u, const std::string &notes)
{
    const MeshResult &mesh = fe.mesh;
    std::vector<double> points, displacement;
    for (std::size_t n = 0; n < mesh.nodes.size(); ++n) {
        for (int d = 0; d < 3; ++d) {
            points.push_back(mesh.nodes[n](d));
            displacement.push_back(u(static_cast<int>(6 * n) + d));
        }
    }
    std::vector<std::int64_t> connectivity, offsets;
    std::vector<std::uint8_t> types;
    std::vector<double> mises, plastic, membrane, pressure, utilization, force, thickness;
    std::vector<std::int32_t> componentId, componentKind;
    const auto cell = [&](std::initializer_list<std::int64_t> nodes, std::uint8_t type, int id, int kind) {
        connectivity.insert(connectivity.end(), nodes);
        offsets.push_back(static_cast<std::int64_t>(connectivity.size()));
        types.push_back(type);
        componentId.push_back(id);
        componentKind.push_back(kind);
    };
    std::vector<double> nodePressure(mesh.nodes.size(), 0.0);
    for (std::size_t c = 0; c < fe.contacts.size(); ++c) {
        nodePressure[fe.contactNode[c]] += fe.contacts[c]->force() / fe.contactArea[c];
    }
    const double strainLimit = *model.criterion.strainLimit;
    for (std::size_t e = 0; e < mesh.quads.size(); ++e) {
        const auto &q = mesh.quads[e];
        cell({q[0], q[1], q[2], q[3]}, 9 /* VTK_QUAD */, mesh.quadPlate[e], PlateCell);
        const ShellElement &shell = *fe.shells[e];
        const J2Material &material = shell.section().material;
        const Eigen::Matrix3d elasticity = planeStressElasticity(material);
        const ShellEpState &state = shell.state();
        double highest = 0.0;
        for (std::size_t i = 0; i < state.points.size(); ++i) {
            highest = std::max(highest, vonMisesPlaneStress(elasticity * (state.strain[i] - state.points[i].plasticStrain)));
        }
        mises.push_back(highest);
        plastic.push_back(shell.maxEquivalentPlasticStrain());
        membrane.push_back(shell.maxPrincipalMembraneStrain());
        pressure.push_back(0.25 * (nodePressure[q[0]] + nodePressure[q[1]] + nodePressure[q[2]] + nodePressure[q[3]]));
        utilization.push_back(shell.maxEquivalentPlasticStrain() / strainLimit);
        force.push_back(0.0);
        const int pi = mesh.quadPlate[e];
        thickness.push_back(pi >= 0 && static_cast<std::size_t>(pi) < model.plates.size() && model.plates[static_cast<std::size_t>(pi)].thickness
                                ? *model.plates[static_cast<std::size_t>(pi)].thickness
                                : 0.0);
    }
    const auto line = [&](double value, double use) {
        mises.push_back(0.0);
        plastic.push_back(0.0);
        membrane.push_back(0.0);
        pressure.push_back(0.0);
        force.push_back(value);
        utilization.push_back(use);
        thickness.push_back(0.0);
    };
    // parafusos e soldas como celulas de linha; o parafuso ganha um no proprio na outra ponta
    for (std::size_t b = 0; b < fe.bolts.size(); ++b) {
        const auto &bolt = fe.bolts[b];
        const std::int64_t tail = static_cast<std::int64_t>(points.size() / 3);
        for (int d = 0; d < 3; ++d) {
            points.push_back(bolt.tail(d));
            displacement.push_back(0.0);
        }
        cell({tail, bolt.headNode}, 3 /* VTK_LINE */, static_cast<int>(b), BoltCell);
        line(bolt.element->response().tension / bolt.share, bolt.element->response().deformationRatio);
    }
    for (std::size_t w = 0; w < fe.welds.size(); ++w) {
        cell({fe.weldNodes[w].first, fe.weldNodes[w].second}, 3, fe.weldIndex[w], WeldCell);
        line(fe.welds[w]->stress().norm(), fe.welds[w]->equivalentPlasticStrain() / 0.05);
    }

    Appended appended;
    std::ostringstream xml;
    std::vector<std::int32_t> version {kFieldSchemaVersion};
    std::vector<std::uint8_t> text(notes.begin(), notes.end());
    text.push_back(0);
    xml << "<?xml version=\"1.0\"?>\n<VTKFile type=\"UnstructuredGrid\" version=\"1.0\" byte_order=\"LittleEndian\" header_type=\"UInt64\">\n"
        << "<UnstructuredGrid>\n<FieldData>\n";
    const auto field = [&](const std::string &tag, std::size_t tuples) {
        std::string out = tag;
        out.insert(out.find(" format="), " NumberOfTuples=\"" + std::to_string(tuples) + "\"");
        return out;
    };
    xml << field(appended.array("Int32", "structura.cbfem.fields.version", 1, version), 1);
    xml << field(appended.array("UInt8", "structura.cbfem.notes", 1, text), text.size());
    xml << "</FieldData>\n<Piece NumberOfPoints=\"" << points.size() / 3 << "\" NumberOfCells=\"" << types.size() << "\">\n";
    xml << "<PointData>\n" << appended.array("Float64", "displacement", 3, displacement);
    if (fe.bucklingMode.size() >= static_cast<Eigen::Index>(6 * mesh.nodes.size())) {
        std::vector<double> mode(points.size(), 0.0);   // os nos extras dos parafusos ficam nulos
        for (std::size_t n = 0; n < mesh.nodes.size(); ++n) {
            for (int d = 0; d < 3; ++d) {
                mode[3 * n + static_cast<std::size_t>(d)] = fe.bucklingMode(static_cast<Eigen::Index>(6 * n) + d);
            }
        }
        xml << appended.array("Float64", "bucklingMode", 3, mode);
    }
    xml << "</PointData>\n<CellData>\n";
    xml << appended.array("Float64", "vonMisesMax", 1, mises) << appended.array("Float64", "equivalentPlasticStrain", 1, plastic)
        << appended.array("Float64", "principalMembraneStrain", 1, membrane) << appended.array("Float64", "contactPressure", 1, pressure)
        << appended.array("Float64", "utilization", 1, utilization) << appended.array("Float64", "connectorForce", 1, force)
        << appended.array("Int32", "componentId", 1, componentId) << appended.array("Int32", "componentKind", 1, componentKind)
        << appended.array("Float64", "componentThickness", 1, thickness);
    xml << "</CellData>\n<Points>\n" << appended.array("Float64", "points", 3, points) << "</Points>\n<Cells>\n"
        << appended.array("Int64", "connectivity", 1, connectivity) << appended.array("Int64", "offsets", 1, offsets)
        << appended.array("UInt8", "types", 1, types) << "</Cells>\n</Piece>\n</UnstructuredGrid>\n<AppendedData encoding=\"raw\">\n_";

    std::ofstream out(std::filesystem::u8path(path), std::ios::binary);
    if (!out) {
        return false;
    }
    const std::string head = xml.str();
    out.write(head.data(), static_cast<std::streamsize>(head.size()));
    out.write(appended.data.data(), static_cast<std::streamsize>(appended.data.size()));
    out << "\n</AppendedData>\n</VTKFile>\n";
    return out.good();
}

bool writePvd(const std::string &path, const std::vector<PvdEntry> &entries)
{
    std::ofstream out(std::filesystem::u8path(path), std::ios::binary);
    out << "<?xml version=\"1.0\"?>\n<VTKFile type=\"Collection\" version=\"1.0\">\n<Collection>\n";
    for (const auto &e : entries) {
        out << "<DataSet timestep=\"" << e.time << "\" file=\"" << e.file << "\"/>\n";
    }
    out << "</Collection>\n</VTKFile>\n";
    return out.good();
}

} // namespace cbfem
