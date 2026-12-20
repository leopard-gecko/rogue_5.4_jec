# Rogue 5.4 JEC — macOS / Linux

[English](README_mac_linux_en.md) | [【運命の洞窟】への案内書](rogue_ja.html) | [テキスト版](rogue_ja.txt)

Homebrewでインストールする方法と、ソースコードからビルドする方法のいずれでも利用できます。

UTF-8対応のターミナルを使用し、ウィンドウのサイズを80列×24行以上にしてください。ゲーム領域は80×24です。

## Homebrewでインストールする

Homebrewを利用している場合は、以下のコマンドでインストールできます。

```sh
brew install leopard-gecko/game/rogue54
```

他のバージョンとセーブデータが混在しないように、専用の作業ディレクトリを用意してから起動してください。

```sh
mkdir -p "$HOME/Games/Rogue54"
cd "$HOME/Games/Rogue54"
rogue54
```

ウィザード対応版を利用する場合も、専用の作業ディレクトリから起動してください。

```sh
brew install leopard-gecko/game/rogue54-wizard
rogue54-wizard
```

Homebrew本家の `rogue` と共存できます。

## ソースコードからビルドする

### ソースコードの取得

[Releases](https://github.com/leopard-gecko/rogue_5.4_jec/releases) から `rogue-src.tar.gz` をダウンロードしてください。ダウンロードしたファイルのあるディレクトリで以下を実行すると、ソースコードを展開できます。

```sh
tar -xzf rogue-src.tar.gz
cd Rogue54_JEC
```

### macOSでの準備

Xcode Command Line Toolsがインストールされていない場合は、以下のコマンドでインストールしてください。

```sh
xcode-select --install
```

### Linuxでの準備

Debian・Ubuntuの場合は、以下のパッケージをインストールしてください。

```sh
sudo apt update
sudo apt install build-essential libncurses-dev libcrypt-dev
```

### ビルドと起動（macOS / Linux 共通）

展開したソースコードのディレクトリで、以下のコマンドを実行します。

```sh
make
```

ビルドが完了すると、実行ファイル `rogue` が作成されます。

```sh
./rogue
```

インストール作業を行わなくても、そのままゲームを遊ぶことができます。

## セーブデータとスコア

既定では、ゲームを起動したディレクトリに以下のファイルが作成されます。書き込み可能なディレクトリから起動してください。

| ファイル名 | 内容 |
|---|---|
| `rogue.save` | セーブデータ |
| `rogue.scr` | スコアデータ |

5.4.5のセーブデータ・スコアとは互換性がありません。他のバージョンとは作業ディレクトリを分けてください。通常版とウィザード対応版では、セーブは保存した版で再開してください。既定のファイル名が同じ場合、スコアは共用できます。

| 操作 | Homebrew版 | ソースからのビルド版 |
|---|---|---|
| 新しいゲームを開始 | `rogue54` | `./rogue` |
| 保存したゲームを再開 | `rogue54 -r` | `./rogue -r` |
| スコア一覧を表示 | `rogue54 -s` | `./rogue -s` |
| 別のセーブから再開 | `rogue54 '冒険者.save'` | `./rogue '冒険者.save'` |

ウィザード対応版では `rogue54` を `rogue54-wizard` に読み替えてください。

プレイ中は S で保存、Q で終了します。通常の再開に成功するとセーブは削除されます。ゲーム終了時にスコア画面で r を押すと再プレイできます。

## 設定

```sh
ROGUEOPTS=language=ja ./rogue
ROGUEOPTS=language=en,nocolor ./rogue
ROGUEOPTS='language=ja,name=冒険者,fruit=りんご' ./rogue
```

Homebrew版の場合は `./rogue` を `rogue54` または `rogue54-wizard` に読み替えてください。

複数の設定はカンマで区切ります。表示言語を省略するか `language=auto` とすると、ロケールに応じて日本語または英語になります。カラーは既定で有効、プレイ中のカーソル表示は既定で無効です。主な設定とゲーム内の操作は[【運命の洞窟】への案内書](rogue_ja.html)をご覧ください。日本語表示にはUTF-8ロケールとワイド文字対応のcursesが必要です。

## 任意のビルド設定とインストール

### ウィザード機能付きビルド

```sh
make wizard
```

実行ファイルは通常版と同じ `rogue` です。別名で作成するには `make wizard PROGRAM=rogue54-wizard` と指定できます（既定のセーブ・スコアファイル名も変更されます）。

通常版に戻す場合は `make` を実行してください。ウィザード機能付きのままインストールするには `make MASTER=1 install` と指定します。

### 実行ファイル名の変更

ソースコードからビルドする際、実行ファイル名を `rogue54` に変更するには、以下のように指定します。

```sh
make PROGRAM=rogue54
./rogue54
```

この指定はビルド時にのみ適用されます。既定のセーブファイル名も `rogue54.save`、スコアファイル名も `rogue54.scr` に変わります。既存のファイルは自動的には移動・改名されません。

### 通常のインストール

ソースコードのディレクトリで以下を実行すると、実行ファイルが既定の `/usr/local/bin/rogue` にインストールされます。`configure` による設定は不要です。

```sh
make
make install
```

インストール先への書き込み権限がない場合は、`make install` の代わりに `sudo make install` を実行してください。

インストール後は、書き込み可能な任意のディレクトリから起動できます。

```sh
rogue
```

セーブデータとスコアは、既定ではゲームを起動したディレクトリに保存されます。`/usr/local/bin` がPATHに含まれていない場合は、`/usr/local/bin/rogue` で起動してください。

インストール先に同名の実行ファイルが既にある場合は上書きされます。別名でインストールするには、例えば `make PROGRAM=rogue54 install` と指定してください（書き込み権限が必要な場合は `sudo` を付けます）。

### インストール先と保存先の指定

実行ファイルを `~/.local/bin` にインストールし、セーブデータとスコアの保存先を `~/.rogue54` に固定する場合：

```sh
make clean
./configure --program=rogue --file-dir="$HOME/.rogue54" --prefix="$HOME/.local"
make
make install
"$HOME/.local/bin/rogue"
```

実行ファイル名を変更する場合は `--program=rogue54` のように指定し、起動する実行ファイル名も読み替えてください。`--file-dir` で保存先を、`--prefix` でインストール先の基準ディレクトリを指定します。

既定のセーブパス全体はUTF-8で79バイトまでです。保存先には絶対パスを推奨します。コンパイラやリンク先を変更して再ビルドする場合は先に `make clean` を行ってください。

[ライセンス](LICENSE.TXT)
