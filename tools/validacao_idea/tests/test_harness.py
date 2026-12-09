"""Testes do roteiro do A1 com SERVIDOR FALSO local: nenhuma chamada ao IDEA, nenhuma cota gasta.  python -m unittest discover tests"""
import json
import os
import sys
import threading
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import idea_client  # noqa: E402
import idea_harness as h  # noqa: E402
import idea_plan  # noqa: E402


class Fake(BaseHTTPRequestHandler):
    calls = []
    ids = {}

    def log_message(self, *a):
        pass

    def _answer(self, code, obj):
        raw = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def _handle(self):
        n = int(self.headers.get("Content-Length") or 0)
        body = json.loads(self.rfile.read(n)) if n else None
        Fake.calls.append((self.command, self.path, body, self.headers.get("ClientId")))
        if self.path.endswith("/clients/connect-client"):
            return self._answer(200, "cid-1")
        if self.path.endswith("/api/5/projects") and self.command == "POST":
            return self._answer(200, {"projectId": "p-1"})
        if "/steel" in self.path or "/bolt-" in self.path or "/welding" in self.path or "/cross-sections" in self.path or self.path.endswith("/connections"):
            Fake.ids["n"] = Fake.ids.get("n", 0) + 1
            return self._answer(200, {"id": Fake.ids["n"]})
        if "/members" in self.path:
            Fake.ids["n"] = Fake.ids.get("n", 0) + 1
            return self._answer(200, {"id": Fake.ids["n"]})
        if self.path.endswith("/load-effects"):
            return self._answer(200, {"id": 99})
        if self.path.endswith("/boom"):
            return self._answer(500, {"error": "falhou"})
        return self._answer(200, {})

    do_GET = do_POST = do_PUT = do_DELETE = _handle


