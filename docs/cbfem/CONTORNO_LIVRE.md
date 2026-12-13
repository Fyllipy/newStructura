# CBFEM — chapas de contorno livre (Adendo 11, A1)

**Estado:** M1 implementado (contorno ortogonal, caminho A). M2 e M3: estudo. Nada instalado. Exigência do dono: polígono qualquer com furos e recortes em arco, como no IDEA.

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

**Feito (13/12/2026):** campo `outline` (lista de pares [u, v]); convertido em `plateCutouts`; recusas e testes do grupo `contorno`; DXF e prévia seguem o contorno. Vermelho 16 falhas, verde 0. **Não feito:** o teste da barra em L com solução fechada de tração (a equivalência testada é nó a nó com o recorte, que já tem teste de resposta); condições de apoio ou carga nas bordas reentrantes (só as quatro bordas da envolvente).

**M2** = arestas inclinadas (caminho B), o que o gusset real precisa. **M3** = arcos. M1 não atende "como o IDEA": atende só a parte ortogonal.

## O que falta para M2 (arestas inclinadas) e M3 (arcos) — Adendo 17, 4b

| Falta | M2 | M3 |
|---|---|---|
| Entrada: vértices com aresta inclinada (hoje recusada) | aceitar no `outline` e validar polígono simples | segmentos com raio ou centro |
| Malha: decompor o polígono em blocos quadriláteros e mapear a grade em cada um, com divisões compatíveis nas arestas comuns | **é o trabalho principal** | idem, com arestas curvas no mapeamento |
| Qualidade: medir ângulo e razão de aspecto de cada elemento e recusar abaixo do mínimo | sim | sim |
| Furos: bloco em anel dentro de um bloco mapeado, sem tocar aresta inclinada | sim | sim |
| Apoio, carga e solda em aresta que não é U0, U1, V0 ou V1 (hoje só as quatro bordas) | identificar aresta pelo índice no contorno | idem |
| Contato e parafuso entre chapas: já usam os nós do furo; o contato por interpolação já aceita malha não coincidente | conferir | conferir |
| Saídas: DXF, prévia 2D, desenho do módulo e VTU | contorno já é seguido em M1; rever com aresta inclinada | arcos no DXF |
| Selo: impressão digital inclui o contorno; casos de referência para chapa inclinada (gusset) | criar antes de qualquer veredito | idem |

## Riscos gerais

1. Canto reentrante vivo concentra deformação sem limite ao refinar; a medida não local (média em raio t/2) atenua, e o efeito na resistência não foi medido.
2. Nenhum caso de referência cobre contorno livre; validar exige solução fechada ou ensaio publicado.
3. Malha não estruturada (C) precisa de estudo de convergência próprio antes de qualquer selo.

## Elemento triangular de casca (Adendo 14, S4: só estudo, nada implementado)

**Para que serve.** Um triângulo permitiria usar direto uma triangulação restrita (CDT, MPL-2.0) em chapas de contorno qualquer, sem subdividir em quadriláteros.

**Candidatos** (referências citadas de memória, a conferir antes de implementar):

| Parte | Opção | Fonte |
|---|---|---|
| Cisalhamento transversal | DSG3 (deslocamentos de cisalhamento discretos) | Bletzinger, Bischoff e Ramm, Computers & Structures 75 (2000) 321-334 |
| Cisalhamento transversal | MITC3 (interpolação assumida) | Lee e Bathe, Computers & Structures 82 (2004) 945-962; MITC3+: Lee, Lee e Bathe, Computers & Structures 138 (2014) 12-23 |
| Membrana | triângulo com giro de perfuração (tipo Allman) | Allman, Computers & Structures 19 (1984) 1-8 |
| Membrana | formulação ANDES/OPT | Felippa, Computer Methods in Applied Mechanics and Engineering 192 (2003) 2125-2168 |

**Recomendação.** MITC3+ no cisalhamento e OPT na membrana. O DSG3 é mais simples, mas o resultado depende da ordem dos nós do triângulo. A membrana de deformação constante (CST) não serve: é rígida demais em flexão no plano, que é o caso das almas e das chapas de gusset.

**Custo.** Elemento novo com integração na espessura e J2 em tensão plana (o mesmo material da casca atual), rigidez geométrica para a flambagem, malha, VTU e interpolação para o acoplamento. É o item mais caro do contorno livre.

**Riscos.** Membrana rígida em malha grossa; a regra de malha e o domínio do selo foram calibrados com Q4 e teriam de ser medidos de novo; mistura Q4/T3 na mesma chapa exige compatibilidade na aresta comum.

**Plano de teste.** Patch test de membrana e flexão em malha distorcida; travamento com L/t de 10 a 1000; placa com furo; os casos de `CASOS_REFERENCIA.md` com T3 contra Q4.

**Alternativa sem elemento novo.** Subdividir cada triângulo da CDT em três quadriláteros. Funciona com a casca atual, ao custo de mais nós e de elementos de forma pior.

A decisão de implementar é do dono.
