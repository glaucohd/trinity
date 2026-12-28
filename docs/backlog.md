# Próximos passos

1. Testar em New 3DS e 2DS.
2. Investigar o travamento de *Gunstar Super Heroes*.
3. Confirmação "Quer fechar o jogo?" ao segurar HOME.
4. Descobrir por que `cia/logo.bin` derrubou o menu HOME, mudando uma coisa por vez.
5. Nome muito longo ainda aparece cortado na lista.

## Antes de publicar

Parado em 28/12/2026 na 0.7.8, enviada para o 3DS do Glauco e ainda sem resposta do teste.

- Conferir no console: idioma sem travada, tela "Abrindo o jogo", artefatos na troca, save depois do HOME, Gunstar.
- Revisão da 0.7.7: o agy liberou; o Codex pediu, em casos raros:
  - favorito que se perde sem aviso se o jogo abrir ou o menu fechar logo depois e o cartão recusar a gravação;
  - pedir nova confirmação se outra cópia do jogo for achada no instante em que se confirma apagar;
  - pastas muito longas e parecidas ainda podem esconder a diferença (`pathLines`), e a primeira linha passa da margem.
- Regravar os GIFs do README com o visual novo e em inglês.
- Juntar os textos completos das licenças que vão com o `.cia`.

## Ideia para depois: caixas em 3D na tela de cima

Pedido do Glauco em 28/12/2026. Em vez de só a frente da capa, mostrar a caixa inteira, um pouco virada, com a
lateral aparecendo, um movimento leve e o efeito 3D do console.

- A caixa vira um modelo simples (frente e lateral) no lugar da imagem plana de `drawCarousel`.
- A frente é a capa que já baixamos. Falta achar uma fonte da arte da lateral que possa ser usada; sem ela, desenhar
  uma lateral padrão com o nome do jogo.
- O 3D desenha a tela de cima duas vezes: medir no Old 3DS. Com o controle de 3D no zero, desenhar uma vez só.
- 2DS não tem 3D: a caixa virada e o movimento têm que ficar bons sem ele.
- Movimento só na caixa escolhida, e parado quando o console estiver economizando bateria.