class WithServer(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = HTTPServer(("127.0.0.1", 0), Fake)
        threading.Thread(target=cls.server.serve_forever, daemon=True).start()
        cls.client = idea_client.IdeaClient("http://localhost:%d" % cls.server.server_port)

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()

    def setUp(self):
        Fake.calls.clear()
        Fake.ids.clear()


class ClientTests(WithServer):
    def test_refuses_non_local_hosts(self):
        for base in ("http://example.com", "https://localhost", "http://192.168.0.5:5000", "http://localhost.evil.com"):
            if base.startswith("http://localhost.") :
                continue   # prefixo textual: ver test abaixo
            with self.assertRaises(ValueError):
                idea_client.IdeaClient(base)

    def test_prefix_trick_is_refused(self):
        with self.assertRaises(ValueError):
            idea_client.IdeaClient("http://localhost.evil.com")
        with self.assertRaises(ValueError):
            idea_client.IdeaClient("http://localhost@evil.com")

    def test_http_error_becomes_idea_error(self):
        with self.assertRaises(idea_client.IdeaError) as c:
            self.client._request("GET", "/boom")
        self.assertEqual(c.exception.status, 500)


class PlanTests(WithServer):
    def test_plan_threads_ids_and_stops_at_first_error(self):
        steps = idea_plan.plan(idea_plan.tstub_spec(10.0), 100000.0)
        self.client.connect()
        ctx = h.run_plan(self.client, steps)
        paths = [p for _, p, _, _ in Fake.calls]
        self.assertTrue(paths[1].endswith("/api/5/projects"))
        self.assertTrue(all("{" not in p for p in paths), paths)           # nenhum marcador sem substituir
        self.assertIn("/projects/p-1/connections", " ".join(paths))
        bolt = [b for m, p, b, _ in Fake.calls if p.endswith("/operations/bolt-grid")][0]
        self.assertEqual(bolt["boltAssemblyId"], ctx["assembly"])          # id inteiro, nao texto
        load = [b for m, p, b, _ in Fake.calls if p.endswith("/load-effects")][0]
        self.assertEqual(load["memberLoadings"][0]["sectionLoad"]["n"], 100000.0)
        self.assertEqual(load["memberLoadings"][0]["memberId"], ctx["m2"])
        self.assertTrue(all(cid == "cid-1" for _, p, _, cid in Fake.calls if "connect-client" not in p))   # ClientId em toda chamada

    def test_unknown_reference_is_an_error_not_a_guess(self):
        with self.assertRaises(h.PlanError):
            h.run_plan(self.client, [{"name": "x", "method": "GET", "path": "/projects/{project}/connections"}])

    def test_server_error_stops_the_plan(self):
        steps = [{"name": "a", "method": "GET", "path": "/boom"}, {"name": "b", "method": "GET", "path": "/projects"}]
        with self.assertRaises(idea_client.IdeaError):
            h.run_plan(self.client, steps)
        self.assertEqual(len(Fake.calls), 1)

    def test_dry_run_plans_are_deterministic_and_use_the_same_inputs_as_ours(self):
        a = json.dumps(idea_plan.plan(idea_plan.tstub_spec(25.0), 1.0), sort_keys=True)
        self.assertEqual(a, json.dumps(idea_plan.plan(idea_plan.tstub_spec(25.0), 1.0), sort_keys=True))
        self.assertIn("25.0", a)
        self.assertEqual(idea_plan.tstub_spec(10.0)["gammaM0"], 1.0)       # modo EN, sem NBR


class SearchTests(unittest.TestCase):
    def test_bisection_finds_the_failure_factor(self):
        calls = []
        def evaluate(f):
            calls.append(f)
            return f / 2.0, "plate:A" if f < 3 else "bolt:B"
        r = h.find_resistance(evaluate, 0.5, 4.0)
        self.assertAlmostEqual(r["factor"], 2.0, delta=0.02)
        self.assertLessEqual(r["calls"], 14)
        self.assertEqual(len(calls), r["calls"])

    def test_bracket_errors_are_explicit(self):
        with self.assertRaises(h.PlanError):
            h.find_resistance(lambda f: (2.0, "x"), 0.5, 4.0)
        with self.assertRaises(h.PlanError):
            h.find_resistance(lambda f: (0.1, "x"), 0.5, 4.0)

    def test_call_limit_is_respected(self):
        r = h.find_resistance(lambda f: (f, "x"), 0.1, 1000.0, tolerance=1e-12, maximum_calls=6)
        self.assertEqual(r["calls"], 6)

    def test_utilization_takes_the_governing_component(self):
        check = {"strain_limit": 0.05, "checkResPlate": [{"name": "P1", "maxStrain": 0.03}], "checkResBolt": [{"name": "B1", "unityCheck": 0.8}],
                 "checkResWeld": [{"name": "W1", "unityCheck": 0.2}]}
        self.assertEqual(h.utilization(check), ("bolt:B1", 0.8))
        check["checkResPlate"][0]["maxStrain"] = 0.06
        self.assertEqual(h.utilization(check)[0], "plate:P1")
        with self.assertRaises(h.PlanError):
            h.utilization({"strain_limit": 0.05})


class CompareTests(unittest.TestCase):
    def test_field_comparison_pairs_homologous_points(self):
        ours = [((float(i), 0.0, 0.0), float(i)) for i in range(5)]
        theirs = [((i / 1000.0, 0.0, 0.0), 2.0 * i) for i in range(5)]      # IDEA em metros, valores dobrados
        s = h.compare_fields(ours, theirs, scale=1000.0)
        self.assertEqual(s["n"], 5)
        self.assertAlmostEqual(s["peak_ratio"], 0.5)
        self.assertAlmostEqual(s["correlation"], 1.0)

    def test_far_points_are_left_out(self):
        s = h.compare_fields([((0, 0, 0), 1.0), ((100, 0, 0), 1.0)], [((0, 0, 0), 1.0)], max_distance=1.0)
        self.assertEqual(s["n"], 1)
        self.assertEqual(h.compare_fields([], [((0, 0, 0), 1.0)]), {"n": 0})

    def test_ratio_table_and_derived_file(self):
        rows = h.ratio_table([("tf10", 42.0, 50.0), ("tf25", 1.0, 0)])
        self.assertAlmostEqual(rows[0]["razao"], 0.84)
        self.assertAlmostEqual(rows[0]["erro_pct"], -16.0)
        self.assertIsNone(rows[1]["razao"])
        path = os.path.join(os.environ.get("TEMP", "."), "derivada_teste.csv")
        h.write_derived(path, rows)
        text = open(path, encoding="utf-8").read()
        os.remove(path)
        self.assertEqual(text.splitlines()[0], "caso;razao;erro_pct")
        self.assertIn("tf10;0.8400;-16.00", text)


if __name__ == "__main__":
    unittest.main()
