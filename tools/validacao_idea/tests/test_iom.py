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
        self.assertEqual(len(welds), 2)   # uma solda de dois filetes por alma
        self.assertEqual({float(w.find("Thickness").text) for w in welds}, {0.01})
        self.assertEqual(float(first(root, ".//MatSteel/MatSteel/fy").text), 235e6)
        self.assertEqual(float(first(root, BOLTS + "/BoreHole").text), 0.026)

    def test_loads_are_tension_in_newtons_on_both_webs(self):
        root = ET.fromstring(iom_gerar.build(spec()).encode("utf-8"))
        values = [float(n.text) for n in root.findall(".//OpenModelResult//SectionResultBase/N")]
        self.assertEqual(values, [100000.0] * 4)   # duas barras, duas pontas

    def test_file_in_the_repository_is_the_generator_output(self):
        with open(OUT, encoding="utf-8") as f:
            self.assertEqual(f.read(), iom_gerar.build(spec()))


class ImporterSafety(unittest.TestCase):
    """O IDEA respondeu "referencia de objeto nao definida" (12/12/2026): nenhuma lista esperada pode faltar, e ha versoes em degraus."""

    def test_element_sets_are_the_ones_the_24_0_export_writes(self):
        """Formato visto no IOM que o dono exportou do IDEA 24.0 (12/12/2026); o arquivo dele nao esta no repositorio."""
        model = ET.fromstring(iom_gerar.build(spec()).encode("utf-8")).find("OpenModel")
        data = model.find("Connections/ConnectionData")

        def tags(node, path):
            return [c.tag for c in node.find(path)]

        self.assertEqual([c.tag for c in data], ["ConenctionPointId", "Beams", "Plates", "BoltGrids", "Welds", "CutBeamByBeams"])
        self.assertEqual(tags(data, "Beams/BeamData"), ["Id", "Name", "OriginalModelId", "Cuts", "IsAdded", "AddedMemberLength",
                         "IsNegativeObject", "MirrorY", "RefLineInCenterOfGravity", "IsBearingMember", "AutoAddCutByWorkplane"])
        self.assertEqual(tags(data, "Plates/PlateData"), ["Id", "Name", "Thickness", "Material", "Origin", "AxisX", "AxisY", "AxisZ",
                         "Geometry", "OriginalModelId", "IsNegativeObject"])
        self.assertEqual(tags(data, "BoltGrids/BoltGrid"), ["Id", "IsAnchor", "AnchorLen", "HoleDiameter", "Diameter", "HeadDiameter",
                         "DiagonalHeadDiameter", "HeadHeight", "BoreHole", "TensileStressArea", "NutThickness", "BoltAssemblyName",
                         "Material", "Origin", "AxisX", "AxisY", "AxisZ", "Positions", "ConnectedPlates", "ConnectedPartIds",
                         "ShearInThread", "BoltInteraction"])
        self.assertEqual(tags(data, "Welds/WeldData"), ["Id", "Name", "Thickness", "Material", "WeldMaterial", "WeldType",
                         "ConnectedPartIds", "Start", "End"])
        self.assertEqual(tags(model, "Member1D/Member1D"), ["Id", "Name", "Elements1D", "Member1DType", "Alignment", "MirrorY", "MirrorZ"])
        self.assertEqual(data.findtext("Plates/PlateData/Material"), "S 235")
        self.assertEqual(data.findtext("BoltGrids/BoltGrid/ConnectedPlates/int"), "11")
        self.assertIsNone(model.find("BoltAssembly"))
        self.assertIsNone(model.find("MatBoltGrade"))
        self.assertEqual(len(model.findall("Point3D/Point3D")), 3)
        self.assertEqual(model.find("MatWelding/MatWelding").findtext("Id"), data.findtext("Welds/WeldData/WeldMaterial/Id"))
        self.assertIsNotNone(model.find("LineSegment3D/LineSegment3D/LocalCoordinateSystem/VecZ"))

    def test_each_web_is_trimmed_by_its_own_flange(self):
        """O IDEA avisou que as mesas e as soldas atravessavam as barras (12/12/2026)."""
        data = ET.fromstring(iom_gerar.build(spec()).encode("utf-8")).find(".//Connections/ConnectionData")
        cuts = [tuple(c.findtext(t) for t in ("ModifiedObject/TypeName", "ModifiedObject/Id", "CuttingObject/TypeName",
                "CuttingObject/Id", "Method", "PlaneOnCuttingObject", "CutPart")) for c in data.find("CutBeamByBeams")]
        self.assertEqual(cuts, [("BeamData", "1", "PlateData", "11", "BoundingBox", "Closer", "Begin"),
                                ("BeamData", "2", "PlateData", "12", "BoundingBox", "Closer", "Begin")])

    def test_web_width_lies_across_the_bolt_line(self):
        """Visto no IDEA 24.0 (12/12/2026): a alma abriu girada 90 graus. Eixo y local da barra = Y global; z local = -X global."""
        root = ET.fromstring(iom_gerar.build(spec()).encode("utf-8"))
        values = {p.findtext("Name"): float(p.findtext("Value")) for p in root.findall(".//CrossSection/CrossSection/Parameters/Parameter")}
        self.assertEqual(values, {"Width": 0.1, "Height": 0.02})   # Width ao longo de Y (b), Height ao longo de X (tw)
        self.assertEqual(sorted({float(p.findtext("X")) for p in root.findall(BOLTS + "/Positions/Point3D")}), [-0.0825, 0.0825])

    def test_each_web_has_one_double_fillet(self):
        """Duas soldas com o mesmo par de pecas viraram uma so no IDEA: a segunda face sumiu."""
        welds = ET.fromstring(iom_gerar.build(spec()).encode("utf-8")).findall(WELD)
        self.assertEqual([w.findtext("WeldType") for w in welds], ["DoubleFillet", "DoubleFillet"])
        self.assertEqual([[n.text for n in w.find("ConnectedPartIds")] for w in welds], [["B1", "Mesa1"], ["B2", "Mesa2"]])
        for weld in welds:
            self.assertEqual((float(weld.findtext("Start/X")), float(weld.findtext("Start/Y")), float(weld.findtext("End/Y"))), (0.0, -0.05, 0.05))

    def test_results_are_given_at_both_ends_of_each_member(self):
        root = ET.fromstring(iom_gerar.build(spec()).encode("utf-8"))
        for item in root.iter("ResultOnMember"):
            self.assertEqual([r.findtext("Position") for r in item.find("Results")], ["0", "1"])

    def test_ladder_adds_one_thing_at_a_time_and_every_step_passes(self):
        steps = iom_gerar.ladder(spec())
        self.assertEqual([name for name, _ in steps], ["d1_barras_ipe", "d2_barras_chatas", "d3_chapas", "d4_soldas"])
        counts = []
        for name, text in steps:
            self.assertEqual(iom_validar.validate(text), [], name)
            data = ET.fromstring(text.encode("utf-8")).find(".//Connections/ConnectionData")
            counts.append((len(data.findall("Plates/PlateData")), len(data.findall("Welds/WeldData")), len(data.findall("BoltGrids/BoltGrid"))))
        self.assertEqual(counts, [(0, 0, 0), (0, 0, 0), (2, 0, 0), (2, 2, 0)])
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
        self.assertEqual(len(result.findall(".//SectionResultBase")), 4)

    def test_pair_files_in_the_repository_are_the_generator_output(self):
        model, result = iom_gerar.split_pair(iom_gerar.build(spec()))
        for name, text in (("tstub_tf20_checkbot.xml", model), ("tstub_tf20_checkbot.xmlR", result)):
            with open(os.path.join(os.path.dirname(OUT), name), encoding="utf-8") as f:
                self.assertEqual(f.read(), text, name)


