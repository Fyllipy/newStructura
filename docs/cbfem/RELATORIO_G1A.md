# CBFEM — relatório do portão G1a (08/12/2026)

Escopo: casca elastoplástica (D1), benchmarks elásticos, patch tests, retorno de tensão, tangentes e custo. Nada foi ligado à `mefs.dll`, à interface ou a flag de liberação.

## O que foi feito

| Arquivo | Conteúdo |
|---|---|
| `Femdll/src/cbfem/plane_stress_j2.*` | von Mises em estado plano, encruamento isotrópico linear, retorno implícito projetado e tangente consistente |
| `Femdll/src/cbfem/shell_ep.*` | Q4 com modos incompatíveis como variáveis internas (condensação consistente), Mindlin, cisalhamento MITC4 e rotação no plano elásticos, Gauss–Lobatto com 3, 5, 7 ou 9 pontos; grava as duas medidas de deformação da D6 |
| `Femdll/tests/cbfem_tests.cpp` | verificação abaixo; `--custo` mede o elemento; um nome de grupo roda só aquele grupo |
| `Femdll/CMakeLists.txt` | `cbfem_core` (estática) e `cbfem_tests`, acrescentados ao fim |

Rodar (depois de `tools/preparar_worktree.ps1`): `cmake --build build-dev/_solvers/src/Femdll/build --config Release --target cbfem_tests` e executar `build/bin/Release/cbfem_tests.exe`. Leva cerca de 6 minutos, 5 deles na placa com furo de malha fina.

Hipóteses do elemento: pequenos deslocamentos; sem flambagem; cisalhamento transversal elástico (não entra no escoamento).

## Resultados

58 verificações aprovadas, 0 falhas.

| Verificação | Obtido | Critério |
|---|---|---|
| Retorno subincrementado × integração explícita independente (erro / fy) | 1,5e-4 | 2e-3 |
| Tangente do material × diferenças finitas | 1,2e-9 | 1e-5 |
| Tangente condensada do elemento × diferenças finitas | 1,1e-11 | 1e-5 |
| Rigidez elástica × `fem_core` (4 formas, 3 espessuras, 4 camadas) | 3,8e-16 | 1e-8 |
| Patch de membrana e de flexão, elástico e em escoamento, malha distorcida | ≤ 1e-14 | 1e-8 / 1e-6 |
| Primeira plastificação fora do plano (Wel·fy), 3 a 9 camadas | exato | – |
| Flexão pura no plano: Wel·fy e Z·fy, 4 a 16 elementos na altura | ≤ 0,82 % | 2 % |
| Balanço no plano, seção livre para contrair, malha fina (Z·fy / L) | +1,96 % | 2 % |
| Placa com furo: concentração de tensão (Howland) | 0,29 % | 3 % |
| Placa com furo: carga limite (seção líquida × fy) | +2,8 % | 3 % |
| Placas de Mindlin apoiada e engastada (Timoshenko) | 0,02 % e 0,33 % | 2 % |

"Casos de `fem_tests` com o elemento novo" foi atendido pela igualdade da rigidez elemento a elemento, e não repetindo cada modelo.

O erro de **um passo** do retorno, em carregamento com mudança de direção, é de 29 % de fy com incremento de 3 deformações de escoamento, 12 % com 1 e 0,4 % com 0,1. O motor não linear (G1b) precisa limitar o incremento.

## Pontos que dependem do dono

### 1. Número de camadas (D1): 5 não atende 2 % na flexão plástica fora do plano

| Camadas de Lobatto | Momento de colapso / (Z·fy) | Custo plástico por avaliação | Histórico por elemento |
|---|---|---|---|
| 3 | 0,667 | 27 µs | 384 B |
| **5 (D1)** | **0,913** | 32 µs | 640 B |
| 7 | 0,960 | 37 µs | 896 B |
| 9 | 0,977 | 42 µs | 1152 B |

O valor medido é exatamente o da integral numérica de ∫\|z\| dz: é limitação da quadratura, não da malha. É conservador. Atinge diretamente chapa em flexão (T-stub, chapa de extremidade). Nem 9 camadas chega a 2 %.

Opções: (a) manter 5, que é o que o livro CBFEM descreve, e declarar o viés; (b) 9 camadas, −2,3 %; (c) trocar a regra de integração, por exemplo ponto médio composto com número par de camadas, que integra ∫\|z\| exatamente e erra um pouco a rigidez elástica. A (c) **não foi implementada nem medida**.

Recomendação: medir a (c) antes de decidir, no começo do G1b.

### 2. Balanço: qual apoio vale como referência

Com engaste total a carga fica **6,5 % acima** de Z·fy / L na malha fina (1,139 → 1,087 → 1,065), porque o engaste impede a contração lateral, que a teoria de viga permite. O critério de 2 % foi aplicado ao caso com a seção livre para contrair (1,074 → 1,041 → 1,020). **Essa escolha é minha**; o caso engastado fica só registrado.

A convergência com a malha é lenta nos dois: com 4 elementos na altura o excesso é de 7 a 14 %, **contra a segurança**.

### 3. Placa com furo: margem pequena

2,8 % contra critério de 3 %, acima da seção líquida (não conservador). Na malha grossa são 4,4 %.

## Defeito conhecido, aberto: iteração local não converge com plasticidade perfeita

Na placa com furo de malha fina, **1 958 210 de cerca de 3,4 milhões** de avaliações de elemento (58 %) não convergiram na iteração dos modos incompatíveis em 25 tentativas (média de 15). Na malha grossa foram 16 076. Nos demais casos, nenhuma.

- Os resultados não são afetados: um passo global só é aceito com todos os elementos convergidos.
- O custo é alto: 62 passos divididos e 265 s de montagem.
- Tentei busca em linha com tangente regularizada: ficou **muito mais lenta** (parei com mais de 19 minutos contra 5) e foi desfeita. A causa não está diagnosticada.

Tem de ser resolvido no G1b, junto com o motor não linear: um modelo de ligação real passa por esse regime.

## Custo

| Item | Medida |
|---|---|
| Avaliação elástica (5 camadas) | 18 µs, igual à rigidez do `fem_core` (18 µs) |
| Avaliação plástica (5 camadas, 4 iterações locais) | 32 µs |
| Balanço, 1536 elementos, 60 passos, 3 camadas | montagem 18 s, solução linear 6 s |
| Placa com furo, 896 elementos, 80 passos | montagem 265 s, solução linear 32 s (efeito do defeito acima) |

Montagem em um único núcleo. Solução linear com `SimplicialLDLT` (D5), com o solver de teste, que não é o motor do G1b.

## Próximo portão

G1b (motor não linear, contato nó-nó, parafuso) **não foi iniciado**.
