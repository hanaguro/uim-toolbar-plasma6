# uim-toolbar-plasma6

KDE Plasma 6 用の UIM ツールバーアプレット（Plasmoid）です。
LXQt パネル用 `uim-toolbar-qt6-lxqtwidget` と同じ UIM の状態表示・
入力切替を、Plasma のパネルで使えるようにしたものです。

> **動作確認について**
> Plamo Linux の Plasma 6 環境で、パネルへの状態表示、branch ごとの
> ポップアップからの入力メソッド／入力モード切替、uim-pref の
> 「ツールバー」→「ボタン」設定との連動まで動作確認済みです。

## 修正履歴

- 0.2.20: README と qdocconf の説明を修正した。`docs/qdoc/index.html`
  を開くよう書いてあったが、qdoc はこのプロジェクトでは index.html
  を作らない (トップページが定義されていないため)。入口はクラスの
  ページ `docs/qdoc/uimhelper.html` なので、そちらを開くよう直した。
  動作の変更はない。
- 0.2.19: 非公開メンバーも文書化するようにした。qdocconf に
  `includeprivate = true` を追加し、`onReconnectTimeout()` などの
  非公開スロットや内部ヘルパー関数もドキュメントに出るようにした。
  動作の変更はない。
- 0.2.18: qdoc6 の警告をさらに修正した。`resolveIconUrl()` の
  ドキュメントに残っていた `\sa isDarkBackground()` は、0.2.16 で
  直した `\sa resolveIconUrl()` と同じ理由 (非公開関数は qdoc が
  文書化せずリンクが張れない) で警告になるので、`\c` による
  コード参照に変えた。動作の変更はない。
- 0.2.17: 箇条書きを qdoc の書き方に直した。`-#` や `-` は Doxygen
  の記法で、qdoc ではそのまま文字として出てしまうため、番号付き
  リストは `\list 1` / `\li` / `\endlist`、箇条書きは `\list` /
  `\li` / `\endlist` に書き換えた (クラスの役割 3つ、branches の
  鍵一覧、メッセージ種別、行の形式)。動作の変更はない。
- 0.2.16: qdoc6 の警告をさらに修正した。`QT_INSTALL_HEADERS` は
  qdoc が自動で展開しないので、qdocconf の先頭で
  `QT_INSTALL_HEADERS = /usr/include/qt6` と定義した (Plamo の
  場所)。クラスのドキュメントに `\inmodule` を追加し、`\brief`
  の末尾をピリオドにした。非公開関数 `resolveIconUrl()` への
  `\sa` リンクは張れないので、`\c` によるコード参照に変えた。
  動作の変更はない。
- 0.2.15: qdoc6 で 13 個のプロパティが「Undocumented property」と
  警告されたのを修正した。原因は、qdocconf に
  `documentationinheaders = true` が無く、qdoc がヘッダーの
  コメントを無視していたこと。あわせてプロパティのドキュメントで
  `\property` を `\brief` より前に出すよう並べ替えた (qdoc の慣習)。
  動作の変更はない。
- 0.2.14: qdoc6 で出た警告を修正した。`\param` と `\return` は
  qdoc のコマンドではなく Doxygen のものだったので、Qt の流儀に
  従い引数は `\a`、戻り値は `Returns ...` と文章で書くようにした
  (初版の説明が誤っていた)。qdocconf に `includepaths` (Qt の
  ヘッダーと /usr/include) と `moduleheader = uimhelper.h` を追加
  し、無名名前空間の内部関数 pixmapSearchDirs のドキュメントは
  通常のコメントにした。動作の変更はない。
- 0.2.13: ドキュメントの生成を Doxygen から qdoc6 に切り替えた。
  コメントを qdoc 形式 (`/*! ... */` に `\class` / `\property` /
  `\param` / `\return` など) に整え、`uim-toolbar-plasma6.qdocconf`
  を追加した (`qdoc6 uim-toolbar-plasma6.qdocconf` で HTML を生成)。
  Doxyfile は残してあり、同じコメントで Doxygen も使える。
  動作の変更はない。
- 0.2.12: 全ての関数・クラスに Doxygen 形式の詳細コメントを
  付けた (Qt/C++ でドキュメントを作る標準的な書き方)。
  `doxygen Doxyfile` で HTML のドキュメントを作れる。
  ユーザーの追加コメント (QString と Q_UNUSED の説明) も
  取り込んだ。なお、受け取ったファイルは 0.2.10 だったため、
  0.2.11 の rebuild.sh は残してある。動作の変更はない。
