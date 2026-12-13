"""Gerador do IOM (IDEA Open Model, XML) de um T-stub do livro (Adendo 16, G1). So escreve texto: nao executa nada do IDEA.

Entradas de gerador_idea.spec (as mesmas do nosso lado). Unidades no arquivo: m, N, Pa.
Representacao: cada alma e uma barra chata (comprimento tf + altura da alma) a partir do no, em +Z e em -Z; cada mesa e uma chapa
bf x b na ponta da sua barra junto do no; duas soldas de filete por alma; um grupo de 2 parafusos atravessando as duas mesas.

Nomes e formatos conferidos nas classes publicas do IOM (idea-statica/ideastatica-public, IdeaRS.OpenModel, licenca MIT) e nos
XML de exemplo do mesmo repositorio; a leitura foi autorizada pelo dono em 12/12/2026. NAO conferido (sem exemplo): BoltAssembly,
a secao retangular como barra e a orientacao dela. O retorno da importacao vai para docs/cbfem/IDEA_IMPORT_LOG.md.
"""
import os
import xml.etree.ElementTree as ET

import gerador_idea

HERE = os.path.dirname(os.path.abspath(__file__))
LOAD_N = 100000.0   # a mesma tracao de referencia do nosso modelo (tstub_book.h)


def _num(x):
    return "%.10g" % x


def _el(parent, tag, text=None, **attrib):
    node = ET.SubElement(parent, tag, {k.replace("_", ":"): v for k, v in attrib.items()})
    if text is not None:
        node.text = _num(text) if isinstance(text, float) else str(text)
    return node


def _ref(parent, tag, type_name, number):
    node = _el(parent, tag)
    _el(node, "TypeName", type_name)
    _el(node, "Id", number)
    return node


def _xyz(parent, tag, x, y, z, number=None, name=None):
    node = _el(parent, tag)
    if number is not None:
        _el(node, "Id", number)
        _el(node, "Name", name)
    _el(node, "X", float(x))
    _el(node, "Y", float(y))
    _el(node, "Z", float(z))
    return node


def _axes(node):
    _xyz(node, "AxisX", 1, 0, 0)
    _xyz(node, "AxisY", 0, 1, 0)
    _xyz(node, "AxisZ", 0, 0, 1)


# listas do OpenModel que os exemplos publicos trazem vazias; o importador pode percorre-las sem testar
EMPTY_LISTS = ("ArcSegment3D", "Region3D", "MatConcrete", "MatReinforcement", "MatPrestressSteel", "MatWelding", "ReinforcedCrossSection",
               "HingeElement1D", "Opening", "DappedEnd", "PatchDevice", "Beam", "Element2D", "Wall", "Member2D", "RigidLink", "PointOnLine3D",
               "PointSupportNode", "LineSupportSegment", "LoadsInPoint", "LoadsOnLine", "StrainLoadsOnLine", "PointLoadsOnLine",
               "LoadsOnSurface", "Settlements", "TemperatureLoadsOnLine", "CombiInput", "Attribute", "Reinforcement", "ISDModel",
               "InitialImperfectionOfPoint", "Tendon", "ResultClass", "DesignMember", "SubStructure", "CheckMember", "ConcreteCheckSection",
               "RebarShape", "RebarGeneral", "RebarSingle", "RebarStirrups", "Taper", "Span", "SolidBlocks3D", "SurfaceSupports3D",
               "BasePlates3D", "Anchors3D", "DetailLoadCase", "DetailCombination")
FULL = 3   # 0 so barras; 1 + chapas; 2 + soldas; 3 + parafusos


