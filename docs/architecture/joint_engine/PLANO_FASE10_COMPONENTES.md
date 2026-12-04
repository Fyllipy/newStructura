# Fase 10 — método dos componentes: o que foi conferido, feito e o que falta

Data: 04/12/2026 (revisto na rodada das bases). Estado: componentes de rigidez das **bases** implementados e testados; MEF das bases executado; **portão fechado; nenhuma tipologia nova liberada**.

## Regra de liberação

Sj,ini, curva M–θ, classificação e comparação com o requerido só são liberados para uma tipologia depois de o modelo ser **validado contra referência independente** (exemplo resolvido publicado, com 5 % de tolerância, ou MEF, com 20 %). Sem modelo validado, o requerido continua ⁇. Não há calibração para passar em teste.

A rigidez usa o método da EN 1993-1-8:2005 como **método complementar**; a resistência segue a NBR 8800:2024. A ficha, a aba Classificação e o memorial exportado declaram isso quando há curva M–θ.

## Correção de um diagnóstico anterior (base JRC 2.3.7)

A versão anterior deste plano afirmava que o exemplo 2.3.7 (JRC / F. Wald, base engastada) era inconsistente no Sj,ini. **A afirmação estava errada.** O erro foi meu: na Tabela 6.12 da EN, N é positivo na tração, então a compressão de 500 kN dá e = M/N **negativo** (−220,4 mm); eu havia usado e positivo.

| Conta | Sj,ini (kN·m/rad) | Diferença para o publicado (37 902) |
|---|---|---|
| Tabela 6.12, e = −220,4 mm, com os arredondamentos do autor (kt = 2,4; kc = 15,5) | 37 913 | 0,0 % |
| Tabela 6.12, e = −220,4 mm, sem arredondar | 37 444 | −1,2 % |
| Conta anterior (e positivo, errada) | 21 575 | −43 % |

Os coeficientes publicados (kb = 2,8; kp = 16,0; kt = 2,4; kc = 15,5) e a montagem (z = 252,5 mm; ek = 58,6 mm) também conferem.

O usuário autorizou o exemplo como referência de Sj,ini. O portão exige também três casos MEF dentro de 20 %: o caso com alavanca ficou em +77 % (ver `docs/validacao_bases/LEIAME.md`).

## Cláusulas conferidas no texto da EN 1993-1-8:2005

| Assunto | Onde | Observação |
|---|---|---|
| Montagem geral da rigidez, μ e ψ (2,7 para bases) | 6.3.1, equações 6.27 e 6.28, Tabela 6.8 | |
| Componentes a considerar por tipo de junta | Tabelas 6.9 e 6.10 | |
| k1 a k6, k10, k11, k12, k13, k15, k16 | 6.3.2, Tabela 6.11 | k14 = ∞ (já incluído em k13); soldas, mesa/alma da viga = ∞ (notas da tabela) |
| Largura e comprimento efetivos do T-stub em compressão para a rigidez | Tabela 6.11, nota 1 | c = 1,25 tp |
| Alavanca nos chumbadores | Tabela 6.11, nota de rodapé | ocorre se Lb ≤ 8,8 m³ As / (leff tp³) |
| Várias fileiras tracionadas (keq, zeq); método simplificado | 6.3.3, equações 6.29 a 6.31 | |
| Rigidez de bases | 6.3.4, Tabela 6.12 | kT = série de k15 e k16; kC = k13 |
| Braços zT e zC; T-stubs em compressão | 6.2.8.1 a 6.2.8.3, Tabela 6.7; 6.2.5 | |

Fórmulas usadas no código (símbolos próprios; unidades N e mm):

- concreto comprimido: k13 = Ec √(beff · leff) / (1,275 E);
- placa de base na tração: k15 = α · leff · (tp / m)³, α = 0,85 com alavanca e 0,425 sem;
- chumbadores: k16 = β · As / Lb, β = 1,6 com alavanca e 2,0 sem; Lb = 8 d + graute + placa + arruela + metade da porca;
- montagem: Sj = E z² / [μ (1/k₁ + 1/k₂)] · e/(e + ek), com ek = (z₂k₂ − z₁k₁)/(k₁ + k₂), e = M/N (N positivo na tração) e os índices 1 e 2 para os lados esquerdo e direito; sem força normal o fator e/(e + ek) vale 1.

