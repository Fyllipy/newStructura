#pragma once

#include "cbfem/joint_analysis.h"

#include <json.hpp>

#include <string>

/// Contrato versionado do cbfem_host (ARQUITETURA.md, 6.2 e 6.3). Campo desconhecido ou de tipo errado e recusado:
/// nada e ignorado em silencio.
namespace cbfem::json_io {

using Json = nlohmann::json;

constexpr const char *kInputSchema = "structura.cbfem.input";
constexpr const char *kResultSchema = "structura.cbfem.result";
constexpr int kSchemaVersion = 1;

struct Input {
    JointModel model;
    Real memoryMB;
    int fieldsEvery {1};   ///< 0 = sem campos
};

Json toJson(const Input &input);
/// false: o documento nao segue o contrato (`error` diz onde). Dado de engenharia ausente NAO e erro aqui: o modelo
/// volta sem ele e a validacao o aponta como FALTA INFORMAR.
bool fromJson(const Json &document, Input &input, std::string &error);

Json resultToJson(const JointResult &result, const std::string &inputHash, const std::string &fieldsIndex);

} // namespace cbfem::json_io
