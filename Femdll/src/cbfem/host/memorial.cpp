#include "memorial.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <vector>

namespace cbfem::report {

namespace {

using Json = nlohmann::json;
using Row = std::vector<std::string>;

const char *const kAbsent = "⊘";
constexpr double kSteelDensity = 7850.0e-9;   // kg/mm3 (NBR 8800: 77 kN/m3)

/// Bloco do memorial: titulo, paragrafo ou tabela (primeira linha = cabecalho). O grafico M-phi so existe no HTML.
struct Block {
    enum Kind { Title, Heading, Text, Table, Chart } kind;
    std::string text;
    std::vector<Row> rows;
    std::vector<std::pair<double, double>> points;   // rotacao (mrad), momento (kN m)
};

std::string number(double v, int digits)
{
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%.*f", digits, v);
    std::string s = buffer;
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

const Json &member(const Json &o, const char *key)
{
    static const Json none;
    if (!o.is_object()) {
        return none;
    }
    const auto it = o.find(key);
    return it == o.end() ? none : *it;
}

const Json &list(const Json &o, const char *key)
{
    static const Json empty = Json::array();
    const Json &v = member(o, key);
    return v.is_array() ? v : empty;
}

std::string str(const Json &o, const char *key)
{
    const Json &v = member(o, key);
    return v.is_string() && !v.get<std::string>().empty() ? v.get<std::string>() : kAbsent;
}

std::string num(const Json &o, const char *key, int digits, double scale = 1.0)
{
    const Json &v = member(o, key);
    return v.is_number() ? number(v.get<double>() * scale, digits) : kAbsent;
}

std::string percent(const Json &o, const char *key)
{
    const std::string v = num(o, key, 1, 100.0);
    return v == kAbsent ? v : v + " %";
}

/// Area liquida da chapa (mm2): retangulo menos recortes e furos. false = dimensao ausente.
bool plateArea(const Json &p, double &area)
{
    const Json &w = member(p, "width"), &h = member(p, "height");
    if (!w.is_number() || !h.is_number()) {
        return false;
    }
    area = w.get<double>() * h.get<double>();
    const auto outline = list(p, "outline");
    if (!outline.empty()) {   // poligono (formula do cadarco)
        double twice = 0.0;
        for (std::size_t i = 0; i < outline.size(); ++i) {
            const Json &a = outline[i], &b = outline[(i + 1) % outline.size()];
            twice += a[0].get<double>() * b[1].get<double>() - b[0].get<double>() * a[1].get<double>();
        }
        area = 0.5 * std::abs(twice);
    }
    for (const Json &c : list(p, "cutouts")) {
        area -= std::abs((c.value("u1", 0.0) - c.value("u0", 0.0)) * (c.value("v1", 0.0) - c.value("v0", 0.0)));
    }
    for (const Json &hole : list(p, "holes")) {
        const double d = hole.value("diameter", 0.0);
        area -= 3.14159265358979323846 * d * d / 4.0;
    }
    return true;
}

std::string seal(const Json &result)
{
    const Json &r = member(result, "reference");
    const std::string status = str(r, "status");
    if (status == "validated") {
        return "validado contra cálculo manual (caso " + str(r, "caseId") + ")";
    }
    if (status == "attention") {
        std::string difference = num(r, "differencePercent", 1);
        if (difference != kAbsent && difference.front() != '-') {
            difference.insert(difference.begin(), '+');
        }
        return "ATENÇÃO (caso " + str(r, "caseId") + ", diferença " + difference + " %)";
    }
    const std::string reason = str(r, "reason");
    return reason == kAbsent ? std::string("INDICATIVO") : "INDICATIVO (" + reason + ")";
}

std::string failureText(const Json &result)
{
    static const std::map<std::string, std::string> codes = {{"timeout", "tempo esgotado"}, {"maxSteps", "número máximo de passos"},
        {"noConvergence", "não convergiu"}, {"cancelled", "cancelado"}, {"failed", "falhou"}};
    const auto it = codes.find(str(result, "failureCode"));
    return (it == codes.end() ? std::string("falhou") : it->second) + ": " + str(result, "failure");
}

std::vector<Block> blocks(const Json &input, const Json &result)
{
    std::vector<Block> out;
    const auto add = [&out](Block::Kind kind, std::string text) { out.push_back({kind, std::move(text), {}, {}}); };
    const auto table = [&out](Row header, std::vector<Row> rows) {
        if (rows.empty()) {
            rows.push_back(Row(header.size(), kAbsent));
        }
        rows.insert(rows.begin(), std::move(header));
        out.push_back({Block::Table, {}, std::move(rows), {}});
    };
    const Json &engine = member(result, "engine"), &variant = member(result, "variant"), &performance = member(result, "performance");
    const Json &mesh = member(input, "mesh");

    add(Block::Title, "Memorial de cálculo da ligação (CBFEM)");
    add(Block::Heading, "Resumo");
    std::string status = str(result, "status");
    if (status == "failed") {
        status = failureText(result);
    } else if (status == "unverifiable") {
        status = "não verificável";
    } else if (status == "ok") {
        status = "concluído";
    }
    table({"Item", "Valor"}, {{"Situação da análise", status}, {"Selo", seal(result)}, {"Aproveitamento", percent(result, "utilization")},
                              {"Fator de carga no limite", num(result, "loadFactorAtLimit", 3)}, {"Componente governante", str(member(result, "governing"), "component")},
                              {"Caso governante", str(result, "governingCase")}, {"Motor (versão do núcleo)", str(engine, "core")},
                              {"Resumo da entrada (hash)", str(engine, "inputHash")}});
    for (const Json &u : list(result, "unverifiable")) {
        add(Block::Text, "Não verificável: " + (u.is_string() ? u.get<std::string>() : str(u, "path") + ": " + str(u, "message")));
    }

    add(Block::Heading, "Entradas");
    std::vector<Row> rows;
    for (const Json &m : list(input, "materials")) {
        rows.push_back({str(m, "id"), num(m, "fy", 0), num(m, "fu", 0), num(m, "E", 0)});
    }
    table({"Material", "fy (MPa)", "fu (MPa)", "E (MPa)"}, rows);
    rows.clear();
    for (const Json &p : list(input, "plates")) {
        rows.push_back({str(p, "id"), str(p, "material"), num(p, "width", 1), num(p, "height", 1), num(p, "thickness", 2), std::to_string(list(p, "holes").size())});
    }
    table({"Chapa", "Material", "Largura (mm)", "Altura (mm)", "Espessura (mm)", "Furos"}, rows);
    rows.clear();
    for (const Json &lc : list(input, "loadCases")) {
        for (const Json &load : list(lc, "loads")) {
            const auto triple = [&load](const char *key, double scale, int digits) {
                std::string text;
                for (const Json &v : list(load, key)) {
                    text += (text.empty() ? "" : " / ") + (v.is_number() ? number(v.get<double>() * scale, digits) : std::string(kAbsent));
                }
                return text.empty() ? std::string(kAbsent) : text;
            };
            rows.push_back({str(lc, "id"), str(load, "plate"), triple("force", 1.0e-3, 2), triple("moment", 1.0e-6, 2)});
        }
    }
    table({"Caso", "Chapa", "Força x/y/z (kN)", "Momento x/y/z (kN·m)"}, rows);

    add(Block::Heading, "Malha e medida");
    table({"Item", "Valor"}, {{"Tamanho de elemento (mm)", num(mesh, "elementSize", 2)}, {"Divisões no furo", num(mesh, "holeDivisions", 0)},
                              {"Elementos", num(performance, "elements", 0)}, {"Graus de liberdade", num(performance, "dofs", 0)},
                              {"Regra na espessura", str(variant, "thicknessRule")}, {"Medida de deformação", str(variant, "strainMeasure")},
                              {"Limite de deformação plástica", percent(variant, "strainLimit")}});

    const Json &strainLimit = member(variant, "strainLimit");
    add(Block::Heading, "Chapas");
    rows.clear();
    const std::string governing = str(member(result, "governing"), "component");
    if (governing.rfind("plate:", 0) == 0) {
        rows.push_back({governing.substr(6), percent(result, "utilization")});
    }
    table({"Chapa governante", "Aproveitamento"}, rows);
    add(Block::Heading, "Parafusos");
    rows.clear();
    for (const Json &c : list(result, "cases")) {
        for (const Json &b : list(c, "bolts")) {
            rows.push_back({str(c, "id"), str(b, "group") + " #" + num(b, "position", 0), num(b, "force", 1, 1.0e-3), percent(b, "ratio")});
        }
    }
    table({"Caso", "Parafuso", "Força (kN)", "Aproveitamento"}, rows);
    add(Block::Heading, "Soldas");
    rows.clear();
    for (const Json &w : list(result, "welds")) {
        const Json &eps = member(w, "maxEquivalentPlasticStrain");
        std::string use = kAbsent;
        if (eps.is_number() && strainLimit.is_number() && strainLimit.get<double>() > 0.0) {
            use = number(100.0 * eps.get<double>() / strainLimit.get<double>(), 1) + " %";
        }
        rows.push_back({str(w, "id"), num(w, "maxEquivalentPlasticStrain", 5), use});
    }
    table({"Solda", "ε pl máx.", "Aproveitamento"}, rows);

    add(Block::Heading, "Momento-rotação (INDICATIVO)");
    bool any = false;
    for (const Json &c : list(result, "cases")) {
        const Json &r = member(c, "rigidity");
        if (!r.is_object()) {
            continue;
        }
        any = true;
        add(Block::Text, "Caso " + str(c, "id") + ": Mj,Rd = " + num(r, "mjRd", 2, 1.0e-6) + " kN·m; Sj,ini = " + num(r, "sjIni", 1, 1.0e-6)
                             + " kN·m/rad; φCd = " + num(r, "phiCd", 3, 1.0e3) + " mrad");
        rows.clear();
        std::vector<std::pair<double, double>> points;
        for (const Json &p : list(r, "points")) {
            rows.push_back({num(p, "moment", 2, 1.0e-6), num(p, "rotation", 3, 1.0e3)});
            if (member(p, "moment").is_number() && member(p, "rotation").is_number()) {
                points.push_back({p["rotation"].get<double>() * 1.0e3, p["moment"].get<double>() * 1.0e-6});
            }
        }
        table({"Momento (kN·m)", "Rotação (mrad)"}, rows);
        out.push_back({Block::Chart, {}, {}, std::move(points)});
    }
    if (!any) {
        add(Block::Text, std::string(kAbsent) + " nenhum caso tem momento aplicado.");
    }

    add(Block::Heading, "Lista de materiais (peças do modelo)");
    rows.clear();
    double total = 0.0;
    bool complete = !list(input, "plates").empty();
    for (const Json &p : list(input, "plates")) {
        double area = 0.0;
        const Json &t = member(p, "thickness");
        std::string mass = kAbsent;
        if (plateArea(p, area) && t.is_number()) {
            const double kg = area * t.get<double>() * kSteelDensity;
            total += kg;
            mass = number(kg, 3);
        } else {
            complete = false;
        }
        rows.push_back({"Chapa " + str(p, "id"), "1", str(p, "material") + ", t = " + num(p, "thickness", 2) + " mm", mass});
    }
    for (const Json &g : list(input, "boltGroups")) {
        rows.push_back({"Parafuso " + str(g, "id"), std::to_string(list(g, "positions").size()),
                        "d = " + num(g, "diameter", 1) + " mm, fub = " + num(g, "fub", 0) + " MPa, aperto " + num(g, "gripLength", 1) + " mm", kAbsent});
    }
    for (const Json &w : list(input, "welds")) {
        rows.push_back({"Solda " + str(w, "id"), "1", "garganta " + num(w, "throat", 1) + " mm, comprimento " + kAbsent, kAbsent});
    }
    rows.push_back({"Total das chapas", "", "", complete ? number(total, 3) : std::string(kAbsent)});
    table({"Peça", "Qtd.", "Descrição", "Massa (kg)"}, rows);
    add(Block::Text, "Massa calculada com 7850 kg/m³, já descontados furos e recortes. Com simetria, a lista traz só a parte modelada (ver premissas).");

    add(Block::Heading, "Premissas e avisos");
    for (const char *key : {"assumptions", "warnings"}) {
        for (const Json &a : list(result, key)) {
            if (a.is_string()) {
                add(Block::Text, a.get<std::string>());
            }
        }
    }
    if (list(result, "assumptions").empty() && list(result, "warnings").empty()) {
        add(Block::Text, kAbsent);
    }
    return out;
}

/// HTML e o HTML dentro do Markdown: <, > e & viram entidades.
std::string escape(const std::string &s)
{
    std::string out;
    for (const char c : s) {
        if (c == '<') {
            out += "&lt;";
        } else if (c == '>') {
            out += "&gt;";
        } else if (c == '&') {
            out += "&amp;";
        } else if (c == '"') {
            out += "&quot;";
        } else if (c == '\n' || c == '\r') {
            out += ' ';
        } else {
            out += c;
        }
    }
    return out;
}

std::string cell(const std::string &s)
{
    std::string out;
    for (const char c : escape(s)) {
        if (c == '|') {
            out += '\\';
        }
        out += c;
    }
    return out;
}

std::string chart(const std::vector<std::pair<double, double>> &points)
{
    double x = 0.0, y = 0.0;
    for (const auto &[r, m] : points) {
        x = std::max(x, std::abs(r));
        y = std::max(y, std::abs(m));
    }
    if (points.size() < 2 || x <= 0.0 || y <= 0.0) {
        return {};
    }
    std::string line;
    for (const auto &[r, m] : points) {
        char buffer[64];
        std::snprintf(buffer, sizeof buffer, "%.1f,%.1f ", 40.0 + 540.0 * std::abs(r) / x, 280.0 - 250.0 * std::abs(m) / y);
        line += buffer;
    }
    return "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 600 320\" width=\"600\" role=\"img\" aria-label=\"Momento-rotação\">"
           "<path d=\"M40 20V280H590\" fill=\"none\" stroke=\"#555\"/><polyline fill=\"none\" stroke=\"#0d7fb9\" stroke-width=\"2\" points=\""
           + line + "\"/><text x=\"44\" y=\"18\" font-size=\"12\">M máx. " + number(y, 2) + " kN·m</text><text x=\"440\" y=\"300\" font-size=\"12\">φ máx. "
           + number(x, 3) + " mrad</text></svg>\n";
}

} // namespace

Memorial buildMemorial(const Json &input, const Json &result)
{
    Memorial out;
    out.html = "<!doctype html>\n<html lang=\"pt-BR\"><head><meta charset=\"utf-8\"><title>Memorial CBFEM</title><style>"
               "body{font-family:Segoe UI,Arial,sans-serif;max-width:60em;margin:2em auto;color:#1b2430}h1,h2{color:#0a6a9b}"
               "table{border-collapse:collapse;margin:.6em 0}th,td{border:1px solid #c4d0da;padding:3px 8px;text-align:left}th{background:#f2f5fa}"
               "</style></head><body>\n";
    for (const Block &b : blocks(input, result)) {
        switch (b.kind) {
        case Block::Title:
            out.markdown += "# " + escape(b.text) + "\n\n";
            out.html += "<h1>" + escape(b.text) + "</h1>\n";
            break;
        case Block::Heading:
            out.markdown += "## " + escape(b.text) + "\n\n";
            out.html += "<h2>" + escape(b.text) + "</h2>\n";
            break;
        case Block::Text:
            out.markdown += escape(b.text) + "\n\n";
            out.html += "<p>" + escape(b.text) + "</p>\n";
            break;
        case Block::Table:
            out.html += "<table>";
            for (std::size_t i = 0; i < b.rows.size(); ++i) {
                const std::string tag = i == 0 ? "th" : "td";
                out.html += "<tr>";
                out.markdown += "|";
                for (const std::string &value : b.rows[i]) {
                    out.html += "<" + tag + ">" + escape(value) + "</" + tag + ">";
                    out.markdown += " " + cell(value) + " |";
                }
                out.html += "</tr>";
                out.markdown += "\n";
                if (i == 0) {
                    out.markdown += "|";
                    for (std::size_t k = 0; k < b.rows[0].size(); ++k) {
                        out.markdown += " --- |";
                    }
                    out.markdown += "\n";
                }
            }
            out.html += "</table>\n";
            out.markdown += "\n";
            break;
        case Block::Chart:
            out.html += chart(b.points);
            break;
        }
    }
    out.html += "</body></html>\n";
    return out;
}

} // namespace cbfem::report
