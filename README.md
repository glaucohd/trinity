<p align="center"><img src="assets/branding/icon.png" width="96" alt=""></p>

<h1 align="center">Trinity</h1>

<p align="center"><b>Seus jogos de Game Boy Advance no Nintendo 3DS, rodando de verdade. Não é emulador.</b></p>

<p align="center"><img src="docs/images/brasil.png" width="100" alt="Bandeira do Brasil em pixel art"><br>
<b>Projeto brasileiro</b>, feito por <a href="https://github.com/glaucohd">Glauco Nascimento</a></p>

<p align="center"><b>Não precisa converter nada.</b> Copie o arquivo <code>.gba</code> para o cartão, escolha na tela e jogue.</p>

| Escolher pela capa | Lista, letras e apagar | Durante o jogo |
|---|---|---|
| <img src="docs/images/carrossel.gif" width="270" alt="Passando pelas capas e pelas abas Recentes, Jogos e Favoritos"> | <img src="docs/images/lista.gif" width="270" alt="Pulando pelas letras e abrindo a confirmação de apagar um jogo"> | <img src="docs/images/painel.png" width="270" alt="Painel com brilho, tamanho da tela, apagar tela e sair"> |

> **Versão de testes (0.6.0).** Funciona em um Old 3DS com Luma3DS 13.5. **Nunca foi testado em New 3DS nem em 2DS.** O
> motor roda com acesso total ao console: tenha um backup da NAND guardado fora do cartão antes de usar.

## O que é

O 3DS consegue rodar jogos de Game Boy Advance no próprio hardware, sem imitar nada por programa. O Trinity é um aplicativo
do menu HOME que usa isso: você escolhe o jogo pela capa, aperta A e ele abre. Não precisa segurar START ao ligar o console.

