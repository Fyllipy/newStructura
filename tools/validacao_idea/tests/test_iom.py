"""Gerador do IOM (Adendo 16, G1) e validador do checklist da secao 7 do guia. Nada aqui chama o IDEA.
python -m unittest discover tests"""
import os
import sys
import unittest
import xml.etree.ElementTree as ET

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import gerador_idea  # noqa: E402
import iom_gerar  # noqa: E402
import iom_validar  # noqa: E402

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "saida", "tstub_tf20.xml")


def spec():
    return gerador_idea.spec(gerador_idea.load_cases(), "tf20")


def corrupted(change):
    root = ET.fromstring(iom_gerar.build(spec()).encode("utf-8"))
    change(root)
    return iom_validar.validate(ET.tostring(root, encoding="unicode"))


def first(root, path):
    node = root.find(path)
    assert node is not None, path
    return node


def setter(path, text):
    def change(root):
        first(root, path).text = text
    return change


PLATE = ".//Connections/ConnectionData/Plates/PlateData"
BOLTS = ".//Connections/ConnectionData/BoltGrids/BoltGrid"
WELD = ".//Connections/ConnectionData/Welds/WeldData"


class Generator(unittest.TestCase):
    def test_generated_model_passes_the_checklist(self):
        self.assertEqual(iom_validar.validate(iom_gerar.build(spec())), [])

    def test_dimensions_are_the_case_values_in_metres(self):
        root = ET.fromstring(iom_gerar.build(spec()).encode("utf-8"))
        plates = root.findall(PLATE)
        self.assertEqual(len(plates), 2)
        self.assertEqual([float(p.find("Thickness").text) for p in plates], [0.02, 0.02])
        xs = sorted(float(p.find("X").text) for p in root.findall(BOLTS + "/Positions/Point3D"))
        self.assertEqual(xs, [-0.0825, 0.0825])
        welds = root.findall(WELD)
        self.assertEqual(len(welds), 4)
        self.assertEqual({float(w.find("Thickness").text) for w in welds}, {0.01})
        self.assertEqual(float(first(root, ".//MatSteel/MatSteel/fy").text), 235e6)
        self.assertEqual(float(first(root, ".//BoltAssembly/BoltAssembly/Borehole").text), 0.026)

    def test_loads_are_tension_in_newtons_on_both_webs(self):
        root = ET.fromstring(iom_gerar.build(spec()).encode("utf-8"))
        values = [float(n.text) for n in root.findall(".//OpenModelResult//SectionResultBase/N")]
        self.assertEqual(values, [100000.0, 100000.0])

    def test_file_in_the_repository_is_the_generator_output(self):
        with open(OUT, encoding="utf-8") as f:
            self.assertEqual(f.read(), iom_gerar.build(spec()))


class ImporterSafety(unittest.TestCase):
    """O IDEA respondeu "referencia de objeto nao definida" (12/12/2026): nenhuma lista esperada pode faltar, e ha versoes em degraus."""

    def test_lists_the_public_samples_carry_are_present(self):
        root = ET.fromstring(iom_gerar.build(spec()).encode("utf-8"))
        data = root.find(".//Connections/ConnectionData")
        for name in ("Beams", "Plates", "FoldedPlates", "BoltGrids", "AnchorGrids", "PinGrids", "Welds", "ConcreteBlocks", "CutBeamByBeams"):
            self.assertIsNotNone(data.find(name), name)
        for beam in data.findall("Beams/BeamData"):
            self.assertIsNotNone(beam.find("Plates"))
            self.assertIsNotNone(beam.find("Cuts"))
        for plate in data.findall("Plates/PlateData"):
            self.assertIsNotNone(plate.find("OutlinePoints"))
        grid = data.find("BoltGrids/BoltGrid")
        for name in ("IsAnchor", "Diameter", "BoreHole", "TensileStressArea", "Material", "ConnectedPlates", "ConnectedPartIds", "BoltInteraction"):
            self.assertIsNotNone(grid.find(name), name)
        self.assertEqual(len(data.findall("Welds/WeldData/ConnectedPartIds/string")), 8)

    def test_ladder_adds_one_thing_at_a_time_and_every_step_passes(self):
        steps = iom_gerar.ladder(spec())
        self.assertEqual([name for name, _ in steps], ["d1_barras_ipe", "d2_barras_chatas", "d3_chapas", "d4_soldas"])
        counts = []
        for name, text in steps:
            self.assertEqual(iom_validar.validate(text), [], name)
            data = ET.fromstring(text.encode("utf-8")).find(".//Connections/ConnectionData")
            counts.append((len(data.findall("Plates/PlateData")), len(data.findall("Welds/WeldData")), len(data.findall("BoltGrids/BoltGrid"))))
        self.assertEqual(counts, [(0, 0, 0), (0, 0, 0), (2, 0, 0), (2, 4, 0)])
        self.assertIn("IPE180", steps[0][1])
        self.assertNotIn("IPE180", steps[1][1])

    def test_ladder_files_in_the_repository_are_the_generator_output(self):
        for name, text in iom_gerar.ladder(spec()):
            with open(os.path.join(os.path.dirname(OUT), name + ".xml"), encoding="utf-8") as f:
                self.assertEqual(f.read(), text, name)


