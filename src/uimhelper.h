// SPDX-License-Identifier: GPL-2.0-or-later
// vim: set ts=4 sw=4 et:
/*
 * UimHelper クラスの宣言。uim-helper-server と話す C++ モデル。
 *
 *  LXQt 版が QUimHelperToolbar / UimStateIndicator (QWidget) で行っていた
 *  ことと同じ通信を、Plasma 6 の QML から使える形にしたものです。
 *
 *  通信の仕組み (uim のヘルパープロトコル):
 *  - uim-helper-server は Unix ドメインソケットで待っている。
 *    場所は通常 $XDG_RUNTIME_DIR/uim/socket/uim-helper
 *    (XDG_RUNTIME_DIR がなければ ~/.uim.d/socket/uim-helper)。
 *  - サーバはただのメッセージバスで、状態そのものは送ってこない。
 *    クライアントが "prop_list_get" を送ると、フォーカス中の
 *    uim 入力コンテキスト (uim-xim や Qt/GTK インプットモジュール)
 *    が "prop_list_update" を全クライアントへ送り返してくる。
 *    その中に現在の入力メソッドや入力モードの一覧 (branch / leaf) が
 *    タブ区切りで入っている。
 *  - 項目を選ぶときは "prop_activate\n<command>\n" を送り返す。
 *  - "custom_reload_notify" が来たら設定を読み込み直す。
 *  - ツールボタン (設定・辞書など) の表示は、uim-pref が書く
 *    ~/.uim.d/customs/custom-toolbar.scm の
 *    toolbar-show-*-button? に従う (LXQt 版と同じ)。
 *    こちらは libuim の custom API ではなく、設定ファイルの
 *    テキストを直接読む (別ライブラリに依存しないため)。
 *  - メッセージは空行で区切られる。
 *
 *  なぜ QLocalSocket を使うのか:
 *  接続には libuim の uim_helper_init_client_fd() ではなく
 *  QLocalSocket を使う。理由は2つ:
 *  1. libuim のヘルパークライアントはプロセス全体で1つの
 *     静的な fd / バッファを持つ。plasmashell のような共有
 *     プロセスの中では脆く、失敗したときに理由も分からない。
 *  2. plasmashell の環境変数 (XDG_RUNTIME_DIR) が、サーバを
 *     起動したセッションと違う場合がある。その場合は
 *     ソケットの場所が食い違い、libuim の1か所だけの
 *     試行ではつながらない。こちらは候補を複数試し、
 *     試した場所とエラーを QML に出せる。
 *
 *  このクラスは QWidget を一切使わない。表示は QML 側の仕事で、
 *  こちらは状態 (branches) と操作 (activateProp / launchApp) だけを持つ。
 *  そのため Plasma 6 の Plasmoid (QML) からそのまま使える。
 */

#pragma once

#include <QObject>
#include <QFileSystemWatcher>
#include <QHash>
#include <QLocalSocket>
#include <QTimer>
#include <QVariant>
#include <QVariantList>

#include <QtQml/qqmlregistration.h>

/*!
 * \class UimHelper
 * \inmodule uim-toolbar-plasma6
 * \brief uim-helper-server と話す C++ モデル。QML (Plasmoid) から使う.
 *
 * 役割は3つだけに絞ってある。
 * \list 1
 *  \li uim-helper-server への接続を保ち、prop list (入力メソッド /
 *     入力モードの一覧) を QML が読める形 (QVariantList) で持つ。
 *  \li 項目の選択 (prop_activate) やヘルパーアプリの起動といった
 *     操作を QML から呼べるスロットとして出す。
 *  \li uim-pref のツールバー設定を読み、パネル末尾のツールボタン
 *     (設定・辞書など) の表示・非表示を決める。
 * \endlist
 *
 * 表示そのものは一切行わない。QML 側がこのクラスのプロパティを
 * 読んで描画する。QWidget は使わない (Plasma 6 には QtWidgets の
 * アプレットがないため)。
 *
 * \note このクラスは QML_ELEMENT で QML に公開される。QML 側では
 * main.qml の `UimHelper { id: uimHelper }` として1つ作られる。
 * 複数インスタンスを作ると、uim のヘルパークライアント同様に
 * 接続を奪い合うため、1つだけ置いて使うこと。
 *
 * \note シグナル / スロットは、接続状態・一覧・ツールボタン表示の
 * 変化を QML へ伝えるためのもの。QML はプロパティの NOTIFY に
 * 紐づけて表示を更新する。
 *
 * \since 0.1.0
 */
