# Motor de GBA do Trinity

open_agb_firm original (`401c3dff`) e libn3ds (`ccbb6a94`), mais os remendos de `patches/`. `build.sh` baixa, aplica,
testa a gravação do save, compila no Docker e empacota para Old e New 3DS. O resultado vai embutido no Trinity.

**O que muda em relação ao original:** lê o jogo de `/trinity/launch-gba.txt` e apaga esse arquivo e o
`/luma/agb.firm`; HOME segurado salva e volta ao menu; o save é gravado à parte, relido e só então troca de lugar com o
anterior, que fica em `.trinity-bak`; falha ao salvar aparece na tela de baixo em vez de ser ignorada; um toque no HOME abre o painel de `panel/`, com brilho e tamanho da tela.

**Créditos:** open_agb_firm e libn3ds, de derrek, profi200 e d0k3 (GPL-3.0-or-later). O empacotador em `wrapper/` e a
ideia de abrir pelo Horizon e sair pelo HOME são do fork de Igor-Domin (`19b00b59`, GPL-3.0). Esta pasta segue a GPL-3.0.

**Testado só em um Old 3DS com Luma 13.5.** Nunca rodou em New 3DS nem em 2DS. O empacotador foi conferido contra o Luma 13.4; as funções do Luma que tratam o
`agb.firm` são idênticas no 13.5.