## Referências independentes disponíveis

| Referência (pasta `normas/`, só leitura) | Cobre | Rigidez? |
|---|---|---|
| JRC 2015, 2.3.7 | base engastada (HE 200 B) | sim, Sj,ini publicado e reproduzido (ver acima) |
| JRC 2015, capítulo 3 | ligação com chapa de extremidade (modelo que já existe) | sim |
| SCI P398, apêndices C, D, E, F | chapa de extremidade, emenda com talas, base, viga–pilar soldada | **não**: só resistência |
| EN 1993-1-8 | — | não traz exemplo resolvido |

Não há, nessas fontes, exemplo utilizável de Sj,ini para perfis T (143) nem para emendas com talas (3, 131, 136, 148). O P398 D.1 é uma emenda com talas calculada só à resistência.

## Resultado por família

| Tipos | Resultado | Motivo |
|---|---|---|
| 4, 172, 173 (bases) | **não validou, continua ⁇** | JRC 2.3.7: −1,2 %; MEF: (a) −16,9 %, (b) com alavanca **+77,4 %**, (c) +4,7 %. Ancoragem continua ⊘ |
| 143 (perfis T) | **não validou, continua ⁇** (só Mj,Rd) | sem exemplo publicado; MEF independente exige parafuso sólido com contato no furo (`docs/validacao_bases/PROTOCOLO_MEF_PARAFUSADAS.md`) |
| 3, 131, 136, 148 (emendas) | **não validou, continua ⁇** | idem; dependem de k11/k12 |
| 0, 1, 101–116, 152 (cisalhamento) | **não validou, continua ⁇** | a EN 1993-1-8 6.3 não dá montagem de rigidez rotacional para essas ligações; sem exemplo publicado; mesma dependência de k11/k12 |
| 161–167 (mistas) | **não validou, continua ⁇** | a NBR 8800:2024 Anexo O (O.2 e O.3.1) dá a rigidez em forma fechada, mas não há exemplo resolvido; a EN 1994-1-1 não está na pasta; um MEF teria de receber a própria lei dos conectores e da armadura |
| 5, 181–186 (tubulares) | **não validou, continua ⁇** | CIDECT DG1 traz só gráficos de rigidez para nós T circulares e declara não haver fórmulas para os demais; a tese sobre nós retangulares monta matrizes por MEF para treliças específicas, sem expressão geral |
| 132–134, 137 (emendas à tração) | **sem requisito** | o requisito do projeto é rotacional; nada usa a rigidez axial |

Contagem do seletor: 6 tipologias com resposta mecânica completa (7, 135, 144–147), 1 só Mj,Rd (143), 51 sem modelo — **inalterada**. Golden de resistência e momento–rotação: inalterados pela Fase 10.

## Para retomar

1. Bases: referência independente para o caso com alavanca, ou decisão do responsável técnico de liberar só o domínio sem alavanca. Depois: campos de entrada (graute, porca, arruela, Ec), 4 chumbadores apenas (Tabela 6.6), Mj,Rd pela Tabela 6.7 (ainda sem validação própria: no JRC 2.3.7 a conta publicada difere da Tabela 6.7), critério de classificação de base (5.2.2.5(2)) e passagem de N e M à resposta mecânica.
2. Parafusadas ao cisalhamento: ensaio publicado de ligação por talas e MEF com parafuso sólido.
3. Mistas: um exemplo resolvido do Anexo O ou a EN 1994-1-1 com exemplo.
4. Q2 (ligações flexíveis) continua aberta.

## Fora desta rodada (registro)

Treliça (121–125), gusset (2), pino (191, 192), formado a frio (6) e capacidade de rotação.
