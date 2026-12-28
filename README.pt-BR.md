<p align="center"><img src="assets/branding/icon.png" width="96" alt=""></p>

<h1 align="center">Trinity</h1>

<p align="center"><a href="README.md">English</a> · <b>Português</b></p>

<p align="center"><b>Seus jogos de Game Boy Advance no Nintendo 3DS, rodando de verdade. Não é emulador.</b></p>

<p align="center"><img src="docs/images/brasil.png" width="100" alt="Bandeira do Brasil em pixel art"><br>
<b>Projeto brasileiro</b>, feito por <a href="https://github.com/glaucohd">glaucohd</a>, dev mobile há mais de 8 anos</p>

<p align="center"><b>Não precisa converter nada.</b> Copie o arquivo <code>.gba</code> para o cartão, escolha na tela e jogue.</p>

| Escolher pela capa | Lista, letras e apagar | Durante o jogo |
|---|---|---|
| <img src="docs/images/carrossel.gif" width="270" alt="Passando pelas capas e pelas abas Recentes, Jogos e Favoritos"> | <img src="docs/images/lista.gif" width="270" alt="Pulando pelas letras e abrindo a confirmação de apagar um jogo"> | <img src="docs/images/painel.png" width="270" alt="Painel com brilho, tamanho da tela, apagar tela e sair"> |

> **Versão de testes (0.6.0).** Funciona em um Old 3DS com Luma3DS 13.5. **Nunca foi testado em New 3DS nem em 2DS.** O
> motor roda com acesso total ao console: tenha um backup da NAND guardado fora do cartão antes de usar.

## Não é emulador

O 3DS já traz dentro dele o processador do Game Boy Advance e um modo próprio para rodar esses jogos. É o recurso nativo que a
Nintendo usou nos jogos de GBA que lançou para o 3DS.

- **Um emulador** imita o Game Boy Advance por programa.
- **O Trinity** liga esse modo nativo e entrega o jogo a ele. Quem roda o jogo é o próprio hardware do console.

É por isso que não há save state nem avanço rápido: esses são recursos de emulador.

Quem liga o modo GBA é o motor [open_agb_firm](https://github.com/profi200/open_agb_firm), com remendos nossos. O Trinity
coloca na frente dele um aplicativo do menu HOME: escolha o jogo pela capa, aperte A e jogue.

- Capas baixadas sozinhas pelo Wi-Fi.
- Abas Recentes, Jogos e Favoritos, com atalho por letra.
- Painel durante o jogo: brilho, bateria, hora e tamanho da tela.

| | Trinity | open_agb_firm | Jogo em `.cia` | Emuladores de GBA |
|---|---|---|---|---|
| Como roda | **Nativo, no hardware** | Nativo, no hardware | Nativo, no hardware | Emulador |
| Precisa converter o jogo | **Não** | Não | Sim, um por um | Não |
| Como abre | Menu HOME | START ao ligar | Um ícone por jogo | Varia |
| Sair do jogo | Reinicia o console | Desliga o console | Volta ao HOME | Varia |
| Save state e avanço rápido | Não | Não | Não | Em geral, sim |
| Game Boy e Game Boy Color | Não | Não | Não | Alguns |

## Instalar

Você precisa de um 3DS desbloqueado com [Luma3DS](https://github.com/LumaTeam/Luma3DS) e do FBI.

1. Baixe o arquivo `.cia` mais novo na página [Releases](https://github.com/glaucohd/trinity/releases).
2. Ligue o console segurando SELECT e ative **Enable loading external FIRMs and modules** no Luma.
3. Copie o `.cia` para a pasta `CIAS` do cartão.
4. Copie seus jogos `.gba` para `roms/gba`. Subpastas funcionam.
5. No FBI, abra **SD → CIAS**, escolha o Trinity e depois **Install CIA**.

Para atualizar, instale a versão nova por cima: favoritos, capas e saves ficam. Para remover, veja
[Instalar e remover](docs/sd-installation.md).

## Usar

| No menu | |
|---|---|
| Direcional | Escolhe o jogo |
| Toque nas letras | Vai para a letra |
| A | Joga |
| X | Apaga o jogo e o save, depois de confirmar |
| Y | Favorita |
| L e R | Troca de aba |
| SELECT | Informações e download de capas |

| Dentro do jogo | |
|---|---|
| Um toque no HOME | Liga ou apaga o painel |
| Segurar o HOME | Grava o save no cartão e reinicia no menu do 3DS |
| X + cima ou baixo | Muda o brilho |

**Salve dentro do jogo e saia pelo HOME.** Se a bateria acabar antes da saída, esse save se perde.

As capas vêm do [libretro-thumbnails](https://github.com/libretro-thumbnails/Nintendo_-_Game_Boy_Advance), no GitHub. Para
desligar o download, aperte SELECT e depois Y. Para usar as suas, veja [como colocar capas](tools/covers/COMO-COLOCAR-CAPAS.txt).

## Se algo der errado

- **Tela preta por mais de um minuto:** segure POWER até desligar, ligue normal e abra o Trinity sem abrir nenhum jogo.
- **Para relatar um problema:** mande o arquivo `trinity/log.txt` do cartão, o modelo do console e a versão do Luma. O
  diário mostra os nomes dos jogos abertos.

## Compilar

Precisa de Docker. O `.cia` só foi gerado em Mac com Apple silicon.

```sh
sh gba/build.sh   # o motor, em gba/build/
make docker       # build/Trinity.3dsx
make cia          # build/Trinity.cia
make test         # testes no computador
```

Mais: [arquitetura](docs/architecture.md) · [motor](gba/README.md) · [testes](docs/testing.md) · [riscos](docs/risks.md) ·
[próximos passos](docs/backlog.md)

## Créditos

O coração do Trinity é o **[open_agb_firm](https://github.com/profi200/open_agb_firm)**, de **profi200**, **derrek**, **d0k3** e colaboradores. É ele que
faz os jogos rodarem direto no hardware do 3DS. Usamos também o trabalho do [fork de Igor-Domin](https://github.com/Igor-Domin/open_agb_firm), que
mostrou como abrir o motor pelo menu do 3DS e voltar pelo HOME. Obrigado!

Problemas com o Trinity devem ser relatados aqui, não a eles. As demais licenças estão em
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Este projeto foi desenvolvido com auxílio de IA.

## Licença

[GPL-3.0](LICENSE). Não acompanha jogos, BIOS, firmware nem chaves. Projeto independente, sem ligação com a Nintendo; Game Boy
Advance e Nintendo 3DS são marcas dela.
