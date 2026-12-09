"""Gerador do IDEA a partir da FONTE UNICA de casos (casos_idea.json). Ninguem redigita dado: o mesmo JSON alimenta o nosso modelo
(parametros em Femdll/tests/tstub_book.h, conferidos por teste) e este roteiro.

Escolha do caminho (Adendo 6, item 2): a documentacao publica do IDEA (developer.ideastatica.com e o repositorio ideastatica-public)
mostra o IOM so como modelo de objetos C# (OpenModel, ConnectionData, Region2D); nao ha esquema XML nem exemplo serializado, e as
operacoes de parafusos, soldas e contato estao marcadas "WiP" no IOM. Por isso o caminho mais direto e o das operacoes da API REST
(bolt-grid, weld, load-effects, calculate) descritas no OpenAPI do proprio servico local, no mesmo script (idea_plan.plan)."""
import hashlib
import json
import os

import idea_plan

HERE = os.path.dirname(os.path.abspath(__file__))
CASES = os.path.join(HERE, "casos_idea.json")
PROTOCOL_VERSION = 1   # muda se o roteiro mudar de forma que invalide resultados em cache


def load_cases(path=CASES):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def case(doc, case_id):
    for c in doc["tstub"]["casos"]:
        if c["id"] == case_id:
            return c
    raise KeyError(case_id)


def spec(doc, case_id):
    """Entradas completas de um caso: comuns do livro + premissas nossas (iguais nos dois programas) + valores do caso."""
    t = doc["tstub"]
    c = case(doc, case_id)
    p = t["premissas_nossas"]
    common = t["comuns"]
    tf = c["tf"]
    return {
        "id": c["id"], "tf": tf, "tw": c.get("tw", common["tw"]), "bf": c.get("bf", common["bf"]), "b": c.get("b", common["b"]),
        "w": c["w"], "aw": c["aw"], "bolt": c["parafuso"], "d0": p["furo"], "fy": common["fy"], "fu": common["fu"], "E": common["E"],
        "nu": p["nu"], "gammaM0": p["gammaM0"], "gammaM2": p["gammaM2"], "strain_limit": p["limite_deformacao"],
        "grip": 2.0 * tf + 25.0, "web_height": p["altura_alma"], "mesh": t["malha"]["tamanho_elemento"], "protocolo": PROTOCOL_VERSION,
    }


def build_plan(spec_, load_newtons):
    return idea_plan.plan(spec_, load_newtons)


def input_hash(spec_):
    return hashlib.sha256(json.dumps(spec_, sort_keys=True, separators=(",", ":")).encode()).hexdigest()
