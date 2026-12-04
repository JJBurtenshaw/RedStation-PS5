<p align="center"><img src="../art/stereostation-logo.png" width="240" alt="Logotipo do StereoStation"></p>

# StereoStation-PS5

**Os jogos em 3D do Master System e do NES, em 3D de verdade, no PS5 desbloqueado**, por JJBurtenshaw.

[English](../../../README.md) · [Français](README.fr.md) · Português · [Español](README.es.md) · [日本語](README.ja.md)

- **Os jogos:** no fim dos anos 1980, a Sega vendia os SegaScope 3-D Glasses para o Master System, e a Nintendo o
  Famicom 3D System no Japão. Alguns jogos americanos de NES usavam óculos vermelho e azul, ou uma lente escura, no
  lugar deles.
- **Onde ver o 3D:** num headset PS VR2, numa TV 3D, ou com óculos vermelho/ciano ou vermelho/azul. Numa TV comum, os
  jogos ficam em 2D.
- **Os emuladores:** [Gearsystem](https://github.com/drhelius/Gearsystem) (Master System) e
  [Mesen](https://github.com/SourMesen/Mesen) (NES, Famicom e Famicom Disk System), ambos precisos.
- **A interface:** [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) de AngelXex.
- **Outros jogos:** todos os outros jogos de Master System e NES também funcionam, em 2D.

> **Versão 0.1: primeira versão.** Os jogos 3D abaixo foram testados num PC. Os testes no PS5 e no PS VR2 estão em
> andamento.

## Precisão em primeiro lugar

- **O 3D é o do próprio jogo.** O StereoStation não acrescenta nem adivinha profundidade. O olho esquerdo vê exatamente
  o que o jogo desenhou para o olho esquerdo, e o direito o que ele desenhou para o direito.
- **Nenhum quadro perdido.** Os óculos originais trocavam de olho 60 vezes por segundo. O StereoStation mostra cada
  quadro ao olho a que ele se destinava.
- **Emuladores precisos, quase sem mudanças.** O suporte aos SegaScope do próprio Gearsystem é usado como está. O Mesen
  tem um único pequeno acréscimo, para dizer a qual olho vai cada quadro do Famicom 3D (`cores/mesen/patches/`).

## Jogos 3D suportados

São todos os jogos 3D lançados para esses consoles até 1991.

- O StereoStation os reconhece pelo nome do arquivo: mantenha o título do jogo nele, por exemplo `Rad Racer (USA).nes`
  ou `Highway Star (Japan).nes`.
- Alguns jogos começam em 2D e esperam que você ligue o 3D com um botão. O StereoStation liga por você: todos ficam em
  3D logo de cara.

### Master System (SegaScope 3-D Glasses)

| Jogo | O que o StereoStation faz |
|---|---|
| Blade Eagle 3-D | Nada a mais: em 3D desde o início |
| Maze Hunter 3-D | Nada a mais: em 3D desde o início |
| Out Run 3-D | Nada a mais: em 3D desde o início |
| Poseidon Wars 3-D | Nada a mais: em 3D desde o início |
| Space Harrier 3-D | Nada a mais: em 3D desde o início |
| Zaxxon 3-D | Nada a mais: em 3D desde o início |
| Missile Defense 3-D | Em 3D desde o início, mas precisa da pistola Light Phaser, que ainda não é suportada. Dá para ver, mas não para jogar |
| Line of Fire | O modo 3D é escondido: é preciso segurar os botões 1 e 2 enquanto o console liga. O StereoStation faz isso por você: não aperte nada até aparecer a tela de título |

- Em todos os jogos de Master System, a faixa vazia à esquerda da tela também fica escondida, e a imagem fica em 4:3.

### Famicom (Famicom 3D System)

| Jogo | Sistema | O que o StereoStation faz |
|---|---|---|
| Attack Animal Gakuen | Famicom | Nada a mais: em 3D desde o início |
| Cosmic Epsilon | Famicom | Nada a mais: em 3D desde o início |
| Falsion | Disk System | Nada a mais: o 3D já vem escolhido na tela de título |
| Highway Star (o Rad Racer japonês) | Famicom | Liga o 3D do jogo durante as corridas. Fica desligado nos menus e no mapa da pista, que ficam errados em 3D |
| JJ (Tobidase Daisakusen Part II) | Famicom | Liga o 3D do jogo desde o início |
| Famicom Grand Prix II: 3D Hot Rally | Disk System | Liga o 3D do jogo. O jogo só desenha a barra de status para o olho direito, então o StereoStation a copia também para o esquerdo |
| Fuuun Shourin Ken: Ankoku no Maou | Disk System | Liga o 3D do jogo desde o início (normalmente é preciso segurar A ao apertar Start na tela de título) |

### NES e Disk System (óculos vermelho e azul)

- Esses jogos mostram uma imagem vermelha para o olho esquerdo e uma azul para o direito, uma depois da outra.
- O StereoStation percebe isso e manda os quadros vermelhos para o olho esquerdo e os azuis para o direito, ambos em
  cinza.
- Você tem o 3D sem a cintilação e sem as lentes coloridas.
- Quando o jogo sai do modo 3D, a imagem volta às cores normais.

| Jogo | Sistema | O que o StereoStation faz |
|---|---|---|
| 3-D WorldRunner | NES | Liga o 3D do jogo desde o início e separa os quadros vermelhos e azuis |
| Rad Racer | NES | Liga o 3D do jogo durante as corridas (como no Highway Star) e separa os quadros vermelhos e azuis. O Rad Racer II não tem 3D e fica como está |
| Tobidase Daisakusen | Disk System | O 3-D WorldRunner japonês: igual ao de cima |

### Orb-3D (NES): o efeito Pulfrich

- O Orb-3D vinha com óculos de uma lente transparente e uma escura. O jogo em si é plano.
- A lente escura faz aquele olho ver tudo uma fração de segundo depois, então o que se move para os lados parece estar
  em outra profundidade.
- O StereoStation cria o mesmo efeito sem a lente escura: o olho direito vê a imagem de dois quadros antes (1/30 de
  segundo).
- Os dois olhos recebem a imagem completa e clara.

### Todos os outros jogos

- Todos os outros jogos de Master System, NES, Famicom e Disk System rodam normalmente, em 2D.

## Ver em 3D

Escolha como ver o 3D em **Configurações > Imagem > Vista 3D**:

| Vista 3D | Use com | O que você vê |
|---|---|---|
| **PS VR2** (Configurações > PS VR2) | um headset PS VR2 | o jogo em 3D numa tela grande à sua frente |
| **2D** | qualquer TV | o jogo, plano |
| **Óculos vermelho/ciano**, **Óculos vermelho/azul** | óculos anáglifos | o jogo em 3D |
| **TV 3D** | uma TV ou monitor 3D no modo lado a lado | o jogo em 3D |
| **Olhos cruzados** | sem óculos | duas imagens lado a lado: cruze os olhos até elas se sobreporem. Não recomendado, pois cansa a vista |

### Usar o PS VR2

- **Ligar:** Configurações > PS VR2 > Usar o PS VR2 (ou na página PS VR2 na primeira vez que abrir o app).
- **Depois:** sempre que o headset estiver conectado e ligado, o jogo aparece nele.
- **A TV** continua mostrando o jogo em 2D. A Vista 3D fica bloqueada enquanto Usar o PS VR2 estiver ligado.
- **A tela** fica parada na sala, então você pode olhar ao redor. Segure **Options** por um segundo para trazê-la de
  volta à sua frente.
- **Tamanho da tela, Distância e Tela** (fixa na sala, ou seguindo a cabeça) ficam nas mesmas configurações.
- **A estante e os menus** também aparecem no headset, com as caixas em 3D.
- **Desligue o headset** e o jogo continua na TV.
- **Firmware:** o headset funciona nos firmwares 5.50 a 13.60 (testado no 13.40). Em outro firmware, o jogo aparece na
  TV como sempre.

### Se o cenário parecer duplicado

- Abra o menu do jogo durante a partida e vá em **Configurações > Imagem > Alinhamento dos olhos**.
- Mova o controle até o cenário se alinhar.
- Cada jogo guarda a sua configuração.

## Do que você precisa

- **Um PS5 desbloqueado** com [etaHEN](https://github.com/etaHEN/etaHEN) e kstuff carregados.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, carregado a cada inicialização. Ele coloca o
  StereoStation na tela inicial.
- **Um cliente FTP**, como o FileZilla, conectado ao servidor FTP do etaHEN (porta 2121).
- **Os seus próprios jogos**, copiados dos seus cartuchos e disquetes: `.sms` ou `.bin` (Master System), `.nes` ou
  `.unf` (NES e Famicom), `.fds` (Disk System). Em zip ou não.
- **Só para jogos de Disk System**: a BIOS do Disk System, `disksys.rom`.
- **Para o 3D**: um headset PS VR2, uma TV ou monitor 3D com modo lado a lado, ou óculos vermelho/ciano ou
  vermelho/azul.

> **Nenhum jogo, BIOS ou outro arquivo protegido vem com o StereoStation, e nenhum será fornecido.**

## Instalação

1. **Baixe** `StereoStation-PS5-v<versão>.zip` da
   [versão mais recente](https://github.com/JJBurtenshaw/StereoStation-PS5/releases/latest) e descompacte. Dentro há
   uma pasta chamada `PPSA98648`.
2. **Copie a pasta `PPSA98648`** para `/data/homebrew/` no PS5, por FTP.
3. **Mude as permissões da pasta para `777`.** No FileZilla: clique com o botão direito na pasta, *Permissões de
   arquivo*, digite `777` e marque a opção de aplicar às subpastas.
4. **Reinicie o ShadowMountPlus** (ou o console). O StereoStation aparece na tela inicial.
5. **Abra o StereoStation uma vez.** Ele cria as pastas em `/data/StereoStation/` e guia você numa configuração rápida.
6. **Copie os seus jogos** para `/data/StereoStation/games/`. Pode usar subpastas. Para jogos de Disk System, copie
   também o `disksys.rom` para `/data/StereoStation/bios/`.
7. **Reinicie o StereoStation.** Os seus jogos estão na estante.

- **Outros lugares para os jogos:** um pendrive ou o armazenamento estendido, numa pasta `StereoStation` ou `stereo`, ou
  um compartilhamento de rede (Configurações > Sistema > Compartilhamentos NFS).

### Pastas

```text
/data/homebrew/PPSA98648/     o app
/data/StereoStation/
├── games/                    os seus jogos
├── bios/                     disksys.rom, para jogos de Disk System
├── saves/                    saves
├── saves-export/             saves exportados pela tela Saves
├── import/                   arquivos .sav para importar
├── states/                   save states
├── covers/                   as suas próprias capas
├── logs/                     o registro (envie com os relatos de bugs)
└── StereoStation.ini         configurações
```

## Controles

| DualSense | Master System | NES e Famicom |
|---|---|---|
| Direcional (ou analógico esquerdo) | direcional | direcional |
| X, Círculo | 1, 2 | B, A |
| Create | Pause | Select |
| Options | 1 (para começar um jogo) | Start |

- **Durante um jogo**, segure o touchpad e aperte:
  - R2: avanço rápido
  - Quadrado: captura de tela
  - Triângulo: iniciar ou pausar o cronômetro; Círculo: zerá-lo
- **O menu do jogo** (save states, configurações) abre com os botões escolhidos em Configurações > Controles > Menu do
  jogo.
- **No headset**, segure Options por um segundo para trazer a tela de volta à sua frente.

## Configurações úteis

- **Alinhamento dos olhos** (Configurações > Imagem): corrige um cenário duplicado. Ajuste para cada jogo, pelo menu do
  jogo.
- **Carregamento rápido do disquete** (Configurações > Sistema, ligado por padrão): as telas de carregamento e as trocas
  de disquete do Disk System ficam umas dez vezes mais rápidas.
- **Logotipos dos jogos** (Configurações > Biblioteca): mostra o logotipo do jogo ao lado do nome.

## A estante

- **Cada jogo na sua caixa de verdade, no tamanho real**: estojos de encaixe no Master System, caixas de papelão no NES,
  as caixas japonesas menores no Famicom, e estojos transparentes com o disquete amarelo no Disk System. Ao começar um
  jogo, o cartucho sai (ou o estojo do Disk System se abre).
- **Abas**: Todos os jogos, Jogados recentemente, Favoritos, **Sega**, **Nintendo**, e uma por região. Troque com L1
  e R1.
- **Nomes limpos**: nomes longos como `Rad Racer (1987-10)(Nintendo)(US)` aparecem como `Rad Racer (US)`.
- **Capas**: o StereoStation ainda não baixa capas. Se você obtiver as imagens dos seus jogos com o
  [Skraper](https://www.skraper.net/) (ou Skyscraper, ES-DE, RetroArch) e guardá-las ao lado dos jogos, ele usa as
  capas, versos de caixa, capturas, telas de título e logotipos.

## Temas

| Tema | Visual |
|---|---|
| **Estéreo** (padrão) | o espaço azul escuro, as caixas sobre um chão escuro |
| **Anáglifo** | claro: branco com vermelho e ciano, capas em grade |
| **SegaScope** | preto e vermelho, as caixas sobre uma grade vermelha luminosa |
| **Famicom 3D** | vermelho profundo e dourado, as caixas sobre pedra |
| Arcade, Bubblegum, Midnight, Terminal | synthwave, cores de bala, preto total para telas OLED, terminal verde |

## Saves

- **Nenhum dos jogos 3D** usa bateria de save.
- **Os jogos de Disk System** podem salvar no próprio disquete, e alguns guardam recordes assim. Isso fica na pasta
  `saves` como `<jogo>.ips`, e volta para o disquete na próxima vez que você jogar.
- **Os save states** funcionam em todos os jogos.
- **Outros jogos** com bateria de save salvam em `<jogo>.sav`, na pasta `saves`. A tela Saves pode exportá-los,
  importá-los e apagá-los.

## Também no app

- Save states, avanço rápido, capturas de tela, cronômetro de speedrun, configurações por jogo, perfis e tempo de jogo.
- Jogos num compartilhamento de rede, pendrive ou armazenamento estendido, além do console.
- Mude qualquer configuração pelo navegador do celular ou do computador (Configurações > Sistema > Configurações no
  celular).
- Inglês, francês, português, espanhol e japonês.

## Compilar a partir do código-fonte

No Linux ou no WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # a compilação baixa o driver Vulkan do PS5 com o gh
git clone <este repositório> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ e StereoStation-PS5-v<versão>.zip
```

- A compilação baixa o Gearsystem (`~/Gearsystem`) e o Mesen (`~/Mesen`) nas versões testadas com esta versão.
- `tests/stereo_cores_test.c` roda os dois emuladores num PC.
- [docs/STEREOSTATION-3D.md](../../../docs/STEREOSTATION-3D.md) explica (em inglês) como cada tipo de 3D funciona no
  código.

## Créditos

- **StereoStation-PS5**: JJBurtenshaw.
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**, o emulador de Master System, com o suporte aos SegaScope:
  Ignacio Sanchez (drhelius).
- **[Mesen](https://github.com/SourMesen/Mesen)**, o emulador de NES e Famicom: Sour.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, a interface: AngelXex.
- **Suporte ao PS VR2**: hmd2, a biblioteca do headset do [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr)
  de Papyszoo, que se baseia no [PS5VR](https://github.com/theghostonline/PS5VR) (Husam Osman), no
  [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2) (theghostonline) e no
  [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan) (mpereiraesaa).
- **Fontes dos temas**: Space Grotesk, Outfit, Tomorrow e Jura (SIL Open Font License 1.1).
- Licenças de terceiros: [THIRD-PARTY.txt](../THIRD-PARTY.txt).
