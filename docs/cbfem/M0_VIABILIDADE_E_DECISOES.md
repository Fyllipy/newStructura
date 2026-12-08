# CBFEM — M0: viabilidade, decisões para o dono, estimativas e riscos

Marco M0 (sem código de produto). Prevalece o prompt do módulo com os adendos 1 (núcleo em `Femdll/`, saída pela `mefs.dll`, `cbfem_host`) e 2 (modelo genérico, `IMesher`, campos binários, visualizador, segunda etapa).
Documentos irmãos: [ARQUITETURA.md](ARQUITETURA.md) e [PLANO_VALIDACAO.md](PLANO_VALIDACAO.md).

> **Portão G0 respondido.** As decisões estão em [DECISOES_DO_DONO.md](DECISOES_DO_DONO.md) e prevalecem sobre as recomendações abaixo.

## 1. Parecer

**Viável**, com o núcleo atual aproveitado só em parte. O que existe (casca Q4 elástica, ties por penalidade, mola só-compressão, `SimplicialLDLT`, e, no `Structuradll`, as ideias do motor incremental e das leis por grau de liberdade) cobre a base linear. Falta tudo o que define o método: plasticidade na casca, contato, parafuso, solda, malha de chapas com furos, critério e pós-processamento. O risco principal não é a formulação, é a **convergência robusta** de contato + plasticidade + parafusos e o **desempenho** com solver de uma thread.

## 2. O que foi lido e o que não foi

| Fonte | Lido | Não lido |
|---|---|---|
| Livro CBFEM (Wald et al.) | sumário; 3.1 a 3.7, 3.11 a 3.13; 5.1; 5.2; 10.1; 10.2 (com as figuras de 5.1, 5.2 e 10.2) | 3.8 a 3.10, 3.14, 3.15; caps. 4, 6 a 9, 11 a 13 e 5.3 a 5.7 |
| NBR 8800:2024 | 4.9 (Tabela 3, γ), início de 4.10, 6.1.1; busca textual por "elementos finitos", "deformação plástica", "análise numérica" | leitura integral; Seção 6 além de 6.1.1.1 a 6.1.1.3 |
| JRC 2015, CIDECT DG1, EN 1993-1-8 | **não lidos nesta rodada** (só o que `docs/validacao_mcalclig/` já registra) | tudo |
| EN 1993-1-5 | **não está em `normas/`**; o valor de 5 % vem citado pelo livro | Anexo C |
| `docs/validacao_mcalclig/` | trechos sobre o livro CBFEM em `MAPA_LIBERACAO.md` e `REFERENCIAS_PUBLICADAS.md` (busca) | o restante |
| `docs/architecture/joint_engine/` | **não lido nesta rodada** (só a lista de arquivos) | tudo |
| `Femdll/` | `shell_q4` (h, cpp), `fem_types.h`, `fem_model.h`, `fem_interface.h`, `fem_model.cpp` (primeiras 400 linhas), gate em `fem_api.cpp`, `CMakeLists.txt`, índice de `fem_tests.cpp` | corpo dos testes; resto do `fem_model.cpp` |
| `Structuradll/` | `nonlinear_engine.h`, `links.h`, enumeração de slots em `solver_security.h` | implementações e testes |
| Cliente | `ShellSolverBridge.cpp` (carga), `dll_cipher.h`, `license_client.h`, `server/app/modules.py`, `build_solvers.bat` | servidor além disso |

Observação de procedência: os nomes dos PDFs do livro CBFEM e do P398 em `normas/` indicam origem não licenciada, e o livro traz marca d'água de terceiro. Para um produto comercial, recomendo adquirir exemplares próprios. Nada deles é versionado.

## 3. Achados no código que mudam o plano

