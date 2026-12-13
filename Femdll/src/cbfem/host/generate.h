#pragma once
// Gera o input.json a partir dos modelos parametrizados (Adendo 11, C2-c). Nenhum valor e inferido: o que falta volta como problema.
#include <json.hpp>

#include <string>
#include <vector>

namespace cbfem::json_io {

/// {"templates": [{"id", "label", "fields": [{"name", "label", "unit"}]}]}: fonte unica dos campos da aba Modelo.
nlohmann::json describeTemplates();

/// Pedido: {"template": id, "mode": "product" | "comparison", "parameters": {nome: numero}}. Nome desconhecido e recusado.
/// false: `problems` diz o que falta ou esta errado, e `input` fica nulo.
bool generateInput(const nlohmann::json &request, nlohmann::json &input, std::vector<std::string> &problems);

} // namespace cbfem::json_io
