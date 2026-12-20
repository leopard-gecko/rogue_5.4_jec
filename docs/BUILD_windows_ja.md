# Rogue 5.4 JEC — Windows

Windows 10/11 x64を対象とします。起動方法、セーブ・スコア、環境変数の設定については [Windows版 README](../windows/README_ja.txt) を参照してください。Windows Terminalを推奨します。

## ソースからビルド

MSYS2 UCRT64シェルで次を実行します。

```sh
pacman -S --needed make diffutils mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-pdcurses
make
```

VT版のPDCursesModを静的リンクします。配布実行ファイルの起動時にMSYS2やPDCursesModの追加DLLは不要です。

- `make original`：オリジナル設定版（`rogue_original.exe`、通常版と既定のセーブ・スコア名を共用）
- `make MASTER=1` または `make wizard`：ウィザード機能付きビルド
- `make PROGRAM=rogue`：実行ファイルのベース名（PROGも可）
- `make FILEDIR='C:/Games/Rogue'`：セーブ・スコアの保存先。事前に書き込み可能なディレクトリを用意してください
- `make clean`：Windows用中間ファイルと指定した実行ファイルを削除

ファイル名を含む既定セーブパスはUTF-8で79バイトまでです。ファイルパスはスラッシュで指定してください。配布用のビルドでは個人のFILEDIRを埋め込まないでください。

## 配布ファイルの作成

```sh
make dist.src
make dist.win
```

- `dist.src`：ソースのtar.gzとZIPを生成
- `dist.win`：通常版とオリジナル設定版の実行ファイル、日英README・案内書・ライセンスを1つのZIPにまとめる

いずれも作業中の実行ファイル、config.mk、セーブ・スコアを変更せず、一時ディレクトリで処理します。配布用Windows版の既定の保存先はカレントディレクトリです。PROGRAMを指定すると配布EXEとZIP、既定ファイル名、および配布README・案内書の表記が変わります。

UCRT64以外からのクロスビルドは `make -f Makefile.win` でCCとMINGW_PREFIXを指定してください。ZIP生成にはzipまたはbsdtarが必要です。

## 検証

Windows x64のクロスビルドと模擬試験を実施済みです。実機での端末・IME・保存などの総合確認は [実機検証手順](../tests/WINDOWS_TEST_ja.md) にまとめています。
