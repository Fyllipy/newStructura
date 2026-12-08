# Roteiro de tela — ligações agrupadas por método

Os testes rodam fora da tela (offscreen, sem as fontes do Windows). **Não foi visto em tela real:** quebra e corte dos títulos longos, altura do painel de descrição com o texto novo, e o resumo do gerenciador em 1366×768.

## Seletor de tipologia ("Nova ligação…")
1. Há dois cabeçalhos, nesta ordem: "Modelo mecânico completo (resistência, rigidez e curva M–θ)" e "Formulação analítica da NBR (resistência)". **Não** há "Análise numérica (CBFEM)".
2. A tabela tem duas colunas: Tipologia e Resistência. Nenhum selo "completa", "só resistência" ou "só Sj,ini".
3. O primeiro grupo tem 9 tipologias: chapa de extremidade, as demais completas (135, 144 a 147) e as três bases (4, 172, 173).
4. Selecione a placa de base: o painel da direita mostra "Atenção: rigidez inicial apenas (sem tração)…" logo abaixo da descrição.
5. Selecione a chapa de extremidade: "Entrega: … curva M–θ e classificação."
6. Selecione a chapa de cisalhamento: "Entrega: verificação de resistência … Não entrega rigidez, curva M–θ nem classificação." Com requisito rígido no par, o aviso amarelo continua aparecendo.
7. Busca e "Aplicáveis a todos os pares" continuam funcionando; grupo sem item some.
8. Em janela estreita, confira se os títulos dos grupos aparecem inteiros.

## Gerenciador
1. Abre com "Agrupar por: método"; os outros agrupamentos continuam no combo.
2. Linhas da formulação analítica: "Resposta mecânica" e "Ao requerido" **vazias**. Linhas do modelo mecânico: preenchidas. Propostas: "—".
3. Resumo à direita: texto "Entrega: …" (ou o aviso das bases) acima de "Estado".
4. Seta anterior/próxima da ficha percorre as ligações na ordem em que a tabela as mostra.
5. "Exportar quadro": as duas colunas vazias nas linhas analíticas.
6. Linhas de grupo em 1366 px: o título cabe inteiro (pode ocupar duas linhas), a linha não fica alta e a coluna ID não alarga depois de "Verificar todas".

## Não mudou (conferir de passagem)
Ficha (abas de rigidez e classificação ocultas fora do primeiro grupo), divisão ficha/3D, bloco "Premissas adotadas", memorial e relatório.

## Pontos para sua decisão
- O grupo 2 se chama "Formulação analítica da NBR", mas inclui tipologias verificadas por outras referências (perfis formados a frio: NBR 14762; tubulares: NBR 16239 e CIDECT, conforme o caso; a descrição da tubular legada cita CIDECT DG1). Manter o título ou ajustar?
- Nas bases, a resistência com tração nos chumbadores continua não liberada; o texto novo do painel não trata disso (a ficha continua mostrando o LIMITE DO MÉTODO).
