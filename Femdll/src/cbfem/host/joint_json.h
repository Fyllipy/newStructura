#pragma once

#include "cbfem/joint_analysis.h"

#include <json.hpp>

#include <optional>
#include <string>

/// Contrato versionado do cbfem_host (ARQUITETURA.md, 6.2 e 6.3). Campo desconhecido ou de tipo errado e recusado:
/// nada e ignorado em silencio.
namespace cbfem::json_io {

using Json = nlohmann::json;

constexpr const char *kInputSchema = "structura.cbfem.input";
constexpr const char *kResultSchema = "structura.cbfem.result";
constexpr int kSchemaVersion = 3;   ///< resultado atual (v3: bloco `reference`); a entrada versao 3 carrega `typology`, `origin` e `generatorSignature`
constexpr int kVariantVersion = 2;  ///< entrada que carrega variantes; a versao 1 continua aceita (sem variantes)
constexpr const char *kEngineVersion = "0.2";

/// Identidade do resultado: SHA-256 so da entrada de engenharia e da versao do motor. Limite de memoria e frequencia de campos
/// nao mudam o resultado e portanto nao entram.
std::string identityText(const struct Input &input);

struct Input {
    JointModel model;
    std::optional<ClassificationInput> classification;   ///< classificacao da ligacao pela rigidez (Adendo 7, 2.4); so versao 2
    Real memoryMB;
    Real timeSeconds;   ///< limite de tempo de parede da analise (Adendo 10, 1.4); ausente = sem limite
    Real maxSteps;      ///< limite de passos de carga por caso, contado pelo hospedeiro; ausente = o do solver
    int fieldsEvery {1};   ///< 0 = sem campos
};

Json toJson(const Input &input);
/// false: o documento nao segue o contrato (`error` diz onde). Dado de engenharia ausente NAO e erro aqui: o modelo
/// volta sem ele e a validacao o aponta como FALTA INFORMAR.
bool fromJson(const Json &document, Input &input, std::string &error);

/// `fields`: objeto de indices de campos, ou nulo quando nao ha campos.
Json resultToJson(const JointResult &result, const std::string &inputHash, const Json &fields,
                  const std::optional<ClassificationInput> &classification = {}, const std::string &stopReason = {});

} // namespace cbfem::json_io
