# Validação contra as formulações do mCalcLIG: análise das divergências

**O que foi feito.** Não há acesso ao programa mCalcLIG. Foram aplicadas, por `calc_mcalclig.py` (fora do produto, sem usar código do Structura), as fórmulas escritas em `docs/MCALCLIG_PLACAS_DE_BASE_E_CHUMBADORES.md` e `docs/MCALCLIG_FORMULACOES_TODAS_LIGACOES.md` aos 90 casos de `CASOS_A_RODAR.csv`; o resultado foi comparado com o do Structura por `TestMcalcligValidation` (modo `STRUCTURA_MCALCLIG_COMPARE`). Saída em `formulas/` (`RELATORIO.md`, `RESULTADOS.csv`, `VERIFICACOES_A_PREENCHER.csv`).

**O que isto NÃO é.** Não é validação contra o mCalcLIG executado: é contra as formulações transcritas do binário, e só onde o documento define todas as variáveis. A validação contra o programa real continua dependendo do preenchimento manual de `VERIFICACOES_A_PREENCHER.csv` (raiz da pasta), que segue em branco (`RELATORIO.md` da raiz: "nenhum caso validado").

**Cobertura.** Das 2056 verificações do Structura, 120 (6 %) têm equivalente calculável: bases 4/172/173 (placa, concreto, chumbador, ancoragem, nervuras) e, nas demais tipologias, só a resistência do parafuso (cisalhamento e tração). O restante (soldas, chapas, rasgamento, alavanca, painel de alma, talas, etc.) **não foi validado**: o material descreve o módulo em resumo, sem a geometria e as variáveis necessárias (por exemplo `R` de laminação, `b'`, `a'`, comprimentos efetivos). Essas linhas contam como "não validado".

Resultado: 120 comparações; **23 conferem, 97 divergem (>5 %)**. Nenhuma divergência indica erro do Structura em relação ao texto da NBR 8800:2024 (abaixo). "Inseguro" nas tabelas significa só "o Structura aceita mais que a fórmula do mCalcLIG"; "conservador", o inverso.

## Hipóteses adotadas (todas nas observações do CSV)
- Geometria da placa de base: a derivada pelo Structura da Tabela 18 (gravada na coluna `observacao` de cada caso): `a` = distância do chumbador à borda, `b` = do chumbador à face externa da mesa, `s` = espaçamento. No módulo 1, os chumbadores a `s/2` do eixo da alma e `n` do caso (o módulo 1 fixa n = 2).
- Bloco de concreto = o do caso (`A2/A1` igual nos dois lados).
- Tensões em MPa com 1 MPa = 10 kgf/cm², como o documento.

## Divergências, por causa, com decisão

| # | Verificação | Dif. | Causa | Cláusula (texto em `normas/`) | Versão que confirma | Decisão proposta |
|---|---|---|---|---|---|---|
| 1 | Cisalhamento do parafuso (48 linhas) | Structura +12,5 % (rosca no plano) | mCalcLIG: 0,40 / 0,50 Ab fub/γa2. Structura: 0,45 / 0,56 | NBR 8800:2024, 6.3.3.2 a) e b) (texto lido: 0,45 e 0,56) | 2024; os 0,40/0,50 são da versão anterior | O texto de 2024 decide: Structura correto, sem alteração |
| 2 | Pressão no concreto, σc,Rd (9) | Structura +70 % | mCalcLIG: 0,70 fck/(1,4·1,4) √(A2/A1). Structura: 0,85 fck/γc √(A2/A1) ≤ 1,7 fck/γc | NBR 8800:2024, 6.6.5 a) (texto lido) | 2024 | Structura correto; o do mCalcLIG é mais conservador. Sem alteração |
| 3 | Espessura mínima da placa tp,min (18) | de −39 % a +49 % (varia com o caso) | Métodos diferentes: Structura segue os casos C1–C3 e T1–T3 de 6.7.2.2 (bloco plástico); mCalcLIG usa teoria elástica com razão modular e tensão admissível 0,75 fy (16/3) e setores logísticos | NBR 8800:2024, 6.7.1.4 e 6.7.2.2 (texto lido) | 2024 | A norma vigente adota o método do Structura. Em 9 casos o mCalcLIG pede placa mais espessa (até 39 %); em 6 o Structura é que pede mais (até 49 %). Anotado, sem alteração |
| 4 | Ancoragem por aderência (18) | Structura até −70 % na razão | mCalcLIG usa só lb = φ fyd/(4 fbd) contra o comprimento embutido. Structura aplica também α (gancho), As,calc/As,ef e lb,min | NBR 6118:2023, 9.4.2.4 e 9.4.2.5 | 2023 (confirmado nesta rodada, ver `RASTREIO_MCALCLIG.md`) | Divergência decidida antes (vale a NBR 6118). Sem alteração |
| 5 | Nervura de base rígida: cisalhamento (3) | Structura +50 % | mCalcLIG usa fv = 1,5 R/(t H) ≤ 0,6 fy/1,10 (pico elástico). Structura: VRd = 0,6 Aw fy/γa1 | NBR 8800:2024, 5.4.3 | 2024 | Structura correto para a resistência; a solicitação difere pela distribuição de pressão (item 3). Sem alteração |
| 6 | Nervura: flexão (3) e solda da nervura (3) | −26 % e −31 % | Distribuição elástica (mCalcLIG) contra bloco uniforme (Structura) e, na solda, critério `min(0,6 fy √2/1,10; 0,6 fw/1,35)` do mCalcLIG sem equivalente no Structura | NBR 8800:2024, 6.2.5 e 6.7.1.4 | 2024 | Consequência da escolha de método do item 3. A solda da nervura é equivalência APROXIMADA; ver abaixo |

**Itens a decidir com o responsável (não foram alterados):**
1. **Solda e flexão das nervuras (T172):** as nervuras não fazem parte do texto de 6.7.2.2 (base "tipo 2" aparece na Figura 21 e em 6.7.1.4, mas os casos C3 e T3 só valem para o tipo 1). Na comparação elástica do mCalcLIG o aproveitamento fica 26 % a 31 % acima do do Structura, e o limite de solda do mCalcLIG (metal-base `0,6 fy √2/1,10` = 192,8 MPa contra 215,6 MPa) é menor. Cabe conferir se o Structura deveria também verificar o metal-base da solda da nervura.
2. **tp,min elástico:** nos 9 casos em que a placa pelo método elástico sai mais espessa (até 39 %), vale decidir se o produto deve exibir esse resultado como informação complementar (não como critério).

## Conferem (23)
- **Chumbador, db,min (9/9):** a fórmula 0,75 Ab fub/1,35 é idêntica nos dois lados (diferença < 1e-8 %).
- **Parafuso tracionado, Ft,Rd (9/9):** idêntica, 0,75 Ab fub/1,35.
- **tp,min (3) e ancoragem (2):** coincidências pontuais dos casos.
