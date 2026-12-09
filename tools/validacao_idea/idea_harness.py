"""Roteiro do A1 (comparacao com o IDEA StatiCa 26.1): execucao de um plano, busca da resistencia, extracao e comparacao.

SO PARA TESTE, nunca no produto nem no instalador. Biblioteca padrao apenas. Fala somente com localhost (ver idea_client.py).
NADA do IDEA e versionado: projetos, JSON bruto e malhas ficam fora do repositorio (padrao D:\\Validacao_IDEA\\); so as tabelas
derivadas (caso, razao, erro) podem ser versionadas, e so quando o dono liberar a licenca.

Estado: o plano de montagem (idea_plan.py) e um RASCUNHO baseado no OpenAPI 5.0 publicado pelo servico; os corpos exatos das
operacoes sao confirmados na primeira execucao. A execucao NAO foi feita: o servico do IDEA aguarda autorizacao de rede do dono.
Quando liberado, em etapas: UM calculo (T-stub de 10 mm), o dono confere o consumo no portal, e so entao o lote.
"""
import json
import math
import os
import re

DEFAULT_OUT = os.environ.get("IDEA_OUT", "D:\\Validacao_IDEA")


# ----------------------------------------------------------------------------- execucao de um plano
class PlanError(RuntimeError):
    pass


def _fill(value, ctx):
    """Troca {nome} pelos ids ja obtidos (em textos) e {{nome}} pelo valor inteiro (num corpo)."""
    if isinstance(value, str):
        whole = re.fullmatch(r"\{\{(\w+)\}\}", value)
        if whole:
            if whole.group(1) not in ctx:
                raise PlanError("id ainda nao obtido: " + whole.group(1))
            return ctx[whole.group(1)]
        def sub(m):
            if m.group(1) not in ctx:
                raise PlanError("id ainda nao obtido: " + m.group(1))
            return str(ctx[m.group(1)])
        return re.sub(r"\{(\w+)\}", sub, value)
    if isinstance(value, list):
        return [_fill(v, ctx) for v in value]
    if isinstance(value, dict):
        return {k: _fill(v, ctx) for k, v in value.items()}
    return value


def run_plan(client, steps, ctx=None, log=None):
    """Executa os passos em ordem. Cada passo: {name, method, path, body?, query?, save?: {chave: caminho_no_json}}.
    Devolve o contexto com os ids salvos. Para no primeiro erro (nao tenta contornar)."""
    ctx = dict(ctx or {})
    for step in steps:
        path = _fill(step["path"], ctx)
        body = _fill(step.get("body"), ctx) if "body" in step else None
        query = _fill(step.get("query"), ctx) if "query" in step else None
        if log:
            log({"step": step["name"], "method": step["method"], "path": path})
        answer = client._request(step["method"], path, body=body, query=query)
        for key, where in (step.get("save") or {}).items():
            node = answer
            for part in where.split("."):
                node = node[int(part)] if isinstance(node, list) else node[part]
            ctx[key] = node
    return ctx


# ----------------------------------------------------------------------------- resistencia por busca no fator de carga
def utilization(check):
    """Maior aproveitamento de um ConnectionCheckRes: chapas por deformacao / limite, parafusos e soldas por unityCheck.
    maxStrain vem em fracao ou em %? CONFIRMAR na primeira execucao: o limite e passado em unidades iguais as do retorno."""
    limit = check["strain_limit"]
    values = []
    for p in check.get("checkResPlate") or []:
        values.append(("plate:" + str(p.get("name")), (p.get("maxStrain") or 0.0) / limit))
    for b in check.get("checkResBolt") or []:
        values.append(("bolt:" + str(b.get("name")), b.get("unityCheck") or 0.0))
    for w in check.get("checkResWeld") or []:
        values.append(("weld:" + str(w.get("name")), w.get("unityCheck") or 0.0))
    if not values:
        raise PlanError("resultado sem verificacoes")
    return max(values, key=lambda kv: kv[1])


def find_resistance(evaluate, low, high, tolerance=0.005, maximum_calls=14):
    """Fator de carga na falha (aproveitamento = 1) por bissecao. `evaluate(f)` -> (aproveitamento, componente).
    Cada chamada e um calculo do IDEA (consome cota): o limite de chamadas e parte do protocolo."""
    calls = 0
    ulow, _ = evaluate(low)
    calls += 1
    uhigh, comp = evaluate(high)
    calls += 1
    if ulow >= 1.0:
        raise PlanError("o limite inferior ja falha: reduza `low`")
    if uhigh < 1.0:
        raise PlanError("o limite superior nao falha: aumente `high`")
    while calls < maximum_calls and (high - low) / high > tolerance:
        mid = 0.5 * (low + high)
        u, c = evaluate(mid)
        calls += 1
        if u >= 1.0:
            high, comp = mid, c
        else:
            low = mid
    return {"factor": 0.5 * (low + high), "low": low, "high": high, "component": comp, "calls": calls}


# ----------------------------------------------------------------------------- comparacao
def ratio_table(rows):
    """rows: [(caso, nosso, idea)] -> linhas derivadas {caso, razao, erro_percentual}. Sem arquivos do IDEA, so numeros."""
    out = []
    for case, ours, idea in rows:
        if not idea:
            out.append({"caso": case, "razao": None, "erro_pct": None})
            continue
        r = ours / idea
        out.append({"caso": case, "razao": r, "erro_pct": 100.0 * (r - 1.0)})
    return out


def nearest(points, target):
    best, bestd = None, math.inf
    for i, p in enumerate(points):
        d = sum((a - b) ** 2 for a, b in zip(p, target))
        if d < bestd:
            best, bestd = i, d
    return best, math.sqrt(bestd)


def compare_fields(ours, theirs, scale=1.0, max_distance=None):
    """Campo contra campo em pontos homologos. ours/theirs: [((x, y, z), valor)] (coordenadas nas mesmas unidades; `scale`
    converte as do IDEA, por exemplo 1000 de m para mm). Cada ponto nosso e pareado ao no mais proximo do IDEA; pares mais
    distantes que `max_distance` ficam de fora. Devolve estatisticas (n, erro medio, maximo, correlacao)."""
    pts = [tuple(c * scale for c in p) for p, _ in theirs]
    pairs = []
    for p, v in ours:
        i, d = nearest(pts, p)
        if i is None or (max_distance is not None and d > max_distance):
            continue
        pairs.append((v, theirs[i][1]))
    n = len(pairs)
    if n == 0:
        return {"n": 0}
    a = [x for x, _ in pairs]
    b = [y for _, y in pairs]
    ma, mb = sum(a) / n, sum(b) / n
    va = sum((x - ma) ** 2 for x in a)
    vb = sum((y - mb) ** 2 for y in b)
    cov = sum((x - ma) * (y - mb) for x, y in pairs)
    return {"n": n, "mean_abs_diff": sum(abs(x - y) for x, y in pairs) / n, "max_abs_diff": max(abs(x - y) for x, y in pairs),
            "peak_ours": max(a), "peak_idea": max(b), "peak_ratio": (max(a) / max(b)) if max(b) else None,
            "correlation": cov / math.sqrt(va * vb) if va > 0 and vb > 0 else None}


def write_derived(path, rows):
    """Tabela derivada (caso, razao, erro), a unica coisa que pode ser versionada (com a licenca liberada)."""
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write("caso;razao;erro_pct\n")
        for r in rows:
            f.write("%s;%s;%s\n" % (r["caso"], "" if r["razao"] is None else "%.4f" % r["razao"],
                                    "" if r["erro_pct"] is None else "%.2f" % r["erro_pct"]))