class UimHelper : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    /*!
     *  \property UimHelper::connected
     *  \brief uim-helper-server に接続できているか。
     */
    // connected: QML からは uimHelper.connected という bool 型プロパティとして見せる
    // isConnected(): QML が値を読み取るときは、C++ の UimHelper::isConnected() を呼び出す
    // connectedChanged(): m_connected が変化したときは、このシグナルで QML に再評価を通知する
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)
    /*!
     *  \property UimHelper::currentLabel
     *  \brief パネルに表示する現在の状態。先頭 branch のラベル。
     *
     *  一覧が空の場合は空文字になる。QML は空文字なら "?" や "UIM"
     *  といった状態ボタンを表示する。
     */
    Q_PROPERTY(QString currentLabel READ currentLabel NOTIFY stateChanged)
    /*!
     *  \property UimHelper::currentTooltip
     *  \brief 先頭 branch のツールチップ。パネル全体のツールチップに使う。
     */
    Q_PROPERTY(QString currentTooltip READ currentTooltip NOTIFY stateChanged)
    /*!
     *  \property UimHelper::currentIconUrl
     *  \brief 先頭 branch のアイコン (ファイル URL)。
     *
     *  見つからなければ空文字になり、QML は文字表示に fallback する。
     *  アイコン URL の解決は \c resolveIconUrl() が行う。
     */
    Q_PROPERTY(QString currentIconUrl READ currentIconUrl NOTIFY stateChanged)
    /*!
     *  \property UimHelper::branches
     *  \brief branch / leaf の一覧。QML の ListView / Repeater が読む。
     *
     *  各 branch は QVariantMap で、次の鍵を持つ:
     *  \list
     *  \li \c iconId : uim のアイコン ID (例: "skk", "anthy")
     *  \li \c label : パネルに表示する文字 (例: "あ", "A")
     *  \li \c tooltip : ツールチップ
     *  \li \c iconUrl : 解決済みのアイコン画像 URL (無ければ空文字)
     *  \li \c leaves : leaf の QVariantList。各 leaf は次の鍵を持つ:
     *  \list
     *  \li \c id : leaf の ID
     *  \li \c label : 一覧に表示する文字
     *  \li \c tooltip : ツールチップ
     *  \li \c command : 選択時に送る prop_activate の引数
     *  \li \c checked : 現在選択中かどうか
     *  \endlist
     *  \endlist
     */
    Q_PROPERTY(QVariantList branches READ branches NOTIFY branchesChanged)
    /*!
     *  \property UimHelper::socketPath
     *  \brief 最後に試した (または接続中の) ソケットのパス。診断用。
     *
     *  ポップアップに表示し、つながらないときに「どこを見に行ったか」
     *  が分かるようにする。
     */
    Q_PROPERTY(QString socketPath READ socketPath NOTIFY connectionInfoChanged)
    /*!
     *  \property UimHelper::lastError
     *  \brief 最後の接続エラーの内容。空ならエラーなし。診断用。
     */
    Q_PROPERTY(QString lastError READ lastError NOTIFY connectionInfoChanged)
    /*!
     *  \property UimHelper::showSwitcherButton
     *  \brief フル機能の入力方式切り換えツール (uim-im-switcher-qt6) の
     *  ボタンを表示するか。uim-pref の「ツールバー」→「ボタン」の
     *  「フル機能の入力方式切り換えツール」に対応する。
     *  \since 0.2.8
     */
    Q_PROPERTY(bool showSwitcherButton READ showSwitcherButton NOTIFY toolbarButtonsChanged)
    /*!
     *  \property UimHelper::showPreferenceButton
     *  \brief 設定ツール (uim-pref-qt6) のボタンを表示するか。uim-pref の
     *  「ツールバー」→「ボタン」の「設定」に対応する。
     *  \since 0.2.8
     */
    Q_PROPERTY(bool showPreferenceButton READ showPreferenceButton NOTIFY toolbarButtonsChanged)
    /*!
     *  \property UimHelper::showDictionaryButton
     *  \brief 日本語辞書ツール (uim-dict-gtk3) のボタンを表示するか。
     *  uim-pref の「ツールバー」→「ボタン」の「日本語辞書ツール」に
     *  対応する。
     *  \since 0.2.8
     */
    Q_PROPERTY(bool showDictionaryButton READ showDictionaryButton NOTIFY toolbarButtonsChanged)
    /*!
     *  \property UimHelper::showInputPadButton
     *  \brief 入力パッド (uim-chardict-qt6) のボタンを表示するか。
     *  uim-pref の「ツールバー」→「ボタン」の「入力パッド」に
     *  対応する。
     *  \since 0.2.8
     */
    Q_PROPERTY(bool showInputPadButton READ showInputPadButton NOTIFY toolbarButtonsChanged)
    /*!
     *  \property UimHelper::showHandwritingButton
     *  \brief 手書き入力パッド (uim-tomoe-gtk) のボタンを表示するか。
     *  uim-pref の「ツールバー」→「ボタン」の「手書き入力パッド」に
     *  対応する。
     *  \since 0.2.8
     */
    Q_PROPERTY(bool showHandwritingButton READ showHandwritingButton NOTIFY toolbarButtonsChanged)
    /*!
     *  \property UimHelper::showHelpButton
     *  \brief ヘルプ (uim-help) のボタンを表示するか。uim-pref の
     *  「ツールバー」→「ボタン」の「ヘルプ」に対応する。
     *  \since 0.2.8
     */
    Q_PROPERTY(bool showHelpButton READ showHelpButton NOTIFY toolbarButtonsChanged)

