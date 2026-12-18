// SPDX-License-Identifier: GPL-2.0-or-later
// vim: set ts=4 sw=4 et:
/*
 * UimHelper クラスの実装。プロトコルの詳細は uimhelper.h を参照。
 *
 *  \note ここでは uim のソースツリーを一切使わない。
 *  インストール済み libuim の公開ヘッダ (uim/uim.h, uim/uim-helper.h)
 *  は、ソケットの場所 (uim_helper_get_pathname) と
 *  設定の読み込み直し (uim_prop_reload_configs) にだけ使う。
 *  接続そのものは QLocalSocket で行う。
 *  LXQt 版のように extern/uim を configure してビルドする必要はない。
 *
 *  \note ドキュメント用のコメント (Doxygen 形式) は、関数の宣言がある
 *  uimhelper.h に付けてある。このファイルのコメントは、実装を読む
 *  ときの説明が中心。ヘッダに宣言が無いもの (無名名前空間の
 *  ヘルパー関数) だけ、ここに Doxygen コメントを付けてある。
 */

#include "uimhelper.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QLocalSocket>
#include <QPalette>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringDecoder>
#include <QUrl>

#include <clocale>
#include <unistd.h>

#include <uim/uim.h>
#include <uim/uim-helper.h>

namespace
{
constexpr int kReconnectIntervalMs = 5000;

/* uim の pixmaps が置かれている候補ディレクトリの一覧を作る。
 * (無名名前空間にある内部ヘルパーのため、qdoc のドキュメント対象外。
 *  ここは通常のコメントにしてある)
 *
 *  ディストリビューションでパスが違うので、見つかるまで順に探す。
 *  順序は次の通り:
 *  - 環境変数 UIM_PIXMAPSDIR (指定されていれば)
 *  - /usr/share/uim/pixmaps
 *  - /usr/local/share/uim/pixmaps
 *  - /usr/share/pixmaps
 *  - XDG_DATA_DIRS 配下の uim/pixmaps (例: ~/.local/share/uim/pixmaps)
 *
 *  重複は除く。resolveIconUrl() がこの一覧の順に探す。
 *  戻り値は候補ディレクトリの一覧。
 */
QStringList pixmapSearchDirs()
{
    QStringList dirs;
    const QString envDir = qEnvironmentVariable("UIM_PIXMAPSDIR");
    if (!envDir.isEmpty()) {
        dirs << envDir;
    }
    dirs << QStringLiteral("/usr/share/uim/pixmaps")
         << QStringLiteral("/usr/local/share/uim/pixmaps")
         << QStringLiteral("/usr/share/pixmaps");
    // XDG_DATA_DIRS 配下 (例: ~/.local/share/uim/pixmaps) も探す
    dirs << QStandardPaths::locateAll(QStandardPaths::GenericDataLocation,
                                       QStringLiteral("uim/pixmaps"),
                                       QStandardPaths::LocateDirectory);
    dirs.removeDuplicates();
    return dirs;
}
} // namespace

UimHelper::UimHelper(QObject *parent)
    : QObject(parent)
{
    // uim_init() はプロセスで1回でよい。複数インスタンスができても
    // 2回目以降は呼ばない。設定の読み込み直しにだけ使う。
    static bool uimInitialized = false;
    if (!uimInitialized) {
        std::setlocale(LC_ALL, "");
        uim_init();
        uimInitialized = true;
    }

    // uim-pref のツールバー設定 (ボタン表示) を読む。
    reloadToolbarSettings();

    // uim-pref の「適用」は custom_reload_notify を送らない
    // (あるいはファイル書き込みより先に送る) ことがあるため、
    // 設定ファイル自体も監視する。ファイルが変われば読み直す。
    connect(&m_toolbarSettingsWatcher, &QFileSystemWatcher::fileChanged,
            this, &UimHelper::onToolbarSettingsChanged);
    connect(&m_toolbarSettingsWatcher, &QFileSystemWatcher::directoryChanged,
            this, &UimHelper::onToolbarSettingsChanged);
    watchToolbarSettingsFile();

    m_reconnectTimer.setSingleShot(true);
    m_reconnectTimer.setInterval(kReconnectIntervalMs);
    connect(&m_reconnectTimer, &QTimer::timeout,
            this, &UimHelper::onReconnectTimeout);

    startConnection();
}

