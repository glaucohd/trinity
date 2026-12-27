# Componentes de terceiros

O `.3dsx` é ligado estaticamente a estas bibliotecas do devkitPro, na versão da imagem fixada no `Makefile`:

| Componente | Versão | Licença |
|---|---|---|
| libctru | 2.7.0 | zlib |
| citro3d | 1.7.1 | zlib |
| citro2d | 1.7.0 | zlib |
| curl | 8.4.0 | curl (MIT) |
| mbedTLS | 2.28.8 | Apache-2.0 |
| libpng | 1.6.53 | libpng-2.0 |
| zlib | 1.3.1 | zlib |

Também entram newlib e o runtime do GCC, com as licenças distribuídas no devkitARM.
A fonte Figtree (Copyright 2022 The Figtree Project Authors, commit `032dfa7f`) vai embutida sob a SIL Open Font
License 1.1; o texto está em `assets/fonts/OFL.txt`.

O console em pixel art veio do kit visual do autor, e o nome sob a tela foi redesenhado aqui. O ícone é nosso
(`tools/assets/make_icon.py`). "Game Boy
Advance" é marca da Nintendo, usada só para identificar a plataforma.

O motor de GBA tem os próprios avisos: open_agb_firm e libn3ds, GPL-3.0, com os remendos de `gba/patches/`.

## Oxanium

Letras da marca TRINITY (`assets/fonts/Oxanium.ttf`), de The Oxanium Project Authors, https://github.com/sevmeyer/oxanium. SIL Open Font License 1.1: `assets/fonts/OFL-Oxanium.txt`.

## Dados dos jogos

`assets/data/games.txt` (ano, jogadores, gênero e produtora) foi montado por `tools/metadata/make_games.py` a partir do
libretro-database, https://github.com/libretro/libretro-database, commit `75b018f6`. Licença CC BY-SA 4.0,
https://creativecommons.org/licenses/by-sa/4.0/. Mudanças: só GBA, reunido por código do jogo, gêneros em português.

## makerom (3DSGuy, MIT)
A abertura "Homebrew" do pacote vem do makerom. `cia/logo.bin`, desligado por padrão, parte da abertura "homebrew" do makerom v0.19.0: estrutura e tempos dela, arte nossa (`cia/make_logo.py`).

## Capas
`assets/data/boxes.txt` tem só nomes de arquivos do libretro-thumbnails, ligados ao código do jogo por
`tools/metadata/make_boxes.py` com os dados do no-intro que estão no libretro-database (CC BY-SA 4.0). As imagens não estão
aqui: o console baixa cada uma para o próprio cartão. Os direitos delas são dos donos dos jogos.
`assets/data/roots.pem` traz autoridades certificadoras da lista da Mozilla (MPL-2.0).

## pycgfx (skyfloogle, MIT)
Converteu `cia/banner_model.py` em `cia/banner.cgfx`, https://github.com/skyfloogle/pycgfx. O programa não vai no pacote.
