# Protocolo MEF para ligações parafusadas (143 e emendas 3, 131, 136, 148)

Data: 04/12/2026. **Estado: protocolo escrito; a prova do método NÃO foi executada; nada foi implementado nem liberado.**

## Por que não há referência publicada

Procurado em `normas/` (EN 1993-1-8, SCI P398, JRC 2015, CIDECT, AISC DG 29, NBR 8800) e em `livros/` (Bellei; Projeto de Aço): não há exemplo resolvido de rigidez rotacional para perfis T nem para emendas com talas. O SCI P398 D.1 calcula só a resistência da emenda.

## Por que o MEF simples não serve aqui

Nessas tipologias a flexibilidade passa por parafusos em cisalhamento (folga, escorregamento, pressão de contato) — os componentes k11 e k12. Um MEF com o parafuso representado por mola precisaria da própria rigidez k11/k12 como dado de entrada: a "referência" repetiria o modelo que pretende conferir.

## Protocolo para uma referência independente

- Geometria: barras com comprimento de pelo menos 3 alturas além do último parafuso; talas e T com furos reais.
- Parafusos sólidos (haste, cabeça e porca), folga de furo nominal, protensão conforme a montagem declarada (ou nenhuma).
- Contato em todas as interfaces, com atrito μ registrado; contato haste–furo.
- Malha: pelo menos 24 elementos no contorno de cada furo e 3 na espessura; estudo de convergência com variação < 5 %.
- Rotação: diferença entre as seções das barras a uma altura h de cada lado da ligação, descontada a flexão elástica do trecho.
- Rigidez: secante até 2/3 do momento resistente.
- Aceitação do método: reproduzir o Sj,ini já validado da chapa de extremidade (tipo 7; JRC capítulo 3) dentro de 20 %, **e**, para o cisalhamento de parafusos, um ensaio ou exemplo publicado de ligação por talas.
- Aceitação de cada tipologia: 3 casos distintos com |erro| ≤ 20 % em Sj,ini.

## Esforço

Estimativa: mais de uma semana de trabalho humano (malhas com furos, convergência do contato haste–furo, e ainda obter o ensaio de referência para talas). Pela regra de parada da rodada, a frente foi interrompida aqui.