1. **Gate recusa cliente antigo.** `_z8m2p` devolve erro se `slotCount < Mefs_SlotCount`. Se o total subir, um Structura anterior não carrega a `mefs.dll` nova. Proposta aditiva: manter `Mefs_SlotCount = 24` intacto, criar `Mefs_ExtendedSlotCount` depois dele e selar os slots novos só quando o chamador pedir o total estendido.
2. **Uma única chave de release** decifra `rds.enc` e `mefs.enc`. Todo licenciado a recebe, então a chave sozinha **não separa** o CBFEM como produto à parte. É preciso um direito por licença (decisão D9).
3. **A Demonstrativa recebe `mefs.enc`** (`build_solvers.bat`). Com o CBFEM dentro da `mefs.dll`, o código de verificação iria para a Demo, contra a regra "demo sem código de dimensionamento" (decisão D10).
4. **Todo build do alvo `fem_dll` roda `protect_pe.py`** e copia a DLL para a raiz (`Femdll/CMakeLists.txt`). Durante o M1, compilar só `cbfem_core` e seus testes não dispara isso; para testar o gate em desenvolvimento é preciso uma opção de CMake que desligue a proteção, com o padrão atual preservado (decisão D11).
5. A casca condensa os modos incompatíveis **de forma linear**, dentro de `shellStiffness`. Com plasticidade eles viram variável interna por elemento: `cbfem_core` precisa de elemento próprio (cópia adaptada), sem mudar a API existente.
6. A NBR 8800:2024, 6.1.1.3, exige equilíbrio, resistência de cada componente e capacidade de deformação; **não localizei nela** critério numérico (deformação limite) nem regra de dimensionamento por elementos finitos para ligações.

## 4. Decisões para o dono

Esforço em dias de trabalho com revisão sua; são estimativas, não medidas.

### D1. Elemento de casca para plasticidade
| Alternativa | Custo | Observação |
|---|---|---|
| **A. Q4 atual (membrana incompatível + MITC4), com os modos tratados como variável interna e condensação consistente; 5 pontos de Lobatto na espessura; retorno em estado plano (von Mises)** — recomendada | 8 a 10 | Reaproveita o que já passa em patch test; mesmo esquema de integração descrito no livro (3.2.1) |
| B. Membrana com rotação de furação (tipo Ibrahimbegovic, a do livro) | 12 a 18 | Mais código novo e nova validação |
| C. Integração reduzida com controle de ampulheta | 8 a 12 | Mais rápido, mas o parâmetro de ampulheta vira ajuste |

Em todas: cisalhamento transversal elástico, penalidade de rotação no plano mantida elástica, pequenos deslocamentos no M1 (não linearidade geométrica só por decisão posterior).

### D2. Malha
**Recomendado:** `IMesher` com implementação paramétrica própria (chapas retangulares com furos, malha mapeada, O-grid nos furos, refino em soldas), sem dependência. Gerador geral só na segunda etapa. Custo do paramétrico: 8 a 12 dias.

| Biblioteca candidata (só para o gerador geral) | Licença | Situação |
|---|---|---|
| CDT (artem-ogre) | MPL-2.0 | permitida; triângulos (exigiria recombinação em quadriláteros própria) |
| poly2tri | BSD-3 | permitida; triângulos |
| Netgen / OpenCASCADE | LGPL-2.1 (OCCT com exceção) | permitida com ligação dinâmica; pesada; malha triangular em superfícies |
| earcut.hpp | ISC | **fora da lista**; precisa de aprovação |
| Clipper2 (recorte de polígonos) | BSL-1.0 | **fora da lista**; precisa de aprovação |
| Gmsh | GPL | **proibida** |
| Triangle | uso não comercial | **proibida** |

As licenças acima são de conhecimento prévio; conferir o arquivo de licença da versão exata antes de adotar.

### D3. Contato
**Recomendado:** nó-nó em malha coincidente, penalidade, sem atrito no M1; atrito (parafuso protendido) no M2; nó-superfície depois. Consequência: o `IMesher` precisa impor linhas de malha comuns nas regiões sobrepostas de duas chapas. Alternativa nó-superfície já no M1: +8 a 12 dias e mais risco de convergência.

### D4. Solda
**Recomendado:** elemento de interface elastoplástico entre as bordas (garganta, posição e orientação), com verificação de tensão pela NBR (metal da solda e metal-base) — corresponde ao modelo do livro, 3.4.2. Alternativa: união rígida (MPC) e verificação só por forças resultantes: -5 dias, mas picos de tensão nas pontas governam e não há redistribuição.

