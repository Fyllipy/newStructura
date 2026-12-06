# Auditoria de redundâncias do catálogo de ligações

Escopo: só auditoria. **Nenhuma tipologia foi removida nem renumerada.** As assinaturas abaixo vêm de `TestConnectionDuplicates::writeCatalogSignaturesWhenAsked` (variável `STRUCTURA_CATALOG_AUDIT=<pasta>`): para cada tipologia, o programa criou a ligação padrão sobre um perfil W 310x32.7 e registrou os campos do formulário, os valores iniciais e as verificações que a avaliação devolve. Duas tipologias só são "iguais" aqui quando a assinatura de campos **e** a de verificações coincidem.

## Como o catálogo representa apelidos

`alias()` (`src/app/services/ConnectionCatalog.cpp:30`) cria uma entrada com `legacyType >= 0`: ela **não tem cálculo próprio**; `ConnectionCatalog::baseType()` (`ConnectionCatalog.cpp:430`) devolve a tipologia anterior e os serviços despacham por ela. O que a entrada acrescenta é um **preset** (valores iniciais) e, em alguns casos, campos extras.

## Resultado por família

| Apelido | Base de cálculo | Preset do apelido | Campos / verificações vs. a base | Veredito | Evidência |
|---|---|---|---|---|---|
| **152** Viga–viga flexível com cantoneiras | **1** Cantoneira dupla | `supBeam = 1` | 38 campos e 26 verificações, **idênticos** à tipologia 1 | **Redundante**: o preset só manda desenhar a viga principal no contexto 3D; nada muda no cálculo | `ConnectionCatalog.cpp:152`; consumo do preset em `ConnectionCatalogVariants.cpp:249` (só `context`) |
| **181–184** Reticulado tubular (diag–diag, gap, overlap, diag–montante–diag) | **5** Ligação tubular (CHS) | `kindT`, `gap`/`overlap`, `th1`, `th2` | 18 campos iguais aos de 5; as quatro têm assinatura de campos **e** de verificações iguais entre si | **Variantes só de valores iniciais**: o tipo K/N e o afastamento são campos editáveis da própria 5 | `ConnectionCatalog.cpp:247-253` |
| **185, 186** Joelho e diagonal–banzo (T/Y) | **5** | `kindT = 1` / `0`, `th1`, `th2` | 18 campos iguais; 8 verificações (conjunto T/Y) iguais entre 185 e 186 | Variantes só de valores iniciais | `ConnectionCatalog.cpp:255-257` |
| **172, 173** Base rígida com chapa / base engastada | **4** Base de pilar | `ribs = 4` ; `ribs = 6, anchors = 8` | 31 campos e 27 verificações **iguais entre 172 e 173**; ambas acrescentam 5 campos de nervuras e 4 verificações à base 4 (26 e 23) | 172 e 173 são **a mesma tipologia com valores iniciais diferentes**; contra a 4 há diferença real (nervuras) | `ConnectionCatalog.cpp:163-164` |
| **131** Emenda entre perfis U | **3** Emenda de viga | `ipT = 0`, `wN = 1` | 39 campos iguais à 3 | **Não redundante**: só a 131 aceita perfil U (portão de perfil) | `ConnectionService.cpp:2049` |
| **136** Emenda de pilares | **3** | `gap = 0` | 39 campos iguais à 3 | Praticamente só preset; o único tratamento próprio encontrado é tratá-la como emenda no teste de integridade | `ConnectionCatalog.cpp:264`; `IntegrityService.cpp:348,360` |
| **148** Viga–pilar com talas fora do nó | **3** | `outside = 1`, solda do apoio | 44 campos (+5) | Variante real (acrescenta campos de solda e geometria) | `ConnectionCatalog.cpp:146` |

## Pares parecidos que **não** são redundantes

Têm campos e nomes de verificação iguais, mas o preset muda a geometria ou a verificação: 103×104, 105×106, 107×108, 113×114, 115×116 (face do pilar: alma ou mesa, `support = 1|2`), 133×137 (cantoneira × chapa, `shape`), 191×192 (corte duplo × simples, `planes`), 145×146 (uma ou duas talas de alma, `webMode`). 162×163 diferem por `cmSup`. Valores iniciais, campos e verificações coincidem em partes, mas cada um representa uma configuração física distinta.

## Impacto na compatibilidade de arquivos

O número da tipologia (`type`) é gravado em cada ligação do `.dat`, em cada **versão do histórico** (snapshot, C6) e em testes e referências (golden). Contagem de ocorrências literais do número em `src` (fora de testes / em testes): 152 (4 / 15), 148 (5 / 7), 131 (4 / 3), 136 (5 / 2), 172 (6 / 12), 173 (12 / 10), 181 (4 / 6), 182 (3 / 3), 183 (4 / 4), 184 (6 / 3), 185 (10 / 8), 186 (4 / 6). Remover ou renumerar qualquer um deixaria ligações antigas sem tipologia. **Por isso nada foi tocado.**

## Mapeamento antigo → canônico (proposta, não implementada)

Tabela somente de leitura para consolidar a interface sem mudar o arquivo (o número gravado fica como está):

| Número gravado | Canônico | Observação |
|---|---|---|
| 152 | 1 + `supBeam = 1` | manter no seletor como atalho "viga principal" |
| 181, 182, 183, 184, 185, 186 | 5 + preset (`kindT`, `gap`/`overlap`, `th1`, `th2`) | atalhos de ponto de partida |
| 172, 173 | 4 + nervuras (`ribs`, `anchors`) | 173 = 172 com 6 nervuras e 8 chumbadores |
| 131, 136, 148 | mantidos | têm regra própria (perfil U; integridade de emenda; campos de solda) |

Antes de qualquer consolidação seria preciso: (1) decidir se o seletor continua a oferecer os atalhos; (2) manter `baseType()` como única porta de despacho (um ponto fraco achado nesta auditoria: `ConnectionService.cpp:1347` comparava 172 e 173 por número — corrigido para usar `baseType`); (3) revisar `IntegrityService.cpp:348-360`, que ainda compara `kSplice || 136` por número.