public:
    /*! \brief コンストラクタ。
     *
     *  uim_init() を (プロセスで初回だけ) 呼び、ツールバー設定を
     *  読み、設定ファイルの監視を始め、ソケットへの接続を開始する。
     *  QML がインスタンスを作ると、ここまでが自動で進む。
     *
     *  引数 \a parent は 親オブジェクト (通常は QML エンジンが渡す)。
     */
    explicit UimHelper(QObject *parent = nullptr);

    /*! \brief デストラクタ。ソケットを切断して破棄する。*/
    ~UimHelper() override;

    /*! \brief uim-helper-server に接続できているかを返す。
     *  Returns 接続中なら true、未接続・切断中なら false。
     */
    bool isConnected() const;

    /*! \brief パネルに表示する現在の状態 (先頭 branch のラベル) を返す。
     *  Returns 先頭 branch の label。一覧が空なら空文字。
     */
    QString currentLabel() const;

    /*! \brief 先頭 branch のツールチップを返す。
     *  Returns 先頭 branch の tooltip。一覧が空なら空文字。
     */
    QString currentTooltip() const;

    /*! \brief 先頭 branch のアイコン URL を返す。
     *  Returns 解決済みのアイコン画像 URL。見つからなければ空文字。
     *  アイコン URL の解決は \c resolveIconUrl() が行う。
     */
    QString currentIconUrl() const;

    /*! \brief branch / leaf の一覧を返す。
     *  Returns branches プロパティと同じ QVariantList。各 branch の
     *  中身については branches プロパティの説明を参照。
     */
    QVariantList branches() const;

    /*! \brief 最後に試した (または接続中の) ソケットのパスを返す。
     *  Returns ソケットのパス。まだ試していなければ空文字。
     */
    QString socketPath() const;

    /*! \brief 最後の接続エラーの内容を返す。
     *  Returns エラー文字列。エラーがなければ空文字。
     */
    QString lastError() const;

    /*! \brief フル機能の入力方式切り換えツールボタンを表示するかを返す。
     *  Returns uim-pref でチェックされていれば true。
     *  \since 0.2.8
     */
    bool showSwitcherButton() const;
    /*! \brief 設定ツールボタンを表示するかを返す。
     *  Returns uim-pref でチェックされていれば true。
     *  \since 0.2.8
     */
    bool showPreferenceButton() const;
    /*! \brief 日本語辞書ツールボタンを表示するかを返す。
     *  Returns uim-pref でチェックされていれば true。
     *  \since 0.2.8
     */
    bool showDictionaryButton() const;
    /*! \brief 入力パッドボタンを表示するかを返す。
     *  Returns uim-pref でチェックされていれば true。
     *  \since 0.2.8
     */
    bool showInputPadButton() const;
    /*! \brief 手書き入力パッドボタンを表示するかを返す。
     *  Returns uim-pref でチェックされていれば true。
     *  \since 0.2.8
     */
    bool showHandwritingButton() const;
    /*! \brief ヘルプボタンを表示するかを返す。
     *  Returns uim-pref でチェックされていれば true。
     *  \since 0.2.8
     */
    bool showHelpButton() const;

