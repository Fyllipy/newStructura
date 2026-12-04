# Fase 10 — método dos componentes: o que foi conferido, feito e o que falta

Data: 04/12/2026. Estado: componentes de rigidez das **bases** implementados e testados; **nenhuma tipologia nova liberada**.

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

**Decisão pendente do usuário:** a instrução desta rodada mandava usar do exemplo só os coeficientes isolados, apoiada no diagnóstico errado. Por isso o portão das bases **continua fechado**; falta autorizar (ou não) o exemplo como referência de Sj,ini.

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

| Tipo | Resultado |
|---|---|
| 4, 172, 173 | componentes e montagem implementados (`src/design/JointComponents.*`) e testados contra o JRC 2.3.7 (erro 1,2 % sem arredondar). **Portão fechado** até a decisão acima; ancoragem continua ⊘ |
| 143 | **não validado**: sem exemplo de rigidez; a Tabela 6.11 traz k6 para cantoneira de mesa, não um coeficiente declarado para o T. Continua só Mj,Rd, requerido ⁇ |
| 3, 131, 136, 148 | **não validado**: sem exemplo de rigidez rotacional para emenda com talas; k11/k12 conferidos no texto, não implementados. Continua ⁇ |

Seletor de tipologias: contagem de "resposta mecânica completa" inalterada (6). Golden de resistência: inalterado pela Fase 10.

## Para ligar as bases (depois da autorização)

A integração em `JointComponentService` / `JointTopologyAdapter::mechanicalCapability` precisa de dados que a ligação de base **não tem hoje** nos campos, e que não devem ser presumidos:

1. espessura do graute (entra em Lb);
2. alturas da porca e da arruela do chumbador (ou regra declarada para estimá-las);
3. módulo do concreto Ec (a partir de fck pela NBR 6118 ou valor informado);
4. confirmação do comprimento efetivo leff e do braço m dos chumbadores para os arranjos de 4 e 6 chumbadores e para a base com enrijecedor (172), que a Tabela 6.6 não cobre diretamente.

Um bloco novo de golden para Sj,ini das bases só será gravado com autorização.

## O que falta para as demais famílias

1. Exemplo publicado com Sj,ini para o T (143) e para emenda com talas, **ou** autorização para validar por MEF (Mecway/CalculiX), com o modelo provado antes contra um caso publicado ou ensaio.
2. k6 (se o T for tratado como cantoneira de mesa — decisão de engenharia), k11 e k12.
3. Q2 (ligações flexíveis) continua aberta.

## Fora desta onda (só registro)

Mistas (Anexo O da NBR 8800 / EN 1994), tubulares, gusset, treliça, pino, cisalhamento flexível e capacidade de rotação.