UimHelper::~UimHelper()
{
    if (m_socket) {
        m_socket->disconnectFromServer();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
}

bool UimHelper::isConnected() const
{
    return m_connected;
}

QString UimHelper::currentLabel() const
{
    if (m_branches.isEmpty()) {
        return QString();
    }
    return m_branches.constFirst().toMap().value(QStringLiteral("label")).toString();
}

QString UimHelper::currentTooltip() const
{
    if (m_branches.isEmpty()) {
        return QString();
    }
    return m_branches.constFirst().toMap().value(QStringLiteral("tooltip")).toString();
}

QString UimHelper::currentIconUrl() const
{
    if (m_branches.isEmpty()) {
        return QString();
    }
    return m_branches.constFirst().toMap().value(QStringLiteral("iconUrl")).toString();
}

QVariantList UimHelper::branches() const
{
    return m_branches;
}

QString UimHelper::socketPath() const
{
    return m_socketPath;
}

QString UimHelper::lastError() const
{
    return m_lastError;
}

bool UimHelper::showSwitcherButton() const
{
    return m_showSwitcherButton;
}

bool UimHelper::showPreferenceButton() const
{
    return m_showPreferenceButton;
}

bool UimHelper::showDictionaryButton() const
{
    return m_showDictionaryButton;
}

bool UimHelper::showInputPadButton() const
{
    return m_showInputPadButton;
}

bool UimHelper::showHandwritingButton() const
{
    return m_showHandwritingButton;
}

bool UimHelper::showHelpButton() const
{
    return m_showHelpButton;
}

void UimHelper::reloadToolbarSettings()
{
    // uim-pref が書く設定ファイルを読む。libuim の custom API
    // (uim_custom_get) でも同じ値が取れるが、別ライブラリ
    // (libuim-custom) と構造体の詳細に依存するので、ここでは
    // テキストを直接読む。形式は (define <シンボル> #t/#f)。
    // ファイルが無い・定義が無い場合は uim の既定値を使う。
    // ~/.uim に直接書いた値は拾えない (uim-pref 経由が対象)。
    const QString path = QDir::homePath()
        + QStringLiteral("/.uim.d/customs/custom-toolbar.scm");
    QFile file(path);
    QString content;	// char *と違い、長さ0の空文字列(QStringオブジェクト)となる
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        content = QString::fromUtf8(file.readAll());
    }

    auto readBool = [&content](const char *symbol, bool defaultValue) {
        const QRegularExpression re(
            QStringLiteral("\\(define\\s+")
            + QRegularExpression::escape(QString::fromLatin1(symbol))
            + QStringLiteral("\\s+#([tf])"));
        const QRegularExpressionMatch m = re.match(content);
        if (!m.hasMatch()) {
            return defaultValue;
        }
        return m.captured(1) == QLatin1String("t");
    };

    const bool switcher = readBool("toolbar-show-switcher-button?", false);
    const bool pref = readBool("toolbar-show-pref-button?", true);
    const bool dict = readBool("toolbar-show-dict-button?", false);
    const bool inputPad = readBool("toolbar-show-input-pad-button?", false);
    const bool handwriting = readBool("toolbar-show-handwriting-input-pad-button?", false);
    const bool help = readBool("toolbar-show-help-button?", false);

    if (switcher == m_showSwitcherButton
        && pref == m_showPreferenceButton
        && dict == m_showDictionaryButton
        && inputPad == m_showInputPadButton
        && handwriting == m_showHandwritingButton
        && help == m_showHelpButton) {
        return;
    }
    m_showSwitcherButton = switcher;
    m_showPreferenceButton = pref;
    m_showDictionaryButton = dict;
    m_showInputPadButton = inputPad;
    m_showHandwritingButton = handwriting;
    m_showHelpButton = help;
    Q_EMIT toolbarButtonsChanged();
}

void UimHelper::watchToolbarSettingsFile()
{
    const QString uimDir = QDir::homePath() + QStringLiteral("/.uim.d");
    const QString customsDir = uimDir + QStringLiteral("/customs");
    const QString toolbarFile = customsDir + QStringLiteral("/custom-toolbar.scm");
    // ~/.uim.d も監視する。customs ディレクトリがまだ無くて
    // あとから作られた場合にも気づけるようにするため。
    if (QDir(uimDir).exists()
        && !m_toolbarSettingsWatcher.directories().contains(uimDir)) {
        m_toolbarSettingsWatcher.addPath(uimDir);
    }
    if (QDir(customsDir).exists()
        && !m_toolbarSettingsWatcher.directories().contains(customsDir)) {
        m_toolbarSettingsWatcher.addPath(customsDir);
    }
    if (QFile::exists(toolbarFile)
        && !m_toolbarSettingsWatcher.files().contains(toolbarFile)) {
        m_toolbarSettingsWatcher.addPath(toolbarFile);
    }
}

