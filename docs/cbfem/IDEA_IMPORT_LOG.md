# CBFEM — importação do IOM no IDEA StatiCa (retorno do dono)

O IDEA é executado só à mão pelo dono (Adendo 16). Arquivo: `tools/validacao_idea/saida/tstub_tf20.xml`, gerado por `python tools/validacao_idea/iom_gerar.py`.

**Como importar:** IDEA StatiCa Checkbot → novo projeto → **Import IOM** → escolher o arquivo → abrir a ligação (botão direito → Open).

**O que conferir ao abrir:** 2 barras chatas 100 × 20 opostas; 2 mesas 300 × 100 × 20 encostadas; 2 parafusos M24 8.8 a 165 mm um do outro; 4 soldas de filete, garganta 10 mm; tração de 100 kN em cada barra. Se a barra vier girada (20 × 100 no lugar de 100 × 20), ou se algo faltar, anotar.

**Pontos não conferidos contra exemplo público:** o conjunto de parafuso (`BoltAssembly`), a seção retangular como barra e a orientação dela, o corte das barras junto das mesas (não gerado).

| Data | Versão do IDEA | Resultado (abre / erro) | Mensagem exata ou observação | Correção |
|---|---|---|---|---|
|  |  |  |  |  |
