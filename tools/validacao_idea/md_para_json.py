"""Conversao UNICA e reprodutivel de docs/cbfem/CASOS_IDEA.md em casos_idea.json (fonte unica dos casos).
Depois da conversao o JSON e a fonte: o gerador do IDEA e o nosso modelo leem dele; ninguem redigita dado.
Uso: python md_para_json.py   (le ../../docs/cbfem/CASOS_IDEA.md, escreve casos_idea.json)"""
import json
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
MD = os.path.join(HERE, "..", "..", "docs", "cbfem", "CASOS_IDEA.md")


def num(text):
    t = text.strip().replace("**", "").replace(",", ".")
    try:
        return float(t)
    except ValueError:
        return None


def tables(lines):
    """[(titulo_da_secao, cabecalho, linhas)] de todas as tabelas markdown."""
    out, title, i = [], "", 0
    while i < len(lines):
        if lines[i].startswith("#"):
            title = lines[i].lstrip("# ").strip()
        if lines[i].startswith("|") and i + 1 < len(lines) and re.match(r"^\|[\s\-|:]+\|$", lines[i + 1]):
            head = [c.strip() for c in lines[i].strip().strip("|").split("|")]
            rows, j = [], i + 2
            while j < len(lines) and lines[j].startswith("|"):
                rows.append([c.strip() for c in lines[j].strip().strip("|").split("|")])
                j += 1
            out.append((title, head, rows))
            i = j
            continue
        i += 1
    return out


def result_pair(text):
    """'44 (1) / 55 (1) / 115 (1)' ou '174 (1)' -> lista de (valor, modo)."""
    return [(num(m.group(1)), int(m.group(2))) for m in re.finditer(r"([\d,\.]+)\s*\((\d)\)", text)]


def main():
    lines = open(MD, encoding="utf-8").read().split("\n")
    tabs = tables(lines)
    doc = {
        "versao": 1,
        "fonte": "docs/cbfem/CASOS_IDEA.md (Wald et al., Component-based finite element design of steel connections, 2021)",
        "unidades": "mm, N, MPa; resultados do livro em kN",
        "tstub": {
            "comuns": {"fy": 235.0, "fu": 360.0, "E": 210000.0, "tw": 20.0, "bf": 300.0, "b": 100.0, "classe_parafuso_padrao": "8.8",
                       "norma_livro": "EN 1993-1-8:2005", "criterio_livro": "deformacao plastica maxima 5 %"},
            # premissas NOSSAS (nao impressas no livro); as mesmas nos dois programas; marcadas para nao virarem dado do livro
            "premissas_nossas": {   # as MESMAS de Femdll/tests/tstub_book.h; nao impressas no livro
                "furo": 26.0, "altura_alma": 100.0, "nu": 0.3, "comprimento_parafuso": "2 tf + 25",
                "parafuso": {"d": 24.0, "area_efetiva": 353.0, "fu": 800.0},
                "gammaM0": 1.0, "gammaM2": 1.25, "gamma_solda": 1.25, "beta_solda": 0.8, "metal_da_solda_fu": 360.0,
                "garganta_aw": "10 (tf < 25), 13,5 (tf >= 25) quando o caso nao a traz", "limite_deformacao": 0.05, "carga": "tracao pura"},
            "malha": {"tamanho_elemento": 4.0, "divisoes_furo": 4, "divisoes_radiais": 4},
            "casos": [],
        },
        "emenda_5_2": [], "outros": [],
    }
    seen = {}
    for title, head, rows in tabs:
        if title.startswith("Prioridade 1 —") and head[0] == "Caso":
            for r in rows:
                d = dict(zip(head, r))
                parts = [p.strip() for p in d[head[8]].split("/")]
                livro = {k: (result_pair(v) or [(None, None)])[0] for k, v in zip(("CM", "CBFEM", "RM"), parts)}
                seen[d["Caso"]] = {
                    "id": d["Caso"], "capitulo": "5.1", "tf": num(d["tf"]), "aw": num(d["aw"]), "w": num(d["w"]), "e1": num(d["e1"]),
                    "m": num(d["m"]), "e": num(d["e = n"]), "parafuso": d["Parafusos"].replace(" ", " "),
                    "livro_kN": {k: {"valor": v[0], "modo": v[1]} for k, v in livro.items() if v[0] is not None},
                }
        elif title.startswith("Prioridade 2 —") and head[0] == "Caso":
            for r in rows:
                d = dict(zip(head, r))
                livro = {}
                for k in ("CM (modo)", "CBFEM (modo)", "RM (modo)"):
                    p = result_pair(d[k])
                    if p:
                        livro[k.split()[0]] = {"valor": p[0][0], "modo": p[0][1]}
                seen[d["Caso"]] = {
                    "id": d["Caso"], "capitulo": "5.1", "tf": num(d["tf"]), "aw": num(d["aw"]), "b": num(d["b"]), "w": num(d["w"]),
                    "e1": num(d["e1"]), "m": num(d["m"]), "e": num(d["e"]), "n": num(d["n"]), "parafuso": d["Parafuso"],
                    "livro_kN": livro,
                }
    for k, v in seen.items():
        v.setdefault("b", 100.0)
        doc["tstub"]["casos"].append(v)
    doc["tstub"]["casos"].sort(key=lambda c: (c["id"] not in ("tf10", "tf25"), c["id"]))
    # exemplo 5.1.8
    doc["tstub"]["casos"].append({"id": "ex5.1.8", "capitulo": "5.1.8", "tf": 20.0, "aw": 10.0, "tw": 20.0, "bf": 300.0, "b": 100.0, "w": 165.0,
                                  "parafuso": "M24 8.8", "livro_kN": {"CBFEM": {"valor": 174.0, "modo": 1}},
                                  "utilizacao_parafusos_pct": 92.6, "utilizacao_soldas_pct": 47.4})
    # demais tabelas: ficam como dados brutos do livro (campo a campo, sem interpretar), por capitulo
    for title, head, rows in tabs:
        if title.startswith(("Prioridade 1 —", "Prioridade 2 —", "Entradas comuns")) and head[0] in ("Caso", "Dado"):
            continue
        doc["outros"].append({"secao": title, "colunas": head, "linhas": rows})
    doc["emenda_5_2"] = {
        "exemplo_5_2_4": {"chapa": [200.0, 10.0], "talas": [2, 200.0, 10.0], "parafusos": "3 x M16 8.8", "e1": 40.0, "p": 55.0, "FRd_kN": 258.0,
                          "governa": "esmagamento da chapa ligada"}}
    json.dump(doc, open(os.path.join(HERE, "casos_idea.json"), "w", encoding="utf-8", newline="\n"), ensure_ascii=False, indent=1)
    print("casos T-stub:", len(doc["tstub"]["casos"]), "; tabelas brutas:", len(doc["outros"]))


if __name__ == "__main__":
    main()