void UimHelper::onToolbarSettingsChanged(const QString &path)
{
    Q_UNUSED(path);	// path はこの関数中で使わない(警告防止)
    // 監視が外れていたら張り直す (置き換え保存をすると
    // ファイルの監視が外れることがあるため)。
    watchToolbarSettingsFile();
    // 書き込みの途中で読むと半端な内容になることがあるので、
    // 少し待ってから読み直す。
    QTimer::singleShot(300, this, [this]() {
        // 300ms後に実行する予約だけをイベントキューにポンと投げて、0ミリ秒で即座に次の行へ進む
        reloadToolbarSettings();
        watchToolbarSettingsFile();
    });
}

void UimHelper::refresh()
{
    if (m_connected) {
        requestPropList();
        return;
    }
    startConnection();
}

void UimHelper::activateProp(const QString &command)
{
    if (command.isEmpty()) {
        return;
    }
    if (!m_connected) {
        startConnection();
        return;
    }
    // 上流の QHelperPopupMenu と同じ形式。
    // libuim の send_message は末尾に "\n" を足すので、
    // 直接送る場合は "\n\n" まで含める。
    sendRaw("prop_activate\n" + command.toUtf8() + "\n\n");
    // 新しい状態はサーバからの prop_list_update で届くので、
    // ここでは表示を変えない。
}

bool UimHelper::launchApp(const QString &command)
{
    if (command.isEmpty()) {
        return false;
    }
    return QProcess::startDetached(command);
}

bool UimHelper::commandAvailable(const QString &command) const
{
    if (command.isEmpty()) {
        return false;
    }
    return !QStandardPaths::findExecutable(command).isEmpty();
}

QStringList UimHelper::candidateSocketPaths() const
{
    QStringList paths;

    // 1. libuim が計算する場所 (現在の環境変数から)
    char libuimPath[4096];
    if (uim_helper_get_pathname(libuimPath, sizeof(libuimPath))) {
        paths << QString::fromLocal8Bit(libuimPath);
    }

    // 2. /run/user/<uid>/uim/socket/uim-helper
    //    plasmashell の XDG_RUNTIME_DIR が空・別値でも、
    //    サーバはたいていここで待っている。
    // arg() -> QString のメンバ関数で、文字列内の %1 を引数で渡された値に置き換えた新しい QString を返す
    // ::getuid() -> 先頭に付いている ::（グローバルスコープ解決演算子）は、
    //              「クラス内のメンバ関数ではなく、C言語のグローバル名前空間にある標準関数 getuid() を
    //              確実に呼び出す」という意味を明示するC++の慣習
    paths << QStringLiteral("/run/user/%1/uim/socket/uim-helper").arg(::getuid());

    // 3. $XDG_RUNTIME_DIR/uim/socket/uim-helper (明示)
    const QString xdgRuntime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (!xdgRuntime.isEmpty()) {
        paths << xdgRuntime + QStringLiteral("/uim/socket/uim-helper");
    }

    // 4. ~/.uim.d/socket/uim-helper (XDG_RUNTIME_DIR がない場合の場所)
    paths << QDir::homePath() + QStringLiteral("/.uim.d/socket/uim-helper");

    paths.removeDuplicates();
    return paths;
}

void UimHelper::startConnection()
{
    if (m_socket
        && (m_socket->state() == QLocalSocket::ConnectingState
            || m_socket->state() == QLocalSocket::ConnectedState)) {
        return;
    }
    m_candidates = candidateSocketPaths();
    m_candidateIndex = 0;
    tryNextCandidate();
}

void UimHelper::tryNextCandidate()
{
    if (m_candidateIndex >= m_candidates.size()) {
        setConnected(false);
        if (m_lastError.isEmpty()) {
            setLastError(QStringLiteral("no helper socket found"));
        }
        scheduleReconnect();
        return;
    }

    if (m_socket) {
        m_socket->deleteLater();
        m_socket = nullptr;
    }

    m_socketPath = m_candidates.at(m_candidateIndex);
    Q_EMIT connectionInfoChanged();

    m_socket = new QLocalSocket(this);
    connect(m_socket, &QLocalSocket::connected,
            this, &UimHelper::onSocketConnected);
    connect(m_socket, &QLocalSocket::disconnected,
            this, &UimHelper::onSocketDisconnected);
    connect(m_socket, &QLocalSocket::errorOccurred,
            this, &UimHelper::onSocketError);
    connect(m_socket, &QLocalSocket::readyRead,
            this, &UimHelper::onSocketReadyRead);
    m_socket->connectToServer(m_socketPath);
}