- 0.2.11: 再ビルド用の `rebuild.sh` を追加。構成 → ビルド →
  インストール → plasmashell 再起動を 1コマンドでやる
  (`./rebuild.sh`)。`--clean` で build を消して最初から、
  `--uninstall` でインストール済みファイルの削除だけ、
  `--no-restart` で再起動なし。インストール先は既定で /usr。
  アプレット本体の動作は 0.2.10 と同じ。

- 0.2.10: アンインストール用のターゲットを追加
  (`cmake --build build --target uninstall`、/usr に入れた
  場合は sudo)。CMake に uninstall は標準で無いため、
  install_manifest.txt を読んで消すスクリプト
  (cmake_uninstall.cmake.in) を用意した。
  なおビルド成果物の掃除 (clean) はもともと CMake 標準で
  あり、CMakeLists.txt の修正は不要。
- 0.2.9: uim-pref の「適用」ではパネルのボタンが変わらない
  問題に対応。「OK」は設定変更の通知 (custom_reload_notify)
  を送るが、「適用」は送らない (あるいはファイル書き込みより
  先に送る) ため、通知だけに頼ると「適用」が拾えなかった。
  設定ファイル (`~/.uim.d/customs/custom-toolbar.scm`) 自体も
  QFileSystemWatcher で監視し、変われば読み直すようにした。
- 0.2.8: パネル末尾のツールボタン (切替 / 設定 / 辞書 / 入力
  パッド / 手書き入力パッド / ヘルプ) を、uim-pref の
  「ツールバー」→「ボタン」のチェックに連動させた
  (uim-toolbar-qt5 と同じ動き)。`~/.uim.d/customs/custom-toolbar.scm`
  の `toolbar-show-*-button?` を読み、uim-pref で変えると
  再起動なしで反映される (custom_reload_notify)。
  アプレット独自の設定 (showPreferences) は廃止し、設定画面
  (configGeneral.qml / main.xml) も削除した。手書き入力パッド
  (uim-tomoe-gtk) のボタンも追加。
  (libuim の custom API ではなく設定ファイルのテキストを直接
  読んでいるため、`~/.uim` に直接書いた値は拾えない)
- 0.2.7: ポップアップ下部の操作ボタン (切替 / Preference /
  辞書 / 文字パレット / ヘルプ) を削除。ポップアップ下部が
  パネルに隠れて見えないことがあり、設定はパネルの歯車ボタン、
  入力メソッドの切替は一覧そのものでまかなえるため。
  使わなくなった設定項目 (showSwitcher / showDictionary /
  showInputPad / showHelp) も削除し、showPreferences は
  パネルの歯車ボタンの表示切替として残した。
- 0.2.6: パネル右端に UIM の設定を開くボタン (歯車アイコン) を
  追加。uim-toolbar-qt5 の右端のボタンに相当し、ポップアップを
  開かずに uim-pref-qt6 を直接起動する。表示は設定の
  showPreferences と uim-pref-qt6 の有無に従う。
- 0.2.5: パネル末尾の「一覧」ボタンを削除。各 branch は自分の
  ボタンから開け、操作ボタン (切替 / 設定 / 辞書など) も
  どのポップアップにも出るため、全 branch 一覧は不要だった。
- 0.2.4: 0.2.3 の「branch ボタンを押すと次の leaf に進む」を
  やめた。ボタンを押すとその branch だけの選択ポップアップが
  開く (例: ▽ は入力メソッド一覧、あ は入力モード一覧)。
  押すたびに勝手に切り替わることはない。全 branch の一覧は
  末尾の「一覧」ボタンで開く。UimHelper.cycleBranch は削除。
  スクロール (0.2.3) はそのまま。
- 0.2.3: ポップアップの一覧を ScrollView に入れ、長い入力メソッド
  一覧をマウスホイールと下 / 上キーでスクロールできるようにした
  (高さは内容に合わせ、16 gridUnit で頭打ち)。
  パネルの branch ボタンはクリックで次の leaf に進むようにした
  (UimHelper.cycleBranch を追加。例: あ → A → カ)。
  一覧ポップアップを開くのは末尾の ▼ ボタン (と未接続時の
  "?" / "UIM" ボタン)。
