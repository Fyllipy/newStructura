// Utilitario de validacao da Fase 6 (no estilo de docs/validacao_mecway/val_dump.cpp):
// le docs/validacao_alavanca/casos.csv e avalia CADA caso chamando DIRETAMENTE o codigo real de
// src/design/ColumnFlangeLever.cpp e src/design/TStub.cpp (sem reimplementar formula em Python).
//
// Avalia com coeficientes NOMINAIS (gamma = 1.0, comparacao mecanica contra MEF/ensaio, §3.3)
// e tambem com os coeficientes normativos padrao (NBR gamma_a1=1.10, gamma_a2=1.35; EN gamma_M0=1.0, gamma_M2=1.25).

#include "design/ColumnFlangeLever.h"
#include "design/ConnectionHelpers.h"
#include "design/TStub.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::vector<std::string> splitCsvLine(const std::string &line)
{
    std::vector<std::string> cols;
    std::string cur;
    bool inQuotes = false;
    for (char ch : line) {
        if (ch == '"') {
            inQuotes = !inQuotes;
        } else if (ch == ',' && !inQuotes) {
            cols.push_back(cur);
            cur.clear();
        } else if (ch != '\r') {
            cur.push_back(ch);
        }
    }
    cols.push_back(cur);
    return cols;
}

double toDouble(const std::string &s)
{
    return s.empty() ? 0.0 : std::strtod(s.c_str(), nullptr);
}

int toInt(const std::string &s)
{
    return s.empty() ? 0 : std::atoi(s.c_str());
}

} // namespace

