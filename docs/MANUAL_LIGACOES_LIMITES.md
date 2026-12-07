# Módulo de ligações — o que é verificado e onde estão os limites

Texto para o engenheiro que usa o módulo. Descreve só o que o programa faz hoje. Onde o programa **não** faz algo, está dito. A conferência final e a responsabilidade técnica são do projetista.

## 1. O que o módulo verifica

Para cada ligação cadastrada em um nó, o módulo calcula, com os esforços das combinações da análise:

- **Resistência** pela NBR 8800:2024: parafusos (6.3), furação e distâncias (6.3.9 a 6.3.12), soldas (6.2), chapas e cantoneiras (6.5), forças localizadas na mesa e na alma (5.7), painel de alma do pilar (5.7.7.1), efeito de alavanca na chapa de extremidade (6.3.5.4), bases de pilar (6.7).
- **Resposta mecânica** (rigidez e curva M–θ) pelo método dos componentes da EN 1993-1-8:2005, usado como método **complementar**; a resistência segue a NBR 8800.
- **Comportamento requerido do nó** (rígido, semirrígido, rotulado) comparado com o da ligação, quando há resposta mecânica.

A família e as verificações de cada tipologia estão em `docs/CATALOGO_LIGACOES.md` e em `docs/architecture/joint_engine/AUDITORIA_PRONTIDAO_COMERCIAL.md`.

## 2. Normas por verificação

| Verificação | Norma |
|---|---|
| Parafusos, furação, soldas, chapas, apoio, painel, alavanca da chapa | NBR 8800:2024 (itens citados na ficha de cada verificação) |
| Barras formadas a frio e suas ligações | NBR 14762:2010 |
| Ligações mistas | NBR 8800:2024, Anexo O |
| Ligações tubulares soldadas | CIDECT DG1 (não é norma brasileira) |
| Rigidez, curva M–θ, classificação | EN 1993-1-8:2005 (método complementar) |
| Concreto da base (pressão, Ec) | NBR 8800:2024 6.7; NBR 6118:2023, 21.2.1 e 8.2.8 |
| Gusset: flambagem da chapa | método complementar (AISC); nunca conformidade com a NBR |

## 3. Como ler os estados

| Símbolo | Estado | Significado |
|---|---|---|
| ✔ | atende | resistência atendida e, havendo requerido, atendido |
| ▲ | atenção | a resistência atende, mas o comportamento requerido não é atendido |
| ✖ | reprova | alguma verificação reprovou |
| ⊘ | não verificável | falta dado ou o caso está fora do domínio do método; o motivo aparece na ficha. Não é aprovação |
| ○ | não calculada | ainda não foi calculada (por exemplo, sem esforços) |
| ⟳ | desatualizada | uma entrada mudou depois do cálculo; recalcule |
| ⁇ | indeterminado | ver 4 |

## 4. O que significa "⁇ indeterminado"

O programa **não consegue afirmar** nem que atende nem que não atende, e por isso não mostra número. Acontece, por exemplo, quando a tipologia não tem modelo de rigidez (o requerido fica ⁇), quando falta um dado que o programa se recusa a presumir, ou quando o caso sai do domínio em que o método foi validado. O ⁇ nunca deve ser lido como "aprovado". A ficha informa a causa.

## 5. Limites declarados

1. **Alavanca da mesa do pilar:** só com **1 fileira** tracionada (escolha do programa). Com 2 fileiras a soma por largura tributária da NBR diverge do T-stub da EN.
2. **Reforço de alma do pilar:** as dimensões são **indicativas** (5.7.7.2); não há dimensionamento. Aparece em magenta, "NÃO FABRICAR", e não sai no IFC, nos arquivos .nc1 nem no plano de corte.
3. **Ancoragem dos chumbadores no concreto:** **não verificada**.
4. **Bases (4, 172, 173):** só a rigidez inicial Sj,ini e **somente no domínio sem tração nos chumbadores**, em todas as combinações. Com tração, ⁇. Não há curva M–θ nem Mj,Rd de base. O método é simplificado (EN 1993-1-8, 6.3.4): neste domínio a rigidez calculada fica cerca de 22 % a 25 % abaixo da do MEF, de modo que o requerido pode ser comparado de forma conservadora ou não conservadora dentro dessa faixa. Ec vem do fck pela NBR 6118:2023, 8.2.8 (Ecs), com o agregado que o usuário declara, ou é informado diretamente; sem isso, ⁇. A classificação (EN 5.2.2.5(2)) só sai com comprimento e inércia do pilar vindos do modelo e contraventamento declarado no nó; "não declarado" mostra só o Sj,ini.
5. **S690:** sem validação contra o MEF.
6. **Mesa do pilar:** sem validação contra o MEF.
7. **Tubulares:** critério do CIDECT, não da NBR. Sem diagonal no modelo, ⊘.
8. **Gusset:** flambagem da chapa por método complementar.
9. **Capacidade de rotação (EN 6.4):** não é verificada em nenhuma tipologia.
10. **Rigidez:** há tipologias sem modelo de rigidez; nelas o requerido fica ⁇.
11. **Detalhamento:** as cotas e os desenhos da ficha são auxiliares, em parte esquemáticos; recortes, folgas, enchimentos, soldas de enrijecedores e demais itens de fabricação devem ser conferidos pelo projetista.