- 0.2.2: compactRepresentation / fullRepresentation を別ファイルから
  main.qml に直書きし、UimHelper の id を同じファイル内で直接参照
  するようにした。0.2.1 の `plasmoid.rootItem.helper` 経由の取得も
  含め、別ファイルへのプロパティ渡しでは helper が null になり、
  「Not connected」のまま Socket: / エラーの行が出ないことが
  あったため。C++ 側は変更なし。CompactRepresentation.qml /
  FullRepresentation.qml は削除。
- 0.2.1: CompactRepresentation / FullRepresentation (別ファイル) が
  main.qml の UimHelper をプロパティで受け取る書き方をやめ、
  `plasmoid.rootItem.helper` から取るようにした (渡した値が届く
  場合はそれを使う)。Plasma 6 では別ファイルの representation に
  id を渡すと binding が届かず、つながっているのに「?」と
  「UIM」が並んで出ることがあるため。パネルの状態ボタンと
  ポップアップの状態メッセージも1つにまとめ、矛盾した表示が
  出ないようにした。`preferredRepresentation: compactRepresentation`
  を追加し、パネルでは常にコンパクト表示にする。
- 0.2.0: 接続方法を libuim の `uim_helper_init_client_fd()` から
  `QLocalSocket` に変更。ソケットの候補を複数試す
  （libuim の計算する場所、`/run/user/<uid>/uim/socket/uim-helper`、
  `$XDG_RUNTIME_DIR/uim/socket/uim-helper`、`~/.uim.d/socket/uim-helper`）。
  試したソケットの場所とエラーをポップアップに表示するようにした。
  つながっているのに一覧が空の場合は、その理由
  （UIM を使うアプリにフォーカスするまで状態は届かない）も出す。
  （0.2.0 の初版は `uimhelper.h` で `QLocalSocket` を前方宣言
  だけにしていたため moc が `LocalSocketError` を解決できず
  ビルドエラーになった。`#include <QLocalSocket>` に修正済み）
- 0.1.1: `CompactRepresentation.qml` の `ToolTip.text` /
  `ToolTip.visible` を削除（`QtQuick.Controls` の import が
  ないため「Non-existent attached object」で読み込めなかった）。
  ツールチップは `main.qml` の `PlasmoidItem` が出すものだけに
  した。あわせてポップアップ下部のボタンを `ToolButton` から
  `Button` に変更（`display: ToolButton.TextBesideIcon` の
  指定も読み込み失敗の原因になりうるため）。

## 「Not connected」と出る場合の確認

サーバのプロセスが動いていても、ソケットの場所が食い違うと
つながりません。サーバは `$XDG_RUNTIME_DIR/uim/socket/uim-helper`
で待つのが普通ですが、plasmashell の `XDG_RUNTIME_DIR` が
サーバと違う場合があります。まず次を確認してください：

```sh
ls -l /run/user/"$(id -u)"/uim/socket/
ls -l ~/.uim.d/socket/ 2>/dev/null
echo "XDG_RUNTIME_DIR=$XDG_RUNTIME_DIR"
```

ソケットファイル（`uim-helper`）が `/run/user/<uid>/uim/socket/` に
あれば、サーバはそこで待っています。ポップアップに表示される
「Socket: ...」と比べて、違う場所を見に行っていないか確認してください。

plasmashell が見ている環境変数は、次でも確認できます：

```sh
tr '\0' '\n' < /proc/"$(pgrep -x plasmashell | head -1)"/environ \
  | grep -E '^(XDG_RUNTIME_DIR|HOME|USER)='
```

また、`uim-toolbar-qt6`（単体のツールバー）を起動して状態が
出るかどうかも切り分けになります。出るなら UIM 側は動いており、
アプレットの接続だけが問題です。出ないなら、UIM を使うアプリに
フォーカスしてからもう一度試してください。サーバは状態を
持たないので、UIM の入力コンテキストがあるアプリにフォーカス
するまで一覧は届きません。

## 再インストール（更新時）

毎回の手順を 1コマンドにまとめた `rebuild.sh` があります：

```sh
./rebuild.sh            # 構成 (初回のみ) → ビルド → インストール → 再起動
./rebuild.sh --clean    # build を消して最初から構成し直す
./rebuild.sh --uninstall # インストール済みファイルを消すだけ
./rebuild.sh --no-restart # 再起動だけしない
```

