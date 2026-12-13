# CBFEM — protocolo de comparação com o IDEA StatiCa (pré-registrado)

> **Adendo 16 (12/12/2026) substitui o aviso abaixo sobre a licença.** O dono **tem** licença do IDEA StatiCa; ela **não cobre a API**. O IDEA é executado **só à mão, pelo dono**. Nenhum executável, endpoint `/api/` ou assembly do IDEA é chamado; `idea_client.py`, `idea_execucao.py` e `rodar_todos.py` saem ao serem carregados. Entradas: IOM XML gerado por `tools/validacao_idea/iom_gerar.py` (ver `IDEA_IMPORT_LOG.md`). No repositório entram só as nossas entradas e as tabelas numéricas que o dono entregar.

> **A1 (IDEA StatiCa): CANCELADO por tempo indeterminado — SEM LICENÇA (decisão do dono, Adendo 8).** Nenhuma execução nem consulta ao IDEA. As ferramentas em `tools/validacao_idea/` ficam sem uso. A validação passa a ser pelo cálculo manual: ver `CASOS_REFERENCIA.md`.

**Registrado em 09/12/2026, antes de qualquer resultado do IDEA ter sido lido.** O hash do commit que contém este arquivo prova a precedência. Mudanças posteriores só por decisão do dono e com nova data.

## 1. Distinção que governa tudo

| Categoria | Regra |
|---|---|
| **ENTRADAS**: geometria, aços, parafusos, soldas, apoios, esforços, γ | **idênticas** nos dois programas, tiradas de `CASOS_IDEA.md`; dado não impresso no livro é premissa declarada nos dois lados |
| **PARÂMETROS DE MODELAGEM**: medida de deformação e seu comprimento, limite de deformação, regra de malha, integração na espessura | os **pré-registrados abaixo**; **nunca** ajustados para casar com o IDEA, com o livro ou com o mecanismo analítico |

As configurações do IDEA lidas pela API (malha, limite de deformação, modelos de material e de parafuso) servem para **alinhar entradas e documentar diferenças**. Se diferirem das nossas, a diferença é registrada e **nada nosso muda**. Os parâmetros de modelagem do IDEA ficam nos valores padrão; só mudam as entradas (material, γM0 pela chave documentada, esforços).

> **Mudança por decisão do dono em 12/12/2026 (Adendo 15).** A linha "PARÂMETROS DE MODELAGEM" da tabela acima e o "sem nenhum parâmetro livre" abaixo deixam de valer para os parâmetros de modelagem: eles podem ser alinhados ao comportamento do IDEA StatiCa e comparados com ele. Entradas continuam idênticas. Alvos: os resultados do IDEA impressos no livro (`CASOS_IDEA.md`); para a base de pilar não há número do IDEA. Onde a NBR 8800 cobre, o padrão é o da NBR (`DECISOES_DO_DONO.md`). Cada valor alinhado está em `PROVENIENCIA_PARAMETROS.md`.

## 2. Parâmetros pré-registrados (sem nenhum parâmetro livre)

**Medidas de deformação** (critério: 5 % de deformação plástica equivalente, o mesmo limite do G1c):

| Id | Definição | Comprimento |
|---|---|---|
| (a) | pico por ponto de Gauss | nenhum |
| (b) | média ponderada por área, na mesma camada, num raio R de cada ponto, **sem tratamento de singulares** | R = t/2, t = espessura da chapa |
| (c) | média no elemento e através da espessura | nenhum |

**Integração na espessura:** Lobatto 5 (padrão provisório), Lobatto 9 e Simpson 5, por parâmetro. As três são rodadas em todos os casos; a escolha é do dono.

**Malha:** regra provisória de até 4 mm na mesa; para dependência de malha também 2 e 8 mm (e 1,5 mm no estudo lento).

## 3. O que se compara

Para cada caso do `CASOS_IDEA.md` rodado:

1. **Resistência**: menor carga em que algum item do IDEA chega a 100 % (deformação plástica ÷ limite, parafuso, solda), obtida por bracketing da carga aplicada até 0,5 % de precisão; do nosso lado, o fator de carga no limite da medida escolhida.
2. Força em cada parafuso, na carga de comparação (a menor das duas resistências, por caso).
3. Campos: tensão equivalente e deformação plástica em pontos homólogos (nós do IDEA interpolados na nossa malha), na mesma carga.
4. Deslocamento da garra na mesma carga.

Só o item 1 entra na regra de escolha; 2 a 4 são informados.

## 4. Regra de escolha da medida (do dono)

Razão do caso: `r = resistência nossa ÷ resistência do IDEA`.

- **Elegível** a medida cujo `r`, em **todos** os casos rodados, satisfaz `0,80 ≤ r ≤ 1,05` (sem viés contra a segurança maior que 5 % e dentro de 20 % do IDEA);
- entre as elegíveis, vence a de **menor dependência de malha**, medida como o maior `|R(8 mm) ÷ R(2 mm) − 1|` entre os casos;
- se **nenhuma** for elegível, informa-se a tabela e **não se escolhe**;
- o relatório informa o resultado de cada medida (a, b, c) e de cada integração (Lobatto 5, Lobatto 9, Simpson 5) **sem escolher**; a escolha final é do dono.

A norma do IDEA é a EN (o IDEA não tem NBR). Nosso lado roda no modo **comparação** (EN): γM0 = 1,0, γM2 = 1,25 e as leis de parafuso e solda da EN. A comparação é com a EN e é declarada assim; ela não valida a NBR.

## 5. Procedimento e limites

- Serviço REST local do IDEA 26.1 (somente `localhost`), documentação pública apenas; nenhum binário, projeto de exemplo ou arquivo da instalação é aberto ou inspecionado;
- todos os arquivos do IDEA (projetos, relatórios, JSON, malhas, a especificação baixada do serviço) ficam em `D:\Validacao_IDEA\`, **fora do repositório**;
- os scripts ficam em `tools/validacao_idea/`, só para teste, fora do produto e do instalador;
- só **tabelas derivadas** (caso, razão, erro) podem ser versionadas, e só **depois** que o dono liberar a licença do IDEA; nenhum resultado do IDEA sai do ambiente interno;
- caso o IDEA não consiga representar um caso com as mesmas entradas, o caso é registrado como **não comparável**, com o motivo, e sai da regra.
