<p align="center"><img src="../art/stereostation-logo.png" width="240" alt="StereoStation のロゴ"></p>

# StereoStation-PS5

**マスターシステムとファミコンの 3D ゲームを、本物の立体視で。脱獄済み PS5 向け**　JJBurtenshaw 作

[English](../../../README.md) · [Français](README.fr.md) · [Português](README.pt.md) · [Español](README.es.md) · 日本語

- **ゲーム：** 1980 年代の終わり、セガはマスターシステム用のセガスコープ 3-D グラスを、任天堂は日本でファミコン 3D
  システムを発売しました。アメリカの NES では、赤と青のメガネや、片側だけ暗いレンズのメガネを使うゲームもありました。
- **3D で見られる場所：** PS VR2 ヘッドセット、3D テレビ、赤/シアンまたは赤/青のメガネ。普通のテレビでは 2D で
  遊べます。
- **エミュレーター：** [Gearsystem](https://github.com/drhelius/Gearsystem)（マスターシステム）と
  [Mesen](https://github.com/SourMesen/Mesen)（NES・ファミコン・ディスクシステム）。どちらも高精度です。
- **画面：** AngelXex の [SwanStationPS5](https://github.com/darkxex/SwanStationPS5)。
- **ほかのゲーム：** マスターシステムと NES のほかのゲームも、すべて 2D で遊べます。

> **バージョン 0.1：最初のリリース。** 下の 3D ゲームは PC でテスト済みです。PS5 と PS VR2 でのテストは進行中です。

## 正確さを第一に

- **3D はゲーム本来のもの。** StereoStation は奥行きを付け足したり推測したりしません。左目にはゲームが左目用に
  描いたものを、右目には右目用に描いたものを、そのまま見せます。
- **フレームを失いません。** 元のメガネは 1 秒に 60 回左右を切り替えていました。StereoStation はすべてのフレームを、
  そのフレームの目に見せます。
- **高精度なエミュレーターを、ほぼそのまま。** Gearsystem 自身のセガスコープ対応をそのまま使います。Mesen には、
  ファミコン 3D の各フレームがどちらの目用かを知らせる小さな追加が 1 つだけあります（`cores/mesen/patches/`）。

## 対応する 3D ゲーム

1991 年までにこれらのゲーム機で発売された 3D ゲームは、これですべてです。

- StereoStation はファイル名の英字表記でゲームを判別します。ファイル名に英字のタイトルを残してください。例：
  `Rad Racer (USA).nes`、`Highway Star (Japan).nes`、`Tobidase Daisakusen (Japan).fds`。
- 2D で始まり、ボタン操作で 3D にするゲームもあります。StereoStation が代わりに 3D にするので、どれもすぐに 3D で
  遊べます。

### マスターシステム（セガスコープ 3-D グラス）

| ゲーム | StereoStation の対応 |
|---|---|
| Blade Eagle 3-D | 特になし：最初から 3D |
| Maze Hunter 3-D | 特になし：最初から 3D |
| Out Run 3-D | 特になし：最初から 3D |
| Poseidon Wars 3-D | 特になし：最初から 3D |
| Space Harrier 3-D | 特になし：最初から 3D |
| Zaxxon 3-D | 特になし：最初から 3D |
| Missile Defense 3-D | 最初から 3D。ただしライトフェイザー（光線銃）が必要で、まだ対応していないため、見ることはできても遊べません |
| Line of Fire | 3D モードは隠しモードで、本体の電源を入れるときにボタン 1 と 2 を押し続けます。StereoStation が代わりに押すので、タイトル画面が出るまで何も押さないでください |

- マスターシステムのゲームはすべて、画面左端の空白の帯を隠し、4:3 で表示します。

### ファミコン（ファミコン 3D システム）

| ゲーム | 機種 | StereoStation の対応 |
|---|---|---|
| アタックアニマル学園（Attack Animal Gakuen） | ファミコン | 特になし：最初から 3D |
| コズミックイプシロン（Cosmic Epsilon） | ファミコン | 特になし：最初から 3D |
| ファルシオン（Falsion） | ディスクシステム | 特になし：タイトル画面で最初から 3D が選ばれています |
| ハイウェイスター（Highway Star、日本版の Rad Racer） | ファミコン | レース中にゲームの 3D をオンにします。メニューとコースマップは 3D だと乱れるので、オフのままです |
| JJ（Tobidase Daisakusen Part II） | ファミコン | 最初からゲームの 3D をオンにします |
| ファミコングランプリ II 3D ホットラリー（3D Hot Rally） | ディスクシステム | ゲームの 3D をオンにします。ゲームはステータスバーを右目にしか描かないので、StereoStation が左目にもコピーします |
| 風雲少林拳 暗黒の魔王（Ankoku no Maou） | ディスクシステム | 最初からゲームの 3D をオンにします（本来はタイトル画面で A を押しながらスタート） |

### NES とディスクシステム（赤と青のメガネ）

- これらのゲームは、左目用の赤い画像と右目用の青い画像を交互に表示します。
- StereoStation はそれを見分け、赤いフレームを左目に、青いフレームを右目に、どちらもグレーで送ります。
- ちらつきも色付きメガネもなしで 3D になります。
- ゲームが 3D モードをやめると、画像は普通のカラーに戻ります。

| ゲーム | 機種 | StereoStation の対応 |
|---|---|---|
| 3-D WorldRunner | NES | 最初からゲームの 3D をオンにし、赤と青のフレームを分けます |
| Rad Racer | NES | レース中にゲームの 3D をオンにし（ハイウェイスターと同じ）、赤と青のフレームを分けます。Rad Racer II には 3D がないので何もしません |
| とびだせ大作戦（Tobidase Daisakusen） | ディスクシステム | 日本版の 3-D WorldRunner：上と同じです |

### Orb-3D（NES）：プルフリッヒ効果

- Orb-3D には、片側が透明、片側が暗いレンズのメガネが付いていました。ゲーム自体は平面です。
- 暗いレンズの側の目には何もかもが一瞬遅れて見えるので、横に動くものが違う奥行きに見えます。
- StereoStation は暗いレンズなしで同じ効果を作ります：右目には 2 フレーム前（1/30 秒前）の画像を見せます。
- どちらの目にも、明るいままの画像が見えます。

### ほかのゲームすべて

- ほかのマスターシステム、NES、ファミコン、ディスクシステムのゲームは、すべて普通に 2D で遊べます。

## 3D で見る

**設定 > 表示 > 3D 表示** で、3D の見え方を選びます。

| 3D 表示 | 使うもの | 見え方 |
|---|---|---|
| **PS VR2**（設定 > PS VR2） | PS VR2 ヘッドセット | 目の前の大きなスクリーンに 3D で |
| **2D** | どのテレビでも | 平面で |
| **赤/シアンのメガネ**、**赤/青のメガネ** | アナグリフメガネ | 3D で |
| **3D テレビ** | サイドバイサイド表示の 3D テレビ・モニター | 3D で |
| **交差法** | メガネなし | 2 つの画像を並べて表示。寄り目にして重ねて見ます。目が疲れるのでおすすめしません |

### PS VR2 を使う

- **オンにする：** 設定 > PS VR2 > PS VR2 を使う（初回起動時の PS VR2 ページでも設定できます）。
- **そのあと：** ヘッドセットをつないで電源を入れると、いつでもゲームがその中に映ります。
- **テレビ** にはゲームが 2D で映り続けます。PS VR2 を使うがオンの間、3D 表示は変えられません。
- **スクリーン** は部屋に固定されるので、周りを見回せます。**オプション** を 1 秒押し続けると、正面に戻ります。
- **画面の大きさ、距離、画面**（部屋に固定、または頭に追従）も同じ設定にあります。
- **棚とメニュー** もヘッドセットに映り、ケースは 3D で並びます。
- **ヘッドセットの電源を切っても**、ゲームはテレビで続きます。
- **ファームウェア：** ヘッドセットはファームウェア 5.50〜13.60 で使えます（13.40 でテスト済み）。それ以外では、
  いつもどおりテレビに映ります。

### 背景が二重に見えるとき

- ゲーム中にゲームメニューを開き、**設定 > 表示 > 左右の目の位置合わせ** に進みます。
- 背景が重なるまでスライダーを動かします。
- ゲームごとに保存されます。

## 必要なもの

- **脱獄済みの PS5**：[etaHEN](https://github.com/etaHEN/etaHEN) と kstuff を読み込んだもの。
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**：起動のたびに読み込みます。StereoStation を
  ホーム画面に置きます。
- **FTP クライアント**：たとえば FileZilla で etaHEN の FTP サーバー（ポート 2121）に接続します。
- **自分のゲーム**：自分のカートリッジやディスクから吸い出したもの。`.sms` か `.bin`（マスターシステム）、`.nes` か
  `.unf`（NES・ファミコン）、`.fds`（ディスクシステム）。zip でもそのままでも構いません。
- **ディスクシステムのゲームのみ**：ディスクシステムの BIOS、`disksys.rom`。
- **3D のために**：PS VR2 ヘッドセット、サイドバイサイド表示のある 3D テレビ・モニター、または赤/シアンか赤/青の
  メガネ。

> **StereoStation にはゲーム、BIOS、その他の著作権のあるファイルは含まれておらず、今後も提供されません。**

## インストール

1. [最新リリース](https://github.com/JJBurtenshaw/StereoStation-PS5/releases/latest)から
   `StereoStation-PS5-v<バージョン>.zip` を**ダウンロード**して展開します。中に `PPSA98648` フォルダがあります。
2. **`PPSA98648` フォルダ** を FTP で PS5 の `/data/homebrew/` にコピーします。
3. **フォルダの権限を `777` にします。** FileZilla ではフォルダを右クリック →「ファイルのパーミッション」→ `777` を
   入力し、サブディレクトリにも適用します。
4. **ShadowMountPlus を再起動**します（または本体を再起動）。ホーム画面に StereoStation が現れます。
5. **StereoStation を一度起動**します。`/data/StereoStation/` にフォルダが作られ、短い初期設定が始まります。
6. **ゲームを `/data/StereoStation/games/` にコピー**します。サブフォルダも使えます。ディスクシステムのゲームには、
   `disksys.rom` も `/data/StereoStation/bios/` にコピーします。
7. **StereoStation を再起動**します。棚にゲームが並びます。

- **ほかの置き場所：** USB ドライブや拡張ストレージの `StereoStation` または `stereo` フォルダ、またはネットワーク
  共有（設定 > システム > NFS共有）。

### フォルダ

```text
/data/homebrew/PPSA98648/     アプリ本体
/data/StereoStation/
├── games/                    ゲーム
├── bios/                     disksys.rom（ディスクシステムのゲーム用）
├── saves/                    セーブ
├── saves-export/             セーブ画面から書き出したセーブ
├── import/                   読み込む .sav ファイル
├── states/                   ステートセーブ
├── covers/                   自分で用意したカバー画像
├── logs/                     ログ（不具合報告のときに添えてください）
└── StereoStation.ini         設定
```

## 操作

| DualSense | マスターシステム | NES・ファミコン |
|---|---|---|
| 方向キー（または左スティック） | 方向ボタン | 方向ボタン |
| ×、○ | 1、2 | B、A |
| クリエイト | ポーズ | セレクト |
| オプション | 1（ゲームを始める） | スタート |

- **ゲーム中**は、タッチパッドを押したまま次を押します：
  - R2：早送り
  - □：スクリーンショット
  - △：タイマーの開始/一時停止、○：タイマーのリセット
- **ゲームメニュー**（ステートセーブ、設定）は、設定 > 操作 > ゲームメニュー で選んだボタンで開きます。
- **ヘッドセットでは**、オプションを 1 秒押し続けるとスクリーンが正面に戻ります。

## 便利な設定

- **左右の目の位置合わせ**（設定 > 表示）：背景が二重に見えるのを直します。ゲームごとに、ゲームメニューから設定します。
- **ディスクの高速読み込み**（設定 > システム、標準でオン）：ディスクシステムの読み込み画面とディスクの切り替えが
  約 10 倍速になります。
- **ゲームのロゴ**（設定 > ライブラリ）：ゲーム名の横にロゴを表示します。

## 棚

- **どのゲームも実物大の本物のケースで**：マスターシステムはスナップケース、NES は紙箱、ファミコンはひと回り小さい
  日本の箱、ディスクシステムは黄色いディスクが入った透明ケース。ゲームを始めると、カートリッジが出てきます
  （ディスクシステムはケースが開きます）。
- **タブ**：すべてのゲーム、最近プレイ、お気に入り、**セガ**、**任天堂**、地域別。L1 と R1 で切り替えます。
- **すっきりした名前**：`Rad Racer (1987-10)(Nintendo)(US)` のような長い名前は `Rad Racer (US)` と表示されます。
- **カバー**：StereoStation はまだカバーをダウンロードしません。[Skraper](https://www.skraper.net/)（または
  Skyscraper、ES-DE、RetroArch）で画像を取得してゲームの横に置くと、カバー、箱の裏、スクリーンショット、タイトル画面、
  ロゴが使われます。

## テーマ

| テーマ | 見た目 |
|---|---|
| **ステレオ**（標準） | 暗い青の宇宙、暗い床の上にケース |
| **アナグリフ** | 明るい画面：白に赤とシアン、カバーをグリッド表示 |
| **セガスコープ** | 黒と赤、光る赤いグリッドの上にケース |
| **ファミコン 3D** | 深い赤と金、石の上にケース |
| Arcade、Bubblegum、Midnight、Terminal | シンセウェイブ、キャンディカラー、有機 EL 向けの真っ黒、緑の端末 |

## セーブ

- **3D ゲームには**、バッテリーバックアップのセーブはありません。
- **ディスクシステムのゲーム** は自分のディスクにセーブでき、ハイスコアやベストタイムを残すものがあります。これは
  `saves` フォルダに `<ゲーム>.ips` として保存され、次に遊ぶときディスクに戻されます。
- **ステートセーブ** はどのゲームでも使えます。
- **ほかのゲーム** でバッテリーバックアップのあるものは、`saves` フォルダの `<ゲーム>.sav` にセーブします。セーブ画面で
  書き出し、読み込み、削除ができます。

## そのほかの機能

- ステートセーブ、早送り、スクリーンショット、スピードラン用タイマー、ゲームごとの設定、プロフィール、プレイ時間。
- ネットワーク共有、USB ドライブ、拡張ストレージのゲームにも、本体のゲームと同じく対応。
- スマホやパソコンのブラウザーから、どの設定も変えられます（設定 > システム > スマホから設定）。
- 英語、フランス語、ポルトガル語、スペイン語、日本語。

## ソースからのビルド

Linux または WSL（Ubuntu 24.04）で：

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # ビルド時に gh で PS5 の Vulkan ドライバーを取得します
git clone <このリポジトリ> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ と StereoStation-PS5-v<バージョン>.zip
```

- ビルドは、このリリースでテストしたバージョンの Gearsystem（`~/Gearsystem`）と Mesen（`~/Mesen`）を取得します。
- `tests/stereo_cores_test.c` は 2 つのエミュレーターを PC で動かします。
- 3D の種類ごとのコードの仕組みは [docs/STEREOSTATION-3D.md](../../../docs/STEREOSTATION-3D.md)（英語）にあります。

## クレジット

- **StereoStation-PS5**：JJBurtenshaw
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**（マスターシステムのエミュレーター、セガスコープ対応）：
  Ignacio Sanchez（drhelius）
- **[Mesen](https://github.com/SourMesen/Mesen)**（NES・ファミコンのエミュレーター）：Sour
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**（画面）：AngelXex
- **PS VR2 対応**：Papyszoo の [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) のヘッドセット用ライブラリ
  hmd2。[PS5VR](https://github.com/theghostonline/PS5VR)（Husam Osman）、
  [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2)（theghostonline）、
  [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan)（mpereiraesaa）を元にしています。
- **テーマのフォント**：Space Grotesk、Outfit、Tomorrow、Jura（SIL Open Font License 1.1）
- 他者のライセンス：[THIRD-PARTY.txt](../THIRD-PARTY.txt)
