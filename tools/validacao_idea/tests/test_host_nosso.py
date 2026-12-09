"""Lado 'nosso' das comparacoes direto do cbfem_host (1.1 do Adendo 7), sem tabela --nossos. Nada aqui chama o IDEA.
   python -m unittest discover tests"""
import json
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import gerador_idea  # noqa: E402
import host_nosso  # noqa: E402
import rodar_todos  # noqa: E402

BASE_INPUT = {"schema": "structura.cbfem.input", "version": 1, "criterion": {"strainMeasure": "equivalentPlasticPointPeak", "strainLimit": 0.05},
              "plates": [{"id": "mesa"}, {"id": "alma"}], "loadCases": [{"id": "tracao", "loads": [{"id": "t", "force": [0, 0, 25000.0]}]}]}


def fake_result(factor=0.8, component="plate:mesa"):
    return {"status": "ok", "loadFactorAtLimit": factor, "governing": {"component": component},
            "bolts": [{"group": "p", "position": 0, "force": 41000.0, "ratio": 0.9}, {"group": "p", "position": 1, "force": 39000.0, "ratio": 0.8}],
            "variant": {"thicknessRule": "lobatto5", "strainMeasure": "equivalentPlasticPointPeak", "strainLimit": 0.05}}


class Variants(unittest.TestCase):
    def test_protocol_matrix_is_all_nine_without_choosing(self):
        names = [n for n, _ in host_nosso.protocol_variants()]
        self.assertEqual(len(names), 9)
        self.assertEqual(len(set(names)), 9)
        for rule in ("lobatto5", "lobatto9", "simpson5"):
            for measure in ("a", "b", "c"):
                self.assertIn(rule + "/" + measure, names)

    def test_input_for_variant_sets_only_the_variant_fields(self):
        out = host_nosso.variant_input(BASE_INPUT, "lobatto9", "b")
        self.assertEqual(out["version"], 2)
        self.assertEqual(out["numerics"], {"thicknessRule": "lobatto9"})
        self.assertEqual(out["criterion"]["strainMeasure"], "equivalentPlasticNonlocalMean")
        self.assertEqual(BASE_INPUT["version"], 1, "a entrada original nao pode ser alterada")
        self.assertNotIn("numerics", BASE_INPUT)
        c = host_nosso.variant_input(BASE_INPUT, "simpson5", "c")
        self.assertEqual(c["criterion"]["strainMeasure"], "equivalentPlasticElementMean")
        self.assertEqual(c["numerics"]["thicknessRule"], "simpson5")

    def test_default_variant_keeps_version_one_bit_for_bit(self):
        out = host_nosso.variant_input(BASE_INPUT, "lobatto5", "a")
        self.assertEqual(out, BASE_INPUT)

    def test_resistance_is_factor_times_full_force(self):
        # forca de um quarto 25 kN -> T-stub inteiro 100 kN; fator 0,8 -> 80 kN
        ours = host_nosso.interpret(BASE_INPUT, fake_result())
        self.assertAlmostEqual(ours["resistencia_kN"], 80.0)
        self.assertEqual(ours["componente"], "plate")
        self.assertEqual(ours["forcas_parafuso_kN"], [41.0, 39.0])

    def test_failed_host_result_has_no_resistance(self):
        ours = host_nosso.interpret(BASE_INPUT, {"status": "failed", "failure": "nao convergiu"})
        self.assertIsNone(ours["resistencia_kN"])
        self.assertIn("nao convergiu", ours["aviso"])


class Runner(unittest.TestCase):
    def test_runner_collects_all_variants_and_primary_is_a_lobatto5(self):
        calls = []

        def fake_host(document, variant):
            calls.append(variant)
            return fake_result(0.8 if variant == ("lobatto5", "a") else 0.9)

        runner = host_nosso.make_runner(dump_input=lambda spec: BASE_INPUT, run_host=fake_host)
        spec = gerador_idea.spec(gerador_idea.load_cases(), "tf10")
        ours = runner(spec)
        self.assertEqual(len(calls), 9)
        self.assertAlmostEqual(ours["resistencia_kN"], 80.0)
        self.assertEqual(len(ours["variantes"]), 9)
        self.assertAlmostEqual(ours["variantes"]["lobatto9/b"], 90.0)

    def test_case_that_is_not_the_book_geometry_is_not_mapped(self):
        runner = host_nosso.make_runner(dump_input=lambda spec: None, run_host=lambda d, v: fake_result())
        self.assertIsNone(runner(gerador_idea.spec(gerador_idea.load_cases(), "tf10")))

    def test_executor_uses_the_runner_without_nossos_table(self):
        import tempfile
        runner = host_nosso.make_runner(dump_input=lambda spec: BASE_INPUT, run_host=lambda d, v: fake_result())
        with tempfile.TemporaryDirectory() as d:
            res = rodar_todos.executar(["tf10"], idea_dir=d, our_runner=runner)
        self.assertAlmostEqual(res[0]["ours"]["resistencia_kN"], 80.0)
        self.assertEqual(res[0]["idea"]["status"], "aguardando autorizacao")


if __name__ == "__main__":
    unittest.main()