## 6. Arquivos antigos

Ligações salvas antes dos campos novos de base (agregado e Ec) mantêm o veredito de resistência; só a rigidez da base fica ⁇ até o agregado (ou Ec) ser informado.

## Bases (4, 172, 173): Mj,Rd com tração nos chumbadores — NÃO LIBERADO (decisão do dono, rodada N1)

**O usuário vê ⊘ LIMITE DO MÉTODO em todo o domínio com tração.** Motivo: no Manual Gerdau PBE (NBR 8800:2008), **12 de 19 pontos de 5 perfis ficam contra a segurança** (Mj,Rd da EN acima do Mdmax do manual, até +58,8 %). O limite anterior de 55 % de FC,Rd era empírico (um só perfil, W250x73) e não se sustentou; **não foi substituído por outro recorte** (seria calibrar a 5 perfis de uma única fonte).

| Perfil (página) | Pontos contra a segurança | Maior desvio |
|---|---|---|
| W200x59 (254) | N = 76 e 0 | +58,8 % |
| W200x100 (257) | N = 475 | +15,5 % |
| W250x44,8 (264) | N = 169, 113, 56, 0 | +16,8 % |
| W250x38,5 (263) | N = 146, 97, 49, 0 | +16,4 % |
| W150x37,1 (243) | N = 128 | +15,2 % |

O código (`baseMomentResistanceTensionCompression`, `BaseResistanceService::components/atAxial`), os dados e os testes permanecem; só deixa de chegar ao usuário, por um único ponto de controle: `BaseResistanceService::releasedToUser` (padrão `false`). Sj,ini e a curva M–θ com tração seguem desligados; Sj,ini sem tração, a resistência à compressão e as demais saídas da base não mudam.

**Critério de religação (proposta, decisão do dono):** nenhum ponto contra a segurança acima de +5 % em pelo menos 5 perfis do PBE e pelo menos 3 casos independentes do manual Gerdau dentro do domínio.

### Famílias que continuam ⊘ (rodada M)
- **Emendas com talas (3, 131, 136, 148):** sem exemplo resolvido nem ensaio reproduzível de Sj,ini na pasta (Yılmaz mede a rigidez do sistema; Yan trata emenda de pilar SHS). Continua ⊘.
- **Tubulares circulares T/Y (186) e demais (181–185):** sem fórmula de rigidez validada nem exemplo resolvido (Ajwad: ramal em chapa, não aplicável; Garifullin: RHS, o método dos componentes superestima 1,1 a 2,1×). Continua ⊘.
- **Mistas (161–167):** Anexo O implementado, mas sem reprodução de ensaio; a força axial no painel e a laje *slim-floor* não são cobertas pelo Anexo O. Continua ⊘ ao usuário.

**Causa (N2):** nos 12 pontos contra a segurança o T-stub da EN é governado pelos chumbadores (modo 3); o manual limita a tração por uma flexão da placa não impressa (empiricamente Td ≤ 4 (t²/6)(1,25 fy/1,1), 105 de 105 pontos reproduzidos). Nada no texto da EN ou da NBR 8800:2024 demonstra erro do produto; a liberação segue desligada. Ver `REFERENCIAS_PUBLICADAS.md`, seção N2.

## Rodada R — o que seria preciso (⊘ definitivo até haver fonte nova)

- **Mistas 161–167:** valores de kr impressos (não em figura) e/ou ensaios com axial no painel; cobertura de *slim-floor*.
- **Emendas com talas (3, 131, 136, 148):** exemplo resolvido de Sj,ini (k11/k12) ou ensaio de emenda sob momento.
- **Sj,ini do 143:** rigidez do T-stub do fabricante; o CBFEM 5.1 mostra CM 4,13 vezes o CBFEM (484 727 contra 117 240 kN/m).
- **Rigidez de tubulares:** fórmula de rigidez com exemplo resolvido (EN 1993-1-8:2024 ou CIDECT).
- **Rigidez de ligações simples:** montagem rotacional não dada pela EN 6.3; ensaios.
- **Bases com tração:** geometria impressa dos chumbadores em exemplos do CBFEM 8.2/10.3 e texto da EN 1992-4 para o cone de concreto.
- **Categoria no programa:** tipologias sem modelo mecânico validado mostram só a verificação de resistência (NBR 8800:2024) e a linha "Modelo mecânico (rigidez e curva M–θ): não disponível para esta ligação".
