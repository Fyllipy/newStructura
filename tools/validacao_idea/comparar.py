"""Comparacao automatica nosso x IDEA: so numeros. Nunca copia campos, malhas, JSON ou texto do IDEA para as saidas."""
import idea_harness

COLUMNS = ("caso", "razao", "erro_pct", "componente", "mesmo_componente")


def _ratio(a, b):
    return None if a is None or not b else a / b


def compare_case(ours, idea):
    out = {"aviso": ""}
    r = _ratio(ours.get("resistencia_kN"), idea.get("resistencia_kN"))
    out["razao_resistencia"] = r
    out["erro_resistencia_pct"] = None if r is None else 100.0 * (r - 1.0)
    bo, bi = ours.get("forcas_parafuso_kN") or [], idea.get("forcas_parafuso_kN") or []
    if bo and bi and len(bo) == len(bi):
        out["razao_parafusos_max"] = _ratio(max(bo), max(bi))
    else:
        out["razao_parafusos_max"] = None
        out["aviso"] = "parafusos: numeros diferentes ou ausentes (%d x %d)" % (len(bo), len(bi))
    out["mesmo_componente"] = ours.get("componente") == idea.get("componente")
    fo, fi = ours.get("campos") or [], idea.get("campos") or []
    out["campo"] = idea_harness.compare_fields(fo, fi) if fo and fi else {"n": 0}
    return out


def protocol_rows(case_id, variants, idea_value):
    """Todas as variantes do protocolo pre-registrado (medida x integracao), sem escolher nenhuma."""
    return [{"caso": case_id, "variante": k, "valor_kN": v, "razao": _ratio(v, idea_value),
             "erro_pct": None if not idea_value else 100.0 * (v / idea_value - 1.0)} for k, v in variants.items()]


def _clean(text, limit=14):
    return " ".join(str(text).split())[:limit]


def _line(row):
    r, e = row.get("razao"), row.get("erro_pct")
    return "%-14s %8s %8s  %-14s %s" % (_clean(row.get("caso"), 14), "-" if r is None else "%.3f" % r, "-" if e is None else "%+.1f%%" % e,
                                        _clean(row.get("componente", "")), "sim" if row.get("mesmo_componente") else "nao")


def summary_table(rows, max_lines=20):
    head = "caso            razao     erro  componente     igual"
    room = max_lines - 2
    body = [_line(r) for r in rows[:room]]
    foot = "mostrando %d de %d" % (len(body), len(rows))
    return "\n".join([head] + body + [foot])


def write_derived(path, rows):
    """Tabela derivada (caso, razao, erro, componente): a unica saida do IDEA que pode ser versionada, e so com a licenca liberada."""
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(";".join(COLUMNS) + "\n")
        for r in rows:
            f.write("%s;%s;%s;%s;%s\n" % (_clean(r.get("caso"), 30), "" if r.get("razao") is None else "%.4f" % r["razao"],
                                          "" if r.get("erro_pct") is None else "%.2f" % r["erro_pct"], _clean(r.get("componente", ""), 20),
                                          "sim" if r.get("mesmo_componente") else "nao"))


def three_way(case_id, ours, manual, idea, book=None):
    """Nosso, manual e IDEA (coletado a mao) lado a lado, com as distancias em %. book = resultado do IDEA impresso no livro."""
    def pct(a, b):
        r = _ratio(a, b)
        return None if r is None else 100.0 * (r - 1.0)
    return {"caso": case_id, "nosso": ours, "manual": manual, "idea": idea, "livro": book, "nosso_vs_manual_pct": pct(ours, manual),
            "nosso_vs_idea_pct": pct(ours, idea), "nosso_vs_livro_pct": pct(ours, book), "idea_vs_livro_pct": pct(idea, book)}


def three_table(rows):
    def num(v, signed=False):
        return "-" if v is None else ("%+.1f%%" % v if signed else "%.1f" % v)
    head = "caso                 nosso  manual    IDEA   livro  n/manual  n/IDEA  n/livro"
    body = ["%-18s %7s %7s %7s %7s  %8s %7s %8s" % (r["caso"], num(r["nosso"]), num(r["manual"]), num(r["idea"]), num(r["livro"]),
                                                    num(r["nosso_vs_manual_pct"], True), num(r["nosso_vs_idea_pct"], True),
                                                    num(r["nosso_vs_livro_pct"], True)) for r in rows]
    return "\n".join([head] + body)