void UimHelper::scheduleNextCandidate(int delayMs)
{
    // 第1引数（delayMs）： 待機時間（ミリ秒）
    // 第2引数（this：コンテキストオブジェクト）： タイマーの寿命を 
    //   UimHelper インスタンス自身に紐づけます。もし待機時間（delayMs）が経過する前に 
    //   UimHelper オブジェクトが破棄（終了）された場合、Qt が自動的にこのタイマーをキャンセルし、
    //   破棄済みオブジェクトへの不正アクセス（ダングリングポインタによるクラッシュ）を防ぐ
    // 第3引数（[this]() { ... }：ラムダ式）： タイマー発火時に実行する処理
    QTimer::singleShot(delayMs, this, [this]() {
        ++m_candidateIndex;
        tryNextCandidate();
    });
}

void UimHelper::scheduleReconnect()
{
    if (!m_reconnectTimer.isActive()) {
        m_reconnectTimer.start();
    }
}

void UimHelper::onReconnectTimeout()
{
    if (m_connected) {
        return;
    }
    startConnection();
}

void UimHelper::setConnected(bool connected)
{
    if (m_connected == connected) {
        return;
    }
    m_connected = connected;
    Q_EMIT connectedChanged();
}

void UimHelper::setLastError(const QString &error)
{
    if (m_lastError == error) {
        return;
    }
    m_lastError = error;
    Q_EMIT connectionInfoChanged();
}

void UimHelper::onSocketConnected()
{
    setConnected(true);
    setLastError(QString());
    requestPropList();
}

void UimHelper::onSocketDisconnected()
{
    setConnected(false);
    if (m_socket && !m_socket->errorString().isEmpty()) {
        setLastError(m_socket->errorString());
    }
    scheduleReconnect();
}

void UimHelper::onSocketError(QLocalSocket::LocalSocketError socketError)
{
    Q_UNUSED(socketError);
    if (!m_socket) {
        return;
    }
    // 接続中のエラーは QLocalSocket のエラー文字列を残す。
    // まだつながっていない場合は次の候補を試す。
    setLastError(m_socket->errorString());
    if (m_connected) {
        return;
    }
    if (m_socket->state() == QLocalSocket::UnconnectedState) {
        scheduleNextCandidate(0);
    }
}

void UimHelper::onSocketReadyRead()
{
    if (!m_socket) {
        return;
    }
    m_readBuffer += m_socket->readAll();

    // メッセージは "\n\n" で区切られる。
    int end = -1;
    while ((end = m_readBuffer.indexOf("\n\n")) >= 0) {
	// m_readBufferの先頭からend + 2までをコピーして切り出す
        const QByteArray raw = m_readBuffer.left(end + 2);
        m_readBuffer.remove(0, end + 2);

        // メッセージは "prop_list_update\ncharset=UTF-8\n..." の形。
        // charset が書かれていればそれでデコードし、なければ UTF-8 とみなす。
        QString message;
        const QList<QByteArray> headLines = raw.split('\n');
        QString charset = QStringLiteral("UTF-8");
	// charset=の行は2行目になると決めうちで問題ない
        if (headLines.size() > 1 && headLines.at(1).startsWith("charset=")) {
            charset = QString::fromLatin1(headLines.at(1).mid(8)).trimmed();
        }
        if (charset.isEmpty()) {
            charset = QStringLiteral("UTF-8");
        }
        QStringDecoder decoder(charset.toLatin1().constData());
        message = decoder(raw);
        if (message.isEmpty()) {
            message = QString::fromUtf8(raw);
        }

        parseHelperMessage(message);
    }
}

void UimHelper::sendRaw(const QByteArray &message)
{
    if (!m_socket || m_socket->state() != QLocalSocket::ConnectedState) {
        return;
    }
    m_socket->write(message);
    m_socket->flush();
}

void UimHelper::requestPropList()
{
    sendRaw("prop_list_get\n\n");
    // uim-helper プロトコルは、複数行にわたるテキストデータをやり取りするため、
    // 「空行（連続する2つの改行 \n\n）を1つのメッセージの終わり（終端記号）とみなす」という
    // 仕様になっている
}

