"""Executor unico da validacao contra o IDEA (Adendo 6): um comando, um calculo por vez, cache por hash das entradas, so localhost.
  python rodar_todos.py [--casos tf10 tf25 ...] [--nossos nossos.json]
Sem D:\\Validacao_IDEA\\AUTORIZADO_1.txt (um calculo: tf10) ou AUTORIZADO_LOTE.txt o IDEA NAO e chamado: o resultado e "aguardando
autorizacao". Se o IDEA pedir login/ativacao, ou responder cota, cobranca ou licenca Basic, para e relata (nao contorna).
Tudo do IDEA (cache, projetos, logs) fica FORA do repositorio."""

# Adendo 16 (12/12/2026): o dono tem licenca do IDEA, mas ela NAO cobre a API. Nada abaixo e executado.
raise SystemExit("IDEA: a licenca nao cobre a API; o IDEA e executado so a mao pelo dono (Adendo 16)")
import argparse
import ctypes
import json
import os
import sys
import threading
import time

import comparar
import gerador_idea

DEFAULT_IDEA_DIR = r"D:\Validacao_IDEA"
MIN_FREE_GB = 6.0
ONE_CASE = "tf10"
STOP_WORDS = ("login", "ativa", "activation", "quota", "cota", "cobran", "billing", "basic", "licen", "license", "unauthorized", "401", "402", "403")


class StopItem(RuntimeError):
    """Parada obrigatoria: pediu interacao do dono, login, ativacao, cota, cobranca ou licenca Basic."""


def authorization(idea_dir):
    def has(name):
        return os.path.isfile(os.path.join(idea_dir, name))
    if has("AUTORIZADO_LOTE.txt"):
        return "lote"
    if has("AUTORIZADO_1.txt"):
        return "um"
    return "nenhuma"


def allowed(auth, case_id):
    return auth == "lote" or (auth == "um" and case_id == ONE_CASE)


def free_memory_gb():
    class Status(ctypes.Structure):
        _fields_ = [("dwLength", ctypes.c_ulong), ("dwMemoryLoad", ctypes.c_ulong), ("ullTotalPhys", ctypes.c_ulonglong),
                    ("ullAvailPhys", ctypes.c_ulonglong), ("ullTotalPageFile", ctypes.c_ulonglong), ("ullAvailPageFile", ctypes.c_ulonglong),
                    ("ullTotalVirtual", ctypes.c_ulonglong), ("ullAvailVirtual", ctypes.c_ulonglong), ("ullAvailExtendedVirtual", ctypes.c_ulonglong)]
    s = Status()
    s.dwLength = ctypes.sizeof(Status)
    ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(s))
    return s.ullAvailPhys / 2.0 ** 30


def require_outside_repo(path, repo):
    a, b = os.path.abspath(path), os.path.abspath(repo)
    if a == b or a.startswith(b + os.sep):
        raise ValueError("dados do IDEA nao ficam no repositorio: " + path)
    return a


def _call_with_timeout(fn, arg, seconds):
    box = {}

    def work():
        try:
            box["value"] = fn(arg)
        except BaseException as error:   # noqa: BLE001 - repassado ao chamador
            box["error"] = error
    t = threading.Thread(target=work, daemon=True)
    t.start()
    t.join(seconds)
    if t.is_alive():
        raise StopItem("tempo limite")
    if "error" in box:
        raise box["error"]
    return box["value"]


