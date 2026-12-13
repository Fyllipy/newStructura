"""Validador do IOM: checklist da secao 7 do guia (unidades SI, identificadores, referencias cruzadas, esforcos).

Devolve a lista de erros (vazia = aprovado). Nao conhece o esquema do IDEA: aprovar aqui nao garante que o IDEA importe.
Uso: python iom_validar.py arquivo.xml
"""
import math
import sys
import xml.etree.ElementTree as ET

# tag -> (minimo, maximo) em SI; fora disso a unidade esta errada (mm, MPa ou kN no lugar de m, Pa ou N)
RANGES = {"Thickness": (0.0005, 0.3), "Diameter": (0.003, 0.2), "Borehole": (0.003, 0.2), "X": (-100.0, 100.0), "Y": (-100.0, 100.0),
          "Z": (-100.0, 100.0), "E": (1.0e10, 5.0e11), "fy": (1.0e8, 2.0e9), "fu": (1.0e8, 2.0e9)}
FORCES = ("N", "Qy", "Qz", "Mx", "My", "Mz")
FORCE_MIN = 1000.0   # N ou N.m: uma carga menor que isto (e nao nula) esta em kN
# nas referencias o TypeName e o nome da lista do modelo (ReferenceElement, atributo OpenModelClass das classes publicas)
NAMED = ("MatSteel", "MatBoltGrade", "CrossSection", "LoadGroup", "BoltAssembly", "Point3D", "LineSegment3D", "Element1D", "Member1D",
         "ConnectionPoint", "MatWelding")
LOCAL = {"PlateData": "Plates", "BeamData": "Beams"}


def _number(text):
    try:
        value = float(text)
    except (TypeError, ValueError):
        return None
    return value if math.isfinite(value) else None


def _ids(container, tag, errors, where):
    found = set()
    if container is None:
        return found
    for item in container.findall(tag):
        number = item.findtext("Id")
        if number is None:
            errors.append("%s sem Id" % where)
        elif number in found:
            errors.append("Id %s repetido em %s" % (number, where))
        else:
            found.add(number)
    return found


def validate(text):
    try:
        root = ET.fromstring(text.encode("utf-8"))
    except ET.ParseError as error:
        return ["XML invalido: %s" % error]
    model = root.find("OpenModel")
    if root.tag != "OpenModelContainer" or model is None:
        return ["XML sem OpenModelContainer/OpenModel"]
    errors = []

    tables = {}
    for table in NAMED:
        tables[table] = _ids(model.find(table), table, errors, table)
    data = model.find("Connections/ConnectionData")
    if data is None:
        errors.append("sem ConnectionData")
        data = ET.Element("ConnectionData")
    for type_name, table in LOCAL.items():
        tables[type_name] = _ids(data.find(table), type_name, errors, table)

    for node in model.iter():
        kind = node.findtext("TypeName")
        if kind is not None and node.findtext("Id") not in tables.get(kind, set()):
            errors.append("referencia %s %s (em %s) nao existe" % (kind, node.findtext("Id"), node.tag))

    names = {p.findtext("OriginalModelId") for p in data.findall("Beams/BeamData") + data.findall("Plates/PlateData")}
    for node in data.findall(".//ConnectedPartIds/string"):
        if node.text not in names:
            errors.append("referencia a peca %s (ConnectedPartIds) nao existe" % node.text)
    for node in data.findall(".//ConnectedPlates/int"):
        if node.text not in tables["PlateData"]:
            errors.append("referencia a chapa %s (ConnectedPlates) nao existe" % node.text)

    for node in root.iter():
        if node.tag in RANGES and len(node) == 0:
            value = _number(node.text)
            low, high = RANGES[node.tag]
            if value is None or not low <= value <= high:
                errors.append("unidade ou valor de %s: %r fora de [%g, %g]" % (node.tag, node.text, low, high))

    for material in model.findall("MatSteel/MatSteel") + model.findall("MatBoltGrade/MatBoltGrade"):
        own = material.findtext("E") and material.findtext("fy")
        if not material.findtext("Name") or (material.findtext("LoadFromLibrary") != "true" and not own):
            errors.append("material sem nome, ou fora da biblioteca e sem E e fy")

    cases = _ids(model.find("LoadCase"), "LoadCase", errors, "LoadCase")
    points = {p.findtext("Id"): [_number(p.findtext(a)) or 0.0 for a in "XYZ"] for p in model.findall("Point3D/Point3D")}
    lines = {s.findtext("Id"): (s.findtext("StartPoint/Id"), s.findtext("EndPoint/Id")) for s in model.findall("LineSegment3D/LineSegment3D")}
    elements = {e.findtext("Id"): e.findtext("Segment/Id") for e in model.findall("Element1D/Element1D")}
    directions = {}
    for member in model.findall("Member1D/Member1D"):
        ends = lines.get(elements.get(member.findtext("Elements1D/ReferenceElement/Id")))
        if ends and ends[0] in points and ends[1] in points:
            vector = [b - a for a, b in zip(points[ends[0]], points[ends[1]])]
            norm = math.sqrt(sum(v * v for v in vector))
            if norm > 0.0:
                directions[member.findtext("Id")] = [v / norm for v in vector]

    has_concrete = data.find("ConcreteBlocks/ConcreteBlockData") is not None or data.find("AnchorGrids/AnchorGrid") is not None   # lista vazia nao e apoio
    total, biggest, loads = {}, 0.0, 0
    for item in root.findall("OpenModelResult/ResultOnMembers/ResultOnMembers/Members/ResultOnMember"):
        member = item.findtext("Member/Id")
        if member not in tables["Member1D"]:
            errors.append("referencia a barra %s nos esforcos nao existe" % member)
        for value in item.iter("SectionResultBase"):
            loads += 1
            load_case = value.findtext("Loading/Id")
            if load_case not in cases:
                errors.append("referencia ao caso de carga %s nao existe" % load_case)
            for tag in FORCES:
                number = _number(value.findtext(tag, "0"))
                if number is None:
                    errors.append("unidade ou valor de %s: nao e numero" % tag)
                elif number != 0.0 and abs(number) < FORCE_MIN:
                    errors.append("unidade de %s: %g parece kN, o arquivo e em N" % (tag, number))
            normal = _number(value.findtext("N", "0")) or 0.0
            biggest = max(biggest, abs(normal))
            direction = directions.get(member, [0.0, 0.0, 0.0])
            sums = total.setdefault(load_case, [0.0, 0.0, 0.0])
            for axis in range(3):
                sums[axis] += normal * direction[axis]
    if loads == 0:
        errors.append("sem esforco em nenhuma barra")
    if not has_concrete:   # sem apoio os esforcos no no tem de se equilibrar (so a normal e conferida aqui)
        for load_case, sums in total.items():
            if max(abs(s) for s in sums) > 1.0e-6 * max(biggest, 1.0):
                errors.append("equilibrio: soma das normais no caso %s = %s N" % (load_case, ["%g" % s for s in sums]))
    return errors


def main(argv):
    with open(argv[0], encoding="utf-8") as f:
        errors = validate(f.read())
    print("\n".join(errors) if errors else "aprovado no checklist")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
