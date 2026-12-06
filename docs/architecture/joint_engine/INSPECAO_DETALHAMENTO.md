# Inspeção do detalhamento para fabricação (IM-20)

Data da inspeção: 04/12/2026 (HEAD d15f057). **Correções feitas depois, na mesma data: ver "Estado das correções".** As seções "Críticas", "Altas" e "Menores" descrevem o que foi achado na inspeção.

## Estado das correções

| # | Estado | O que passou a valer | Commit |
|---|---|---|---|
| C1 | corrigido (tipos 1 e 152) | aba do apoio com 3 furos e parafusos 2 × linhas | a207952 |
| C2 | corrigido (tipos 1 e 152) | um parafuso por fileira na alma; sem furo repetido na lista, no PDF e no `.nc1` | b85e21c |
| C3 | corrigido | 2 cordões de comprimento H | 31e4996 |
| C4 | corrigido (7, 135, 147) | por mesa: 1 cordão bf e 2 de (bf − tw)/2; alma: 2 de d − 2tf | b9d924f |
| C5 | corrigido | penetração total em lista própria (marca P), fora dos filetes | 1ae369d |
| A2 | corrigido | nota quebrada em linhas; perna com uma casa quando fracionária | b22a5fe |
| A3 | corrigido | cada chamada diz a perna do cordão cortado ou "penetração total" | f393d37 |
| C6 | corrigido, com ressalva | o reforço de alma é peça; sem as dimensões do pilar, a folha avisa | ee8efb6 |
| A5 | corrigido (1, 152, 7) | tabela "apoio": a e b a partir do eixo da viga. Tipos 0 e 147 fora do nó são soldados ao apoio | e87b50f |
| A1 | corrigido | vista "Peças da ligação" oferecida (desmarcada por padrão) | 1c3dcdf |
| M1 | corrigido | Ø = `%%c`, ° = `%%d`, ± = `%%p`; travessão, η e outros transliterados | 044826d |
| M4 | corrigido | sem análise: "não calculado" | a165892 |
| A4, A6, M2, M3, M5, M6, M7 | **não corrigidos** | fora do pedido desta rodada | — |

Contagens fixadas por `src/tests/TestDetailing.cpp` (tipos 0, 1, 152, 7 e 147). O golden `numerics.txt` não mudou.

**Ressalvas das correções:**

- **Vista 3D (atualizado):** passou a mostrar os parafusos do apoio da cantoneira dupla (1, 152), o filete nas duas faces da chapa de cisalhamento (0) e o reforço de alma do tipo 7. No golden mudaram só as linhas `solidos` dos tipos 0, 1 e 152. **Continuam como antes na vista 3D:** os cordões de solda dos tipos 7, 135 e 147 (corrigi-los muda os sólidos desses tipos) e os desenhos reaproveitados pelas ligações mistas 161–165 (`ConnectionSolids::buildUncorrected`).
- **C6 — as dimensões do reforço NÃO servem para fabricação.** O programa não tem campos para elas: peça e lista do memorial usam uma chapa de (d − 2tf) × bf do pilar (`EndPlateConnection.cpp`, lista de peças). Conferência contra a NBR 8800:2024, 5.7.7.2:
  - **altura:** a chapa deve cobrir todo o comprimento do painel de alma **e mais pelo menos 150 mm além de cada seção de aplicação das forças** (as mesas da viga). Para uma viga de 310 mm isso dá da ordem de 600 mm; o programa usa bf do pilar (146 mm no caso padrão);
  - **lados:** o texto fala em chapas "dos dois lados da alma"; o programa lista e desenha uma só, de um lado;
  - **largura:** d − 2tf ignora a concordância do perfil laminado (a chapa não assenta encostada na alma sem chanfro ou recorte);
  - **solda:** deve ser soldada "adequadamente" nas duas mesas; o programa não define nem lista essa solda.
  Nada disso foi alterado no programa: precisa de decisão e de campos novos.
- **Atualizado (trava de fabricação):** a peça sai marcada "DIMENSÕES INDICATIVAS — NÃO FABRICAR; definir pelo projetista (5.7.7.2)" na lista de peças, na prancha, no memorial, na ficha e no 3D (magenta e legenda). Não gera `.nc1`, não entra no IFC como peça física (teste `ifcNeverCarriesTheIndicativeWebDoubler`) e fica fora do plano de corte. Nos tipos 143–146 não há peça desenhada: sai só o aviso. Arquivos `.nc1` do reforço exportados antes continuam em disco e devem ser apagados.

### Backlog: dimensionar o reforço de alma (5.7.7.2)

