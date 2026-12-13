"""Planilha de coleta do IDEA (Adendo 16, G3). O IDEA e executado a mao pelo dono; aqui so se le o CSV preenchido."""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import coleta  # noqa: E402
import comparar  # noqa: E402

SAIDA = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "saida")


def filled(values, case="tstub_tf20"):
    """Modelo em branco do caso com a coluna valor preenchida."""
    lines = []
    for line in coleta.template(case).splitlines():
        cells = line.split(";")
        if cells[0] in values:
            cells[1] = values[cells[0]]
        lines.append(";".join(cells))
    path = os.path.join(tempfile.mkdtemp(), "c.csv")
    with open(path, "w", encoding="utf-8-sig", newline="") as f:
        f.write("\r\n".join(lines) + "\r\n")
    return path


class Sheet(unittest.TestCase):
    def test_every_case_has_a_blank_sheet_in_the_repository(self):
        self.assertEqual(len(coleta.CASES), 9)
        for case in coleta.CASES:
            with open(os.path.join(SAIDA, "coleta_%s.csv" % case), encoding="utf-8-sig") as f:
                self.assertEqual(f.read(), coleta.template(case), case)

    def test_sheet_asks_for_what_the_addendum_lists_and_says_where_to_read(self):
        rows = [r.split(";") for r in coleta.template("base_tf30").splitlines()]
        self.assertEqual(rows[0], ["campo", "valor", "unidade", "onde_ler"])
        fields = [r[0] for r in rows[1:]]
        for name in ("versao_idea", "norma", "gama_m0", "gama_m2", "tamanho_malha", "limite_deformacao_plastica_pct", "carga_limite_kn",
                     "fator_de_carga", "componente_governante", "modo", "rigidez_inicial", "deformacao_plastica_max_pct", "forca_chumbadores_kn"):
            self.assertIn(name, fields)
        self.assertTrue(all(len(r) == 4 and r[3] for r in rows[1:]))

    def test_blank_sheet_is_not_filled(self):
        self.assertIsNone(coleta.read(filled({})))

    def test_reads_decimal_comma(self):
        got = coleta.read(filled({"versao_idea": "26.1", "carga_limite_kn": "172,5", "componente_governante": "placa"}))
        self.assertAlmostEqual(got["resistencia_kN"], 172.5)
        self.assertEqual(got["campos"]["versao_idea"], "26.1")

    def test_resistance_from_factor_and_applied_load(self):
        got = coleta.read(filled({"versao_idea": "26.1", "fator_de_carga": "1,74", "carga_aplicada_kn": "100"}))
        self.assertAlmostEqual(got["resistencia_kN"], 174.0)

    def test_disagreeing_load_and_factor_is_an_error(self):
        with self.assertRaises(ValueError):
            coleta.read(filled({"versao_idea": "26.1", "carga_limite_kn": "200", "fator_de_carga": "1,74", "carga_aplicada_kn": "100"}))

    def test_missing_version_is_an_error(self):
        with self.assertRaises(ValueError):
            coleta.read(filled({"carga_limite_kn": "200"}))

    def test_text_where_a_number_goes_is_an_error(self):
        with self.assertRaises(ValueError):
            coleta.read(filled({"versao_idea": "26.1", "carga_limite_kn": "cento e poucos"}))

    def test_three_way_distances(self):
        row = comparar.three_way("tstub_tf20", ours=173.5, manual=177.85, idea=174.0, book=174.0)
        self.assertAlmostEqual(row["nosso_vs_manual_pct"], 100.0 * (173.5 / 177.85 - 1.0))
        self.assertAlmostEqual(row["nosso_vs_idea_pct"], 100.0 * (173.5 / 174.0 - 1.0))
        self.assertAlmostEqual(row["idea_vs_livro_pct"], 0.0)
        self.assertIsNone(comparar.three_way("x", ours=1.0, manual=None, idea=None, book=None)["nosso_vs_idea_pct"])

    def test_table_has_our_values_for_every_case(self):
        rows = coleta.table({})
        self.assertEqual([r["caso"] for r in rows], list(coleta.CASES))
        self.assertTrue(all(r["nosso"] > 0 and r["manual"] > 0 for r in rows))
        self.assertTrue(all(r["idea"] is None for r in rows))


if __name__ == "__main__":
    unittest.main()