São duas partes: o **menu**, feito do zero para este projeto, e o **motor**, que é o
[open_agb_firm](https://github.com/profi200/open_agb_firm) com remendos nossos. Quem faz o jogo rodar é o motor, e o mérito
dessa parte é dos autores dele.

### Comparando

| | Trinity | open_agb_firm original | Jogo convertido em `.cia` | mGBA no 3DS |
|---|---|---|---|---|
| Como roda o jogo | No hardware | No hardware | No hardware | Emulador |
| Precisa converter o jogo | **Não** | Não | Sim, um por um | Não |
| Como abre | Ícone no menu HOME | Segurando START ao ligar | Um ícone para cada jogo | Aplicativo |
| Escolha do jogo | Capas, recentes e favoritos | Lista de arquivos | Menu HOME | Lista de arquivos |
| Painel de brilho e tela durante o jogo | Sim | Não | Não | Menu do emulador |
| Sair do jogo | Reinicia o console | Desliga o console | Volta ao menu HOME | Volta à lista |
| Save state e avanço rápido | Não | Não | Não | Sim |
| Game Boy e Game Boy Color | Não | Não | Não neste formato | Sim |

Quer save state, trapaças ou Game Boy Color? Use o [mGBA](https://mgba.io). Quer o motor puro, com todos os ajustes? Use o
[open_agb_firm](https://github.com/profi200/open_agb_firm). O Trinity é para quem quer ligar, escolher pela capa e jogar.

## O que ele faz

- Abre o `.gba` direto do cartão, sem converter nem instalar jogo por jogo.
- Capas em carrossel, baixadas sozinhas pelo Wi-Fi.
- Abas Recentes, Jogos e Favoritos, com as letras ao lado da lista para ir direto a um jogo.
- Apagar um jogo do cartão, com o save, depois de confirmar.
- Painel dentro do jogo: brilho, bateria, hora, **Tela cheia** ou **Original** (240 × 160) e sair.
- Save conferido antes de substituir o anterior, que fica guardado ao lado.

**O que ele não faz:** save state, avanço rápido, trapaças, Game Boy e Game Boy Color. Para isso, use um emulador, como o mGBA.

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
| Cima e baixo | Um jogo por vez |
| Esquerda e direita | Vai para o jogo do lado |
| Toque nas letras | Vai para essa letra; arrastando, passa por todas |
| A | Joga |
| X | Apaga o jogo, depois de confirmar |
| Y | Favorita ou desfavorita |
| L e R | Troca entre Recentes, Jogos e Favoritos |
| SELECT | Informações do console |
| HOME | Sai para o menu do 3DS |

| Dentro do jogo | |
|---|---|
| Um toque no HOME | Liga ou apaga o painel |
| Segurar o HOME | Grava o save no cartão, reinicia e volta ao menu do 3DS |
| X + cima ou baixo | Muda o brilho |

**Salve dentro do jogo antes de sair.** O HOME só leva para o cartão o save que o jogo já fez. Se a bateria acabar antes da
saída, esse save se perde.

## Capas

Com o Wi-Fi ligado, o Trinity baixa sozinho as capas que faltam e guarda em `trinity/boxes/` no cartão. Elas vêm do
repositório público [libretro-thumbnails](https://github.com/libretro-thumbnails/Nintendo_-_Game_Boy_Advance). O app só
pede a imagem pelo nome do jogo; como em qualquer site, o GitHub vê o endereço da sua internet. Para desligar, aperte
SELECT e depois Y.

Nenhuma capa acompanha o app. Para usar a sua, siga
[COMO-COLOCAR-CAPAS.txt](tools/covers/COMO-COLOCAR-CAPAS.txt): capa que já está no cartão nunca é trocada.

## Se algo der errado

- **Tela preta por mais de um minuto:** segure POWER até desligar, ligue normal e abra o Trinity sem abrir nenhum jogo.
- **Para relatar um problema:** mande o arquivo `trinity/log.txt` do cartão, o modelo do console e a versão do Luma. O
  diário mostra os nomes dos jogos abertos.

## Compilar

Precisa de Docker. A imagem do devkitARM é fixada por digest. O `.cia` só foi gerado em Mac com Apple silicon.

```sh
sh gba/build.sh   # o motor, em gba/build/
make docker       # build/Trinity.3dsx
make cia          # build/Trinity.cia
make test         # testes no computador
```

`make cia` baixa `makerom` e `bannertool` para `build/tools`, com o hash conferido, sem instalar nada no sistema. O `UniqueId`
em `cia/trinity.rsf` não pode mudar: o console passaria a ver outro aplicativo.

Mais: [arquitetura](docs/architecture.md) · [motor](gba/README.md) · [testes](docs/testing.md) · [riscos](docs/risks.md) ·
[próximos passos](docs/backlog.md)

## Créditos

O Trinity só existe por causa do trabalho destas pessoas:

| Quem | O que fez |
|---|---|
| **profi200**, **derrek**, **d0k3** e quem contribui com o [open_agb_firm](https://github.com/profi200/open_agb_firm) e a [libn3ds](https://github.com/profi200/libn3ds) | O motor que roda os jogos no hardware: a parte mais difícil de tudo isto |
| **Igor-Domin** | O [fork](https://github.com/Igor-Domin/open_agb_firm) que mostrou como abrir o motor pelo menu do 3DS e voltar pelo HOME |
| **[LumaTeam](https://github.com/LumaTeam/Luma3DS)** | O Luma3DS, que carrega o motor |
| **[devkitPro](https://github.com/devkitPro)** | As ferramentas e bibliotecas para criar programas de 3DS |
| **[libretro](https://github.com/libretro)** e **No-Intro** | Os dados dos jogos e o acervo de capas |
| **[3DSGuy](https://github.com/3DSGuy/Project_CTR)** | O makerom, que monta o pacote |
| **[skyfloogle](https://github.com/skyfloogle/pycgfx)** | O pycgfx, que converteu o banner em 3D |

Nenhum deles participa do Trinity nem responde por ele. Se algo der errado aqui, avise neste repositório, não no deles.
Versões e licenças estão em [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Licença

[GPL-3.0](LICENSE). Não acompanha jogos, BIOS, firmware nem chaves. Projeto independente, sem ligação com a Nintendo; Game Boy
Advance e Nintendo 3DS são marcas dela.
