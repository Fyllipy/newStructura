# CBFEM — planejamento do cálculo da ligação inteira (Adendo 17, item 6)

**Estado:** plano. Nenhum código deste plano foi escrito. Começa pela **tala de alma parafusada** (chapa soldada ao apoio, alma da viga furada e parafusada).

## Requisito do dono (13/12/2026): o nó inteiro de uma vez

O cálculo é do **nó**: todas as barras, todas as ligações e os esforços de todas as barras no mesmo modelo e no mesmo passo de carga. **Nunca uma ligação por vez.** Consequências:

- o modelo tem o apoio (pilar ou viga principal) e um trecho de cada barra que chega, cada uma com a sua ligação;
- um caso de carga leva N, V e M nas pontas de **todas** as barras, da mesma combinação; uma barra (a de apoio) fica presa numa ponta e o equilíbrio do nó é conferido contra a reação dela;
- os geradores são por ligação, mas **montam dentro de um só modelo**: as chapas da mesa e da alma do apoio são compartilhadas;
- enquanto isso não existir, o módulo não calcula nó com duas ou mais ligações (já é assim na tela).

## O que hoje impede o cálculo

Conferido em `mesher.cpp`, `joint_model.cpp`, `joint_analysis.cpp` e `elements.cpp`.

| Limite | Efeito na tala | Onde |
|---|---|---|
| Chapa soldada com furos ou recortes é recusada | a tala é soldada numa borda **e** furada | `mesher.cpp` |
| Chapa com mais de uma solda é recusada | alma e mesas da viga não podem ser unidas entre si nem ao apoio | `mesher.cpp` |
| Chapa não pode ser base e soldada ao mesmo tempo | mesa do pilar (base) ligada à alma do pilar | `mesher.cpp` |
| **Uma carga por caso** | **impede o nó inteiro**: são necessárias cargas simultâneas, uma por barra | `joint_model.cpp`, `joint_analysis.cpp` |
| Parafuso só entre chapas paralelas | suficiente para tala e emendas | `joint_model.cpp` |
| **Sem verificação de pressão de contato no furo** (NBR 8800:2024, 6.3.3.3) | a tala costuma ser governada por ela: sem isso o resultado fica **a favor do lado inseguro** | não existe |
| Interação tração e cisalhamento no parafuso é a linear da EN (Fv/Fv,Rd + Ft/(1,4 Ft,Rd)) | a NBR usa a expressão quadrática; o modo produto precisa dela | `elements.cpp` |

## Etapas

Cada etapa: cálculo manual escrito **antes** (NBR 8800:2024; EN só onde a NBR não cobre), fase vermelha registrada, código, medição, veredito pelo critério vigente. Sem veredito VALIDADO a tipologia sai como INDICATIVA.

| Etapa | Entrega | Referência manual | Depende de |
|---|---|---|---|
| L1 Pressão de contato | verificação por parafuso com a força do elemento; entra na utilização e no memorial | NBR 6.3.3.3 (esmagamento e rasgamento entre furos e à borda) | — |
| L2 Interação NBR | expressão quadrática no modo produto; a da EN fica no modo comparação | NBR 6.3.3.4 | — |
| L2b Várias cargas por caso | cada barra com a sua carga e o seu nó mestre; fator de carga comum; equilíbrio nos seis graus de liberdade | viga contínua com duas cargas opostas: reação nula no apoio; portal de teoria de vigas | — |
| L3 Junta contínua entre chapas | borda de uma chapa presa à face de outra por restrição (RBE3 de `coupling.h`), sem malha coincidente; une alma e mesas de um perfil | viga em balanço I: flecha e momento de plastificação por teoria de vigas | — |
| L4 Chapa soldada e furada | malha da chapa soldada pelo gerador com furos; borda soldada ligada à base por solda com interpolação | tala isolada sob cortante excêntrico: grupo de parafusos pelo método elástico; solda pela NBR 6.2 | L3 |
| L5 Montador do nó + gerador `finplate` | apoio uma vez; para cada barra ligada, trecho (alma, mesas, recortes) e a sua ligação; entradas iguais às do Structura | tala: parafusos, esmagamento, chapa a cisalhamento e flexão (NBR 6.5), rasgamento em bloco, solda | L1 a L4 |
| L6 Ponte | `NodeConnection` tipo 0 gera `finplate` direto, sem redigitar; a galeria passa a calcular | caso do nó comparado com o mesmo cálculo da tela de ligações do Structura | L5 |
| L7 Demais tipologias | cantoneiras duplas, chapa de extremidade completa (várias linhas), emenda de mesa e alma, base com pilar e solda completos, gusset parafusado | uma referência por tipologia | L3 a L6 |