def executar(ids, idea_dir=DEFAULT_IDEA_DIR, idea_runner=None, our_runner=None, free_gb=free_memory_gb, log_path=None, cache_dir=None,
             overrides=None, timeout_s=3600, doc=None):
    doc = doc or gerador_idea.load_cases()
    auth = authorization(idea_dir)
    cache_dir = cache_dir or os.path.join(idea_dir, "cache")
    log_path = log_path or os.path.join(idea_dir, "rodada.log")
    for p in (cache_dir, os.path.dirname(log_path)):
        os.makedirs(p, exist_ok=True)

    def log(entry):
        with open(log_path, "a", encoding="utf-8") as f:
            f.write(json.dumps(dict(entry, t=time.strftime("%Y-%m-%d %H:%M:%S")), ensure_ascii=False) + "\n")

    results, stopped = [], None
    for case_id in ids:
        spec = dict(gerador_idea.spec(doc, case_id), **((overrides or {}).get(case_id) or {}))
        digest = gerador_idea.input_hash(spec)
        ours = our_runner(spec) if our_runner else None
        cached = os.path.join(cache_dir, digest + ".json")
        idea = None
        if os.path.isfile(cached):
            with open(cached, encoding="utf-8") as f:
                idea = dict(json.load(f), status="ok", cache=True)
        elif stopped:
            idea = {"status": "parado: " + stopped}
        elif not allowed(auth, case_id):
            idea = {"status": "aguardando autorizacao"}
        elif free_gb() < MIN_FREE_GB:
            idea = {"status": "memoria insuficiente"}
        elif idea_runner is None:
            idea = {"status": "sem executor"}
        else:
            try:
                value = _call_with_timeout(idea_runner, spec, timeout_s)
                idea = dict(value, status="ok")
                with open(cached, "w", encoding="utf-8") as f:
                    json.dump(value, f, ensure_ascii=False)
            except StopItem as error:
                stopped = str(error)
                idea = {"status": "parado: " + stopped}
        log({"caso": case_id, "hash": digest, "auth": auth, "idea": idea.get("status"), "cache": idea.get("cache", False)})
        comparison = comparar.compare_case(ours, idea) if ours and idea.get("status") == "ok" else None
        results.append({"caso": case_id, "ours": ours, "idea": idea, "comparacao": comparison, "hash": digest})
    return results


def resumo(results):
    rows = []
    for r in results:
        c = r["comparacao"]
        if c:
            rows.append({"caso": r["caso"], "razao": c["razao_resistencia"], "erro_pct": c["erro_resistencia_pct"],
                         "componente": (r["ours"] or {}).get("componente", ""), "mesmo_componente": c["mesmo_componente"]})
        else:
            rows.append({"caso": r["caso"], "razao": None, "erro_pct": None, "componente": r["idea"]["status"], "mesmo_componente": False})
    return comparar.summary_table(rows)


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--casos", nargs="*", default=None)
    ap.add_argument("--nossos", help="JSON {caso: {resistencia_kN, componente, forcas_parafuso_kN}} do nosso modulo")
    ap.add_argument("--host", help="cbfem_host.exe: o lado nosso sai direto dele (precisa de --host-testes)")
    ap.add_argument("--host-testes", help="cbfem_host_tests.exe, que grava a entrada do T-stub do livro")
    ap.add_argument("--idea-dir", default=DEFAULT_IDEA_DIR)
    ap.add_argument("--derivada", help="grava a tabela derivada (caso, razao, erro) neste arquivo")
    a = ap.parse_args(argv)
    doc = gerador_idea.load_cases()
    ids = a.casos or [c["id"] for c in doc["tstub"]["casos"]]
    ours_table = {}
    if a.nossos:
        with open(a.nossos, encoding="utf-8") as f:
            ours_table = json.load(f)
    our_runner = (lambda s: ours_table.get(s["id"])) if a.nossos else None
    if a.host:
        import host_nosso
        our_runner = host_nosso.real_runner(a.host, a.host_testes)
    runner = None   # o executor real do IDEA so e ligado com autorizacao (idea_runner_real em idea_execucao.py)
    if authorization(a.idea_dir) != "nenhuma":
        import idea_execucao
        runner = idea_execucao.idea_runner_real
    res = executar(ids, idea_dir=a.idea_dir, idea_runner=runner, our_runner=our_runner)
    print(resumo(res))
    if a.derivada:
        comparar.write_derived(a.derivada, [{"caso": r["caso"], "razao": (r["comparacao"] or {}).get("razao_resistencia"),
                                             "erro_pct": (r["comparacao"] or {}).get("erro_resistencia_pct"),
                                             "componente": (r["ours"] or {}).get("componente", ""),
                                             "mesmo_componente": (r["comparacao"] or {}).get("mesmo_componente", False)} for r in res])
    return 0


if __name__ == "__main__":
    sys.exit(main())