### D5. Solver linear
**Recomendado:** `Eigen::SimplicialLDLT` (MPL-2.0, já no repositório) atrás de uma interface; medir no M1 antes de trocar.

| Alternativa | Licença | Observação |
|---|---|---|
| CHOLMOD | parte simplicial LGPL; **módulo supernodal é GPL** | o ganho de desempenho está justamente no supernodal |
| Intel oneMKL PARDISO | Intel Simplified Software License | **fora da lista**; precisa de aprovação |
| MUMPS | CeCILL-C | **fora da lista**; precisa de aprovação |

Só o paralelismo de montagem e de retorno de tensão (por elemento, `std::thread`) não depende de biblioteca.

### D6. Critério de falha
**PROVISÓRIO** e marcado como tal em toda saída: 5 % (EN 1993-1-5, Anexo C, citado pelo livro). Há uma escolha que o número não resolve, a **medida**:

- (a) **deformação plástica equivalente máxima entre as camadas** — recomendada como provisória: é mais restritiva e enxerga a flexão de chapa (T-stub);
- (b) deformação principal de **membrana** (texto do livro, 3.1): menor em chapa fletida, pode não governar.

Proposta: calcular e gravar as duas; (a) decide. A NBR não fornece o valor: a palavra final é sua.

### D7. Fatores γ e relação com γa1 e γa2
Proposta:
- chapas e perfis: material da análise com patamar em `fy/γa1` (1,10 em combinações normais), módulo E sem redução;
- parafusos: resistências da NBR com `γa2` (1,35); soldas: coeficientes da NBR para metal da solda;
- **estados-limite de ruptura que a análise com patamar não captura** (esmagamento e rasgamento no furo, seção líquida, colapso por rasgamento, punção): verificação analítica da NBR com `fu/γa2`, usando as forças que o modelo calculou;
- γ explícitos na entrada (combinações especiais e excepcionais usam a Tabela 3).

Atenção: a NBR é menos restritiva que a EN no esmagamento do furo (já registrado no `MAPA_LIBERACAO.md`); a comparação com o livro e com o IDEA precisa ser feita também com os γ e fórmulas deles, em modo de comparação separado do modo de produto.

### D8. Parâmetros de deformabilidade dos parafusos
O livro (3.5 e 3.6) dá rigidez, ramo plástico, capacidade de deformação (com coeficientes por classe baseados na ISO 898) e a interação tração-cisalhamento. Para classes e protensão que a NBR trata de forma diferente (a Tabela 19 não dá protensão de 8.8): resultado **⊘**, sem inferir. Decidir: adotar o diagrama do livro como parâmetro de literatura (recomendado, declarado na saída) ou aguardar outra fonte.

### D9. Licença do módulo
**Recomendado:** o servidor entrega um token assinado (Ed25519, como o de licença) com os módulos liberados; a própria `mefs.dll` verifica a assinatura antes de selar os slots do CBFEM. Exige mudança no servidor (módulo `analise_numerica`) e a definição do nível (A com Keystone ou B só com licença online). Alternativa mais simples: o cliente checa o direito — burlável, não recomendada. Custo: 5 a 8 dias, mais a publicação do servidor.

### D10. Demonstrativa
(a) **Compilar a `mefs.dll` da Demo sem `cbfem_core`** (opção de CMake, duas variantes cifradas) — recomendada, mantém a regra atual; (b) aceitar o código na Demo, bloqueado por licença.

### D11. Proteção em build de desenvolvimento
Criar opção `STRUCTURA_FEM_PROTECT` (padrão ligado, comportamento atual) para os builds de desenvolvimento do `Femdll` não rodarem `protect_pe.py`. Altera um CMake existente, por isso pede sua aprovação.

### D12. Empacotamento (adendo 1)
| | **Hospedeiro externo `cbfem_host` (recomendado)** | Dentro do processo |
|---|---|---|
| Falta de memória ou queda | derruba só o hospedeiro | derruba o Structura e o modelo não salvo |
| Cancelamento | encerrar o processo, imediato | cooperativo; uma fatoração longa não responde |
| Interface | nunca congela | depende de thread correta; a memória é compartilhada |
| Limite de memória | Job Object do Windows | inviável de impor |
| Custo | 6 a 8 dias (contrato, credenciais, empacotamento) | 3 a 4 dias |
| Risco novo | entrega da credencial ao filho; antivírus sobre executável novo | nenhum |