def _bolt_grid(grid, number, spec, diameter, d0, spacing, point):
    """Dados do parafuso no proprio grupo (forma dos exemplos) e a referencia ao conjunto (forma das classes atuais)."""
    _el(grid, "Id", number)
    _el(grid, "IsAnchor", "false")
    _el(grid, "AnchorLen", 0.0)
    _el(grid, "HoleDiameter", d0)
    _el(grid, "Diameter", diameter)
    _el(grid, "HeadDiameter", 1.5 * diameter)
    _el(grid, "DiagonalHeadDiameter", 1.65 * diameter)
    _el(grid, "HeadHeight", 0.015)
    _el(grid, "BoreHole", d0)
    _el(grid, "TensileStressArea", 353.0e-6)
    _el(grid, "NutThickness", 0.019)
    _el(grid, "BoltAssemblyName", spec["bolt"])
    _el(grid, "Standard", "EN 14399-4")
    _el(grid, "Material", spec["bolt"].split()[1])
    point(grid, "Origin", 0, 0, 0)
    _axes(grid)
    positions = _el(grid, "Positions")
    for x in (-spacing / 2.0, spacing / 2.0):
        point(positions, "Point3D", x, 0, 0)
    _el(grid, "ConnectedPlates")
    ids = _el(grid, "ConnectedPartIds")
    for name in ("Mesa1", "Mesa2"):
        _el(ids, "string", name)
    parts = _el(grid, "ConnectedParts")
    for plate in (11, 12):
        _ref(parts, "ReferenceElement", "PlateData", plate)
    _el(grid, "Name", "BG1")
    _el(grid, "ShearInThread", "true")
    _el(grid, "BoltInteraction", "Interaction")
    _ref(grid, "BoltAssembly", "BoltAssembly", 1)


def split_pair(container):
    """(modelo, esforcos) em dois documentos, raizes OpenModel e OpenModelResult: a forma do SaveToXmlFile, para a interface."""
    root = ET.fromstring(container.encode("utf-8"))
    ET.register_namespace("xsi", "http://www.w3.org/2001/XMLSchema-instance")
    out = []
    for tag in ("OpenModel", "OpenModelResult"):
        part = root.find(tag)
        ET.indent(part, space="  ")
        part.tail = None
        text = ET.tostring(part, encoding="unicode")
        namespaces = ' xmlns:xsd="http://www.w3.org/2001/XMLSchema"'
        if "xmlns:xsi=" not in text.split(">", 1)[0]:
            namespaces += ' xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"'
        text = text.replace("<%s" % tag, "<%s%s" % (tag, namespaces), 1)
        out.append('<?xml version="1.0" encoding="utf-8"?>\n' + text + "\n")
    return tuple(out)


def ladder(spec):
    """Versoes em degraus para achar a peca que o importador recusa."""
    return [("d1_barras_ipe", build(spec, 0, "ipe")), ("d2_barras_chatas", build(spec, 0)), ("d3_chapas", build(spec, 1)),
            ("d4_soldas", build(spec, 2))]


