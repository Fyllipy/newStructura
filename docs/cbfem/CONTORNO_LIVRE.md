# CBFEM — chapas de contorno livre (Adendo 11, A1)

**Estado:** estudo. Nada implementado, nada instalado. Exigência do dono: polígono qualquer com furos e recortes em arco, como no IDEA.

## O que já existe

`meshPlate` (`Femdll/src/cbfem/plate_mesh.h`) gera só quadriláteros: chapa retangular, grade estruturada, anel mapeado em cada furo circular e **recortes retangulares** alinhados aos eixos (células dentro do recorte não geram elemento). Limites atuais: recorte só em chapa não soldada pela borda, e sem furo cujo bloco encoste no recorte. O resto é recusado com LIMITE DO MÉTODO, sem malha aproximada.

Exigências de qualquer solução: só Q4 (o núcleo não tem triângulo); linhas de nós forçadas em soldas e apoios; anel em volta de cada furo (o parafuso e o contato usam esses nós); resultado repetível (a impressão digital do selo depende disso); erro declarado quando a qualidade não atinge o mínimo.

## Caminhos

| Caminho | Como | Cobre | Qualidade | Riscos | Tamanho |
|---|---|---|---|---|---|
| A. Recortes sobre a grade atual | o polígono ortogonal vira retângulo envolvente menos recortes | contornos ortogonais (L, U, entalhes, janelas), furos circulares e retangulares | a mesma de hoje | recorte estreito força células ruins; furo junto de canto reentrante | pequeno: conversão, validação e bordas novas para apoio, carga e solda |
| B. Decomposição em blocos quadriláteros com mapeamento | cortar o polígono em quadriláteros e mapear a grade em cada um | arestas retas inclinadas (gusset chanfrado, enrijecedor triangular truncado) | boa se os ângulos ficam entre 45° e 135° | a decomposição automática é o problema difícil; compatibilizar divisões entre blocos | médio |
| C. Triangular e subdividir | triangulação restrita com Delaunay (biblioteca), recombinação gulosa própria e subdivisão no ponto médio (triângulo → 3 Q4, quadrilátero → 4) | qualquer polígono com furos; arcos como poligonais | só Q4 garantido; qualidade irregular, exige suavização | dobra a densidade; malha não estruturada muda o pico de deformação e invalida a comparação com os casos atuais | médio a grande |
| D. Avanço de frente (paving) próprio | quadriláteros do contorno para dentro | qualquer contorno | a melhor | o mais complexo; robustez em frentes que colidem | grande |

Recomendação: **A, depois B, e C só para o que B não cobrir.** A e B não trazem dependência e mantêm a malha estruturada, que é a calibrada nos casos de referência.

## Bibliotecas candidatas

Licença conferida por busca em 12/12/2026; o texto do `LICENSE` de cada uma deve ser lido antes de adotar.

| Biblioteca | Serve para | Licença | Situação |
|---|---|---|---|
| [CDT](https://github.com/artem-ogre/CDT) | Delaunay restrito (caminho C) | MPL-2.0 | **permitida**; só cabeçalhos, sem dependências. Preferida |
| [poly2tri](https://doc.qt.io/qt-6/qtpositioning-attribution-poly2tri.html) | Delaunay restrito | BSD-3 | permitida; menos robusta com pontos colineares (de memória) |
| [Netgen](https://docu.ngsolve.org/latest/netgen_tutorials/define_2d_geometries.html) | quad-dominante | LGPL (DLL) | permitida, mas a saída é **mista** (triângulos sobram); grande |
| [QuadriFlow](https://stanford.edu/~jingweih/papers/quadriflow/) | requadrangulação de superfície | MIT, com Boost e partes LGPL do Eigen | não serve: não respeita furo e linha de solda exatos |
| [Instant Meshes](https://github.com/wjakob/instant-meshes) | idem | texto próprio, não é BSD-3 padrão (não confirmado) | não usar sem ler a licença |
| [Gmsh](https://gmsh.info/) | quads diretos | GPL 2+ | **proibida** |
| [Triangle](https://www.cs.cmu.edu/~quake/triangle.html) | triangulação | não livre para uso comercial | **proibida** |
| [CGAL](https://www.cgal.org/license.html) (pacotes de triangulação, em geral GPL) | triangulação | GPL ou comercial | **proibida** sem licença comercial |
| Clipper2 | operações booleanas de polígono | Boost (de memória) | fora da lista: exigiria decisão do dono |

## Primeiro marco (M1)

**Polígono ortogonal com furos circulares e janelas retangulares**, caminho A.

- Entrada: `outline` opcional na chapa (lista de vértices; arestas só em u ou em v). Ausente = retângulo, sem mudar nada dos arquivos atuais.
- Conversão para os recortes que já existem; vértices do polígono viram linhas forçadas da grade.
- Recusas declaradas: aresta inclinada, polígono que se cruza, furo fora do contorno ou com o bloco sobre a borda reentrante, faixa mais estreita que um elemento.
- Testes: área da malha igual à do polígono; malha conforme; polígono retangular gera a mesma malha de hoje, nó a nó; barra em L com solução fechada de tração; furo junto de reentrância recusado.
- Selo: sempre INDICATIVO (sem caso de referência).

**M2** = arestas inclinadas (caminho B), o que o gusset real precisa. **M3** = arcos. M1 não atende "como o IDEA": atende só a parte ortogonal.

## Riscos gerais

1. Canto reentrante vivo concentra deformação sem limite ao refinar; a medida não local (média em raio t/2) atenua, e o efeito na resistência não foi medido.
2. Nenhum caso de referência cobre contorno livre; validar exige solução fechada ou ensaio publicado.
3. Malha não estruturada (C) precisa de estudo de convergência próprio antes de qualquer selo.