- altura: o painel e mais 150 mm além de cada força (campos ou cálculo a partir das mesas da viga);
- número de lados (uma chapa ou duas) e espessura por chapa;
- largura com folga ou chanfro para a concordância do perfil laminado;
- solda nas duas mesas, dimensionada e listada;
- só então retirar a marca "não fabricar", o bloqueio do `.nc1`, do IFC e do plano de corte.
- **A5:** a espessura do apoio no tipo 7 é a mesa informada do pilar. Sem ela, aparece "n.i.".
- **C1:** as duas abas do apoio saem com marcas diferentes (C2 e C3), porque a furação é espelhada; uma chapa plana virada serve às duas.

**Visto durante as correções, não corrigido:**

- A prancha de detalhe do tipo 147 omitia a tabela de soldas quando ela não cabia na célula, sem aviso. **Atualizado:** a prancha escreve "ATENÇÃO, não coube: …" com as tabelas que ficaram de fora (chapas, parafusos ou soldas) e remete à folha "Peças da ligação". A tabela continua fora desta prancha.
- A vista frontal desenha um símbolo de solda por grupo (perna e comprimento); no 147 são quatro, sobrepostos, com a perna 8 repetida.

## Resumo

**O material de fabricação não deve ir para a oficina como está.** Há peça faltando na lista (parafusos do apoio da cantoneira dupla), furos duplicados no arquivo de CNC, soldas contadas a menos e uma folha de peças que o programa tem mas não oferece.

| Gravidade | Quantidade | Critério |
|---|---|---|
| Crítica | 6 | peça, furo ou solda errada ou ausente no que vai para a fabricação |
| Alta | 6 | informação necessária ausente ou enganosa |
| Menor | 7 | leitura do desenho, formato, aproximação |

## Como foi feito