def build(spec, level=FULL, section="flat"):
    mm = 0.001
    tf, tw, bf, b = spec["tf"] * mm, spec["tw"] * mm, spec["bf"] * mm, spec["b"] * mm
    w, aw, d0 = spec["w"] * mm, spec["aw"] * mm, spec["d0"] * mm
    length = tf + spec["web_height"] * mm
    diameter = float(spec["bolt"].split()[0][1:]) * mm
    kind = section
    grade = spec["bolt"].split()[1]
    MPa = 1.0e6

    root = ET.Element("OpenModelContainer", {"xmlns:xsd": "http://www.w3.org/2001/XMLSchema",
                                             "xmlns:xsi": "http://www.w3.org/2001/XMLSchema-instance"})
    model = _el(root, "OpenModel")
    _el(model, "Version", "2")
    origin = _el(model, "OriginSettings")
    _el(origin, "CrossSectionConversionTable", "NoUsed")
    _el(origin, "ProjectName", "Structura_TStub_%s" % spec["id"])
    _el(origin, "CountryCode", "ECEN")
    _el(origin, "ImportRecommendedWelds", "false")
    _el(origin, "CheckEquilibrium", "true")

    points = _el(model, "Point3D")
    for number, z in ((1, 0.0), (2, length), (3, -length)):
        _xyz(points, "Point3D", 0, 0, z, number=number, name="N%d" % number)

    def point(parent, tag, x, y, z):
        """Ponto usado por chapa, parafuso ou solda: entra tambem na lista de pontos do modelo, com o mesmo Id."""
        number = 101 + len(points) - 3
        _xyz(points, "Point3D", x, y, z, number=number, name="P%d" % number)
        return _xyz(parent, tag, x, y, z, number=number, name="P%d" % number)

    lines = _el(model, "LineSegment3D")
    for number, end in ((1, 2), (2, 3)):
        line = _el(lines, "LineSegment3D")
        _el(line, "Id", number)
        _ref(line, "StartPoint", "Point3D", 1)
        _ref(line, "EndPoint", "Point3D", end)
    polylines = _el(model, "PolyLine3D")
    for number in (1, 2):
        poly = _el(polylines, "PolyLine3D")
        _el(poly, "Id", number)
        _ref(_el(poly, "Segments"), "ReferenceElement", "LineSegment3D", number)

    steel = _el(_el(model, "MatSteel"), "MatSteel", xsi_type="MatSteelEc2")
    for tag, value in (("Id", 1), ("Name", "S 235"), ("LoadFromLibrary", "true"), ("E", spec["E"] * MPa),
                       ("G", spec["E"] * MPa / (2.0 * (1.0 + spec["nu"]))), ("Poisson", float(spec["nu"])), ("UnitMass", 7850.0),
                       ("fu", spec["fu"] * MPa), ("fy", spec["fy"] * MPa), ("fu40", spec["fu"] * MPa), ("fy40", 215.0 * MPa)):
        _el(steel, tag, value)
    bolt_grade = _el(_el(model, "MatBoltGrade"), "MatBoltGrade", xsi_type="MatBoltGradeEc2")
    _el(bolt_grade, "Id", 1)
    _el(bolt_grade, "Name", grade)
    _el(bolt_grade, "LoadFromLibrary", "true")

    assembly = _el(_el(model, "BoltAssembly"), "BoltAssembly")
    _el(assembly, "Id", 1)
    _el(assembly, "Name", spec["bolt"])
    _ref(assembly, "BoltGrade", "MatBoltGrade", 1)
    _el(assembly, "LoadFromLibrary", "true")
    _el(assembly, "Diameter", diameter)
    _el(assembly, "Borehole", d0)
    _el(assembly, "TensileStressArea", 353.0e-6)

    sections = _el(model, "CrossSection")
    section = _el(sections, "CrossSection", xsi_type="CrossSectionParameter")
    _el(section, "Id", 1)
    _el(section, "Name", "FL %gx%g" % (spec["b"], spec["tw"]) if kind == "flat" else "IPE180")
    _el(section, "CrossSectionRotation", 0.0)
    _el(section, "IsInPrincipal", "false")
    _el(section, "CrossSectionType", "Rect" if kind == "flat" else "UniqueName")
    parameters = _el(section, "Parameters")
    if kind == "flat":
        for name, value in (("Width", tw), ("Height", b)):
            p = _el(parameters, "Parameter", xsi_type="ParameterDouble")
            _el(p, "Name", name)
            _el(p, "Value", value)
    else:   # perfil de biblioteca, como nos exemplos publicos: so para separar a causa do erro
        p = _el(parameters, "Parameter", xsi_type="ParameterString")
        _el(p, "Name", "UniqueName")
        _el(p, "Value", "IPE180")
    _ref(section, "Material", "MatSteel", 1)

    elements = _el(model, "Element1D")
    for number in (1, 2):
        element = _el(elements, "Element1D")
        _el(element, "Id", number)
        _el(element, "Name", "E%d" % number)
        _ref(element, "CrossSectionBegin", "CrossSection", 1)
        _ref(element, "CrossSectionEnd", "CrossSection", 1)
        _ref(element, "Segment", "LineSegment3D", number)
        _el(element, "RotationRx", 0.0)
        for end in ("Begin", "End"):
            for axis in "XYZ":
                _el(element, "Eccentricity%s%s" % (end, axis), 0.0)
    members = _el(model, "Member1D")
    for number in (1, 2):
        member = _el(members, "Member1D")
        _el(member, "Id", number)
        _el(member, "Name", "B%d" % number)
        _ref(_el(member, "Elements1D"), "ReferenceElement", "Element1D", number)
        _el(member, "Member1DType", "Beam")
        _ref(member, "CrossSection", "CrossSection", 1)
        _el(member, "Alignment", "Center")
        _el(member, "MirrorY", "false")
        _el(member, "MirrorZ", "false")

    group = _el(_el(model, "LoadGroup"), "LoadGroup", xsi_type="LoadGroupEC")
    for tag, value in (("Id", 1), ("Name", "LG1"), ("Relation", "Standard"), ("GroupType", "Permanent"), ("GammaQ", 1.35),
                       ("Dzeta", 0.85), ("GammaGInf", 1.0), ("GammaGSup", 1.35)):
        _el(group, tag, value)
    case = _el(_el(model, "LoadCase"), "LoadCase")
    _el(case, "Id", 1)
    _el(case, "Name", "LC1_Tracao")
    _el(case, "LoadType", "Permanent")
    _el(case, "Type", "PermanentStandard")
    _el(case, "Variable", "Standard")
    _ref(case, "LoadGroup", "LoadGroup", 1)
    for name in ("LoadsInPoint", "LoadsOnLine", "StrainLoadsOnLine", "PointLoadsOnLine", "LoadsOnSurface", "Settlements",
                 "TemperatureLoadsOnLine"):
        _el(case, name)

    connection_point = _el(_el(model, "ConnectionPoint"), "ConnectionPoint")
    _el(connection_point, "Id", 1)
    _el(connection_point, "Name", "TStub_%s" % spec["id"])
    _ref(connection_point, "Node", "Point3D", 1)
    connected = _el(connection_point, "ConnectedMembers")
    for number in (1, 2):
        item = _el(connected, "ConnectedMember")
        _el(item, "Id", number)
        _ref(item, "MemberId", "Member1D", number)
        _el(item, "IsContinuous", "false")
        _el(item, "Length", 0.0)

    data = _el(_el(model, "Connections"), "ConnectionData")
    _ref(data, "ConnectionPoint", "ConnectionPoint", 1)
    _el(data, "ConenctionPointId", 1)   # grafia dos exemplos antigos; o leitor ignora o que nao conhece
    beams = _el(data, "Beams")
    for number in (1, 2):
        beam = _el(beams, "BeamData")
        _el(beam, "Id", number)   # o mesmo Id da barra
        _el(beam, "Name", "B%d" % number)
        _el(beam, "Plates")
        _el(beam, "OriginalModelId", "B%d" % number)
        _el(beam, "Cuts")
        _el(beam, "IsAdded", "false")
        _el(beam, "AddedMemberLength", 0.0)
        _el(beam, "IsNegativeObject", "false")
        _el(beam, "MirrorY", "false")
        _el(beam, "RefLineInCenterOfGravity", "true")
        _el(beam, "IsBearingMember", "true" if number == 1 else "false")
        _el(beam, "AutoAddCutByWorkplane", "false")
    plates = _el(data, "Plates")
    for number, z in ((11, tf / 2.0), (12, -tf / 2.0))[:2 if level >= 1 else 0]:
        plate = _el(plates, "PlateData")
        _el(plate, "Id", number)
        _el(plate, "Name", "Mesa%d" % (number - 10))
        _el(plate, "Thickness", tf)
        _ref(plate, "Material", "MatSteel", 1)
        _el(plate, "OutlinePoints")
        point(plate, "Origin", 0, 0, z)
        _axes(plate)
        outline = _el(_el(plate, "Geometry"), "Outline")
        half_w, half_b = bf / 2.0, b / 2.0
        corners = ((-half_w, -half_b), (half_w, -half_b), (half_w, half_b), (-half_w, half_b), (-half_w, -half_b))
        first_point = _el(outline, "StartPoint")
        _el(first_point, "X", corners[0][0])
        _el(first_point, "Y", corners[0][1])
        segments = _el(outline, "Segments")
        for x, y in corners[1:]:
            end_point = _el(_el(segments, "Segment2D", xsi_type="LineSegment2D"), "EndPoint")
            _el(end_point, "X", x)
            _el(end_point, "Y", y)
        _el(plate, "OriginalModelId", "Mesa%d" % (number - 10))
        _el(plate, "IsNegativeObject", "false")

    _el(data, "FoldedPlates")
    _el(data, "AnchorGrids")
    _el(data, "PinGrids")
    _el(data, "ConcreteBlocks")
    _el(data, "CutBeamByBeams")
    grids = _el(data, "BoltGrids")
    for number in (21,)[:1 if level >= 3 else 0]:
        grid = _el(grids, "BoltGrid")
        _bolt_grid(grid, number, spec, diameter, d0, w, point)

    welds = _el(data, "Welds")
    number = 31
    for member, plate, side in ((1, 11, 1.0), (2, 12, -1.0))[:2 if level >= 2 else 0]:
        for face in (-1.0, 1.0):
            weld = _el(welds, "WeldData")
            _el(weld, "Id", number)
            _el(weld, "Name", "S%d" % (number - 30))
            _el(weld, "Thickness", aw)   # garganta; sem Material: o da barra ligada
            _el(weld, "WeldType", "Fillet")
            _el(weld, "IsIntermittent", "false")
            parts = _el(weld, "ConnectedParts")
            _ref(parts, "ReferenceElement", "BeamData", member)
            _ref(parts, "ReferenceElement", "PlateData", plate)
            ids = _el(weld, "ConnectedPartIds")   # forma dos exemplos antigos: os OriginalModelId das pecas
            _el(ids, "string", "B%d" % member)
            _el(ids, "string", "Mesa%d" % member)
            point(weld, "Start", face * tw / 2.0, -b / 2.0, side * tf)
            point(weld, "End", face * tw / 2.0, b / 2.0, side * tf)
            number += 1

    results = _el(_el(_el(root, "OpenModelResult"), "ResultOnMembers"), "ResultOnMembers")
    on_members = _el(results, "Members")
    for number in (1, 2):
        item = _el(on_members, "ResultOnMember")
        member = _el(item, "Member")
        _el(member, "MemberType", "Member1D")
        _el(member, "Id", number)
        _el(item, "ResultType", "InternalForces")
        _el(item, "LocalSystemType", "Principle")
        section_result = _el(_el(item, "Results"), "ResultBase", xsi_type="ResultOnSection")
        _el(section_result, "AbsoluteRelative", "Relative")
        _el(section_result, "Position", 0.0)
        value = _el(_el(section_result, "Results"), "SectionResultBase", xsi_type="ResultOfInternalForces")
        loading = _el(value, "Loading")
        _el(loading, "LoadingType", "LoadCase")
        _el(loading, "Id", 1)
        _el(value, "N", LOAD_N)
        for tag in ("Qy", "Qz", "Mx", "My", "Mz"):
            _el(value, tag, 0.0)

    for name in EMPTY_LISTS:
        if model.find(name) is None:
            _el(model, name)

    ET.indent(root, space="  ")
    return '<?xml version="1.0" encoding="utf-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n"


def main(case_id="tf20"):
    spec = gerador_idea.spec(gerador_idea.load_cases(), case_id)
    out = os.path.join(HERE, "saida")
    os.makedirs(out, exist_ok=True)
    model, result = split_pair(build(spec))
    files = [("tstub_%s.xml" % case_id, build(spec)), ("tstub_%s_checkbot.xml" % case_id, model), ("tstub_%s_checkbot.xmlR" % case_id, result)]
    for name, text in files + [(n + ".xml", t) for n, t in ladder(spec)]:
        path = os.path.join(out, name)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print(path)


if __name__ == "__main__":
    main()
