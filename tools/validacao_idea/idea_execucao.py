"""Executor REAL do IDEA (so e importado com autorizacao do dono por arquivo). NAO TESTADO contra o servico: os pontos marcados
CONFIRMAR dependem da primeira execucao autorizada (um calculo, tf10). Servico so em localhost; para ao ver login, ativacao,
cota, cobranca ou licenca Basic (StopItem) e nunca tenta contornar."""

# Adendo 16 (12/12/2026): o dono tem licenca do IDEA, mas ela NAO cobre a API. Nada abaixo e executado.
raise SystemExit("IDEA: a licenca nao cobre a API; o IDEA e executado so a mao pelo dono (Adendo 16)")
import idea_client
import idea_harness
import gerador_idea
import rodar_todos

LOAD_STEP = "esforco"


def _stop_if_blocked(error):
    text = (str(error) or "").lower()
    if any(w in text for w in rodar_todos.STOP_WORDS):
        raise rodar_todos.StopItem("o servico respondeu: " + str(error)[:120])
    raise error


def bolt_forces(raw):
    """Forcas por parafuso dos resultados brutos (JSON). CONFIRMAR as chaves na primeira execucao: procura listas sob chaves com
    'bolt' cujos itens tenham um campo numerico com 'tension'/'axial' no nome."""
    found = []

    def walk(node, under_bolt=False):
        if isinstance(node, dict):
            if under_bolt:
                for k, v in node.items():
                    if isinstance(v, (int, float)) and any(w in k.lower() for w in ("tension", "axial")):
                        found.append(float(v))
                        break
            for k, v in node.items():
                walk(v, under_bolt or "bolt" in k.lower())
        elif isinstance(node, list):
            for v in node:
                walk(v, under_bolt)
    walk(raw)
    return found


def idea_runner_real(spec, base="http://localhost:5000", low_kN=5.0, high_kN=2000.0):
    client = idea_client.IdeaClient(base)
    ctx = {}
    try:
        client.connect()
        steps = gerador_idea.build_plan(spec, 1.0)
        ctx = idea_harness.run_plan(client, steps)
        state = {"raw": None}

        def evaluate(factor):
            # CONFIRMAR: troca do esforco por delete + post do mesmo corpo com a nova carga (em N)
            load = [s for s in gerador_idea.build_plan(spec, factor * 1000.0) if s["name"] == LOAD_STEP][0]
            if ctx.get("loadEffect") is not None:
                client.delete("/projects/%s/connections/%s/load-effects/%s" % (ctx["project"], ctx["connection"], ctx["loadEffect"]))
            body = idea_harness._fill(load["body"], ctx)
            ctx["loadEffect"] = client.post(idea_harness._fill(load["path"], ctx), body)["id"]
            check = client.calculate(ctx["project"], ctx["connection"], [ctx["loadEffect"]])
            check = dict(check[0] if isinstance(check, list) else check, strain_limit=spec["strain_limit"])
            state["raw"] = client.raw_results(ctx["project"], ctx["connection"], [ctx["loadEffect"]])
            return _split(idea_harness.utilization(check))
        found = idea_harness.find_resistance(evaluate, low_kN, high_kN)
        evaluate(found["factor"])
        return {"resistencia_kN": found["factor"], "componente": found["component"].split(":")[0], "forcas_parafuso_kN": bolt_forces(state["raw"]),
                "campos": [], "chamadas": found["calls"]}
    except idea_client.IdeaError as error:
        _stop_if_blocked(error)
    finally:
        try:
            if client.client_id and ctx.get("project"):
                client.close(ctx["project"])
        except Exception:   # noqa: BLE001 - fechamento e melhor esforco
            pass


def _split(pair):
    name, value = pair
    return value, name
