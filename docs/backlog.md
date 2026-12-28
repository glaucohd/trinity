# Próximos passos

1. Testar em New 3DS e 2DS.
2. Investigar o travamento de *Gunstar Super Heroes*.
3. Confirmação "Quer fechar o jogo?" ao segurar HOME.
4. Descobrir por que `cia/logo.bin` derrubou o menu HOME, mudando uma coisa por vez.
5. Nome muito longo ainda aparece cortado na lista.

## Antes de publicar

Em 28/12/2026 o Glauco testou a 0.7.8 no Old 3DS dele e aprovou, sem detalhar cada item.

- Confirmar com ele: idioma sem travada, artefatos na troca, save depois do HOME, Gunstar.
- Ver no console as correções da branch `fix/rare-losses` (o Codex liberou para teste; ainda não vistas no emulador):
  aviso quando o cartão recusa um favorito, nova pergunta se as cópias mudarem ao apagar, pastas longas.
  Fechar pelo HOME ou POWER não mostra aviso: insiste uma vez e anota no log.
- Regravar os GIFs do README com o visual novo e em inglês.
- Juntar os textos completos das licenças que vão com o `.cia`.
- Gerar o instalador sempre com `TRINITY_BANNER=3d make cia`: sem isso, o banner animado do menu HOME vira o parado.

## Otimizações (branch `perf/low-risk`, ainda sem versão)

Cinco otimizações e a tela de ajustes com um tamanho de letra só. Codex e agy liberaram para teste; no emulador, as outras
oito telas ficaram idênticas à 0.7.9. Nada medido no console. Esperando o Glauco testar a 0.7.9 no 3DS dele.

Para depois, com o ok dele:
- Versão menor e suavizada de cada capa na memória (mipmap): hoje, ao encolher de 256 para 134 e 100, as letras serrilham.
- Não redesenhar as telas quando nada muda (bateria). Risco médio: uma mudança esquecida deixa a tela desatualizada.
- Ler a lista mais rápido quando o jogador aperta A antes de ela terminar. Risco médio.
- Não mexer: conferência do save, das preferências, de apagar jogo e do motor gravado.

## Ideia para depois: caixas em 3D na tela de cima

Pedido do Glauco em 28/12/2026. Em vez de só a frente da capa, mostrar a caixa inteira, um pouco virada, com a
lateral aparecendo, um movimento leve e o efeito 3D do console.

- A caixa vira um modelo simples (frente e lateral) no lugar da imagem plana de `drawCarousel`.
- A frente é a capa que já baixamos. Falta achar uma fonte da arte da lateral que possa ser usada; sem ela, desenhar
  uma lateral padrão com o nome do jogo.
- O 3D desenha a tela de cima duas vezes: medir no Old 3DS. Com o controle de 3D no zero, desenhar uma vez só.
- 2DS não tem 3D: a caixa virada e o movimento têm que ficar bons sem ele.
- Movimento só na caixa escolhida, e parado quando o console estiver economizando bateria.
