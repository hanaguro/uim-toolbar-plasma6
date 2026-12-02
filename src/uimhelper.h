// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * UimHelper -- uim-helper-server と話す C++ モデル
 *
 * LXQt 版が QUimHelperToolbar / UimStateIndicator (QWidget) で行っていた
 * ことと同じ通信を、Plasma 6 の QML から使える形にしたものです。
 *
 * 通信の仕組み (uim のヘルパープロトコル):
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
 *  - メッセージは "\n\n" で区切られる。
 *
 * 接続には libuim の uim_helper_init_client_fd() ではなく
 * QLocalSocket を使う。理由は2つ:
 *  1. libuim のヘルパークライアントはプロセス全体で1つの
 *     静的な fd / バッファを持つ。plasmashell のような共有
 *     プロセスの中では脆く、失敗したときに理由も分からない。
 *  2. plasmashell の環境変数 (XDG_RUNTIME_DIR) が、サーバを
 *     起動したセッションと違う場合がある。その場合は
 *     ソケットの場所が食い違い、libuim の1か所だけの
 *     試行ではつながらない。こちらは候補を複数試し、
 *     試した場所とエラーを QML に出せる。
 *
 * このクラスは QWidget を一切使わない。表示は QML 側の仕事で、
 * こちらは状態 (branches) と操作 (activateProp / launchApp) だけを持つ。
 * そのため Plasma 6 の Plasmoid (QML) からそのまま使える。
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

class UimHelper : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // uim-helper-server に接続できているか
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)
    // パネルに表示する現在の状態 (先頭 branch のラベル等)
    Q_PROPERTY(QString currentLabel READ currentLabel NOTIFY stateChanged)
    Q_PROPERTY(QString currentTooltip READ currentTooltip NOTIFY stateChanged)
    // 先頭 branch のアイコン (見つからなければ空文字。QML は文字表示に fallback)
    Q_PROPERTY(QString currentIconUrl READ currentIconUrl NOTIFY stateChanged)
    // branch / leaf の一覧。QML の ListView / Repeater が読む。
    // 各 branch は QVariantMap:
    //   { iconId, label, tooltip, iconUrl,
    //     leaves: [ { id, label, tooltip, command, checked } ] }
    Q_PROPERTY(QVariantList branches READ branches NOTIFY branchesChanged)
    // 最後に試した (または接続中の) ソケットのパス。診断用。
    Q_PROPERTY(QString socketPath READ socketPath NOTIFY connectionInfoChanged)
    // 最後の接続エラーの内容。空ならエラーなし。
    Q_PROPERTY(QString lastError READ lastError NOTIFY connectionInfoChanged)
    // uim のツールバー設定 (uim-pref の「ツールバー」→「ボタン」) に
    // 連動する、パネル末尾のツールボタンの表示・非表示。
    // ~/.uim.d/customs/custom-toolbar.scm の
    // toolbar-show-*-button? を読む。読めなければ既定値。
    Q_PROPERTY(bool showSwitcherButton READ showSwitcherButton NOTIFY toolbarButtonsChanged)
    Q_PROPERTY(bool showPreferenceButton READ showPreferenceButton NOTIFY toolbarButtonsChanged)
    Q_PROPERTY(bool showDictionaryButton READ showDictionaryButton NOTIFY toolbarButtonsChanged)
    Q_PROPERTY(bool showInputPadButton READ showInputPadButton NOTIFY toolbarButtonsChanged)
    Q_PROPERTY(bool showHandwritingButton READ showHandwritingButton NOTIFY toolbarButtonsChanged)
    Q_PROPERTY(bool showHelpButton READ showHelpButton NOTIFY toolbarButtonsChanged)

public:
    explicit UimHelper(QObject *parent = nullptr);
    ~UimHelper() override;

    bool isConnected() const;
    QString currentLabel() const;
    QString currentTooltip() const;
    QString currentIconUrl() const;
    QVariantList branches() const;
    QString socketPath() const;
    QString lastError() const;
    bool showSwitcherButton() const;
    bool showPreferenceButton() const;
    bool showDictionaryButton() const;
    bool showInputPadButton() const;
    bool showHandwritingButton() const;
    bool showHelpButton() const;

public Q_SLOTS:
    // 接続し直して、prop list を要求し直す
    void refresh();
    // leaf の command を選ぶ (prop_activate を送る)
    void activateProp(const QString &command);
    // uim-im-switcher-qt6 / uim-pref-qt6 などのヘルパーアプリを起動する
    // 成功すれば true を返す
    bool launchApp(const QString &command);
    // 指定したコマンドが PATH 上にあるか (ボタンの表示・非表示用)
    bool commandAvailable(const QString &command) const;

Q_SIGNALS:
    void connectedChanged();
    void stateChanged();
    void branchesChanged();
    void connectionInfoChanged();
    void toolbarButtonsChanged();

private Q_SLOTS:
    void onSocketConnected();
    void onSocketDisconnected();
    void onSocketError(QLocalSocket::LocalSocketError error);
    void onSocketReadyRead();
    void onReconnectTimeout();
    void onToolbarSettingsChanged(const QString &path);

private:
    void startConnection();
    void tryNextCandidate();
    void scheduleNextCandidate(int delayMs);
    void scheduleReconnect();
    void setConnected(bool connected);
    void setLastError(const QString &error);
    QStringList candidateSocketPaths() const;
    void sendRaw(const QByteArray &message);
    void requestPropList();
    void parseHelperMessage(const QString &message);
    void applyPropList(const QStringList &lines);
    void reloadToolbarSettings();
    void watchToolbarSettingsFile();
    QString resolveIconUrl(const QString &iconId) const;
    bool isDarkBackground() const;

    QLocalSocket *m_socket = nullptr;
    QTimer m_reconnectTimer;
    QFileSystemWatcher m_toolbarSettingsWatcher;
    bool m_connected = false;
    QStringList m_candidates;
    int m_candidateIndex = 0;
    QString m_socketPath;
    QString m_lastError;
    QByteArray m_readBuffer;
    QVariantList m_branches;
    // uim-pref のツールバー設定。既定値は uim と同じ
    // (設定ボタンだけ表示、他は非表示)。
    bool m_showSwitcherButton = false;
    bool m_showPreferenceButton = true;
    bool m_showDictionaryButton = false;
    bool m_showInputPadButton = false;
    bool m_showHandwritingButton = false;
    bool m_showHelpButton = false;
    mutable QHash<QString, QString> m_iconCache;
};