public Q_SLOTS:
    /*! \brief 接続し直して、prop list を要求し直す。
     *
     *  接続中なら prop_list_get を送るだけ。未接続なら
     *  最初から接続を試みる。ポップアップの「再試行」ボタンや
     *  QML から呼ぶ。つながらないときの手動のきっかけ。
     */
    void refresh();

    /*! \brief leaf の command を選ぶ (prop_activate を送る)。
     *
     *  ポップアップで項目を選ぶと QML から呼ばれる。サーバへ
     *  "prop_activate" と <command> を送る (各行の末尾は改行、最後に空行)。新しい状態は
     *  サーバからの prop_list_update で届くので、ここでは表示を
     *  変えない。
     *
     *  引数 \a command は leaf の command (例: "action_skk_hiragana")。
     *  空文字なら何もしない。未接続なら接続を試みるだけで、
     *  選択は送らない (つながってから一覧を出し直す)。
     */
    void activateProp(const QString &command);

    /*! \brief uim-im-switcher-qt6 / uim-pref-qt6 などのヘルパーアプリを
     *  起動する。
     *
     *  QProcess::startDetached() で、終了を待たずに起動する。
     *  パネルのツールボタンやポップアップから呼ばれる。
     *
     *  引数 \a command は 起動するコマンド名 (PATH 上のもの。例: "uim-pref-qt6")。
     *  Returns 起動できれば true。command が空文字なら false。
     *  \note コマンドが存在しない場合の表示・非表示は
     *  commandAvailable() で QML 側が判断する。
     */
    bool launchApp(const QString &command);

    /*! \brief 指定したコマンドが PATH 上にあるかを返す。
     *
     *  ツールボタンの表示・非表示の判断に QML から使う。
     *  入っていないヘルパーアプリのボタンは出さないため。
     *
     *  引数 \a command は 調べるコマンド名 (例: "uim-pref-qt6")。
     *  Returns PATH 上に見つかれば true。空文字なら false。
     */
    bool commandAvailable(const QString &command) const;

