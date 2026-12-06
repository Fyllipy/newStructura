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

## Bases (4, 172, 173): Mj,Rd com tração nos chumbadores (rodada K)

**Passou a ser calculado** (método complementar da EN 1993-1-8:2005, 6.2.6.9, 6.2.6.11-12, 6.2.8, Tabela 6.7; a NBR 8800:2024 não traz o método dos componentes e suas verificações da base não mudaram): o Mj,Rd e as resistências FT,Rd (T-stub tracionado) e FC,Rd (concreto sob a mesa), por combinação, na ficha e no memorial. Não altera o veredito da NBR; a base não fica ✔ enquanto a ancoragem pelo cone de concreto for ⊘ LIMITE DO MÉTODO.

**Domínio liberado (restrito pelo portão K1):** 4 chumbadores, 2 por fileira tracionada (nb = 1); esforço axial de compressão ou nulo; lado esquerdo tracionado e direito comprimido; concreto a no máximo 55 % de FC,Rd no estado resistente.

**Continua ⊘ (LIMITE DO MÉTODO, com o motivo):** 3 ou mais chumbadores por fileira (a EN fixa nb só para fileiras de 2); mais de uma fileira por lado (6, 8 chumbadores); tração axial (sem evidência); ambos os lados comprimidos ou tracionados; concreto acima de 55 % de FC,Rd (o PBE do manual Gerdau fica 26 % a 96 % abaixo da EN em N = 492 a 737 kN). Dado ausente (chumbadores por fileira, graute, porca, comprimento embutido): FALTA INFORMAR. **Sj,ini e curva M–θ com tração seguem desligados.**

### Limite empírico de 55 % de FC,Rd (L3, achado pendente de decisão)
O limite de 55 % de FC,Rd das bases com tração é **empírico**: foi fixado abaixo do último ponto que concorda com o Manual Gerdau PBE no perfil W250x73 (tabela da p. 266, N = 369 kN, 57 %, +3 %). Em outros 5 perfis do mesmo manual (p. 243, 254, 257, 263, 264), **12 dos 19 pontos dentro do domínio ficam acima do Mdmax do manual (até +59 %)**; o limite de tração do manual não está impresso e o inferido no W250x73 não se repete. Ver `docs/validacao_mcalclig/REFERENCIAS_PUBLICADAS.md`, seção L3. A ficha e o memorial ainda não trazem esta declaração (aguarda a decisão do dono sobre restringir ou desligar o domínio).

### Famílias que continuam ⊘ (rodada M)
- **Emendas com talas (3, 131, 136, 148):** sem exemplo resolvido nem ensaio reproduzível de Sj,ini na pasta (Yılmaz mede a rigidez do sistema; Yan trata emenda de pilar SHS). Continua ⊘.
- **Tubulares circulares T/Y (186) e demais (181–185):** sem fórmula de rigidez validada nem exemplo resolvido (Ajwad: ramal em chapa, não aplicável; Garifullin: RHS, o método dos componentes superestima 1,1 a 2,1×). Continua ⊘.
- **Mistas (161–167):** Anexo O implementado, mas sem reprodução de ensaio; a força axial no painel e a laje *slim-floor* não são cobertas pelo Anexo O. Continua ⊘ ao usuário.