void UimHelper::parseHelperMessage(const QString &message)
{
    const QStringList lines = message.split(u'\n', Qt::SkipEmptyParts);
    if (lines.isEmpty()) {
        return;
    }
    if (lines.constFirst() == QLatin1String("prop_list_update")) {
        applyPropList(lines);
    } else if (lines.constFirst() == QLatin1String("custom_reload_notify")) {
        uim_prop_reload_configs();
        // uim-pref で設定が変わった (ツールバーのボタン表示など)。
        // 設定ファイルを読み直してパネルのツールボタンに反映する。
        reloadToolbarSettings();
        requestPropList();
    }
}

void UimHelper::applyPropList(const QStringList &lines)
{
    QVariantList branches;
    for (const QString &line : lines) {
	// prop_list_updateではツールバーに表示するボタンやメニュー項目のデータが
	// タブ文字区切り(TSV形式)の1行テキストとして送られてくる
        const QStringList fields = line.split(u'\t', Qt::SkipEmptyParts);
        if (fields.isEmpty()) {
            continue;
        }
        // branch:  branch \t <icon id> \t <label> \t <tooltip>
        if (fields.constFirst().startsWith(QLatin1String("branch"))) {
            QVariantMap branch;
            const QString iconId = fields.size() > 1 ? fields.at(1) : QString();
            branch[QStringLiteral("iconId")] = iconId;
            branch[QStringLiteral("label")] = fields.size() > 2 ? fields.at(2) : QString();
            branch[QStringLiteral("tooltip")] = fields.size() > 3 ? fields.at(3) : QString();
            branch[QStringLiteral("iconUrl")] = resolveIconUrl(iconId);
            branch[QStringLiteral("leaves")] = QVariantList{};
            branches.append(branch);
            // leaf は branches.last() に足していく (下の leaf 処理を参照)。
        }
        // leaf:  leaf \t <id> \t (未使用) \t <label> \t <tooltip>
        //        \t <command> [\t * (現在選択中)]
        else if (fields.constFirst().startsWith(QLatin1String("leaf"))) {
            if (branches.isEmpty() || fields.size() < 6) {
                continue;
            }
            QVariantMap leaf;
            leaf[QStringLiteral("id")] = fields.at(1);
            leaf[QStringLiteral("label")] = fields.at(3);
            leaf[QStringLiteral("tooltip")] = fields.at(4);
            leaf[QStringLiteral("command")] = fields.at(5);
            leaf[QStringLiteral("checked")] = fields.size() > 6 && fields.at(6) == QLatin1String("*");

            // リストの末尾にある直近の branch をリストから抜き取り（削除して取得）、QVariantMap に変換
            QVariantMap branch = branches.takeLast().toMap();
            // その中の "leaves" リストを取り出し("leaves"は残る)、新しい leaf を append
            QVariantList leaves = branch.value(QStringLiteral("leaves")).toList();
            leaves.append(leaf);
            // branch["leaves"] = leaves: 更新したリストを branch に戻す(上書き更新)
            branch[QStringLiteral("leaves")] = leaves;
            // 書き換え終わった branch を再び branches の末尾に戻す
            branches.append(branch);
        }
    }

    m_branches = branches;
    Q_EMIT branchesChanged();
    Q_EMIT stateChanged();
}

QString UimHelper::resolveIconUrl(const QString &iconId) const
{
    if (iconId.isEmpty()) {
        return QString();
    }
    if (m_iconCache.contains(iconId)) {
        return m_iconCache.value(iconId);
    }
    QString found;
    const QStringList candidates = isDarkBackground()
        ? QStringList{iconId + QStringLiteral("_dark_background.png"),
                      iconId + QStringLiteral(".png")}
        : QStringList{iconId + QStringLiteral(".png")};
    for (const QString &dir : pixmapSearchDirs()) {
        for (const QString &name : candidates) {
            const QString path = QDir(dir).filePath(name);
            if (QFile::exists(path)) {
                found = QUrl::fromLocalFile(path).toString();
                break;
            }
        }
        if (!found.isEmpty()) {
            break;
        }
    }
    m_iconCache.insert(iconId, found);
    return found;
}

bool UimHelper::isDarkBackground() const
{
    // qAppはplasmashell 自身の QGuiApplication インスタンスを指すマクロ
    const QGuiApplication *app = qApp;
    if (!app) {
        return false;
    }
    // パネルの背景が暗いかどうかを、アプリケーションパレットの
    // Window 色の明るさで近似する。厳密なテーマ判定ではない。
    return app->palette().color(QPalette::Window).lightness() < 128;
}