Q_SIGNALS:
    /*! \brief connected プロパティが変わった。QML の表示更新用。*/
    void connectedChanged();
    /*! \brief currentLabel / currentTooltip / currentIconUrl が変わった。
     *  パネルの状態表示の更新用。
     */
    void stateChanged();
    /*! \brief branches プロパティ (branch / leaf の一覧) が変わった。
     *  ポップアップの一覧の更新用。
     */
    void branchesChanged();
    /*! \brief socketPath / lastError (接続の診断情報) が変わった。*/
    void connectionInfoChanged();
    /*! \brief ツールボタンの表示・非表示 (show*Button) のいずれかが
     *  変わった。パネル末尾のツールボタン群の更新用。
     *  \since 0.2.8
     */
    void toolbarButtonsChanged();

private Q_SLOTS:
    /*! \brief ソケットへの接続が確立したときの処理。
     *
     *  接続状態を true にし、エラーを消し、prop_list_get を送って
     *  現在の一覧を要求する。
     */
    void onSocketConnected();

    /*! \brief ソケットが切断されたときの処理。
     *
     *  接続状態を false にし、エラーがあれば残し、再接続タイマーを
     *  始める (5 秒後に startConnection() を呼ぶ)。
     */
    void onSocketDisconnected();

    /*! \brief ソケットでエラーが起きたときの処理。
     *
     *  エラー文字列を残す。まだつながっていない (接続試行中の)
     *  場合は次の候補ソケットを試す。接続中のエラーなら
     *  再接続は onSocketDisconnected() に任せる。
     *
     *  引数 \a error は QLocalSocket のエラー種別。文字列化した内容を
     *  lastError に入れるため、ここでは使わない (Q_UNUSED)。
     */
    void onSocketError(QLocalSocket::LocalSocketError error);

    /*! \brief ソケットからデータが届いたときの処理。
     *
     *  readAll() で読んで m_readBuffer に足し、空行で区切られた
     *  メッセージ単位に切り出して parseHelperMessage() に渡す。
     *  メッセージは charset=... の指定に従ってデコードする。
     */
    void onSocketReadyRead();

    /*! \brief 再接続タイマーが切れたときの処理。
     *
     *  接続中なら何もしない。未接続なら startConnection() で
     *  最初から接続を試みる。
     */
    void onReconnectTimeout();

    /*! \brief ツールバー設定ファイル (またはその親ディレクトリ) が
     *  変わったときの処理。
     *
     *  QFileSystemWatcher から呼ばれる。uim-pref の「適用」は
     *  custom_reload_notify を送らないことがあるため、ファイル
     *  自体の変化も見る。書き込み途中の半端な内容を読まないよう
     *  300 ms 待ってから reloadToolbarSettings() を呼ぶ。
     *  置き換え保存で監視が外れることがあるので、監視の張り直しも
     *  行う。
     *
     *  引数 \a path は 変わったファイル / ディレクトリのパス。
     *  この関数中では使わない (Q_UNUSED)。
     *  \since 0.2.9
     */
    void onToolbarSettingsChanged(const QString &path);