class OtherThicknesses(unittest.TestCase):
    """G2: os T-stubs tf10 e tf30 saem do mesmo gerador, depois que o tf20 abriu certo no IDEA 24.0."""

    def test_files_are_the_generator_output_and_pass_the_checklist(self):
        for case in ("tf10", "tf30"):
            case_spec = gerador_idea.spec(gerador_idea.load_cases(), case)
            container = iom_gerar.build(case_spec)
            self.assertEqual(iom_validar.validate(container), [], case)
            for suffix, text in zip((".xml", ".xmlR"), iom_gerar.split_pair(container)):
                with open(os.path.join(os.path.dirname(OUT), "tstub_%s_checkbot%s" % (case, suffix)), encoding="utf-8") as f:
                    self.assertEqual(f.read(), text, case + suffix)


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
        self.assertRejected(corrupted(setter(WELD + "/ConnectedPartIds/string", "Mesa9")), "referencia")

    def test_bolts_connected_to_a_missing_plate(self):
        self.assertRejected(corrupted(setter(BOLTS + "/ConnectedPlates/int", "99")), "referencia")

    def test_load_on_a_missing_member(self):
        self.assertRejected(corrupted(setter(".//ResultOnMember/Member/Id", "99")), "referencia")

    def test_load_on_a_missing_load_case(self):
        self.assertRejected(corrupted(setter(".//Loading/Id", "99")), "referencia")

    def test_unbalanced_loads(self):
        self.assertRejected(corrupted(setter(".//OpenModelResult//SectionResultBase/N", "150000")), "equilibrio")

    def test_material_outside_the_library_without_its_data(self):
        self.assertRejected(corrupted(setter(".//MatSteel/MatSteel/E", "")), "biblioteca")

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
