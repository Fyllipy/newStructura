"""Testes da automacao do A1 (Adendo 6): fonte unica de casos, gerador, autorizacao por arquivo, cache, comparacao e relatorio.
Nada aqui chama o IDEA: servicos e calculos sao injetados.   python -m unittest discover tests"""
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import comparar  # noqa: E402
import gerador_idea  # noqa: E402
import rodar_todos  # noqa: E402

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def fake_idea(spec):
    return {"resistencia_kN": 50.0, "componente": "plate", "forcas_parafuso_kN": [20.0, 20.0], "deformacao_max": 0.05,
            "campos": [], "chamadas": 9}


def fake_ours(spec):
    return {"resistencia_kN": 44.0, "componente": "plate", "forcas_parafuso_kN": [22.0, 22.0], "campos": []}


class Cases(unittest.TestCase):
    def test_single_source_has_the_book_cases(self):
        doc = gerador_idea.load_cases()
        ids = [c["id"] for c in doc["tstub"]["casos"]]
        self.assertEqual(len(ids), len(set(ids)))
        self.assertEqual(ids[:2], ["tf10", "tf25"])
        for needed in ("tf10", "tf25", "tf30", "ex5.1.8", "w200", "b400"):
            self.assertIn(needed, ids)
        tf10 = gerador_idea.case(doc, "tf10")
        self.assertEqual((tf10["tf"], tf10["aw"], tf10["w"]), (10.0, 10.0, 165.0))
        self.assertEqual(tf10["livro_kN"]["CBFEM"], {"valor": 55.0, "modo": 1})

    def test_unknown_case_is_an_error(self):
        with self.assertRaises(KeyError):
            gerador_idea.case(gerador_idea.load_cases(), "nao-existe")

    def test_spec_uses_the_same_inputs_as_our_book_helper(self):
        # os valores de Femdll/tests/tstub_book.h; se um mudar la, este teste obriga a mudar o JSON
        doc = gerador_idea.load_cases()
        s10 = gerador_idea.spec(doc, "tf10")
        s25 = gerador_idea.spec(doc, "tf25")
        for s, tf, aw in ((s10, 10.0, 10.0), (s25, 25.0, 13.5)):
            self.assertEqual((s["tf"], s["tw"], s["bf"], s["b"], s["w"], s["aw"]), (tf, 20.0, 300.0, 100.0, 165.0, aw))
            self.assertEqual((s["d0"], s["fy"], s["fu"], s["E"], s["nu"]), (26.0, 235.0, 360.0, 210000.0, 0.3))
            self.assertEqual((s["gammaM0"], s["gammaM2"], s["strain_limit"]), (1.0, 1.25, 0.05))
            self.assertEqual(s["grip"], 2.0 * tf + 25.0)

    def test_spec_defaults_do_not_override_case_values(self):
        s = gerador_idea.spec(gerador_idea.load_cases(), "w200")
        self.assertEqual((s["tf"], s["aw"], s["w"]), (20.0, 7.0, 200.0))

    def test_plan_is_deterministic_and_carries_the_spec(self):
        spec = gerador_idea.spec(gerador_idea.load_cases(), "tf10")
        a = gerador_idea.build_plan(spec, 1000.0)
        b = gerador_idea.build_plan(spec, 1000.0)
        self.assertEqual(json.dumps(a, sort_keys=True), json.dumps(b, sort_keys=True))
        text = json.dumps(a)
        self.assertIn("1000.0", text)
        self.assertIn("EN_1993_1_8_2005", text)

    def test_plan_changes_with_the_load_factor_only_in_the_load_step(self):
        spec = gerador_idea.spec(gerador_idea.load_cases(), "tf10")
        a = gerador_idea.build_plan(spec, 1000.0)
        b = gerador_idea.build_plan(spec, 2000.0)
        diff = [x["name"] for x, y in zip(a, b) if x != y]
        self.assertEqual(diff, ["esforco"])

    def test_input_hash_depends_on_inputs_and_not_on_key_order(self):
        s = gerador_idea.spec(gerador_idea.load_cases(), "tf10")
        h1 = gerador_idea.input_hash(s)
        self.assertEqual(h1, gerador_idea.input_hash(dict(reversed(list(s.items())))))
        s2 = dict(s, tf=12.0)
        self.assertNotEqual(h1, gerador_idea.input_hash(s2))
        self.assertEqual(len(h1), 64)


