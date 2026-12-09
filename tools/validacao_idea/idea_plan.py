"""RASCUNHO do plano de montagem do T-stub (10 e 25 mm) no IDEA via API 5.0, a partir da descricao do caso (CASOS_IDEA.md).

Corpos baseados nos nomes de campos do OpenAPI publicado pelo servico (ConProjectData, ConMember, ConBoltGridOperation,
ConWeldOperation, ConLoadEffect...). Valores marcados CONFIRMAR dependem da primeira execucao. Entradas IGUAIS as do nosso
modelo (geometria, aco, parafuso, solda, apoio, esforco); parametros de modelagem nao se ajustam (PROTOCOLO_IDEA.md).
Norma do IDEA: EN 1993-1-8 (nao ha NBR): comparacao em modo EN, gammaM0 = 1,0 e gammaM2 = 1,25.
"""

P = "/projects/{project}"
C = "/projects/{project}/connections/{connection}"


def tstub_spec(tf):
    """Entradas comuns do T-stub do livro (CASOS_IDEA.md, 'Entradas comuns')."""
    return {"tf": tf, "tw": 20.0, "bf": 300.0, "aw": 10.0, "b": 100.0, "w": 165.0, "bolt": "M24 8.8", "d0": 26.0,
            "fy": 235.0, "E": 210000.0, "fu": 360.0, "gammaM0": 1.0, "gammaM2": 1.25}


def plan(spec, load_newtons):
    return [
        {"name": "projeto", "method": "POST", "path": "/projects",
         "body": {"name": "tstub-tf%g" % spec["tf"], "countryCode": "ecen", "steelEdition": "EN_1993_1_8_2005"}, "save": {"project": "projectId"}},
        {"name": "aco", "method": "POST", "path": P + "/materials/steel", "body": {"name": "S235"}, "save": {"steel": "id"}},   # CONFIRMAR corpo
        {"name": "parafuso-classe", "method": "POST", "path": P + "/materials/bolt-grade", "body": {"name": "8.8"}, "save": {"grade": "id"}},
        {"name": "parafuso", "method": "POST", "path": P + "/materials/bolt-assemblies", "body": {"name": spec["bolt"]}, "save": {"assembly": "id"}},
        {"name": "solda-material", "method": "POST", "path": P + "/materials/welding", "body": {"name": "S235"}, "save": {"weldmat": "id"}},
        {"name": "secao-mesa", "method": "POST", "path": P + "/materials/cross-sections",
         "body": {"$type": "ConCrossSectionParametricDefinition", "shapeType": "Rect", "materialName": "S235",
                  "dimensions": [spec["bf"], spec["tf"]]}, "save": {"flange": "id"}},   # CONFIRMAR shapeType e ordem das dimensoes
        {"name": "secao-alma", "method": "POST", "path": P + "/materials/cross-sections",
         "body": {"$type": "ConCrossSectionParametricDefinition", "shapeType": "Rect", "materialName": "S235",
                  "dimensions": [spec["aw"] * 2, spec["tw"]]}, "save": {"web": "id"}},
        {"name": "ligacao", "method": "POST", "path": P + "/connections", "body": {"name": "T-stub"}, "save": {"connection": "id"}},
        {"name": "barra-mesa", "method": "POST", "path": C + "/members", "body": {"crossSectionId": "{{flange}}", "isBearing": True,
                                                                              "connectedBy": "begin"}, "save": {"m1": "id"}},   # CONFIRMAR posicao
        {"name": "barra-alma", "method": "POST", "path": C + "/members", "body": {"crossSectionId": "{{web}}", "isBearing": False,
                                                                              "connectedBy": "begin"}, "save": {"m2": "id"}},
        {"name": "parametros-comuns", "method": "PUT", "path": C + "/operations/common-properties",
         "body": {"plateMaterialId": "{{steel}}", "weldMaterialId": "{{weldmat}}", "boltAssemblyId": "{{assembly}}"}},
        {"name": "parafusos", "method": "POST", "path": C + "/operations/bolt-grid",
         "body": {"boltAssemblyId": "{{assembly}}", "connectedItems": [{"id": "{{m1}}"}]}},   # CONFIRMAR geometria da grade (dois furos em w)
        {"name": "solda-alma", "method": "POST", "path": C + "/operations/weld",
         "body": {"firstMemberOrPlate": {"id": "{{m1}}"}, "secondMemberOrPlate": {"id": "{{m2}}"},
                  "weld": {"kind": "fillet", "type": "doubleFillet", "size": spec["aw"]}}},
        {"name": "esforco", "method": "POST", "path": C + "/load-effects",
         "body": {"name": "tracao", "isPercentage": False, "active": True,
                  "memberLoadings": [{"memberId": "{{m2}}", "position": "End", "sectionLoad": {"n": load_newtons}}]},
         "save": {"loadEffect": "id"}},
        {"name": "gammaM0", "method": "PUT", "path": P + "/settings",
         "body": {"calculation/Analysis/CodeFactors/EN/GammaM0": spec["gammaM0"]}},   # CONFIRMAR a chave exata com GET /settings
    ]