手でやる場合は今まで通り：

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr   # /usr に入れた場合
cmake --build build -j"$(nproc)"
sudo cmake --install build
systemctl --user restart plasma-plasmashell
```

`~/.local` と `/usr` の両方に入っていると、`~/.local` の方が
優先されて古い方が使われます。どちらか一方だけにしてください：

```sh
ls ~/.local/share/plasma/plasmoids/io.github.hanaguro.uimtoolbar
ls /usr/share/plasma/plasmoids/io.github.hanaguro.uimtoolbar
```

## ビルドの掃除とアンインストール

ビルド成果物の掃除は CMake 標準の機能で、CMakeLists.txt の
修正は要りません：

```sh
cmake --build build --target clean   # コンパイル済みファイルを消す
                                     # (build ディレクトリと設定は残る)
rm -rf build                         # 全部消す (再ビルド時は cmake からやり直し)
```

インストール済みファイル (`/usr/share/plasma/plasmoids/...` など)
の削除は、CMake に標準の方法が無いため 0.2.10 で uninstall
ターゲットを追加しました：

```sh
sudo cmake --build build --target uninstall
```

`install_manifest.txt` (build ディレクトリ内) を読んで消すので、
build ディレクトリを消してしまうと使えなくなります。
その場合はインストール先のディレクトリを手で消してください。

## ドキュメントの生成 (qdoc6)

C++ の関数・クラスには、Qt のドキュメント生成ツール qdoc 用の
コメント (`/*! ... */` に `\brief` / `\a` / `Returns ...` など)
を付けてあります。qdoc は Qt 6 の Qt Tools (qttools) に含まれて
いて、Plamo Linux で Qt 6 の開発環境を入れていれば一緒に入って
いるはずです。まずあるか確認します：

```sh
which qdoc6
qdoc6 --version
```

なければ Qt 6 のツール一式を入れてください。なお qdoc は C++ の
解析に libclang を使うので、qdoc6 が libclang の不足で動かない
場合は clang を入れてください。

ドキュメントを作るには、プロジェクトのトップで次を実行します：

```sh
qdoc6 uim-toolbar-plasma6.qdocconf
xdg-open docs/qdoc/uimhelper.html
```

出力は `docs/qdoc/` に HTML で作られます。なお、qdoc はこの
プロジェクトでは `index.html` を作りません (トップページを定義
していないため)。入口はクラスのページ `docs/qdoc/uimhelper.html`
です。qdoc は実行のたびに
出力先を作り直すので、Doxygen の出力 (`docs/html`) とは別にして
あります。

コメントの書き方は Qt の流儀に従っています：ドキュメントは
宣言のあるヘッダ (`src/uimhelper.h`) が中心で、実装
(`src/uimhelper.cpp`) のコメントは実装を読むときの説明です。
クラスには `\class`、プロパティには `\property` を付けてあり、
関数の引数は `\a`、戻り値は `Returns ...` と文章で書いてあります。
(注: `\param` や `\return` は qdoc のコマンドではなく Doxygen
のものなので使えない。初版で誤って使っていたのを修正した。)
箇条書きは `\list` / `\li` / `\endlist` で書く (番号付きは
`\list 1`)。Doxygen の `-` / `-#` は qdoc ではそのまま文字と
して出てしまう。
設定ファイルでは、ドキュメントがヘッダーにあるので
`documentationinheaders = true` を指定してある (これが無いと qdoc
はヘッダーのコメントを無視し、プロパティが「Undocumented
property」と警告される)。非公開メンバーも文書化するため
`includeprivate = true` も指定してある。既定では qdoc は公開 API
だけを文書化する。また、qdoc が C++ を解析するための
インクルードパス (`includepaths`、Qt のヘッダーと /usr/include)
とモジュールヘッダー (`moduleheader = uimhelper.h`) も指定して
ある。Qt のヘッダーの場所は qdocconf の先頭で
`QT_INSTALL_HEADERS = /usr/include/qt6` と定義してある (Plamo
の場所。qdoc は `$QT_INSTALL_HEADERS` を自動では展開しない)。
Qt が別の場所にある場合は、この行のパスを書き換えること。
場所は `qmake6 -query QT_INSTALL_HEADERS` で確認できる。
なお、Doxygen でも (qdoc 専用の `\class` / `\property` には警告が
出るが) 出力は作れるので、Doxyfile (`doxygen Doxyfile`) は
残してある。

## できること

- パネルに現在の入力メソッド / 入力モードを表示する
  （アイコンが見つかれば uim のアイコン、なければ「あ」「A」などの文字）