int main(int argc, char **argv)
{
    if (argc < 3) {
        std::fprintf(stderr, "uso: lever_dump <casos.csv> <prog_dump.json>\n");
        return 2;
    }
    std::ifstream in(argv[1]);
    if (!in) {
        std::fprintf(stderr, "erro ao abrir %s\n", argv[1]);
        return 3;
    }

    namespace C = Structura::Design::Connections;
    namespace TS = Structura::Design::TStub;

    std::string headerLine;
    std::getline(in, headerLine);
    const auto headers = splitCsvLine(headerLine);
    auto colIdx = [&](const std::string &name) -> int {
        for (std::size_t i = 0; i < headers.size(); ++i) {
            if (headers[i] == name) return static_cast<int>(i);
        }
        return -1;
    };

    std::ofstream out(argv[2]);
    if (!out) {
        std::fprintf(stderr, "erro ao gravar %s\n", argv[2]);
        return 4;
    }
    out << "{\n  \"cases\": [\n";
    bool first = true;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        const auto c = splitCsvLine(line);
        if (c.size() < headers.size()) continue;
        auto getS = [&](const std::string &k) { int i = colIdx(k); return i >= 0 ? c[static_cast<std::size_t>(i)] : std::string {}; };
        auto getD = [&](const std::string &k) { return toDouble(getS(k)); };
        auto getI = [&](const std::string &k) { return toInt(getS(k)); };

        const std::string caseId = getS("case_id");
        const int etapa = getI("etapa");
        const std::string specType = getS("specimen_type");
        if (specType == "cantilever") {
            if (!first) out << ",\n";
            first = false;
            out << "    {\"case_id\": \"" << caseId << "\", \"etapa\": " << etapa << ", \"specimen_type\": \"cantilever\"}";
            continue;
        }

        const double tf = getD("tf");
        const double tw = getD("tw");
        const double rFillet = getD("r");
        const double aw = getD("aw");
        const double bf = getD("bf");
        const double fy = getD("fy_flange");
        const double fu = getD("fu_flange");
        const int rows = std::max(1, getI("rows"));
        const double pitch = getD("p");
        const double g = getD("g");
        const double bLength = getD("b_length");
        const double db = getD("db");
        const double d0 = getD("d0");
        const double dw = getD("dw");
        const double fub = getD("fub");

        // Geometria da mesa conforme ColumnFlangeLever.cpp
        const double bLiteral = (g - tw) / 2.0;
        const double rEffective = rFillet > 0.0 ? rFillet : (aw * std::sqrt(2.0));
        const double mEn = bLiteral - 0.8 * rEffective;
        const double aEdge = (bf - g) / 2.0;
        const double dh = d0 > 0.0 ? d0 : C::standardHoleDiameter(db);
        const int dbRounded = static_cast<int>( std::lround(db) );
        double as = TS::boltStressArea(dbRounded);
        if (as <= 0.0) {
            as = 0.7854 * (db - 0.9382 * 1.75) * (db - 0.9382 * 1.75);
        }
        const double abGross = 0.25 * 3.14159265358979 * db * db;

        // 1) Camada A (NBR 6.3.5.4 via nbrPryingRowResistance de ColumnFlangeLever.cpp)
        // Em ensaio T-stub de comprimento finito bLength, a borda longitudinal e e_ext = (bLength - (rows-1)*p)/2;
        // em coluna continua (column_plate), e_ext >= 1.75*b.
        const bool finiteTStub = (specType == "tstub_sym");
        const double eLong = finiteTStub ? std::max(5.0, 0.5 * (bLength - (rows - 1) * pitch)) : 1.0e6;
        auto rowTribP = [&](int rowIdx, double bRef) {
            double pRow = 0.0;
            pRow += (rowIdx == 0) ? std::min(eLong, 1.75 * bRef) : std::min(0.5 * pitch, 1.75 * bRef);
            pRow += (rowIdx == rows - 1) ? std::min(eLong, 1.75 * bRef) : std::min(0.5 * pitch, 1.75 * bRef);
            return pRow;
        };

        // Resistencia nominal do parafuso:
        // - NBR nominal (gamma_a2 = 1.0): 0.75 * Ab * fub (6.3.3.1, que aproxima As * fub)
        // - Em T-stub ensaiado com As conhecida e fub medido em tracao direta: Ft,u = As * fub
        const double boltNomNbr = 0.75 * abGross * fub;   // N, gamma_a2 = 1.0
        const double boltDesNbr = 0.75 * abGross * fub / 1.35;

        double rNbrNomSum_bLit = 0.0;
        double rNbrDesSum_bLit = 0.0;
        double rNbrNomSum_bM = 0.0;
        for (int rIdx = 0; rIdx < rows; ++rIdx) {
            const double pLit = rowTribP(rIdx, bLiteral);
            rNbrNomSum_bLit += C::nbrPryingRowResistance(tf, bLiteral, aEdge, pLit, db, dh, fu, 1.0, boltNomNbr);
            rNbrDesSum_bLit += C::nbrPryingRowResistance(tf, bLiteral, aEdge, pLit, db, dh, fu, 1.10, boltDesNbr);
            const double pM = rowTribP(rIdx, mEn);
            rNbrNomSum_bM += C::nbrPryingRowResistance(tf, mEn, aEdge, pM, db, dh, fu, 1.0, boltNomNbr);
        }

        // 2) Camada B (EN 1993-1-8 Metodo 2 via TStub::columnFlange / TStub::resistance de TStub.cpp)
        TS::EnCoefficients coefNom;
        coefNom.gammaM0 = 1.0;
        coefNom.gammaM2 = 1.0;
        coefNom.k2 = 1.0;   // nominal puro (Ft,u = As * fub, Mpl = 0.25 * leff * tf^2 * fy)

        TS::EnCoefficients coefDes;   // padrao EN (gammaM0=1.0, gammaM2=1.25, k2=0.9)

        double enNomkn = 0.0;
        double enDeskn = 0.0;
        int enNomMode = 0;
        if (finiteTStub) {
            // Para especime T-stub de comprimento total bLength: leff <= bLength!
            TS::Geometry geom;
            geom.m = mEn;
            geom.e = aEdge;
            geom.emin = aEdge;
            geom.ew = (dw > 0.0 ? dw : 1.8 * db) / 4.0;
            TS::EffectiveLength el;
            if (rows == 1) {
                const TS::EffectiveLength iso = TS::columnFlangeRow(mEn, aEdge);
                el.circular = std::min(iso.circular, bLength);
                el.nonCircular = std::min(iso.nonCircular, bLength);
            } else {
                const TS::EffectiveLength grp = TS::columnFlangeGroup(mEn, aEdge, std::vector<double>(static_cast<std::size_t>(rows - 1), pitch));
                el.circular = std::min(grp.circular, bLength);
                el.nonCircular = std::min(grp.nonCircular, bLength);
            }
            const double boltU = TS::boltTensionResistance(fub, as, coefNom);
            const TS::Modes mNom = TS::resistance(geom, el, tf, {fy}, {boltU, 2 * rows}, coefNom, TS::Method::Two, "TStub ensaio");
            if (mNom.valid) {
                enNomkn = mNom.resistance / 1e3;
                enNomMode = mNom.governing;
            }
            const double boltRdEn = TS::boltTensionResistance(fub, as, coefDes);
            const TS::Modes mDes = TS::resistance(geom, el, tf, {fy}, {boltRdEn, 2 * rows}, coefDes, TS::Method::Two, "TStub EN design");
            if (mDes.valid) {
                enDeskn = mDes.resistance / 1e3;
            }
        } else {
            TS::ColumnFlangeInput cf;
            cf.m = mEn;
            cf.e = aEdge;
            cf.emin = aEdge;
            cf.tf = tf;
            cf.fy = fy;
            const TS::HeadWidth hw = TS::boltHeadWidth(dbRounded);
            cf.ew = (dw > 0.0 ? dw : hw.acrossPoints) / 4.0;
            cf.rows = rows;
            if (rows > 1) {
                cf.rowSpacings.assign(static_cast<std::size_t>(rows - 1), pitch);
            }
            cf.boltFtRd = TS::boltTensionResistance(fub, as, coefNom);
            const TS::ColumnFlangeResult resNom = TS::columnFlange(cf, coefNom, TS::Method::Two);
            if (resNom.valid) {
                enNomkn = resNom.total / 1e3;
                enNomMode = resNom.rows.empty() ? 0 : resNom.rows.front().isolated.governing;
            }
            cf.boltFtRd = TS::boltTensionResistance(fub, as, coefDes);
            const TS::ColumnFlangeResult resDes = TS::columnFlange(cf, coefDes, TS::Method::Two);
            if (resDes.valid) {
                enDeskn = resDes.total / 1e3;
            }
        }

        // Candidatas §3.1 para 2+ fileiras (mantendo NBR 6.3.5.4 como nucleo):
        // - Candidata A-1: NBR 6.3.5.4 com largura tributaria de grupo efetiva limitada pela razao leff_grupo / (rows * leff_isol)
        // - Candidata A-2: envelope min(NBR 6.3.5.4 b_literal, mecanismo de grupo de linhas de plastificacao)
        double candA1NomKn = rNbrNomSum_bLit / 1e3;
        double candA2NomKn = std::min(rNbrNomSum_bLit / 1e3, enNomkn > 0.0 ? enNomkn : rNbrNomSum_bLit / 1e3);
        if (rows >= 2) {
            const TS::EffectiveLength iso = TS::columnFlangeRow(bLiteral, aEdge);
            const TS::EffectiveLength grp = TS::columnFlangeGroup(bLiteral, aEdge, std::vector<double>(static_cast<std::size_t>(rows - 1), pitch));
            const double leffIso1 = std::min(iso.circular, iso.nonCircular);
            const double leffGrp1 = std::min(grp.circular, grp.nonCircular);
            const double groupRatio = (rows * leffIso1 > 0.0) ? std::min(1.0, leffGrp1 / (rows * leffIso1)) : 1.0;
            const double pGrouped = (3.5 * bLiteral) * groupRatio;
            const double rPerRowA1 = C::nbrPryingRowResistance(tf, bLiteral, aEdge, pGrouped, db, dh, fu, 1.0, boltNomNbr);
            candA1NomKn = (rows * rPerRowA1) / 1e3;
        }

        if (!first) out << ",\n";
        first = false;
        out << "    {\n"
            << "      \"case_id\": \"" << caseId << "\",\n"
            << "      \"etapa\": " << etapa << ",\n"
            << "      \"specimen_type\": \"" << specType << "\",\n"
            << "      \"rows\": " << rows << ",\n"
            << "      \"b_literal_mm\": " << bLiteral << ",\n"
            << "      \"m_en_mm\": " << mEn << ",\n"
            << "      \"a_edge_mm\": " << aEdge << ",\n"
            << "      \"as_mm2\": " << as << ",\n"
            << "      \"nbr_nom_blit_kn\": " << (rNbrNomSum_bLit / 1e3) << ",\n"
            << "      \"nbr_des_blit_kn\": " << (rNbrDesSum_bLit / 1e3) << ",\n"
            << "      \"nbr_nom_bm_kn\": " << (rNbrNomSum_bM / 1e3) << ",\n"
            << "      \"cand_a1_nom_kn\": " << candA1NomKn << ",\n"
            << "      \"cand_a2_nom_kn\": " << candA2NomKn << ",\n"
            << "      \"en_nom_kn\": " << enNomkn << ",\n"
            << "      \"en_des_kn\": " << enDeskn << ",\n"
            << "      \"en_nom_mode\": " << enNomMode << "\n"
            << "    }";
    }
    out << "\n  ]\n}\n";
    return 0;
}