### D13. Primeira família do M2
**Recomendado: T-stub em tração** (livro 5.1): exercita chapa em flexão plástica, contato, alavanca, parafuso à tração e solda, com 26 amostras publicadas com três métodos. Em seguida, emenda em cisalhamento (5.2), que exercita esmagamento e cisalhamento do parafuso. A chapa de cisalhamento em viga fica depois: precisa de malha de perfil e há menos dado impresso.

**Decidido no G0:** o grupo 3 **não** é exclusivo. A análise numérica é um bloco complementar na ficha e a tipologia continua no grupo 2 (a 143 não sai dele). O grupo 3 fica reservado a ligações que só existam numericamente (segunda etapa).

### D14. Formato dos campos
**Recomendado:** VTU (XML do VTK, bloco binário anexado) por passo de carga, com índice `.pvd` e versão de esquema em `FieldData`: o visualizador abre com o VTK já usado, sem conversor. Formato próprio: +4 a 6 dias sem ganho identificado.

### D15. Persistência do modelo genérico
Aprovar ou não a gravação (o esquema está em [ARQUITETURA.md](ARQUITETURA.md), seção 7). Nada foi implementado.

## 5. Estimativa por marco

| Marco | Conteúdo | Dias (faixa) |
|---|---|---|
| M1 | `cbfem_core`: casca elastoplástica (8–10), motor não linear (4–6), contato nó-nó (4–6), parafuso (5–7), solda (4–6), benchmarks e relatório (5–7) | 30 a 42 |
| M2 | modelo genérico e `IMesher` paramétrico (10–15), `cbfem_host`, contrato, gate e licença (10–14), critério e extração (4–6), bloco na ficha (4–6), validação (6–10) | 34 a 51 |
| M2b | visualizador: extrusão e componentes (4–6), campos, legenda e passos (4–6), probe e tabelas (3–5), exportação e memorial (2–3), testes offscreen (3–5) | 16 a 25 |
| M3+ | por família adicional | 8 a 15 cada |
| M3+ | `Sj,ini` e curva M–φ (livro 3.11 e 3.12) | 8 a 12 |
| Segunda etapa | editor de ligações livres (30–50), gerador geral de malha (20–35), contato automático robusto (10–20), persistência e migração (6–10) | 66 a 115 |

## 6. Riscos

| Risco | Efeito | Mitigação |
|---|---|---|
| Não convergência (contato que abre e fecha + plasticidade) | resultado ausente em casos reais | controle de deslocamento e redução de passo; falha vira ⊘ explícito, nunca último passo como resultado |
| Desempenho com uma thread (viga–pilar: da ordem de 10⁵ graus de liberdade, estimativa não medida) | minutos por ligação | medir no M1; paralelizar montagem; decidir D5 com números |
| Dependência de malha | resistência muda com o refino | estudo de convergência obrigatório por template (o livro 3.2.2 faz isso) |
| Dados não impressos no livro | menos casos válidos para o critério de 3 independentes | ver PLANO_VALIDACAO; marcar INDICATIVO |
| IDEA indisponível ou licença que proíba comparar/guardar | G2 sem segunda régua | verificar o contrato antes; versionar só tabelas numéricas, se permitido |
| Dois agentes alterando `solver_security.h`, CMake de testes e interface de ligações | conflitos na integração | mudanças pequenas e aditivas; rebase no fim de cada marco, com sua autorização |
| `cbfem_host` precisar da chave de release | credencial em outro processo | pipe anônimo herdado; nunca argumento, variável de ambiente ou arquivo |
| Responsabilidade técnica de um resultado numérico | uso fora do domínio | família desligada por padrão, domínio declarado por template, ⊘ fora dele |

## Portão G0

Respondido: ver [DECISOES_DO_DONO.md](DECISOES_DO_DONO.md). Texto original do pedido:

Não avanço para o M1 sem suas respostas, no mínimo, para D1 a D7, D10, D11, D12 e D13.