**Ordem proposta:** L1, L2, L2b, L3, L4, L5, L6; L7 uma tipologia por vez, sempre dentro do montador do nó.

## Riscos

1. **Canto de recorte e fim de cordão** concentram deformação; o limite de 5 % pode governar num ponto, com a malha decidindo o número. Medir a convergência antes de qualquer veredito.
2. **A junta por restrição (L3) não é solda:** não tem resistência própria. Onde a solda alma–mesa importar, ela precisa de elemento de solda (perfil soldado).
3. **Tempo de cálculo:** um T-stub leva de 10 a 30 s. Uma ligação com viga e apoio terá várias vezes mais graus de liberdade; medir em L5 antes de prometer uso interativo.
4. **O parâmetro de rigidez ao cisalhamento do parafuso** (k11 sem k12) reparte a força entre parafusos; com L1 ele passa a influir no veredito.

## Fora deste plano

Concreto e ancoragem da base, fadiga, sismo, chapas não planas, contorno inclinado ou em arco (`CONTORNO_LIVRE.md`, M2 e M3).

## Situação de L1 e L2 (13/12/2026)

Feitos e conferidos contra cálculo manual (`CASOS_REFERENCIA.md`, 1.18). O item da interação na NBR 8800:2024 é o **6.3.3.4, p. 85**; o da pressão de contato é o **6.3.3.3, p. 84–85**. L3 em diante só começa depois de entregues a tabela dos T-stubs (1.14) e a base de pilar (1.17).

## Limite de tempo por cálculo em L4 e L5 (proposta, a fixar antes de implementar)

**Medido nesta máquina, um processo:** T-stub tf10 27,8 s; tf30 14,1 s. Uma chapa tracionada de 240 × 120 mm levada ao escoamento geral, com malha de 5 mm, chegou a 1 546 s: o tempo cresce muito mais com a extensão plastificada do que com o tamanho.

| Etapa | Limite proposto | Ao estourar |
|---|---|---|
| L4 (chapa soldada e furada isolada) | **120 s** | sem resultado, estado `timeout`; nunca um número parcial |
| L5 (nó inteiro com tala) | **600 s**, com progresso e cancelar | idem |

O hospedeiro já aceita `limits.timeSeconds` e o aplicativo já encerra o processo no tempo. Se L5 não couber em 600 s, a saída é reduzir o custo (malha por região, paralelismo), e não aumentar o limite sem decisão do dono.

## Risco novo para L5: folga do furo sob controle de força

Com várias cargas e folga no furo, a peça presa só por parafusos é um mecanismo até encostar, e a análise não converge. L2b precisa resolver isso (encostar primeiro por deslocamento, ou protensão, ou rigidez de estabilização declarada e medida).

## Situação da L2b (14/12/2026): parada no equilíbrio de momentos

Feitos: convergência com folga no furo e várias cargas por caso (`CASOS_REFERENCIA.md`, 1.22). **Não passou:** o equilíbrio de momentos em ligação parafusada com cortante, por defeito do elemento de parafuso (não usa as rotações). L3 a L6 não foram iniciadas. Correção proposta, a aprovar: medir o deslizamento num plano de corte comum, `u + θ × (p − x)`, em cada lado, o que devolve a invariância a movimento de corpo rígido; depois repetir os casos com parafuso (T-stubs, bases, 1.18) e o selo.

**Atualização (15/12/2026):** a correção foi autorizada e feita; o equilíbrio de momentos fecha (`CASOS_REFERENCIA.md`, 1.23). Selos dos casos com parafuso "a revalidar" até a aprovação da tabela. L3 não iniciada.
