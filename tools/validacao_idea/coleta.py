"""Planilha de coleta do IDEA (Adendo 16, G3): um CSV por caso, preenchido a mao pelo dono. Nada aqui executa o IDEA.

  python coleta.py modelos                grava os CSV em branco em saida/ (nao sobrescreve um preenchido)
  python coleta.py tabela PASTA           le os CSV preenchidos de PASTA e imprime nosso, manual, IDEA e distancias
"""
import csv
import io
import json
import os
import sys

import comparar

HERE = os.path.dirname(os.path.abspath(__file__))
CASES = ("base_tf30", "tstub_tf10", "tstub_tf20", "tstub_tf30", "chapa_extremidade", "solda_0", "solda_45", "solda_90", "emenda_2xM16")
TEXT = ("versao_idea", "data", "norma", "tipo_de_analise", "componente_governante", "modo", "forca_chumbadores_kn", "premissas_diferentes", "observacao")

# campo, unidade, onde ler. Os caminhos de tela vem da documentacao publica e NAO foram vistos na versao do dono: ver PLANO_COLETA_IDEA.md.
FIELDS = (
    ("versao_idea", "", "Help / About"),
    ("data", "dd/mm/aaaa", "dia da rodada"),
    ("norma", "", "configuracoes do projeto: norma e edicao"),
    ("gama_m0", "", "Code setup: fatores parciais"),
    ("gama_m2", "", "Code setup: fatores parciais"),
    ("gama_c", "", "Code setup: fatores parciais (so base)"),
    ("tipo_de_analise", "EPS ou DR", "tipo de analise escolhido antes de calcular"),
    ("tamanho_malha", "mm ou numero de elementos", "Code setup: malha (tamanho minimo, maximo, elementos na maior alma ou mesa)"),
    ("limite_deformacao_plastica_pct", "%", "Code setup: deformacao plastica limite"),
    ("carga_aplicada_kn", "kN", "esforco que ficou no modelo"),
    ("carga_limite_kn", "kN", "maior carga em que todas as verificacoes passam (ou resultado da analise DR)"),
    ("fator_de_carga", "", "analise DR: fator sobre a carga aplicada"),
    ("componente_governante", "", "resumo dos resultados: item de maior utilizacao"),
    ("modo", "", "resumo dos resultados: modo ou verificacao que governa"),
    ("rigidez_inicial", "kN/mm ou MNm/rad (anotar)", "analise de rigidez (ST), se rodada"),
    ("deformacao_plastica_max_pct", "%", "resultados das chapas"),
    ("forca_parafuso_max_kn", "kN", "tabela de parafusos"),
    ("forca_chumbadores_kn", "kN, separados por |", "tabela de chumbadores (so base)"),
    ("premissas_diferentes", "", "o que o IDEA nao deixou igual ao caso (furo, material, solda...)"),
    ("observacao", "", "livre"),
)


def template(case):
    if case not in CASES:
        raise KeyError(case)
    out = io.StringIO()
    writer = csv.writer(out, delimiter=";", lineterminator="\n")
    writer.writerow(("campo", "valor", "unidade", "onde_ler"))
    for name, unit, where in FIELDS:
        writer.writerow((name, "", unit, where))
    return out.getvalue()


def _number(name, text):
    try:
        return float(text.strip().replace(",", "."))
    except ValueError:
        raise ValueError("%s: %r nao e um numero" % (name, text)) from None


def read(path):
    """CSV preenchido -> {"resistencia_kN", "campos"}; None se estiver em branco. ValueError com o campo que falta ou esta errado."""
    with open(path, encoding="utf-8-sig", newline="") as f:
        rows = list(csv.reader(f, delimiter=";"))
    known = {name for name, _, _ in FIELDS}
    values = {r[0]: r[1].strip() for r in rows[1:] if len(r) > 1 and r[0] in known and r[1].strip()}
    if not values:
        return None
    if "versao_idea" not in values:
        raise ValueError("falta versao_idea")
    numbers = {k: _number(k, v) for k, v in values.items() if k not in TEXT and k not in ("tamanho_malha", "rigidez_inicial")}
    direct = numbers.get("carga_limite_kn")
    factored = None
    if "fator_de_carga" in numbers and "carga_aplicada_kn" in numbers:
        factored = numbers["fator_de_carga"] * numbers["carga_aplicada_kn"]
    if direct is not None and factored is not None and abs(direct - factored) > 0.01 * abs(direct):
        raise ValueError("carga_limite_kn %g e fator x carga %g discordam" % (direct, factored))
    resistance = direct if direct is not None else factored
    if resistance is None:
        raise ValueError("falta carga_limite_kn, ou fator_de_carga com carga_aplicada_kn")
    return {"resistencia_kN": resistance, "campos": values}


def reference():
    with open(os.path.join(HERE, "nosso_manual.json"), encoding="utf-8") as f:
        return json.load(f)["casos"]


def table(filled):
    """Uma linha por caso; filled = {caso: retorno de read}."""
    data = reference()
    rows = []
    for case in CASES:
        d = data[case]
        got = filled.get(case)
        rows.append(comparar.three_way(case, d["nosso_kN"], d["manual_kN"], got and got["resistencia_kN"], d.get("livro_idea_kN")))
    return rows


def main(argv):
    if argv[:1] == ["modelos"]:
        for case in CASES:
            path = os.path.join(HERE, "saida", "coleta_%s.csv" % case)
            if not (os.path.exists(path) and read(path)):
                with open(path, "w", encoding="utf-8-sig", newline="\n") as f:
                    f.write(template(case))
        return 0
    if argv[:1] == ["tabela"] and len(argv) == 2:
        filled = {}
        for case in CASES:
            path = os.path.join(argv[1], "coleta_%s.csv" % case)
            if os.path.exists(path):
                got = read(path)
                if got:
                    filled[case] = got
        print(comparar.three_table(table(filled)))
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