- Cópia de `docs/architecture/joint_engine/visual/ref_perfis_W.dat` em `build-dev\tmp\fase9\detalhamento\`.
- Executável auxiliar (`build-dev\tmp\fase9\detalhamento\probe\`, fora do repositório) que chama `SheetBuilder`, `sheetToDxf`, `FabricationModel`, `DstvExporter` e `paintSheet`.
- O arquivo só tem ligações dos tipos 0 e 147. Os tipos **1 e 7 foram criados com os padrões do programa** (`interactiveDefaults`) na mesma barra e no mesmo apoio.
- Capturas e saídas: `build-dev\tmp\fase9\detalhamento\saida\tipoN\` (`pranchas.pdf`, `p-1.png` a `p-3.png`, `*.dxf`, `*.nc1`, `pecas.txt`, `valores.txt`).
- A janela de pranchas não foi operada; a escolha de vistas foi reproduzida pelo serviço.

## Críticas

| # | Tipo | Discrepância | Onde |
|---|---|---|---|
| C1 | 1 | **Os parafusos do apoio não existem.** A nota diz "3 parafusos na alma" e "no apoio 2 × 3" (9 no total), mas o modelo só cria os da alma: a aba do apoio (chapa C2) sai sem nenhum furo no PDF, na lista e no `.nc1`. | `ConnectionSolids.cpp:96` (aba do apoio sem `addBolt`) |
| C2 | 1 | **Parafusos e furos da alma duplicados:** o laço dos dois lados cria o mesmo parafuso duas vezes. Lista com 6 parafusos onde há 3; chapa C1 com "6 furos" (3 posições repetidas); `lig11_C1.nc1` manda furar cada posição duas vezes; massa da chapa descontada em dobro. | `ConnectionSolids.cpp:99` |
| C3 | 0 | **Solda contada pela metade:** nota e símbolo dizem filete nos dois lados (2 × 210 mm); a lista diz 1 cordão, 0,21 m. Só um sólido de solda é criado. | `ConnectionSolids.cpp:85` |
| C4 | 7 | **Solda da alma ausente da lista** (a nota pede 6 mm) e a solda das mesas entra como 1 cordão por mesa, com comprimento bf + 2 pernas (181 mm), em vez dos cordões das duas faces. | `ConnectionSolids.cpp:170` |
| C5 | 147 | **Penetração total listada como filete:** com "solda das mesas = penetração total", a tabela de soldas de filete traz um cordão de 6,8 mm (0,7 tf) como se fosse filete. | `ConnectionCatalogVariants.cpp:151-152` |
| C6 | 7, 147 | **Reforço de alma (`doubler`) não vira peça:** não há sólido para ele, então não entra em lista, desenho nem `.nc1`. Conferido no código; os casos inspecionados tinham `doubler = 0`. | `ConnectionSolids.cpp:157-190` |

## Altas

| # | Tipo | Discrepância | Onde |
|---|---|---|---|
| A1 | todos | A folha **"Peças da ligação"** (chapa cotada, furos, parafusos, soldas) existe, mas `availableViews` nunca cria essa vista: o usuário não consegue gerá-la. Foi gerada aqui por chamada direta. | `SheetBuilder.cpp:436` (lista de vistas) e `:1535` (ramo inalcançável) |
| A2 | 147 | Nota **cortada em 77 bytes**: sai "mesas penetração total, ." e a perna do filete da alma (5,5 mm) se perde. O corte é por byte, não por caractere. | `ConnectionDrawing.cpp:1856-1861` |
| A3 | 147 | Todas as chamadas de solda dizem **"Solda filete 6"** (a menor perna da lista, arredondada), inclusive onde a solda é de 8 mm ou de penetração total. | `ConnectionDrawing.cpp:1608` |
| A4 | 7 | A prancha tem **só a vista frontal**: sem corte, sem símbolo de solda, sem diâmetro e classe do parafuso, sem cotas de borda dos furos. Cotas presentes: g, b, H, B. | `ConnectionDrawing.cpp:681` e desenho do tipo 7 |
| A5 | 0, 1, 7, 147 | **Furação do pilar ou viga de apoio** não aparece em lugar nenhum: o apoio é só um sólido de referência. A "furação nos perfis ligados" sai vazia nos tipos 7 e 147. | `ConnectionSolids.cpp:168`; `FabricationDrawing.cpp:338` |
| A6 | 0, 1 | A furação da alma da viga é dada em relação ao canto de uma "placa" arbitrária (374,214 mm de altura): a coordenada b (117,1; 187,1; 257,1) não se mede a partir de nenhuma face do perfil. Também não há `.nc1` do perfil. | `FabricationModel.cpp:239` |

## Menores

| # | Tipo | Discrepância |
|---|---|---|
| M1 | todos (DXF) | "Ø", "—" e "η" viram **"?"** (por exemplo "?22"). Em DXF R12 o diâmetro se escreve `%%c`. `SheetPainter.cpp:112-122` |
| M2 | todos (DXF) | Geometria em **milímetros de papel** (escala 1:4, 1:8...), cotas como linhas e textos soltos, sem entidades `DIMENSION`: serve para imprimir, não para corte. |
| M3 | 0, 1 | Cotas verticais sobrepostas (cadeia 35-70-70-35 contra a cota total 210) e sobre a hachura do apoio; rótulos "ALMA" e "CH." em cima das linhas no corte; o corte A-A não tem marca na vista. |
| M4 | 7, 147 | "APROVEITAMENTO η = 0,00" quando não há esforços de análise: deveria dizer que não foi calculado. `ConnectionDrawing.cpp:220` e `:1853` |
| M5 | 1 | Coluna "Aço" vazia (o aço está em `angleFy`); a cantoneira sai como duas chapas planas separadas, sem indicação de perfil dobrado ou soldado. Nos demais o aço sai como "fy 250 MPa", sem designação. |
| M6 | todos (`.nc1`) | O referencial troca x e y quando a chapa é mais alta que larga (`DstvExporter.cpp:31-33`): isso **espelha** a peça (inócuo em chapa plana com furos passantes, errado se houver marcação ou preparo de face). O cabeçalho não foi conferido contra a especificação DSTV (não está na pasta). |
| M7 | todos | Massa dos parafusos usa arruela maciça de diâmetro 3d, sem o furo: tende a superestimar (`FabricationModel.cpp:177-184`). No símbolo de solda da folha de peças só o primeiro cordão aparece, e no 147 ele cai sobre a cota total. |

## O que conferiu

| Tipo | Conferido |
|---|---|
| 0 | chapa 9,5 × 95 × 210; 3 furos Ø22 (db 20 + 2) em 35/70/70/35 e a 60 da face; 3 parafusos M20 A325; DXF e `.nc1` com as mesmas posições |
| 1 | abas 9,5 × 85 × 210 e posições dos furos da alma (a menos da duplicação C2) |
| 7 | chapa 22,4 × 185 × 460; 4 furos a 40 das mesas, gabarito 99; `.nc1` igual ao modelo de peças |
| 147 | 2 chapas 22,4 × 185 × 530; 6 furos em 35/425/495 e 43/142; 6 parafusos; cotas do desenho (35-390-70-35 e 43-99-43) iguais ao `.nc1` |

## Ordem sugerida de correção

1. C1 e C2 (cantoneira dupla; conferir também o tipo 152, que é um apelido dela e não foi inspecionado aqui).
2. C3, C4, C5 (lista de soldas) e A2, A3 (textos de solda).
3. C6 e A5 (peças e furos do apoio).
4. A1 (oferecer a folha de peças) e A4.
5. Menores.

Cada correção precisa de teste com a contagem esperada de parafusos, furos e cordões por tipologia.
