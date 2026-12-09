#pragma once

#include "joint_analysis.h"

#include <string>

/// Campos por passo em VTU (D14): XML do VTK com bloco binario anexado, mais o indice .pvd.
namespace cbfem {

constexpr int kFieldSchemaVersion = 1;

/// Grava o estado confirmado do modelo. `notes` (premissas e vies declarado) vai em FieldData.
bool writeVtu(const std::string &path, const JointModel &model, const JointFe &fe, const Eigen::VectorXd &u, const std::string &notes);

struct PvdEntry {
    double time;        ///< fator de carga
    std::string file;   ///< relativo ao .pvd
};

bool writePvd(const std::string &path, const std::vector<PvdEntry> &entries);

} // namespace cbfem
