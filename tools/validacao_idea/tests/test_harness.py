"""Testes do roteiro do A1 com SERVIDOR FALSO local: nenhuma chamada ao IDEA, nenhuma cota gasta.  python -m unittest discover tests"""
import json
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import idea_harness as h  # noqa: E402
import idea_plan  # noqa: E402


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
