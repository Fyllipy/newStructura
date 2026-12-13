# CBFEM — plano de validação (proposta do M0)

> **Adendo 16 (12/12/2026) substitui o aviso abaixo sobre a licença.** O dono **tem** licença do IDEA StatiCa; ela **não cobre a API**. O IDEA é executado **só à mão, pelo dono**. Nenhum executável, endpoint `/api/` ou assembly do IDEA é chamado; `idea_client.py`, `idea_execucao.py` e `rodar_todos.py` saem ao serem carregados. Entradas: IOM XML gerado por `tools/validacao_idea/iom_gerar.py` (ver `IDEA_IMPORT_LOG.md`). No repositório entram só as nossas entradas e as tabelas numéricas que o dono entregar.

> **A1 (IDEA StatiCa): CANCELADO por tempo indeterminado — SEM LICENÇA (decisão do dono, Adendo 8).** Nenhuma execução nem consulta ao IDEA. As ferramentas em `tools/validacao_idea/` ficam sem uso. A validação passa a ser pelo cálculo manual: ver `CASOS_REFERENCIA.md`.

Regras: a NBR prevalece; o livro e o IDEA StatiCa são réguas de comparação, nunca fonte de calibração; dado não impresso não é inferido.

## 1. Benchmarks do M1 (antes de qualquer ligação)

| Benchmark | Referência | Tolerância proposta |
|---|---|---|
| Patch test de membrana e de flexão, elástico e com escoamento uniforme | exata | 1e-8 relativo |
| Casos atuais de `fem_tests` repetidos com o elemento novo em regime elástico | o próprio `fem_core` | 1e-8 relativo |
| Placa com furo em tração: fator de concentração e carga-limite | Kirsch/Howland; seção líquida × fy | 3 % |
| Balanço: primeira plastificação e colapso plástico | Wel·fy e Z·fy | 2 % |
| Placa de Mindlin apoiada e engastada | Timoshenko | 2 % |
| Viga sobre apoio só-compressão com descolamento | solução analítica | 2 % |
| Parafuso isolado: tração, cisalhamento, interação, protensão | diagrama adotado (D8) | 0,5 % |
| T-stub elementar nos três modos | mecanismo plástico (limite analítico) | relatar; sem meta de ajuste |

Mais o retorno de tensão contra solução de referência por subincrementos e a tangente consistente contra diferenças finitas.

### Notas do G1a (decisões do dono)

- **Balanço:** a referência é a seção livre para contrair; o caso engastado (+6,5 % sobre Z·fy/L) é diferença teórica conhecida, não erro de malha.
- **Placa com furo:** a carga limite da seção líquida é referência **aproximada**; +2,8 % foi aceito sem calibração.
- Nenhuma tolerância foi relaxada.

### Regra de malha — PENDENTE DE DECISÃO DO DONO (parada obrigatória)

- Exigência desde já: todo caso informa o tamanho de elemento e traz teste de convergência com pelo menos três refinamentos.
- Medido no T-stub (G1c): a resistência **cai** quando a malha é refinada; malha grossa erra contra a segurança. Contra a malha de 2 mm: 3 mm +3,6 %; 4 mm +6,5 a +7,5 %; 6 mm +10 a +11 %; 8 mm +11 a +13 %; 16 mm +15 a +22 %.
- Não há convergência até 2 mm. Causa provável (não demonstrada): a resistência é definida pelo **pico** de 5 % de deformação plástica, que se concentra à medida que a malha afina. Por isso "refinar até convergir" não serve como regra.
- Proposta (não adotada): elemento de no máximo 4 mm na mesa do T-stub avaliado (b = 100 mm), declarando o viés medido; antes de generalizar, estudar medida de deformação menos dependente da malha. Dono da pendência: o dono decide a regra; o estudo é meu, 2 a 3 dias.

## 2. Casos do livro CBFEM

"Reproduzível" = todos os dados que alteram o resultado estão impressos, salvo os listados, que seriam premissas declaradas.