class Authorization(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()

    def test_no_file_no_permission(self):
        self.assertEqual(rodar_todos.authorization(self.dir), "nenhuma")
        self.assertFalse(rodar_todos.allowed("nenhuma", "tf10"))

    def test_one_file_allows_only_the_10mm_tstub(self):
        open(os.path.join(self.dir, "AUTORIZADO_1.txt"), "w").close()
        a = rodar_todos.authorization(self.dir)
        self.assertEqual(a, "um")
        self.assertTrue(rodar_todos.allowed(a, "tf10"))
        self.assertFalse(rodar_todos.allowed(a, "tf25"))

    def test_batch_file_allows_everything(self):
        open(os.path.join(self.dir, "AUTORIZADO_LOTE.txt"), "w").close()
        a = rodar_todos.authorization(self.dir)
        self.assertEqual(a, "lote")
        self.assertTrue(rodar_todos.allowed(a, "tf25") and rodar_todos.allowed(a, "w200"))

    def test_a_directory_with_the_name_is_not_an_authorization(self):
        os.mkdir(os.path.join(self.dir, "AUTORIZADO_LOTE.txt"))
        self.assertEqual(rodar_todos.authorization(self.dir), "nenhuma")

    def test_missing_folder_means_no_permission(self):
        self.assertEqual(rodar_todos.authorization(os.path.join(self.dir, "x")), "nenhuma")


class Runner(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.calls = []

        def idea(spec):
            self.calls.append(spec["id"])
            return fake_idea(spec)
        self.idea = idea

    def run_all(self, ids, **kw):
        args = dict(idea_dir=self.dir, idea_runner=self.idea, our_runner=fake_ours, free_gb=lambda: 16.0, log_path=os.path.join(self.dir, "log.txt"),
                    cache_dir=os.path.join(self.dir, "cache"))
        args.update(kw)
        return rodar_todos.executar(ids, **args)

    def test_without_authorization_idea_is_not_called(self):
        r = self.run_all(["tf10"])
        self.assertEqual(self.calls, [])
        self.assertEqual(r[0]["idea"]["status"], "aguardando autorizacao")
        self.assertEqual(r[0]["ours"]["resistencia_kN"], 44.0)   # o nosso modulo roda sempre
        self.assertIsNone(r[0]["comparacao"])

    def test_one_authorization_runs_only_tf10(self):
        open(os.path.join(self.dir, "AUTORIZADO_1.txt"), "w").close()
        r = self.run_all(["tf10", "tf25"])
        self.assertEqual(self.calls, ["tf10"])
        self.assertEqual(r[0]["idea"]["status"], "ok")
        self.assertEqual(r[1]["idea"]["status"], "aguardando autorizacao")

    def test_batch_runs_all_one_at_a_time_and_compares(self):
        open(os.path.join(self.dir, "AUTORIZADO_LOTE.txt"), "w").close()
        r = self.run_all(["tf10", "tf25"])
        self.assertEqual(self.calls, ["tf10", "tf25"])
        self.assertAlmostEqual(r[0]["comparacao"]["razao_resistencia"], 0.88)

    def test_cache_by_input_hash_avoids_recalculation(self):
        open(os.path.join(self.dir, "AUTORIZADO_LOTE.txt"), "w").close()
        self.run_all(["tf10"])
        self.run_all(["tf10"])
        self.assertEqual(self.calls, ["tf10"])

    def test_cache_is_invalidated_by_a_changed_input(self):
        open(os.path.join(self.dir, "AUTORIZADO_LOTE.txt"), "w").close()
        self.run_all(["tf10"])
        self.run_all(["tf10"], overrides={"tf10": {"d0": 28.0}})
        self.assertEqual(self.calls, ["tf10", "tf10"])

    def test_low_memory_stops_before_each_calculation(self):
        open(os.path.join(self.dir, "AUTORIZADO_LOTE.txt"), "w").close()
        r = self.run_all(["tf10"], free_gb=lambda: 5.9)
        self.assertEqual(self.calls, [])
        self.assertEqual(r[0]["idea"]["status"], "memoria insuficiente")

    def test_memory_limit_is_exactly_six_gigabytes(self):
        open(os.path.join(self.dir, "AUTORIZADO_LOTE.txt"), "w").close()
        self.run_all(["tf10"], free_gb=lambda: 6.0)
        self.assertEqual(self.calls, ["tf10"])

    def test_a_failure_stops_that_case_and_is_reported_not_hidden(self):
        open(os.path.join(self.dir, "AUTORIZADO_LOTE.txt"), "w").close()

        def broken(spec):
            raise rodar_todos.StopItem("pediu login")
        r = self.run_all(["tf10", "tf25"], idea_runner=broken)
        self.assertEqual(r[0]["idea"]["status"], "parado: pediu login")
        self.assertEqual(r[1]["idea"]["status"], "parado: pediu login")   # nao tenta contornar nem seguir: parada global

    def test_quota_answer_stops_everything(self):
        open(os.path.join(self.dir, "AUTORIZADO_LOTE.txt"), "w").close()
        count = []

        def quota(spec):
            count.append(1)
            raise rodar_todos.StopItem("cota")
        r = self.run_all(["tf10", "tf25", "tf30"], idea_runner=quota)
        self.assertEqual(len(count), 1)
        self.assertTrue(all(x["idea"]["status"].startswith("parado") for x in r))

    def test_log_is_complete_and_the_summary_is_short(self):
        open(os.path.join(self.dir, "AUTORIZADO_LOTE.txt"), "w").close()
        r = self.run_all(["tf10"])
        log = open(os.path.join(self.dir, "log.txt"), encoding="utf-8").read()
        self.assertIn("tf10", log)
        self.assertLessEqual(len(rodar_todos.resumo(r).splitlines()), 22)

    def test_idea_results_stay_outside_the_repository(self):
        open(os.path.join(self.dir, "AUTORIZADO_LOTE.txt"), "w").close()
        self.run_all(["tf10"])
        self.assertTrue(os.listdir(os.path.join(self.dir, "cache")))
        repo = os.path.abspath(os.path.join(HERE, "..", ".."))
        self.assertFalse(os.path.abspath(self.dir).startswith(repo))
        with self.assertRaises(ValueError):
            rodar_todos.require_outside_repo(os.path.join(repo, "docs"), repo)


class Comparison(unittest.TestCase):
    def test_resistance_ratio_bolts_and_governing_component(self):
        c = comparar.compare_case(fake_ours({}), fake_idea({}))
        self.assertAlmostEqual(c["razao_resistencia"], 0.88)
        self.assertAlmostEqual(c["erro_resistencia_pct"], -12.0)
        self.assertAlmostEqual(c["razao_parafusos_max"], 1.1)
        self.assertTrue(c["mesmo_componente"])

    def test_bolt_ratio_uses_the_most_loaded_bolt(self):
        c = comparar.compare_case(dict(fake_ours({}), forcas_parafuso_kN=[10.0, 30.0]), dict(fake_idea({}), forcas_parafuso_kN=[20.0, 20.0]))
        self.assertAlmostEqual(c["razao_parafusos_max"], 1.5)

    def test_different_governing_component_is_flagged(self):
        c = comparar.compare_case(dict(fake_ours({}), componente="bolt"), fake_idea({}))
        self.assertFalse(c["mesmo_componente"])

    def test_missing_idea_value_gives_none_not_zero(self):
        c = comparar.compare_case(fake_ours({}), dict(fake_idea({}), resistencia_kN=None))
        self.assertIsNone(c["razao_resistencia"])

    def test_bolt_count_mismatch_is_reported(self):
        c = comparar.compare_case(fake_ours({}), dict(fake_idea({}), forcas_parafuso_kN=[20.0]))
        self.assertIsNone(c["razao_parafusos_max"])
        self.assertIn("parafusos", c["aviso"])

    def test_fields_are_compared_at_homologous_points(self):
        ours = {"campos": [((0, 0, 0), 1.0), ((1, 0, 0), 2.0)]}
        idea = {"campos": [((0, 0, 0), 1.0), ((1, 0, 0), 4.0)]}
        c = comparar.compare_case(dict(fake_ours({}), **ours), dict(fake_idea({}), **idea))
        self.assertEqual(c["campo"]["n"], 2)
        self.assertAlmostEqual(c["campo"]["peak_ratio"], 0.5)

    def test_protocol_matrix_lists_every_variant_and_never_picks_one(self):
        variants = {"a|Lobatto5": 44.0, "b t/2|Lobatto5": 46.0, "c|Lobatto5": 45.0, "a|Lobatto9": 46.0, "a|Simpson5": 43.0}
        rows = comparar.protocol_rows("tf10", variants, 50.0)
        self.assertEqual(len(rows), 5)
        self.assertEqual(sorted(r["variante"] for r in rows), sorted(variants))
        self.assertAlmostEqual([r for r in rows if r["variante"] == "a|Lobatto9"][0]["razao"], 0.92)
        self.assertFalse(any("melhor" in json.dumps(r) or "escolh" in json.dumps(r) for r in rows))

    def test_summary_table_is_limited_to_twenty_lines_and_has_only_numbers(self):
        rows = [{"caso": "c%d" % i, "razao": 0.9, "erro_pct": -10.0, "componente": "plate", "mesmo_componente": True} for i in range(40)]
        text = comparar.summary_table(rows)
        self.assertLessEqual(len(text.splitlines()), 20)
        self.assertIn("de 40", text.splitlines()[-1])
        self.assertNotIn("{", text)

    def test_derived_file_has_no_fields_or_raw_data(self):
        path = os.path.join(tempfile.mkdtemp(), "t.csv")
        comparar.write_derived(path, [{"caso": "tf10", "razao": 0.88, "erro_pct": -12.0, "componente": "plate", "mesmo_componente": True,
                                       "campos": [1, 2, 3], "json": "x"}])
        text = open(path, encoding="utf-8").read()
        self.assertEqual(text.splitlines()[0], "caso;razao;erro_pct;componente;mesmo_componente")
        self.assertNotIn("campos", text)
        self.assertNotIn("[", text)

    def test_idea_text_is_never_pasted_into_a_report_line(self):
        rows = [{"caso": "tf10", "razao": 0.88, "erro_pct": -12.0, "componente": "plate\nmuito texto do idea " * 5, "mesmo_componente": True}]
        lines = comparar.summary_table(rows).splitlines()
        self.assertEqual(len(lines), 3)   # cabecalho, uma linha, rodape: nenhuma quebra de linha vinda do IDEA
        for line in lines:
            self.assertLess(len(line), 120)


@unittest.skipUnless(rodar_todos.authorization(rodar_todos.DEFAULT_IDEA_DIR) != "nenhuma", "NAO EXECUTADO: requer-idea-autorizado (sem AUTORIZADO_1.txt nem AUTORIZADO_LOTE.txt)")
class IdeaSmoke(unittest.TestCase):
    """requer-idea-autorizado: so roda com o arquivo do dono; sem ele aparece como NAO EXECUTADO, nunca como aprovado."""

    def test_one_tstub_10mm(self):
        import idea_execucao
        try:
            r = rodar_todos.executar(["tf10"], idea_dir=rodar_todos.DEFAULT_IDEA_DIR, idea_runner=idea_execucao.idea_runner_real)
        except OSError as error:   # servico local fora do ar: nao e aprovacao nem reprovacao
            self.skipTest("NAO EXECUTADO: servico do IDEA indisponivel (%s)" % type(error).__name__)
        status = r[0]["idea"]["status"]
        if status.startswith("parado") or status in ("memoria insuficiente",):
            self.skipTest("NAO EXECUTADO: " + status)   # licenca/quota/login: parada obrigatoria, nunca aprovado
        self.assertEqual(status, "ok", r[0]["idea"])


if __name__ == "__main__":
    unittest.main()