class FilePair(unittest.TestCase):
    """Importacao pela interface: modelo (.xml, raiz OpenModel) e esforcos (.xmlR, raiz OpenModelResult), como o SaveToXmlFile do IOM."""

    def test_pair_has_the_two_roots_and_the_same_content(self):
        container = ET.fromstring(iom_gerar.build(spec()).encode("utf-8"))
        model, result = (ET.fromstring(t.encode("utf-8")) for t in iom_gerar.split_pair(iom_gerar.build(spec())))
        self.assertEqual((model.tag, result.tag), ("OpenModel", "OpenModelResult"))
        self.assertEqual([c.tag for c in model], [c.tag for c in container.find("OpenModel")])
        self.assertEqual(len(result.findall(".//SectionResultBase")), 2)

    def test_pair_files_in_the_repository_are_the_generator_output(self):
        model, result = iom_gerar.split_pair(iom_gerar.build(spec()))
        for name, text in (("tstub_tf20_checkbot.xml", model), ("tstub_tf20_checkbot.xmlR", result)):
            with open(os.path.join(os.path.dirname(OUT), name), encoding="utf-8") as f:
                self.assertEqual(f.read(), text, name)


class Validator(unittest.TestCase):
    """O validador reprova cada versao corrompida."""

    def assertRejected(self, errors, word):
        self.assertTrue(any(word in e for e in errors), "%r nao aparece em %r" % (word, errors))

    def test_not_xml(self):
        self.assertRejected(iom_validar.validate("<OpenModelContainer>"), "XML")

    def test_millimetres_instead_of_metres(self):
        self.assertRejected(corrupted(setter(PLATE + "/Thickness", "20")), "unidade")

    def test_megapascal_instead_of_pascal(self):
        self.assertRejected(corrupted(setter(".//MatSteel/MatSteel/fy", "235")), "unidade")

    def test_kilonewton_instead_of_newton(self):
        self.assertRejected(corrupted(setter(".//OpenModelResult//SectionResultBase/N", "100")), "unidade")

    def test_duplicate_identifier(self):
        def change(root):
            first(root, ".//Point3D/Point3D[2]/Id").text = "1"
        self.assertRejected(corrupted(change), "repetido")

    def test_dangling_reference(self):
        self.assertRejected(corrupted(setter(".//Element1D/Element1D/Segment/Id", "99")), "referencia")

    def test_weld_connected_to_a_missing_plate(self):
        self.assertRejected(corrupted(setter(WELD + "/ConnectedParts/ReferenceElement/Id", "99")), "referencia")

    def test_load_on_a_missing_member(self):
        self.assertRejected(corrupted(setter(".//ResultOnMember/Member/Id", "99")), "referencia")

    def test_load_on_a_missing_load_case(self):
        self.assertRejected(corrupted(setter(".//Loading/Id", "99")), "referencia")

    def test_unbalanced_loads(self):
        self.assertRejected(corrupted(setter(".//OpenModelResult//SectionResultBase/N", "150000")), "equilibrio")

    def test_material_without_library_flag(self):
        self.assertRejected(corrupted(setter(".//MatSteel/MatSteel/LoadFromLibrary", "false")), "biblioteca")

    def test_missing_loads(self):
        def change(root):
            root.remove(first(root, "OpenModelResult"))
        self.assertRejected(corrupted(change), "esforco")


class Neutralized(unittest.TestCase):
    """A licenca do dono nao cobre a API: estes tres modulos saem ao serem carregados."""

    def test_api_modules_exit_at_once(self):
        for name in ("idea_client", "idea_execucao", "rodar_todos"):
            sys.modules.pop(name, None)
            with self.assertRaises(SystemExit) as c:
                __import__(name)
            self.assertIn("nao cobre a API", str(c.exception), name)


if __name__ == "__main__":
    unittest.main()
