<p align="center"><img src="../art/stereostation-logo.png" width="240" alt="Logotipo do StereoStation"></p>

# StereoStation-PS5

**Os jogos em 3D do Master System e do NES, em 3D de verdade, para PS5 desbloqueado**, por JJBurtenshaw.

[English](../../../README.md) · [Français](README.fr.md) · Português · [Español](README.es.md) · [日本語](README.ja.md)

No fim dos anos 1980, a Sega e a Nintendo venderam óculos 3D: os SegaScope 3-D Glasses para o Master System e, no Japão,
o Famicom 3D System, óculos com obturadores que mostravam a cada olho a sua própria imagem, quadro a quadro. Um punhado
de jogos foi feito para eles, e alguns jogos americanos de NES faziam o mesmo com lentes coloridas ou com uma só lente
escura. O StereoStation roda esses jogos com dois emuladores precisos, [Gearsystem](https://github.com/drhelius/Gearsystem)
(Master System) e [Mesen](https://github.com/SourMesen/Mesen) (NES e Famicom), dentro da interface do
[SwanStationPS5](https://github.com/darkxex/SwanStationPS5) de AngelXex, e mantém os dois olhos separados até a tela: num
headset PS VR2, numa TV 3D, com óculos anáglifos ou em 2D em qualquer TV. Todos os outros jogos de Master System e de
NES também rodam, em 2D.

> **Versão 0.1: uma primeira amostra.** Os jogos 3D abaixo foram testados num PC; os testes no PS5 e num headset PS VR2
> estão em andamento.

## Precisão em primeiro lugar

- **O 3D dos próprios jogos**: nada é adivinhado, desenhado duas vezes ou acrescentado. Cada imagem que um olho vê é uma
  que o jogo desenhou para esse olho, no momento em que a desenhou.
- **Cada quadro para o seu olho**: os óculos alternavam de um olho para o outro 60 vezes por segundo, então cada olho via
  30. O StereoStation mostra a cada olho todas as imagens desenhadas para ele, e nunca uma feita para o outro olho.
- **Dois emuladores conhecidos pela precisão**: Gearsystem (Ignacio Sanchez) para o Master System e Mesen (Sour) para o
  NES, o Famicom e o Famicom Disk System, cada um como núcleo libretro, escolhido pelo arquivo do jogo.
- **Os emuladores como são**: o suporte aos SegaScope do próprio Gearsystem é usado sem mudanças. O Mesen é alterado em
  um único ponto, para registrar o que os jogos do Famicom 3D System dizem aos seus óculos (`tools/build-mesen.sh`,
  `cores/mesen/patches/`).

## Os jogos, um a um

Estes são todos os jogos estereoscópicos feitos para os óculos 3D dos dois consoles até 1991. O jogo é reconhecido pelo
nome do arquivo (como a estante o mostra), então mantenha o título nele: `Rad Racer (USA).nes`,
`Highway Star (Japan).nes`.

### Master System: os SegaScope 3-D Glasses

Antes de desenhar cada quadro, um jogo SegaScope escreve na porta dos óculos (endereço `$FFF8`) qual obturador abrir. O
Gearsystem observa essa escrita e entrega cada quadro ao seu olho; o StereoStation guarda a última imagem de cada olho e
mostra as duas juntas. Em todos os jogos de Master System, a coluna vazia que a maioria dos jogos deixa à esquerda da tela
também fica escondida, e a imagem tem o formato 4:3 de uma TV.

| Jogo | O que o StereoStation faz |
|---|---|
| Blade Eagle 3-D | nada mais: em 3D desde o início |
| Maze Hunter 3-D | nada mais: em 3D desde o início |
| Out Run 3-D | nada mais: em 3D desde o início |
| Poseidon Wars 3-D | nada mais: em 3D desde o início |
| Space Harrier 3-D | nada mais: em 3D desde o início |
| Zaxxon 3-D | nada mais: em 3D desde o início |
| Missile Defense 3-D | em 3D desde o início; a mira é com a pistola Light Phaser, que o StereoStation ainda não tem, então dá para vê-lo em 3D, mas não jogar |
| Line of Fire | tem um modo 3D escondido, escolhido segurando os botões 1 e 2 enquanto o console liga: o StereoStation os segura por você no primeiro segundo e meio (90 quadros), então não aperte nada até aparecer a tela de título |

### Famicom: o Famicom 3D System

Um jogo do Famicom 3D System alterna os obturadores dos óculos pela linha OUT1 da porta do controle (o bit 1 de cada
escrita em `$4016`). O Mesen alterado registra essa linha a cada quadro que desenha, então o StereoStation sabe para qual
olho é o quadro e o entrega a esse olho. Vários desses jogos começam em 2D e só ligam o 3D com um botão. O StereoStation
liga o 3D por você, mantendo a própria opção de 3D do jogo ativada na memória dele, então todos são jogados em 3D.

| Jogo | Sistema | O que o StereoStation faz |
|---|---|---|
| Attack Animal Gakuen | Famicom | nada mais: em 3D desde o início |
| Cosmic Epsilon | Famicom | nada mais: em 3D desde o início |
| Falsion | Famicom Disk System | nada mais: "3 Dimension Play" já vem escolhido na tela de título |
| Highway Star (o Rad Racer japonês) | Famicom | o 3D do jogo é ligado com Select durante uma corrida: o StereoStation mantém a opção de 3D (`$E0`) ligada enquanto há uma corrida (`$33` vale 1) e desligada entre as corridas, onde os menus e o mapa da pista sairiam com defeito com ela ligada |
| JJ (Tobidase Daisakusen Part II) | Famicom | o 3D do jogo é ligado com Select: o StereoStation mantém a opção de 3D (`$2A`) ligada desde o início; a tela de título e a demonstração não mudam |
| Famicom Grand Prix II: 3D Hot Rally | Famicom Disk System | o 3D do jogo é ligado com Select durante uma corrida: o StereoStation mantém as duas opções de 3D (`$32`, `$33`) ligadas |
| Fuuun Shourin Ken: Ankoku no Maou | Famicom Disk System | o 3D é escolhido segurando A ao apertar Start na tela de título: o StereoStation mantém a opção de 3D (`$C6`) ligada desde o início; a introdução, a tela de título e as telas da história não mudam |

### NES e Disk System: vermelho e azul alternados

Os americanos 3-D WorldRunner e Rad Racer vinham com óculos de papel vermelho e azul em vez de óculos com obturadores. No
modo 3D, eles desenham uma imagem vermelha para o olho esquerdo e depois uma ciano (verde e azul) para o direito,
alternando, 60 vezes por segundo; os óculos e o rastro de luz da tela faziam o resto. O japonês Tobidase Daisakusen, no
Disk System, faz o mesmo.

O StereoStation observa quão vermelho é cada quadro. Quando o vermelho sobe e desce quadro após quadro (seis alternâncias
seguidas), ele sabe que o jogo está no modo 3D e entrega o quadro vermelho ao olho esquerdo e o ciano ao direito, cada um
em cinza (feito a partir da sua cor mais forte, então a cor da lente sai e os dois olhos ficam igualmente claros). O 3D
funciona então sem a cintilação e sem as lentes coloridas: no headset, numa TV 3D ou com as vistas anáglifas. Alguns
quadros depois de o jogo sair do modo 3D, a imagem volta para os dois olhos, em cores.

| Jogo | Sistema | O que o StereoStation faz |
|---|---|---|
| 3-D WorldRunner | NES | o 3D do jogo é ligado com Select: o StereoStation mantém a opção de 3D (`$2A`) ligada desde o início; os quadros vermelhos e azuis vão cada um para o seu olho, em cinza |
| Rad Racer | NES | o 3D do jogo é ligado com Select durante uma corrida: o StereoStation o mantém ligado durante as corridas (`$E0` enquanto `$33` vale 1), como no Highway Star; os quadros vermelhos e azuis vão cada um para o seu olho, em cinza. O Rad Racer II não tem 3D e fica como está |
| Tobidase Daisakusen | Famicom Disk System | como o 3-D WorldRunner, que ele é: `$2A` mantido ligado, os quadros vermelhos e azuis para cada olho, em cinza |

### Orb-3D: o efeito Pulfrich

O Orb-3D (NES) vinha com óculos de lente esquerda transparente e lente direita escura, e nada no jogo é desenhado duas
vezes. Ele usa o efeito Pulfrich: o olho atrás de uma lente escura recebe menos luz, e o cérebro leva um pouco mais de
tempo para ver uma imagem escura do que uma clara, então o olho direito vê tudo um instante depois do esquerdo. Tudo o que
se move para os lados fica, então, num lugar um pouco diferente para cada olho, e essa diferença é percebida como
profundidade: num sentido o objeto salta da tela, no outro ele afunda nela. O Orb-3D mantém o seu Orb balançando de um
lado para o outro para que a profundidade não pare de mudar.

O StereoStation faz com o tempo o que a lente fazia com a luz: o olho esquerdo vê o quadro que o jogo acabou de desenhar
e o olho direito o de dois quadros antes (1/30 de segundo), os dois com brilho total e em cores. Não é preciso lente
escura, o atraso é o mesmo para todos (com óculos de verdade ele depende da lente e da luz do ambiente), e funciona no
headset, numa TV 3D e com as vistas anáglifas.

### Todos os outros jogos

Todos os outros jogos de Master System, NES, Famicom e Famicom Disk System rodam como sempre, em 2D (a mesma imagem nos
dois olhos no headset). Os jogos de Disk System pedem um lado do disquete de vez em quando: o Mesen coloca o lado que o
jogo pede.

## As vistas 3D

Configurações > Imagem > Vista 3D escolhe como os dois olhos chegam até você:

| Vista | Para | O que você vê |
|---|---|---|
| **PS VR2** (Configurações > PS VR2) | um headset PS VR2 | cada olho a sua própria imagem, numa tela flutuando no escuro |
| **2D** | qualquer TV | a imagem do olho esquerdo, plana |
| **Óculos vermelho/ciano**, **Óculos vermelho/azul** | óculos anáglifos | os dois olhos ao mesmo tempo, em 3D |
| **TV 3D** | uma TV ou monitor 3D no modo lado a lado | os dois olhos lado a lado, cada um na sua metade da tela |
| **Olhos cruzados** | os seus próprios olhos | os dois lado a lado, a imagem do olho direito à esquerda: cruze os olhos até elas se juntarem. Não recomendado, pois cansa a vista |

Com Usar o PS VR2 ligado, o 3D é o do headset: a Vista 3D fica bloqueada e a TV mostra a imagem 2D. Desligue Usar o PS
VR2 para escolher de novo uma vista para a TV.

**PS VR2**: ligue Configurações > PS VR2 > Usar o PS VR2 (ou na página PS VR2 da primeira inicialização). Sempre que um
headset estiver conectado e ligado, o jogo aparece nele, cada olho na sua própria tela no escuro; a TV continua mostrando
o jogo. A tela fica parada na sala, à frente de onde você olhava quando o headset ligou, então você pode virar a cabeça e
olhar ao redor; segure Options por um segundo para trazê-la de volta à sua frente. Tamanho da tela (36 a 72 graus de
largura), Distância (o 3D dos jogos fica à frente e atrás da tela) e Tela (Fixo na sala, ou Segue a cabeça) estão ao
lado. A estante e os menus também aparecem no headset, as caixas da estante em 3D sobre o preto (Configurações > PS VR2 >
Estante em 3D, Fundo). Desligue o headset e o jogo continua na TV.

## Do que você precisa

- **Um PS5 desbloqueado** com [etaHEN](https://github.com/etaHEN/etaHEN) e kstuff carregados.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, carregado a cada inicialização: ele coloca o
  StereoStation na tela inicial a partir de `/data/homebrew/PPSA98648/`.
- **Um cliente FTP**, como o servidor FTP do etaHEN na porta 2121 com o FileZilla.
- **Os seus próprios jogos**, copiados de cartuchos e disquetes que você tem: `.sms` (ou `.bin`), `.nes` (ou `.unf`),
  `.fds`, compactados em zip ou não.
- **Só para jogos de Famicom Disk System**: a BIOS dele, `disksys.rom`, em `/data/StereoStation/bios/`.
- **Para o 3D**: um headset PS VR2, uma TV ou monitor 3D com modo lado a lado, ou óculos vermelho/ciano ou
  vermelho/azul.

> **Nenhum jogo, BIOS ou outro dado protegido por direitos autorais vem com o StereoStation, e nenhum será fornecido.**

## Primeiros passos

1. **Baixe** `StereoStation-PS5-v<versão>.zip` da
   [versão mais recente](https://github.com/JJBurtenshaw/StereoStation-PS5/releases/latest) e extraia: ele contém a
   pasta `PPSA98648`.
2. **Instale o app**: copie a pasta `PPSA98648` para `/data/homebrew/` por FTP e mude as permissões dela para `777` (no
   FileZilla: clique com o botão direito na pasta → *Permissões de arquivo* → `777`, incluindo as subpastas).
3. **Reinicie o ShadowMountPlus** (ou o console). O StereoStation aparece na tela inicial.
4. **Abra o StereoStation uma vez.** Ele cria as suas pastas em `/data/StereoStation/` e abre uma configuração rápida,
   com a página do PS VR2.
5. **Coloque os seus jogos** em `/data/StereoStation/games/`, todos juntos ou em pastas suas, e o `disksys.rom` em
   `/data/StereoStation/bios/` para os jogos de Disk System.
6. **Reinicie o StereoStation.** A estante abre com os seus jogos.

### Pastas

```text
/data/homebrew/PPSA98648/     o app
/data/StereoStation/
├── games/                    os seus jogos, todos juntos ou em pastas suas
├── bios/                     disksys.rom, para os jogos de Famicom Disk System
├── saves/                    saves de bateria: <jogo>.sav
├── saves-export/             saves exportados pela tela Saves (.sav)
├── import/                   saves .sav para importar
├── states/                   save states
├── covers/                   as suas próprias imagens de capa
├── logs/                     o registro da sessão (envie junto com relatos de bugs)
└── StereoStation.ini         configurações
```

Também são lidos: nos pendrives e no armazenamento estendido (`/mnt/usb0` a `/mnt/usb7`, `/mnt/ext0`, `/mnt/ext1`) uma
pasta `stereo/` ou `StereoStation/` (Configurações > Sistema > Pasta dos jogos nas unidades), e os compartilhamentos NFS
de Configurações > Sistema > Compartilhamentos NFS.

## A estante

- **Cada jogo na sua própria caixa, no tamanho real**: um jogo de Master System no seu estojo de encaixe, um jogo de NES
  na sua caixa de papelão, um jogo de Famicom na sua caixa japonesa menor e um jogo de Disk System no seu estojo
  transparente, com a capa atrás da frente e o disquete amarelo embaixo. Quando um jogo começa, o cartucho sai da caixa;
  a frente do estojo do Disk System se abre para baixo e mostra o disquete.
- **Abas**: Todos os jogos, Jogados recentemente, Favoritos, **Sega** (os jogos de Master System), **Nintendo** (os
  jogos de NES, Famicom e Disk System) e por região. L1 e R1 passam de uma para outra.
- **Nomes limpos**: nomes no estilo TOSEC, como `Rad Racer (1987-10)(Nintendo)(US)`, aparecem como `Rad Racer (US)`; um
  jogo de Disk System conta como japonês. As etiquetas de cada jogo dizem em que mídia ele veio: cartucho de Master
  System, cartucho de NES, cartucho de Famicom ou disquete de Disk System.
- **As suas imagens obtidas**: capas, versos de caixa, capturas de tela, telas de título e logotipos já obtidos com o
  [Skraper](https://www.skraper.net/), o Skyscraper, o ES-DE ou o RetroArch e guardados ao lado dos seus jogos são usados
  nas caixas e nos detalhes de cada jogo (Configurações > Biblioteca > Usar as imagens já obtidas ao lado dos jogos). O
  StereoStation ainda não baixa imagens: use um desses programas para as capas dos seus jogos. O logotipo do jogo
  aparece ao lado do nome (Configurações > Biblioteca > Logotipos dos jogos).

## Temas

Quatro próprios e quatro compartilhados:

| Tema | Visual |
|---|---|
| **Estéreo** (o padrão) | o espaço profundo e o azul do logotipo: as caixas sobre um chão escuro |
| **Anáglifo** | papel branco e o vermelho e o ciano dos óculos: claro, as capas em grade |
| **SegaScope** | o preto dos óculos SegaScope e o vermelho do Master System: as caixas sobre uma grade vermelha luminosa |
| **Famicom 3D** | o vermelho profundo e o dourado do Famicom: as caixas sobre pedra |
| Arcade, Bubblegum, Midnight, Terminal | synthwave; cores de bala; preto total para telas OLED; fósforo verde |

Cada um tem a sua fonte: Space Grotesk, Outfit, Tomorrow e Jura.

## Controles

| DualSense | Master System | NES e Famicom |
|---|---|---|
| Direcional (ou o analógico esquerdo) | direcional | direcional |
| X, Círculo | 1, 2 | B, A |
| Create | | Select |
| Options | Pause (no console) | Start |

**Durante um jogo**, segure o touchpad e aperte: R2 avanço rápido, Quadrado captura de tela, Triângulo iniciar/pausar o
cronômetro, Círculo zerá-lo. O menu do jogo (save states, configurações) abre com os botões escolhidos em Configurações >
Controles > Menu do jogo. No headset, segure Options por um segundo para trazer a tela à sua frente.

## Também no app

- **Saves**: o save de bateria de cada jogo, gravado só quando o jogo o muda, numa thread própria para que o jogo nunca
  espere pelo armazenamento. A tela Saves os lista, exporta, importa e apaga.
- **Save states**, avanço rápido, capturas de tela, cronômetro de speedrun, configurações por jogo, perfis e tempo de
  jogo.
- **Jogos em servidores NFS**, em pendrives e no armazenamento estendido, além do console.
- **Configurações no celular**: todas as configurações também estão numa página no navegador do celular ou do
  computador, na mesma rede (Configurações > Sistema > Configurações no celular).
- Em inglês, francês, português, espanhol e japonês.

## Compilar a partir do código-fonte

No Linux ou no WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # a compilação baixa o driver Vulkan do PS5 com o gh
git clone <este repositório> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ e StereoStation-PS5-v<versão>.zip
```

A compilação clona o Gearsystem (`~/Gearsystem`) e o Mesen (`~/Mesen`) ao lado do repositório, nos commits em que esta
versão foi testada. `tests/stereo_cores_test.c` roda os dois emuladores num PC e conta os quadros de cada olho
(`tools/make-stereo-test-roms.py` cria dois pequenos cartuchos de teste que piscam uma cor diferente em cada olho).
[docs/STEREOSTATION-3D.md](../../../docs/STEREOSTATION-3D.md) explica (em inglês) como cada tipo de 3D é detectado e
onde fica o código.

## Créditos

- **StereoStation-PS5**: JJBurtenshaw.
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**, o emulador de Master System, com o seu suporte aos
  SegaScope 3-D Glasses: Ignacio Sanchez (drhelius).
- **[Mesen](https://github.com/SourMesen/Mesen)**, o emulador de NES e Famicom: Sour.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, a interface: AngelXex.
- **PS VR2**: a biblioteca do headset, hmd2, do [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) de
  Papyszoo. Nela: a preparação do headset e o envio dos quadros do [PS5VR](https://github.com/theghostonline/PS5VR)
  (Husam Osman); o ritmo dos quadros do [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2)
  (theghostonline); e o layout em blocos da memória dos olhos, do renderizador de CPU do
  [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan) (mpereiraesaa), que o desenho dos olhos do StereoStation
  também usa.
- **Fontes dos temas**: Space Grotesk, Outfit, Tomorrow e Jura, SIL Open Font License 1.1.
- Licenças de terceiros: [THIRD-PARTY.txt](../THIRD-PARTY.txt).
