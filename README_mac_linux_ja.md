# Rogue 5.4 JEC — macOS / Linux

[English](README_mac_linux_en.md) | [【運命の洞窟】への案内書](rogue_ja.html) | [テキスト版](rogue_ja.txt)

## Homebrewでのインストール

Homebrew配布版を利用する場合：

```sh
brew install leopard-gecko/game/rogue54
rogue54
```

ウィザード対応版は `brew install leopard-gecko/game/rogue54-wizard` でインストールし、`rogue54-wizard` で起動できます。両版の既定ファイル名は同じですが、セーブは保存した版で再開してください。スコアは共用できます。5.4.5など別バージョンとは作業フォルダーを分けてください。Homebrew本家の `rogue` と共存できます。5.4.5のセーブ・スコアとは互換性がありません。以下の起動例では、Homebrew版の場合は `./rogue` を `rogue54` または `rogue54-wizard` に読み替えてください。

## ビルドと起動

macOSではXcode Command Line Tools、Debian・Ubuntuでは以下のパッケージを用意してください。

```sh
sudo apt install build-essential libncurses-dev libcrypt-dev
```

ソースを展開したディレクトリで実行します。

```sh
make
./rogue
```

UTF-8対応端末で80列×24行以上のウィンドウを使用してください。ゲーム領域は80×24です。

## 再開とスコア

```sh
./rogue -r                 # 保存したゲームを再開
./rogue -s                 # スコア一覧
./rogue '冒険者.save'       # 別のセーブから再開
```

プレイ中は S で保存、Q で終了します。既定のセーブファイルは `rogue.save`、スコアファイルは `rogue.scr` です。書き込み可能なディレクトリから起動してください。通常の再開に成功するとセーブは削除されます。ゲーム終了時にスコア画面で r を押すと再プレイできます。

## 設定

```sh
ROGUEOPTS=language=ja ./rogue
ROGUEOPTS=language=en,nocolor ./rogue
ROGUEOPTS='language=ja,name=冒険者,fruit=りんご' ./rogue
```

複数の設定はカンマで区切ります。表示言語を省略するか `language=auto` とすると、ロケールに応じて日本語または英語になります。カラーは既定で有効、プレイ中のカーソル表示は既定で無効です。主な設定とゲーム内の操作は[【運命の洞窟】への案内書](rogue_ja.html)をご覧ください。日本語表示にはUTF-8ロケールとワイド文字対応のcursesが必要です。

## インストールと保存先の指定（任意）

```sh
./configure --program=rogue --file-dir="$HOME/.rogue" --prefix="$HOME/.local"
make
make install
```

この例ではセーブとスコアの保存先を `~/.rogue`、実行ファイルの配置先を `~/.local/bin` にします。既定のセーブパス全体はUTF-8で79バイトまでです。保存先には絶対パスを推奨します。コンパイラやリンク先を変更して再ビルドする場合は先に `make clean` を行ってください。

[ライセンス](LICENSE.TXT)