private:
    /*! \brief ソケットへの接続を開始する。
     *
     *  接続中・接続試行中なら何もしない。候補パスの一覧を作り直し、
     *  先頭から tryNextCandidate() で順に試す。
     */
    void startConnection();

    /*! \brief 次の候補ソケットを試す。
     *
     *  m_candidateIndex の指すパスに QLocalSocket で接続を試みる。
     *  候補が尽きたら接続失敗として再接続タイマーを始める。
     */
    void tryNextCandidate();

    /*! \brief 少し待ってから次の候補ソケットを試す。
     *  引数 \a delayMs は 待つ時間 (ミリ秒)。0 ならすぐ次を試す。
     */
    void scheduleNextCandidate(int delayMs);

    /*! \brief 再接続タイマーを始める (まだ動いていなければ)。
     *
     *  間隔は 5 秒。切れたら onReconnectTimeout() が接続を試みる。
     */
    void scheduleReconnect();

    /*! \brief 接続状態を変え、変わったときだけ connectedChanged を出す。
     *  引数 \a connected は 新しい接続状態。
     */
    void setConnected(bool connected);

    /*! \brief 最後の接続エラーを変え、変わったときだけ
     *  connectionInfoChanged を出す。
     *  引数 \a error は 新しいエラー文字列。空文字は「エラーなし」。
     */
    void setLastError(const QString &error);

    /*! \brief 試すソケットパスの候補一覧を作る。
     *
     *  順序は次の通り:
     *  1. libuim が計算する場所 (uim_helper_get_pathname)
     *  2. /run/user/<uid>/uim/socket/uim-helper
     *  3. $XDG_RUNTIME_DIR/uim/socket/uim-helper
     *  4. ~/.uim.d/socket/uim-helper
     *
     *  重複は除く。plasmashell の XDG_RUNTIME_DIR がサーバと
     *  違う場合に備え、1か所だけでなく複数を試す。
     *
     *  Returns ソケットパスの候補一覧。
     */
    QStringList candidateSocketPaths() const;

    /*! \brief ソケットへ生のメッセージを送る。
     *
     *  接続中でなければ何もしない。呼び出し側はメッセージを
     *  末尾の空行まで含めて渡すこと。
     *
     *  引数 \a message は 送るバイト列 (例: "prop_list_get" の後に空行)。
     */
    void sendRaw(const QByteArray &message);

    /*! \brief prop_list_get を送り、現在の一覧を要求する。*/
    void requestPropList();

    /*! \brief サーバからのメッセージ 1つを解釈する。
     *
     *  先頭行で種類を分ける:
     *  \list
     *  \li \c prop_list_update : applyPropList() で一覧に反映する。
     *  \li \c custom_reload_notify : uim_prop_reload_configs() と
     *    reloadToolbarSettings() で設定を読み直し、一覧を要求し直す。
     *  \endlist
     *  それ以外は無視する。
     *
     *  引数 \a message は デコード済みのメッセージ全文。
     */
    void parseHelperMessage(const QString &message);

    /*! \brief prop_list_update の各行を解析して m_branches を作る。
     *
     *  行の形式 (タブ区切り):
     *  \list
     *  \li branch: branch、<icon id>、<label>、<tooltip> (タブ区切り)
     *  \li leaf: leaf、<id>、(未使用)、<label>、
     *    <tooltip>、<command>、[ * (現在選択中)] (タブ区切り)
     *  \endlist
     *
     *  leaf は直前の branch に属する。解析できたら m_branches を
     *  置き換え、branchesChanged と stateChanged を出す。
     *
     *  引数 \a lines は メッセージを行ごとに分けたもの
     *  (先頭行 "prop_list_update" や "charset=..." の行を含む)。
     */
    void applyPropList(const QStringList &lines);

    /*! \brief uim-pref のツールバー設定を読み直す。
     *
     *  ~/.uim.d/customs/custom-toolbar.scm をテキストとして読み、
     *  (define toolbar-show-*-button? #t/#f) の 6つを調べる。
     *  ファイルが無い・定義が無い場合は uim の既定値を使う
     *  (設定ボタンだけ true、他は false)。
     *  値が変わったものがあれば m_show*Button を更新し、
     *  toolbarButtonsChanged を出す。変わらなければ何もしない。
     *
     *  libuim の custom API (uim_custom_get) でも同じ値が取れるが、
     *  別ライブラリ (libuim-custom) と構造体の詳細に依存するので、
     *  ここではテキストを直接読んでいる。
     *
     *  \note ~/.uim に直接書いた値は拾えない (uim-pref 経由が対象)。
     *  \since 0.2.8
     */
    void reloadToolbarSettings();

    /*! \brief ツールバー設定ファイルの監視を (必要なら) 張る。
     *
     *  監視する場所は3つ: ~/.uim.d、~/.uim.d/customs、
     *  ~/.uim.d/customs/custom-toolbar.scm。
     *  存在するものだけを QFileSystemWatcher に加える。
     *  customs ディレクトリがまだ無い場合に備え、親の ~/.uim.d
     *  も監視する。すでに監視中のものは重ねて加えない。
     *  変化があれば onToolbarSettingsChanged() が呼ばれる。
     *
     *  \since 0.2.9
     */
    void watchToolbarSettingsFile();

    /*! \brief アイコン ID に対応する画像ファイルの URL を探す。
     *
     *  候補ディレクトリ (UIM_PIXMAPSDIR、/usr/share/uim/pixmaps など)
     *  から "<iconId>.png" を探す。背景が暗い場合は
     *  "<iconId>_dark_background.png" を先に試す。
     *  見つかったものは m_iconCache に覚えて、次からは探さない。
     *
     *  引数 \a iconId は uim のアイコン ID (例: "skk")。
     *  Returns 画像の file:// URL。見つからなければ空文字。
     *  背景が暗いかどうかの判定は \c isDarkBackground() が行う。
     */
    QString resolveIconUrl(const QString &iconId) const;

    /*! \brief パネルの背景が暗いかどうかを近似で判定する。
     *
     *  アプリケーションパレットの Window 色の明るさで見る。
     *  厳密なテーマ判定ではない。
     *
     *  Returns 暗ければ true (暗い背景用アイコンを使う)。
     */
    bool isDarkBackground() const;

    /*! \brief サーバとのソケット。接続試行ごとに作り直す。*/
    QLocalSocket *m_socket = nullptr;
    /*! \brief 再接続用のタイマー (1回だけ鳴る。間隔は 5 秒)。*/
    QTimer m_reconnectTimer;
    /*! \brief ツールバー設定ファイルの監視用。\since 0.2.9 */
    QFileSystemWatcher m_toolbarSettingsWatcher;
    /*! \brief ソケットに接続できているか。*/
    bool m_connected = false;
    /*! \brief 試すソケットパスの候補一覧。*/
    QStringList m_candidates;
    /*! \brief m_candidates のうち、次に試すものの位置。*/
    int m_candidateIndex = 0;
    /*! \brief 最後に試した (または接続中の) ソケットのパス。*/
    QString m_socketPath;
    /*! \brief 最後の接続エラーの内容。空ならエラーなし。*/
    QString m_lastError;
    /*! \brief ソケットから読んだ、まだ区切れていない受信データ。
     *
     *  メッセージは空行で区切られる。区切りが来るまでここに
     *  ためておく。
     */
    QByteArray m_readBuffer;
    /*! \brief 現在の branch / leaf の一覧。branches プロパティの中身。*/
    QVariantList m_branches;
    /*! \brief フル機能の入力方式切り換えツールボタンを表示するか。
     *  既定値は uim と同じ false。\since 0.2.8
     */
    bool m_showSwitcherButton = false;
    /*! \brief 設定ツールボタンを表示するか。既定値は uim と同じ true。
     *  \since 0.2.8
     */
    bool m_showPreferenceButton = true;
    /*! \brief 日本語辞書ツールボタンを表示するか。
     *  既定値は uim と同じ false。\since 0.2.8
     */
    bool m_showDictionaryButton = false;
    /*! \brief 入力パッドボタンを表示するか。
     *  既定値は uim と同じ false。\since 0.2.8
     */
    bool m_showInputPadButton = false;
    /*! \brief 手書き入力パッドボタンを表示するか。
     *  既定値は uim と同じ false。\since 0.2.8
     */
    bool m_showHandwritingButton = false;
    /*! \brief ヘルプボタンを表示するか。
     *  既定値は uim と同じ false。\since 0.2.8
     */
    bool m_showHelpButton = false;
    /*! \brief アイコン ID から解決済み URL への対応表。
     *
     *  一度探したアイコンはここに覚え、ファイルの有無を
     *  毎回調べ直さない。mutable なのは、const な
     *  resolveIconUrl() からも書き込みたいため。
     */
    mutable QHash<QString, QString> m_iconCache;
};