- クリックで開くポップアップから、入力メソッドや入力モードを切り替える
- パネル末尾のツールボタンから、入力切替・設定・辞書・文字パレット・
  手書き入力パッド・ヘルプを起動する。表示は uim-pref の
  「ツールバー」→「ボタン」のチェックに連動する
  (uim-toolbar-qt5 と同じ)

### uim-sni との違い

uim 2.0.1 で追加された `uim-sni` は、StatusNotifierItem 対応の
トレイ（KDE Plasma、Waybar、swaybar など）に状態アイコンを出す
上流のツールバーです。アイコンをクリック／スクロールすると
次の候補へ切り替わり、右クリックのメニューからも選べます。

このアプレットは Plasma 専用のウィジェットで、次の点が違います。

- branch のボタンを押しても候補は切り替わらず、その branch の
  選択ポップアップが開きます
- ボタンの並びは固定です（Plasma のトレイでは `uim-sni` の
  アイコンがタイトル順に並ぶため、状態が変わると順序も変わります）
- アイコンが無い状態は「あ」「A」などの文字で表示します
  （`uim-sni` では代替アイコンになります）
- 設定・辞書などのツールボタンがあり、表示は uim-pref の
  「ツールバー」→「ボタン」設定に連動します
  （`uim-sni` のメニューには設定を開く項目がありません）

トレイ表示で十分なら `uim-sni`、パネルに置いてポップアップで
選びたい場合はこのアプレット、という使い分けになります。

## 必要なもの

- KDE Plasma 6、Qt 6.5 以上
- KDE Frameworks 6 の開発ファイル（Extra CMake Modules、Plasma Framework）
- UIM 本体と開発ファイル（`libuim-dev` など、`pkg-config uim` が使えること）
- UIM のヘルパーアプリ（`uim-im-switcher-qt6`、`uim-pref-qt6`、
  `uim-chardict-qt6` など。入っていないボタンは自動で隠れます）
- UIM が実際に動いているセッション
  （`GTK_IM_MODULE=uim`、`QT_IM_MODULE=uim`、`XMODIFIERS=@im=uim` など。
  `uim-helper-server` は、通常は UIM を使うアプリが起動すると
  自動で立ち上がります）

Debian / Ubuntu 系の例：

```sh
sudo apt install cmake extra-cmake-modules \
  plasma-framework-dev qt6-base-dev qt6-declarative-dev \
  libuim-dev uim-qt6
```

ディストリビューションでパッケージ名が違う場合は、読み替えてください。

## ビルドとインストール

```sh
git clone <このリポジトリ>
cd uim-toolbar-plasma6
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build -j"$(nproc)"
cmake --install build
```

システム全体に入れる場合は `-DCMAKE_INSTALL_PREFIX=/usr` で、
`cmake --install build` を `sudo` で実行してください。

インストール後、Plasma を再起動します：

```sh
systemctl --user restart plasma-plasmashell
```

## パネルへの追加とテスト

- パネルを右クリック → 「ウィジェットを追加」→ 「UIM Toolbar」を追加
- インストールせずに試す場合（C++ プラグインのインストール後）：

```sh
plasmoidviewer -a io.github.hanaguro.uimtoolbar
```

QML だけを直した場合は、再インストールなしで `plasmoidviewer` で
確認できます。C++ を直した場合は再ビルド・再インストールが必要です。

## 使い方

- パネルの表示をクリックするとポップアップが開きます。
  一覧から入力メソッド / 入力モードを選ぶと切り替わります。
- ポップアップが開かない、または「?」や
  「Not connected to uim-helper-server」と出る場合は、まず
  UIM 自体が動いているか確認してください：

```sh
ps aux | grep uim-helper-server
uim-toolbar-qt6   # 別ウィンドウでツールバーが出れば UIM 側は動いている
```

`uim-toolbar-qt6` でも表示が出ない場合は、アプレットの問題ではなく
UIM 側の設定（環境変数や入力メソッドの有効化）を確認してください。

## LXQt 版との違い

