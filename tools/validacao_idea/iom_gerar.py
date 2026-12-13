"""Gerador do IOM (IDEA Open Model, XML) de um T-stub do livro (Adendo 16, G1). So escreve texto: nao executa nada do IDEA.

Entradas de gerador_idea.spec (as mesmas do nosso lado). Unidades no arquivo: m, N, Pa.
Representacao: cada alma e uma barra chata (comprimento tf + altura da alma) a partir do no, em +Z e em -Z; cada mesa e uma chapa
bf x b na ponta da sua barra junto do no; uma solda de filete duplo por alma; um grupo de 2 parafusos atravessando as duas mesas.

Nomes e formatos conferidos nas classes publicas do IOM (idea-statica/ideastatica-public, IdeaRS.OpenModel, licenca MIT) e nos
XML de exemplo do mesmo repositorio; a leitura foi autorizada pelo dono em 12/12/2026. A ordem e o conjunto de elementos
seguem um IOM que o dono exportou do IDEA 24.0 (o arquivo dele nao esta no repositorio; os valores sao os nossos). NAO
conferido: a secao retangular como barra e a orientacao dela. O retorno vai para docs/cbfem/IDEA_IMPORT_LOG.md.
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


def _point(parent, tag, x, y, z):
    """Ponto de chapa, parafuso ou solda: escrito no proprio objeto, com Id 0."""
    node = _el(parent, tag)
    _el(node, "Id", 0)
    _el(node, "X", float(x))
    _el(node, "Y", float(y))
    _el(node, "Z", float(z))
    return node


def _material(model, tag, xsi_type, number, name, spec, extra):
    """Material com todos os dados no arquivo (nao depende da biblioteca). Termicos: valores usuais do aco."""
    MPa = 1.0e6
    node = _el(_el(model, tag), tag, xsi_type=xsi_type)
    for key, value in (("Id", number), ("Name", name), ("LoadFromLibrary", "false"), ("E", spec["E"] * MPa),
                       ("G", spec["E"] * MPa / (2.0 * (1.0 + spec["nu"]))), ("Poisson", float(spec["nu"])), ("UnitMass", 7850.0),
                       ("SpecificHeat", 490.0), ("ThermalExpansion", 1.2e-05), ("ThermalConductivity", 50.2),
                       ("IsDefaultMaterial", "true"), ("OrderInCode", 0)):
        _el(node, key, value)
    curves = ("ThermalExpansion", "ThermalConductivity", "ThermalSpecificHeat", "ThermalStressStrain", "ThermalStrain")
    for curve in curves:
        _el(node, "StateOf" + curve, "Code")
    for curve in ("SpecificHeat", "Conductivity", "Expansion", "Strain"):
        _el(_el(node, "UserThermal%sCurvature" % curve), "Points")
    _el(node, "UserThermalStressStrainCurvature")
    for key, value in extra:
        _el(node, key, value)
    return node


# listas do OpenModel que os exemplos publicos trazem vazias; o importador pode percorre-las sem testar
EMPTY_LISTS = ("ArcSegment3D", "Region3D", "MatConcrete", "MatReinforcement", "MatPrestressSteel", "MatWelding", "ReinforcedCrossSection",
               "HingeElement1D", "Opening", "DappedEnd", "PatchDevice", "Beam", "Element2D", "Wall", "Member2D", "RigidLink", "PointOnLine3D",
               "PointSupportNode", "LineSupportSegment", "LoadsInPoint", "LoadsOnLine", "StrainLoadsOnLine", "PointLoadsOnLine",
               "LoadsOnSurface", "Settlements", "TemperatureLoadsOnLine", "CombiInput", "Attribute", "Reinforcement", "ISDModel",
               "InitialImperfectionOfPoint", "Tendon", "ResultClass", "DesignMember", "SubStructure", "CheckMember", "ConcreteCheckSection",
               "RebarShape", "RebarGeneral", "RebarSingle", "RebarStirrups", "Taper", "Span", "SolidBlocks3D", "SurfaceSupports3D",
               "BasePlates3D", "Anchors3D", "DetailLoadCase", "DetailCombination")
FULL = 3   # 0 so barras; 1 + chapas; 2 + soldas; 3 + parafusos


def _bolt_grid(grid, number, spec, diameter, d0, spacing):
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
    _el(grid, "Material", spec["bolt"].split()[1])
    _point(grid, "Origin", 0, 0, 0)
    _axes(grid)
    positions = _el(grid, "Positions")
    for x in (-spacing / 2.0, spacing / 2.0):
        _point(positions, "Point3D", x, 0, 0)
    plates = _el(grid, "ConnectedPlates")
    for plate in (11, 12):
        _el(plates, "int", plate)
    ids = _el(grid, "ConnectedPartIds")
    for name in ("Mesa1", "Mesa2"):
        _el(ids, "string", name)
    _el(grid, "ShearInThread", "true")
    _el(grid, "BoltInteraction", "Interaction")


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
    MPa = 1.0e6

    root = ET.Element("OpenModelContainer", {"xmlns:xsd": "http://www.w3.org/2001/XMLSchema",
                                             "xmlns:xsi": "http://www.w3.org/2001/XMLSchema-instance"})
    model = _el(root, "OpenModel")
    _el(model, "Version", "2")
    origin = _el(model, "OriginSettings")
    _el(origin, "ProjectName", "Structura_TStub_%s" % spec["id"])
    _el(origin, "DateOfCreate", "2026-12-12T00:00:00")
    _el(origin, "CrossSectionConversionTable", "NoUsed")
    _el(origin, "CountryCode", "ECEN")
    _el(origin, "ImportRecommendedWelds", "false")
    _el(origin, "CheckEquilibrium", "true")

    points = _el(model, "Point3D")
    for number, z in ((1, 0.0), (2, length), (3, -length)):
        _xyz(points, "Point3D", 0, 0, z, number=number, name="N%d" % number)

    lines = _el(model, "LineSegment3D")
    for number, end in ((1, 2), (2, 3)):
        line = _el(lines, "LineSegment3D")
        _el(line, "Id", number)
        _ref(line, "StartPoint", "Point3D", 1)
        _ref(line, "EndPoint", "Point3D", end)
        system = _el(line, "LocalCoordinateSystem", xsi_type="CoordSystemByVector")
        sign = 1.0 if number == 1 else -1.0   # x local ao longo da barra
        _xyz(system, "VecX", 0, 0, sign)
        _xyz(system, "VecY", 0, 1, 0)
        _xyz(system, "VecZ", -sign, 0, 0)
    polylines = _el(model, "PolyLine3D")
    for number in (1, 2):
        poly = _el(polylines, "PolyLine3D")
        _el(poly, "Id", number)
        _ref(_el(poly, "Segments"), "ReferenceElement", "LineSegment3D", number)

    steel_name = "S %g" % spec["fy"]
    steel = _material(model, "MatSteel", "MatSteelEc2", 1, steel_name, spec,
                      (("fy", spec["fy"] * MPa), ("fu", spec["fu"] * MPa), ("fy40", 215.0 * MPa), ("fu40", spec["fu"] * MPa),
                       ("DiagramType", "Bilinear")))
    _el(_el(steel, "UserDiagram"), "Points")
    # betaW da EN 1993-1-8, Tabela 4.1 (S235)
    _material(model, "MatWelding", "MatWeldingEc2", 2, steel_name, spec, (("fu", spec["fu"] * MPa), ("BetaW", 0.8)))

    sections = _el(model, "CrossSection")
    section = _el(sections, "CrossSection", xsi_type="CrossSectionParameter")
    _el(section, "Id", 1)
    _el(section, "Name", "FL %gx%g" % (spec["b"], spec["tw"]) if kind == "flat" else "IPE180")
    _el(section, "CrossSectionRotation", 0.0)
    _el(section, "IsInPrincipal", "false")
    _el(section, "CrossSectionType", "Rect" if kind == "flat" else "UniqueName")
    parameters = _el(section, "Parameters")
    if kind == "flat":
        for name, value in (("Width", b), ("Height", tw)):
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
    _el(connection_point, "NodeId", 0)

    data = _el(_el(model, "Connections"), "ConnectionData")
    _el(data, "ConenctionPointId", 1)   # grafia do proprio IDEA
    beams = _el(data, "Beams")
    for number in (1, 2):
        beam = _el(beams, "BeamData")
        _el(beam, "Id", number)   # o mesmo Id da barra
        _el(beam, "Name", "B%d" % number)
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
        _el(plate, "Material", steel_name)
        _point(plate, "Origin", 0, 0, z)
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

    grids = _el(data, "BoltGrids")
    for number in (21,)[:1 if level >= 3 else 0]:
        _bolt_grid(_el(grids, "BoltGrid"), number, spec, diameter, d0, w)

    welds = _el(data, "Welds")
    number = 31
    for member, plate, side in ((1, 11, 1.0), (2, 12, -1.0))[:2 if level >= 2 else 0]:
        weld = _el(welds, "WeldData")
        _el(weld, "Id", number)
        _el(weld, "Name", "S%d" % member)
        _el(weld, "Thickness", aw)   # garganta
        _el(weld, "Material", steel_name)
        _ref(weld, "WeldMaterial", "MatWelding", 2)
        _el(weld, "WeldType", "DoubleFillet")   # os dois lados da alma numa solda so
        ids = _el(weld, "ConnectedPartIds")   # OriginalModelId das pecas
        _el(ids, "string", "B%d" % member)
        _el(ids, "string", "Mesa%d" % member)
        _point(weld, "Start", 0.0, -b / 2.0, side * tf)
        _point(weld, "End", 0.0, b / 2.0, side * tf)
        number += 1

    cuts = _el(data, "CutBeamByBeams")   # cada alma aparada na face externa da sua mesa, como o IDEA escreve
    for member, plate in ((1, 11), (2, 12))[:2 if level >= 1 else 0]:
        cut = _el(cuts, "CutBeamByBeamData")
        _el(cut, "Name", "CUT%d" % member)
        _ref(cut, "ModifiedObject", "BeamData", member)
        _ref(cut, "CuttingObject", "PlateData", plate)
        for tag, value in (("IsWeld", "false"), ("WeldThickness", 0), ("WeldType", "NotSpecified"), ("Offset", 0),
                           ("Method", "BoundingBox"), ("Orientation", "Parallel"), ("PlaneOnCuttingObject", "Closer"),
                           ("CutPart", "Begin"), ("ExtendBeforeCut", "false")):
            _el(cut, tag, value)

    results = _el(_el(_el(root, "OpenModelResult"), "ResultOnMembers"), "ResultOnMembers")
    on_members = _el(results, "Members")
    for number in (1, 2):
        item = _el(on_members, "ResultOnMember")
        member = _el(item, "Member")
        _el(member, "MemberType", "Member1D")
        _el(member, "Id", number)
        _el(item, "ResultType", "InternalForces")
        _el(item, "LocalSystemType", "Principle")
        positions = _el(item, "Results")
        for position in (0, 1):
            section_result = _el(positions, "ResultBase", xsi_type="ResultOnSection")
            _el(section_result, "AbsoluteRelative", "Relative")
            _el(section_result, "Position", position)
            value = _el(_el(section_result, "Results"), "SectionResultBase", xsi_type="ResultOfInternalForces")
            loading = _el(value, "Loading")
            _el(loading, "LoadingType", "LoadCase")
            _el(loading, "Id", 1)
            _el(_el(_el(loading, "Items"), "ResultOfLoadingItem"), "Coefficient", 1)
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
    steps = ladder(spec) if case_id == "tf20" else []   # os degraus sao um diagnostico, com nomes fixos
    for name, text in files + [(n + ".xml", t) for n, t in steps]:
        path = os.path.join(out, name)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print(path)


if __name__ == "__main__":
    for case in ("tf20", "tf10", "tf30"):
        main(case)
