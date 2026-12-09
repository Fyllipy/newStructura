"""Lado 'nosso' das comparacoes, direto do cbfem_host (Adendo 7, 1.1). So biblioteca padrao; nao toca o IDEA.

O host calcula o T-stub do livro (quarto de simetria). Os casos cuja geometria nao e a do livro (parafuso, garganta) ficam
'nao mapeados' ate o gerador do modelo aceitar parametros: o runner devolve None e o executor segue sem comparacao.
As nove variantes do protocolo (regra de espessura x medida de deformacao) sao todas calculadas; nenhuma e escolhida.
"""
import copy
import json
import os
import subprocess
import tempfile

RULES = ("lobatto5", "lobatto9", "simpson5")
MEASURES = {"a": "equivalentPlasticPointPeak", "b": "equivalentPlasticNonlocalMean", "c": "equivalentPlasticElementMean"}
DEFAULT_VARIANT = ("lobatto5", "a")
HOST_TIMEOUT_S = 1800


def protocol_variants():
    return [(r + "/" + m, (r, m)) for r in RULES for m in MEASURES]


def variant_input(document, rule, measure):
    """Copia da entrada com a variante. O padrao (Lobatto 5, medida a) devolve a entrada igual, versao 1, bit a bit."""
    out = copy.deepcopy(document)
    if (rule, measure) == DEFAULT_VARIANT:
        return out
    out["version"] = 2
    out["numerics"] = {"thicknessRule": rule}
    out.setdefault("criterion", {})["strainMeasure"] = MEASURES[measure]
    return out


def interpret(document, result):
    """result.json do host -> o formato que o comparador entende (kN)."""
    if result.get("status") != "ok":
        return {"resistencia_kN": None, "componente": "", "forcas_parafuso_kN": [], "campos": [],
                "aviso": "host: " + str(result.get("failure") or result.get("status"))}
    quarter = abs(document["loadCases"][0]["loads"][0]["force"][2])
    component = (result.get("governing") or {}).get("component", "")
    return {"resistencia_kN": result["loadFactorAtLimit"] * 4.0 * quarter / 1000.0, "componente": component.split(":")[0],
            "forcas_parafuso_kN": [b["force"] / 1000.0 for b in result.get("bolts", [])], "campos": [], "aviso": ""}


def make_runner(dump_input, run_host):
    """dump_input(spec) -> entrada do host ou None (nao mapeado); run_host(entrada, (regra, medida)) -> result.json."""
    def runner(spec):
        document = dump_input(spec)
        if document is None:
            return None
        variants = {}
        primary = None
        for name, (rule, measure) in protocol_variants():
            ours = interpret(document, run_host(variant_input(document, rule, measure), (rule, measure)))
            variants[name] = ours["resistencia_kN"]
            if (rule, measure) == DEFAULT_VARIANT:
                primary = ours
        primary = dict(primary)
        primary["variantes"] = variants
        return primary
    return runner


BOOK_WELD = {True: 13.5, False: 10.0}   # garganta do livro por faixa de tf (>= 25 mm)


def real_runner(host_exe, tests_exe, work_dir=None):
    """Runner de verdade: gera a entrada com `cbfem_host_tests --dump-input` e roda `cbfem_host --job`. Tudo fora do repositorio."""
    work = work_dir or tempfile.mkdtemp(prefix="cbfem_nosso_")

    def dump(spec):
        if spec["bolt"] != "M24 8.8" or spec["aw"] != BOOK_WELD[spec["tf"] >= 25.0] or (spec["w"], spec["b"], spec["tw"], spec["bf"]) != (165.0, 100.0, 20.0, 300.0):
            return None
        path = os.path.join(work, "entrada_%s.json" % spec["tf"])
        subprocess.run([tests_exe, "--dump-input", path, repr(float(spec["tf"]))], check=True, timeout=120)
        with open(path, encoding="utf-8") as f:
            document = json.load(f)
        document["fields"] = {"every": 0}   # so o numero; sem campos VTU
        return document

    def run(document, variant):
        job = os.path.join(work, "job_%s_%s" % variant)
        os.makedirs(job, exist_ok=True)
        with open(os.path.join(job, "input.json"), "w", encoding="utf-8") as f:
            json.dump(document, f)
        out = os.path.join(job, "result.json")
        if os.path.exists(out):
            os.remove(out)
        subprocess.run([host_exe, "--job", job], timeout=HOST_TIMEOUT_S, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if not os.path.exists(out):
            return {"status": "failed", "failure": "o host nao gerou result.json"}
        with open(out, encoding="utf-8") as f:
            return json.load(f)

    return make_runner(dump, run)