|  | LXQt 版 | Plasma 版（これ） |
| --- | --- | --- |
| パネルへの組み込み | LXQt パネルプラグイン（`ILXQtPanelPlugin`） | Plasma 6 Plasmoid（`PlasmoidItem` + `metadata.json`） |
| 表示 | `QUimHelperToolbar`（QWidget）をそのまま埋め込む | QML で描画する。QWidget は使わない（Plasma 6 には QtWidgets のアプレットがないため） |
| UIM との通信 | `UimStateIndicator` が `uim-helper-server` と話す | 同じプロトコルを C++ の `UimHelper`（`QML_ELEMENT`）で実装し、QML に状態を渡す |
| 実行ボタン | `uim-im-switcher-qt6` など。表示は uim の Scheme 変数 `toolbar-show-*-button?` で決まる | 同じコマンドを起動する。表示も同じ Scheme 変数 (`~/.uim.d/customs/custom-toolbar.scm`) で決まる |
| ビルド時の uim | `extern/uim` サブモジュールをコピーして `autogen.sh` / `configure` を実行する | 不要。インストール済み libuim（`pkg-config uim`）にリンクするだけ |

通信の中身は LXQt 版と同じです：

- アプレットは `uim-helper-server` の Unix ドメインソケットに
  `QLocalSocket` で接続する（libuim のヘルパークライアントは
  使わない。プロセス全体で1つの静的な fd を持つため、
  plasmashell のような共有プロセスでは脆いため）
- サーバから `prop_list_update` が届くと、`branch` / `leaf` の
  一覧（アイコン名・ラベル・ツールチップ・コマンド・選択状態）を
  解析して表示を更新する
- 項目を選ぶと `prop_activate\n<command>\n` を送り返す
- `custom_reload_notify` が届くと設定を読み込み直す

なおサーバは状態を持たないメッセージバスです。一覧が届くのは、
UIM を使っているアプリ（uim-xim や Qt/GTK インプットモジュールが
動くアプリ）にフォーカスしているときだけです。つながって
いても一覧が空の場合は、まず UIM を使うアプリの入力欄を
クリックしてみてください。

## ファイル構成

```text
uim-toolbar-plasma6/
├── CMakeLists.txt                  ビルドとインストール
├── cmake_uninstall.cmake.in        uninstall ターゲット用
├── rebuild.sh                      再ビルド〜再起動を1コマンドで
├── uim-toolbar-plasma6.qdocconf    qdoc6 の設定
├── Doxyfile                        Doxygen 用（任意）
├── README.md                       このファイル
├── src/
│   ├── uimhelper.h                 UIM と話す C++ モデル
│   └── uimhelper.cpp
└── package/
    ├── metadata.json               アプレットの ID・名前・バージョン
    └── contents/
        └── ui/
            └── main.qml            ルート (PlasmoidItem。パネル表示と
                                    ポップアップもこのファイルに直書き)
```

## 制限と既知の注意点

- 動作確認は Plamo Linux の Plasma 6 環境で行っています。
  他のディストリビューションでは、パッケージ名や Qt のヘッダーの
  場所などを読み替える必要がある場合があります。
- UIM 側は接続を1つしか持たない設計（上流と同じ）です。
  パネルに同じアプレットを2つ置くと、後から作られた方が
  接続を握ります。1つだけ置いて使ってください。
- アイコンは、インストール済み uim の pixmaps
  （`/usr/share/uim/pixmaps` など）から探します。見つからない
  場合は文字表示になります。暗い背景用の `_dark_background.png`
  は、アプリケーションパレットの明るさで近似して選びます。
- 辞書ボタンは上流と同じ `uim-dict-gtk3` を起動します。
  手書きパッド（`uim-tomoe-gtk`）のボタンも、uim-pref で
  「手書き入力パッド」にチェックすればパネルに出ます。
- Wayland では、UIM の Qt / GTK インプットモジュールが
  動いているアプリでは状態表示・切替が使えますが、X11 と
  同じ挙動になる保証はありません。X11 セッションでの利用が確実です。
- C++ 側でクラッシュすると `plasmashell` ごと落ちます。
  まずは `plasmoidviewer` で試すことをおすすめします。

## ライセンスと出典

- このアプレットの新規コード：GPL-2.0-or-later
  （各ファイル先頭の SPDX 表示を参照）
- 参考にしたもの：
  - LXQt 版 `uim-toolbar-qt6-lxqtwidget`
    （https://github.com/hanaguro/uim-toolbar-qt6-lxqtwidget）
  - uim プロジェクト（https://github.com/uim/uim）の
    ヘルパープロトコルとツールバー（`common-quimhelpertoolbar` /
    `common-uimstateindicator` の考え方）
- uim 本体のライセンスは BSD 系です。uim のソースを
  コピーしたものはこのリポジトリには含んでいません。
