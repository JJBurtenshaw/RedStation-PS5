<p align="center"><img src="../art/stereostation-logo.png" width="240" alt="Logo do StereoStation"></p>

# StereoStation-PS5

**Os jogos em 3D do Master System, do NES e do arcade, em 3D no PS5 desbloqueado, feito para o PS VR2**, por
JJBurtenshaw.

[English](../../../README.md) · [Français](README.fr.md) · Português · [Español](README.es.md) · [日本語](README.ja.md)

O StereoStation roda o [Gearsystem](https://github.com/drhelius/Gearsystem) (Master System), o
[Mesen](https://github.com/SourMesen/Mesen) (NES, Famicom e Famicom Disk System) e o
[MAME](https://www.mamedev.org/) (arcade) dentro da interface do
[SwanStationPS5](https://github.com/darkxex/SwanStationPS5), de AngelXex. No fim dos anos 1980, a Sega e a Nintendo
vendiam óculos 3D para os seus consoles, e alguns jogos americanos de NES vinham com óculos vermelho e azul ou com uma
lente escura. Nos arcades, quatro jogos tinham o 3D embutido no gabinete: um visor ou óculos com obturadores, ou dois
monitores e um espelho. O StereoStation foi feito para o PS VR2 e testado com ele: coloque o headset e todos esses jogos
ficam em 3D na sua frente, sem a cintilação nem as lentes coloridas. Sem headset, eles rodam numa TV 3D, com óculos
anaglifos, ou em 2D em qualquer TV. O StereoStation roda só esses jogos em 3D: não é um emulador geral de Master System,
NES ou arcade.

## Precisão em primeiro lugar

O StereoStation foi feito para rodar os jogos como os consoles e os gabinetes rodavam:

- **Três emuladores precisos**: o Gearsystem, de Ignacio Sanchez, para o Master System; o Mesen, de Sour, para o NES,
  o Famicom e o Famicom Disk System; e o MAME, do MAMEdev, para os jogos de arcade.
- **O 3D dos próprios jogos**: nada é acrescentado nem adivinhado. O olho esquerdo vê exatamente o que o jogo desenhou
  para o olho esquerdo, e o direito o que ele desenhou para o direito.
- **Nenhum quadro perdido**: os óculos originais trocavam de olho 60 vezes por segundo. O StereoStation mostra cada
  quadro para o olho a que ele se destinava.
- **Os emuladores quase não mudaram**: o suporte do Gearsystem ao SegaScope é usado como está. O Mesen tem um pequeno
  acréscimo para dizer a que olho vai cada quadro do Famicom 3D (`cores/mesen/patches/`). O MAME já conhece os
  obturadores de cada jogo de arcade: ele só liga o 3D de cada jogo por padrão e desenha separados os dois monitores do
  Wyvern F-0 (`cores/mame/patches/`).

## Feito para o PS VR2

O StereoStation foi pensado para o PS VR2 e testado com ele (firmware 13.40):

- **3D de verdade, como os óculos pretendiam**: o jogo numa tela grande no escuro, em 3D.
- **Fácil de começar**: ligue Configurações > PS VR2 > Usar o PS VR2 (ou na página do PS VR2 da primeira
  inicialização). Sempre que o headset estiver conectado e ligado, o jogo aparece nele. A TV continua mostrando o jogo
  em 2D.
- **Uma tela fixa no ambiente**: olhe em volta à vontade. Segure Options por um segundo para trazê-la de volta à sua
  frente.
- **O seu tamanho e a sua distância**: Tamanho da tela (36 a 72 graus de largura), Distância (1, 2 ou 4 m) e Tela (fixa
  no ambiente ou seguindo a cabeça).
- **Alinhamento dos olhos** (Configurações > Imagem): se o fundo de um jogo parecer duplicado, mova o controle deslizante
  pelo menu do jogo até ele se alinhar. Cada jogo guarda o seu.
- **O app inteiro no headset**: a estante e os menus também estão lá, as caixas dos jogos em 3D (Configurações > PS VR2
  > Estante em 3D, Fundo).
- **Desligue o headset** e o jogo continua na TV.
- **Firmware**: o headset funciona do firmware 5.50 ao 13.60. Em outro firmware, ou sem headset, o jogo roda na TV
  normalmente.

## Novidades

As últimas melhorias da interface, compartilhadas por todos os apps Station:

- **Português do Brasil** em tudo: a tradução é Português (Brasil), cada linha revisada.
- **O espaço livre das unidades** aparece nos consoles em que antes não era lido: ele é lido de novo pelas chamadas de arquivo do próprio sistema, e nunca estimado.
- **Configurações > Biblioteca**: Fundo e Ordenar por ficam junto com Tema, no grupo Estante no topo.
- **Uma interface para todos os apps**: a do StereoStation é a que todos os apps Station compartilham, usada também como estante de um port do Supermodel (Sega Model 3) em andamento, então todos recebem as mesmas correções.

## Como os óculos 3D funcionavam

<p align="center">
  <img src="shutter-glasses.svg" width="85%" alt="Como funcionam os óculos com obturadores LCD: a TV mostra a imagem do olho esquerdo enquanto a lente direita está escura, depois a do olho direito enquanto a esquerda está escura">
</p>

- **Duas imagens, uma tela**: um jogo em 3D desenha cada cena duas vezes, uma para cada olho, de ângulos um pouco
  diferentes, e as mostra uma depois da outra: esquerda, direita, esquerda, direita, uma por campo de televisão, 60
  campos por segundo (50 nas TVs europeias).
- **Lentes que escurecem**: cada lente dos óculos é um pequeno painel LCD. Com tensão, fica preta; sem tensão, é
  transparente.
- **No ritmo do jogo**: o jogo diz aos óculos qual imagem está na tela. O SegaScope se conecta à entrada de cartões do
  Master System, o Famicom 3D System à porta de expansão do Famicom. Os jogos de arcade tinham os obturadores embutidos
  no gabinete. Enquanto a imagem do olho esquerdo está na tela, a lente direita fica escura, e vice-versa.
- **O cérebro faz o resto**: cada olho só vê a sua própria imagem, e o cérebro junta as duas numa só imagem com
  profundidade.
- **O problema**: cada olho vê só 30 campos por segundo (25 na Europa), com preto entre eles, e a imagem cintila. Num
  headset PS VR2, o StereoStation mostra as duas imagens ao mesmo tempo, uma para cada olho, então não há cintilação.

## Jogos em 3D compatíveis

Estes são todos os jogos em 3D lançados para esses consoles, e os de arcade com obturadores ou espelho:

- **Encontrados pelo nome do arquivo**: mantenha o título do jogo no nome do arquivo, por exemplo `Rad Racer (USA).nes`
  ou `Highway Star (Japan).nes`, e os nomes do MAME para os zips de arcade (`subroc3d.zip`). Só esses jogos aparecem na
  estante; qualquer outro jogo da pasta é deixado de fora.
- **3D desde o início**: alguns jogos começam em 2D e esperam você ligar o 3D com um botão. O StereoStation liga para
  você.

### Master System: SegaScope 3-D Glasses

| Jogo | O que o StereoStation faz |
|---|---|
| Blade Eagle 3-D | Nada a mais: é 3D desde o início |
| Maze Hunter 3-D | Nada a mais: é 3D desde o início |
| Out Run 3-D | Nada a mais: é 3D desde o início |
| Poseidon Wars 3-D | Nada a mais: é 3D desde o início |
| Space Harrier 3-D | Nada a mais: é 3D desde o início |
| Zaxxon 3-D | Nada a mais: é 3D desde o início |
| Missile Defense 3-D | É 3D desde o início. Joga-se com a pistola Light Phaser da Sega: o StereoStation conecta uma para você, apontada inclinando o controle (veja *Light Phaser*, abaixo) |
| Line of Fire | O modo 3D é escondido: é preciso segurar os botões 1 e 2 ao ligar o console. O StereoStation faz isso por você, então não aperte nada até a tela de título |

### Famicom: Famicom 3D System

| Jogo | Sistema | O que o StereoStation faz |
|---|---|---|
| Attack Animal Gakuen | Famicom | Nada a mais: é 3D desde o início |
| Cosmic Epsilon | Famicom | Nada a mais: é 3D desde o início |
| Falsion | Disk System | Nada a mais: o 3D já vem escolhido na tela de título |
| Highway Star (o Rad Racer japonês) | Famicom | Liga o 3D do jogo durante as corridas. Fica desligado nos menus e no mapa do percurso, que ficam errados em 3D |
| JJ (Tobidase Daisakusen Part II) | Famicom | Liga o 3D do jogo desde o início |
| Famicom Grand Prix II: 3D Hot Rally | Disk System | Liga o 3D do jogo. O jogo desenha a barra de status só para o olho direito, então o StereoStation a copia para o esquerdo |
| Fuuun Shourin Ken: Ankoku no Maou | Disk System | Liga o 3D do jogo desde o início (normalmente se segura A ao apertar Start na tela de título) |

### NES e Disk System: óculos vermelho e azul

- **Como funcionam**: esses jogos mostram uma imagem vermelha para o olho esquerdo e uma azul para o direito, uma depois
  da outra.
- **O que o StereoStation faz**: manda os quadros vermelhos para o olho esquerdo e os azuis para o direito, todos em
  cinza. Você tem o 3D sem a cintilação nem as lentes coloridas.
- **De volta às cores**: quando o jogo sai do modo 3D, a imagem volta ao normal.

| Jogo | Sistema | O que o StereoStation faz |
|---|---|---|
| 3-D WorldRunner | NES | Liga o 3D do jogo desde o início e separa os quadros vermelhos e azuis |
| Rad Racer | NES | Liga o 3D do jogo durante as corridas (como no Highway Star) e separa os quadros vermelhos e azuis. Rad Racer II não tem 3D e fica como está |
| Tobidase Daisakusen | Disk System | O 3-D WorldRunner japonês: o mesmo |

### Orb-3D (NES): o efeito Pulfrich

- **Como funciona**: o Orb-3D vinha com óculos de uma lente clara e uma escura. A lente escura faz esse olho ver tudo
  uma fração de segundo atrasado, então o que se move para os lados parece mais perto ou mais longe.
- **O que o StereoStation faz**: o mesmo, sem a lente escura. O olho direito vê a imagem de dois quadros antes (1/30 de
  segundo), e os dois olhos recebem a imagem inteira e clara.

### Arcade: óculos com obturadores e um espelho

Quatro jogos de arcade foram feitos em 3D. Eles rodam num terceiro emulador, o [MAME](https://www.mamedev.org/) (0.289),
compilado só com esses quatro jogos.

| Jogo | Zip | O 3D dele | O que o StereoStation faz |
|---|---|---|---|
| SubRoc-3D (Sega, 1982) | `subroc3d.zip` | Um visor de periscópio no gabinete, com obturadores no ritmo da tela | Cada quadro para o olho para o qual o jogo o desenhou; a opção de 3D do jogo ligada |
| 3-D Thunder Ceptor II (Namco, 1986) | `tceptor2.zip`, com `tceptor.zip` ao lado | Óculos com obturadores LCD no gabinete | O mesmo |
| Continental Circus (Taito, 1987) | `contcirc.zip`, `contcircu.zip`, `contcircua.zip`, `contcircj.zip` | Óculos com obturadores LCD no gabinete | O mesmo, depois que a corrida começa |
| Wyvern F-0 (Taito, 1985) | `wyvernf0.zip`, `wyvernf0a.zip` | Dois monitores misturados por um espelho semitransparente: o chão num, o seu jato e os inimigos aéreos flutuando por cima no outro | Desenha os dois monitores separados e deixa a camada aérea mais perto, como no gabinete |

- **Os zips**: os sets do MAME 0.289, com os nomes do MAME, como acima.
- **Um jogo por título**: os outros sets de um jogo (os de Continental Circus para o mundo, os EUA e o Japão) são um só
  jogo na estante. Ao iniciar, um menu pergunta qual versão, já no set Mundo ou EUA.
- **Os sons do SubRoc-3D são samples**: coloque o set de samples `subroc3d.zip` do MAME numa pasta `samples` ao lado do
  zip do jogo (ou em `/data/StereoStation/samples/`). Sem ele o jogo fica mudo.
- **Na estante**: uma aba Arcade, cada jogo num pôster (o flyer dele), e o gabinete dele quando você o inicia, se as
  suas imagens obtidas tiverem um.
- **Controles**: um toque no touchpad insere uma ficha, Options é Start. Continental Circus se dirige com o analógico
  esquerdo, R2 acelera e L2 freia.

## Destaques

- **3D também sem headset** (Configurações > Imagem > Vista 3D): óculos vermelho/ciano ou vermelho/azul, o modo lado a
  lado de uma TV 3D, a visão cruzada (não recomendada: cansa os olhos) ou 2D em qualquer TV.
- **Uma estante de caixas de verdade** em 3D, cada uma no tamanho real: estojos do Master System, caixas de papelão do
  NES, as caixas menores do Famicom e os estojos transparentes do Disk System com o disquete amarelo dentro. Quando um
  jogo começa, o cartucho desliza para fora, ou o estojo do Disk System se abre. Os jogos de arcade ficam em pé como
  pôsteres, os flyers deles.
- **A Light Phaser** para Missile Defense 3-D, apontada inclinando o controle, com a mira no headset também.
- **Abas**: Sega, Nintendo, Arcade e por região; a aba escolhida diz quantos jogos tem.
- **Os detalhes de cada jogo**: quem fez e quando, o sistema, o tipo de 3D e algumas linhas sobre ele.
- **Carregamento rápido do disquete**: as telas de carregamento e as trocas de lado do Disk System passam umas dez vezes
  mais rápido.
- **Saves em disquete**: o que os jogos do Disk System gravam nos disquetes (os melhores tempos do 3D Hot Rally) é
  guardado sozinho, como `<jogo>.ips` na pasta de saves. Nenhum dos cartuchos 3D tem save com bateria.
- **Estados salvos**, avanço rápido, capturas de tela, cronômetro de speedrun, configurações por jogo, perfis e tempo
  de jogo.
- **Jogos em servidores NFS**, em pendrives e no armazenamento estendido, além do console.
- Em inglês, francês, português do Brasil, espanhol e japonês.

## Também no app

- **As suas imagens obtidas**: capas, versos de caixa, capturas, telas de título e logotipos já obtidos com o Skraper,
  o Skyscraper, o ES-DE ou o RetroArch, ao lado dos seus jogos, são usados nas caixas e nos detalhes de cada jogo
  (Configurações > Biblioteca > Usar as imagens já obtidas ao lado dos jogos) (veja *Capas: obtenha as dos seus jogos
  com o Skraper*).
- **Capas baixadas**: capas, telas de título e imagens de jogo do libretro-thumbnails, para o que faltar nas suas
  imagens obtidas (veja *Capas*).
- **Nomes limpos**: as etiquetas do nome do arquivo ficam de fora, então
  `Highway Star (Japan) (En) (Famicom 3D System)` e `Rad Racer (1987-10)(Nintendo)(US)` aparecem como `Highway Star` e
  `Rad Racer`. A região aparece abaixo do nome; num arquivo sem região no nome, é a região onde o jogo foi lançado.
- **Configurações pelo celular**: todas as configurações também ficam numa página no navegador do seu celular ou
  computador, na mesma rede (ligue em Configurações > Sistema > Configurações no celular e escaneie o código QR); a
  configuração da primeira inicialização também pode ser feita por lá, uma página de cada vez (cada uma termina com
  Continue, a última com Done). Um novo compartilhamento NFS começa com o servidor e a pasta do anterior, como no
  console.
- **Oito temas**: os quatro do StereoStation (Stereo, o espaço profundo e o azul do logo; Anaglyph, claro, vermelho e
  ciano; SegaScope, preto e vermelho numa grade brilhante; Famicom 3D, vermelho profundo e dourado, sobre pedra) e
  Arcade, Bubblegum, Midnight e Terminal, cada um com as suas cores, fontes e estante.

## Do que você precisa

- **Um PS5 desbloqueado** com o [etaHEN](https://github.com/etaHEN/etaHEN) e o kstuff carregados.
- **O [ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, carregado a cada inicialização: ele põe o
  StereoStation na tela inicial a partir de `/data/homebrew/PPSA98648/`.
- **Um cliente FTP**, como o servidor FTP do etaHEN na porta 2121 com o FileZilla.
- **Os seus próprios jogos**, extraídos de cartuchos, disquetes e placas de arcade que você tem: `.sms` (ou `.bin`),
  `.nes` (ou `.unf`) e `.fds`, zipados ou não, e os jogos de arcade como zips do MAME 0.289.
- **Um headset PS VR2**, para o 3D para o qual ele foi feito (ou uma TV 3D, ou óculos anaglifos).
- **Para os jogos do Disk System, a BIOS do Disk System**, extraída do seu: `disksys.rom`. Os jogos de Master System,
  NES e Famicom não precisam de nenhuma.

> **Nenhuma BIOS, jogo ou outro dado protegido por direitos autorais vem com o StereoStation, e nenhum será fornecido.**

## Arquivos de BIOS

Coloque-a em `/data/StereoStation/bios/`:

| | Arquivo | Para |
|---|---|---|
| **Obrigatória** para os jogos do Disk System | `disksys.rom` (a BIOS do Famicom Disk System, 8 KB) | jogos do Famicom Disk System (`.fds`) |

## Primeiros passos

1. **Baixe** `StereoStation-PS5-v<versão>.zip` (por exemplo `StereoStation-PS5-v0.1.0.zip`) da
   [versão mais recente](https://github.com/JJBurtenshaw/StereoStation-PS5/releases/latest) e extraia: ele contém a
   pasta `PPSA98648`.
2. **Instale o app**: copie a pasta `PPSA98648` para `/data/homebrew/` por FTP e depois mude as permissões para `777`
   (no FileZilla: botão direito na pasta → *Permissões de arquivo* → `777`, aplicando às subpastas). Sem isso, o PS5
   diz *"Não é possível iniciar o jogo ou app"* (CE-107750-0).
3. **Reinicie o ShadowMountPlus** (ou o console). O StereoStation aparece na tela inicial.
4. **Abra o StereoStation uma vez.** Ele cria as pastas em `/data/StereoStation/` e abre uma configuração curta: o
   idioma, a página do PS VR2 e depois a configuração inteira pelo navegador do celular ou computador (escaneie o
   código QR mostrado e depois *Configuração concluída*) ou as páginas uma a uma no console. Apertar X em todas as
   páginas mantém as escolhas de sempre.
5. **Coloque a BIOS do Disk System** (para os jogos do Disk System) em `/data/StereoStation/bios/`, como `disksys.rom`.
6. **Coloque os seus jogos** em `/data/StereoStation/games/`, todos juntos ou em pastas suas:
   ```text
   /data/StereoStation/games/Space Harrier 3-D (USA, Europe).sms
   /data/StereoStation/games/Rad Racer (USA).nes
   /data/StereoStation/games/Tobidase Daisakusen (Japan).fds
   /data/StereoStation/games/subroc3d.zip
   ```
7. **Reinicie o StereoStation.** A estante abre com os seus jogos, e as capas são baixadas. Melhor ainda: obtenha as
   capas de verdade com o Skraper (*Capas: obtenha as dos seus jogos com o Skraper*, abaixo).

### Pastas

```text
/data/homebrew/PPSA98648/     o app
/data/StereoStation/
├── games/                    os seus jogos, todos juntos ou em pastas suas
├── bios/                     disksys.rom, para os jogos do Disk System
├── samples/                  subroc3d.zip, os samples do SubRoc-3D, se não estiverem ao lado do jogo
├── saves/                    o que os jogos do Disk System gravam nos disquetes: <jogo>.ips
├── states/                   estados salvos
├── covers/                   as suas próprias imagens de capa
├── logs/                     o registro da sessão (envie junto com relatos de bugs)
└── StereoStation.ini         configurações
```

Também lidas: em pendrives e no armazenamento estendido (`/mnt/usb0` a `/mnt/usb7`, `/mnt/ext0`, `/mnt/ext1`) uma
pasta `stereo/` ou `StereoStation/` (Configurações > Sistema > Pasta dos jogos nas unidades), e os compartilhamentos
NFS de Configurações > Sistema > Compartilhamentos NFS.

## Capas: obtenha as dos seus jogos com o Skraper

Os seus jogos ficam mais bonitos com as capas de verdade, então, se puder, obtenha as imagens com o
[Skraper](https://www.skraper.net/) (imagens do [ScreenScraper](https://www.screenscraper.fr/)) e deixe a pasta
`media` dele ao lado dos seus jogos: na pasta dos jogos ou na de cima. O StereoStation a usa antes de qualquer coisa
que baixe, mesmo com os downloads desligados, do console, de uma unidade ou de um compartilhamento NFS (Configurações >
Biblioteca > Usar as imagens já obtidas ao lado dos jogos, ligado por padrão). Selecione estas mídias no Skraper
(mostradas aqui para OutRun). Os nomes das pastas do Skraper nem sempre dizem o que contêm, então a tabela abaixo dá a
pasta de cada uma e onde o StereoStation a usa.

<p align="center">
  <img src="../../../docs/screenshots/skraper-media.png" width="100%" alt="As mídias do Skraper para OutRun: Box 2D, Box 2D (back), Box 2D (side), Support, Screenshot, Title screenshot e Wheel">
</p>

Ajuste o tamanho das imagens do Skraper para caber em 1920×1080, mantendo a proporção. As digitalizações grandes de
caixas ficam então com 1080 pixels de altura, o máximo que o StereoStation usa, e as imagens menores ficam como estão
no ScreenScraper (nunca são ampliadas).

<p align="center">
  <img src="../../../docs/screenshots/skraper-resize.png" width="63%" alt="O tamanho das imagens do Skraper: largura 1920, altura 1080, manter a proporção">
</p>

| No Skraper | Pasta em `media` | O que tem | Onde aparece |
|---|---|---|---|
| Box 2D | `box2dfront` (ou `covers`), ou `images` no formato Recalbox do Skraper (ao lado de uma pasta `mix`, ou com um checksum no nome) | frentes das caixas (o flyer de um jogo de arcade) | a frente de cada caixa na estante (o pôster de um jogo de arcade) |
| Box 2D (back), Box 2D (side) | `boxes` (ou `box2dback`, `box2dside`, `box2dtop`) | versos e laterais das caixas | L3 vira uma caixa para mostrar o verso; a lateral vai na lombada (Configurações > Biblioteca > Verso das caixas, Lombadas) |
| Support | `support` | **digitalizações de cartuchos e disquetes** (o gabinete de um jogo de arcade) | o cartucho que sai da caixa quando um jogo começa (o gabinete de um jogo de arcade, ao iniciar ou com Mostrar o gabinete) |
| Screenshot | `screenshot` | capturas de jogo | os detalhes de um jogo |
| Title screenshot | `screenshottitle` (ou `sstitle`) | telas de título | os detalhes de um jogo |
| Wheel | `wheels` (ou `wheel`) | logotipos | ao lado do nome do jogo selecionado (Configurações > Biblioteca > Logotipos dos jogos) |

As pastas do ES-DE (`covers`, `backcovers`, `physicalmedia`, `screenshots`, `titlescreens`, `marquees`) e do RetroArch
(`Named_Boxarts`, `Named_Snaps`, `Named_Titles`) também funcionam. O que faltar é baixado do libretro-thumbnails quando
Configurações > Biblioteca > Baixar capas faltantes está ligado: as do Master System, do NES (os cartuchos do Famicom
também), do Disk System e os flyers de arcade.

## Controles

| DualSense | Master System | NES e Famicom |
|---|---|---|
| Direcional (e o analógico esquerdo, se Analógico esquerdo como direcional estiver ligado) | Direcional | Direcional |
| X, Círculo | 1, 2 | B, A |
| Touchpad (um toque) | Pause (no console) | Select |
| Options | 1 (os jogos começam com ele) | Start |

**Light Phaser:** o Missile Defense 3-D recebe a pistola sozinho (Configurações > Controles > Pistola de luz). Aponte o
DualSense para a tela para mirar (sensor de movimento), R2 atira, segure L2 ou Quadrado para mirar fora da tela, R3
centraliza a mira de novo. A mira é desenhada na imagem do jogo, então aparece também no headset.

**Jogos de arcade:** um toque no touchpad insere uma ficha, Options é Start, X e Círculo são os botões 1 e 2 do jogo.
Continental Circus se dirige com o analógico esquerdo, R2 acelera e L2 freia.

**Durante um jogo**, segure o touchpad e aperte: R2 avanço rápido, Quadrado captura de tela, Triângulo iniciar/pausar
o cronômetro, Círculo zerá-lo. O menu do jogo (estados salvos, configurações) abre com os botões escolhidos em
Configurações > Controles > Menu do jogo: touchpad + R3, L3 + R3 ou Options + touchpad. No headset, segure Options por
um segundo para trazer a tela para a sua frente.

## Configurações que vale conhecer

- **Configurações > PS VR2**: Usar o PS VR2, o tamanho e a distância da tela, fixa no ambiente ou seguindo a cabeça, a
  estante em 3D e o fundo dela.
- **Configurações > Imagem**: a vista 3D na TV (2D, vermelho/ciano, vermelho/azul, TV 3D, visão cruzada) e o
  Alinhamento dos olhos, por jogo, para um fundo que pareça duplicado.
- **Configurações > Sistema**: Carregamento rápido do disquete (ligado por padrão), os compartilhamentos NFS.
- **Configurações > Controles**: a Light Phaser (Automática, ligada ou desligada) e a mira dela.
- **Configurações > Biblioteca**: os logotipos dos jogos, os versos das caixas, a animação do cartucho.
- **Por jogo**: aperte os gatilhos esquerdo e direito no topo das Configurações para mudar uma configuração só para um
  jogo.
- **Configurações > Sistema > Restaurar configurações de fábrica**: todas as configurações como quando o StereoStation
  foi instalado, e as configurações próprias de cada jogo removidas (os seus jogos, saves e estados salvos ficam). Ele
  pergunta antes. Depois de uma atualização as suas configurações são mantidas; este é o caminho de volta se algo der
  errado.

## Limitações conhecidas

- O headset precisa de um firmware do 5.50 ao 13.60 (testado no 13.40). Em outro firmware, o jogo roda na TV.
- Os jogos em 3D são encontrados pelo nome do arquivo: um jogo renomeado sem o título não aparece (os jogos de arcade:
  pelo nome do zip).
- Ainda sem trapaças, rebobinar ou run-ahead.
- Os estados salvos pertencem à versão do emulador que os criou: os de outra versão do StereoStation podem não carregar.
  Os saves sempre continuam valendo.

## Compilar a partir do código

No Linux ou no WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # a compilação baixa o driver Vulkan do PS5 com o gh
git clone <este repositório> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ e StereoStation-PS5-v<versão>.zip
```

A compilação clona o Gearsystem (`~/Gearsystem`), o Mesen (`~/Mesen`) e o MAME (`~/MAME`, o da libretro) ao lado do
repositório, nos commits em que esta versão foi testada, e compila do MAME só os drivers dos quatro jogos de arcade
(`tools/build-mame.sh`, cerca de 1000 arquivos: demora). `tests/stereo_cores_test.c` roda o Gearsystem e o Mesen num PC
e conta os quadros de cada olho; `tests/mame_stereo_test.c` faz o mesmo com os jogos de arcade.
[`docs/STEREOSTATION-3D.md`](../../../docs/STEREOSTATION-3D.md) explica como cada tipo de 3D funciona no código (em
inglês).

## Créditos

- **StereoStation-PS5**: JJBurtenshaw.
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**, o emulador de Master System, com o suporte aos SegaScope 3-D
  Glasses: Ignacio Sanchez (drhelius).
- **[Mesen](https://github.com/SourMesen/Mesen)**, o emulador de NES e Famicom: Sour.
- **[MAME](https://www.mamedev.org/)** ([o da libretro](https://github.com/libretro/mame)), o emulador de arcade: a
  equipe do MAME, sob a GPL (versão 2 ou posterior).
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, a interface: AngelXex.
- **PS VR2**: a biblioteca do headset, hmd2, do [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr), de
  Papyszoo. Nela: a preparação do headset e o envio dos quadros do [PS5VR](https://github.com/theghostonline/PS5VR)
  (Husam Osman); o ritmo dos quadros do [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2)
  (theghostonline); e o layout de memória em blocos dos buffers dos olhos, do renderizador por CPU do
  [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan) (mpereiraesaa), que o desenho dos olhos do StereoStation
  também usa.
- **Fontes dos temas**: Space Grotesk, Outfit, Tomorrow e Jura, SIL Open Font License 1.1.
- Todo o resto, com a licença: [`systems/stereo/THIRD-PARTY.txt`](../THIRD-PARTY.txt).

**Feito com IA.** As mudanças do StereoStation no SwanStationPS5 foram escritas com o Claude, da Anthropic, dirigidas e
testadas num PS5 e num PS VR2 por JJBurtenshaw. O logo e o fundo da tela inicial foram feitos com geração de imagens
por IA.

## Aviso legal

O StereoStation é software livre sob a GNU General Public License v3 ou posterior ([`LICENSE`](../../../LICENSE)),
assim como o Gearsystem, o Mesen e o SwanStationPS5; o MAME está sob a GPL v2 ou posterior. Nenhuma BIOS ou jogo vem
incluído: use extrações suas. Ele não tem ligação com a Sega, a Nintendo, a Namco, a Taito nem a Sony. Sega, Master
System e SegaScope são marcas da Sega; Nintendo, NES, Famicom e Famicom Disk System são marcas da Nintendo; Namco é uma
marca da Bandai Namco Entertainment; Taito é uma marca da Taito Corporation; PlayStation, PS5 e PS VR2 são marcas da
Sony Interactive Entertainment.
