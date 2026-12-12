#pragma once
// Memorial do lado do motor (Adendo 10, 2.4): monta Markdown e HTML a partir do input.json e do result.json gravados. Nao calcula nada: campo
// ausente sai como "⊘". Todo texto vindo dos arquivos e escapado.
#include <json.hpp>

#include <string>

namespace cbfem::report {

struct Memorial {
    std::string markdown;
    std::string html;
};

Memorial buildMemorial(const nlohmann::json &input, const nlohmann::json &result);

} // namespace cbfem::report