| Caso | Situação | O que não está impresso |
|---|---|---|
| 5.1 T-stub (Tab. 5.1.1 e 5.1.3, 26 amostras; exemplo 5.1.8) | **reproduzível com ressalvas** | altura da alma; diâmetro do furo; dimensões da arruela; γ usados no capítulo; metal da solda |
| 5.2 emendas (Tab. 5.2.1; exemplo 5.2.4) | **indicativo** | posição transversal dos furos; comprimento das chapas; folga entre as chapas ligadas; furo. No bloco "Splice thickness" falta a espessura da chapa ligada (já registrado no `MAPA_LIBERACAO.md`) |
| 10.2 viga–pilar parafusada (rigidez e resistência) | **reproduzível com ressalvas** (cotas dos parafusos nas figuras) | comprimentos das barras do modelo; furo; γ; metal da solda |
| 10.1 viga–pilar soldada | **reproduzível com ressalvas** | comprimento das barras (há só "offset s = 150 mm"); γ; metal da solda |
| 4.3 solda em chapa de cisalhamento | não reproduzível | eletrodo não impresso (já registrado) |
| 5.5 atrito | não verificável pela NBR | protensão de 8.8 não está na Tabela 19 (já registrado) |
| 5.6 | fora do M2 | padrão irregular (o modelo genérico representaria; o catálogo não) |
| 8.2 bases | não reproduzível | cotas dos chumbadores (já registrado) |
| 4.1, 4.2, 4.4, 4.5, 5.3, 5.4, 5.7, 6, 7, 9, 11 a 13 | **não avaliados nesta rodada** | — |

Decisão do dono (D13): no 5.1, cada premissa não impressa (altura da alma, diâmetro do furo, arruela, γ, metal da solda) é variada num estudo de sensibilidade; se alguma mudar o resultado em mais de 5 %, o caso fica **INDICATIVO**. As ressalvas dos casos 10.x ainda não têm aceite: ficam indicativos. Observação: em 5.1 o texto extraído da Tabela 5.1.1 sai desalinhado; os nomes das amostras e os valores devem ser transcritos olhando a página, com conferência dupla.

## 3. Critério do G2

Pelo menos 3 casos independentes dentro do domínio, desvio de até 20 %, nenhum contra a segurança acima de 20 %, mesmo γ. Proposta de leitura de "independente": fontes ou geometrias que não sejam variação de um só parâmetro; 26 amostras paramétricas do 5.1 contam como **uma** fonte. Confirmar.

Comparação em dois modos, sem misturar: `comparacao` (γ e fórmulas EN, como a referência) para medir o modelo numérico; `produto` (NBR) para mostrar o que o usuário veria.

Estudo de malha obrigatório por template: três refinamentos, variação do resultado relatada.

## 4. IDEA StatiCa (quando você instalar)

Antes de tudo: **ler a licença** quanto a comparação, publicação e armazenamento de resultados. Arquivos e resultados ficam em pasta local fora do versionamento; ao git vão só tabelas numéricas, e só se a licença permitir.

Acesso previsto (não verificado, o programa não está instalado): serviço local `IdeaStatiCa.ConnectionRestApi.exe` e o pacote Python `ideastatica-connection-api`.

### Matriz proposta

| Tipologia | Parâmetros variados | Casos |
|---|---|---|
| T-stub em tração | tf (10, 20, 30, 45); M16 e M24; w (110, 200) | 8 a 10 |
| Emenda em cisalhamento | espessura (6, 10, 15); M16 e M24; p e e1 mínimos e folgados | 8 |
| Chapa de cisalhamento viga–pilar | espessura da chapa; 2 e 4 parafusos; V puro e V+N | 6 |
| Viga–pilar com chapa de extremidade (só se houver M3) | espessura da chapa; com e sem enrijecedor | 6 |

Cada caso com malha padrão do IDEA e uma refinada.

### Capacidade por escalonamento
Fator λ sobre o conjunto de esforços: dobrar até reprovar, depois bisseção até intervalo de 1 %, registrando o critério que reprovou (chapa, parafuso, solda). Reprovação por não convergência é registrada à parte e não conta como capacidade.

### Registro
Tabela: caso, λ do IDEA, λ do Structura, razão, componente que governa em cada um, γ, versões. Nenhum parâmetro do Structura é alterado em resposta a essa tabela.
