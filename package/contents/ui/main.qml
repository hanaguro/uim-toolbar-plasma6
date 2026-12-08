// SPDX-License-Identifier: GPL-2.0-or-later
// UIM Toolbar -- Plasma 6 Plasmoid のルート
//
// LXQt 版では QUimHelperToolbar (QWidget) をパネルにそのまま
// 埋め込んでいたが、Plasma 6 には QtWidgets のアプレットがないため、
// ここでは PlasmoidItem (QML) をルートにし、状態は C++ の
// UimHelper (QML_ELEMENT) からもらう。表示だけが QML の仕事。
//
// compactRepresentation / fullRepresentation は別ファイルに分けず
// このファイルに直書きする。別ファイルに分け、UimHelper を
// プロパティで渡す (0.2.0) や plasmoid.rootItem 経由で取る (0.2.1)
// 書き方では、Plasma 6 で binding が届かず helper が null になり、
// 「Not connected」のまま Socket: / エラーの行も出ないことがあった。
// 同じファイル内なら id (uimHelper) を直接参照でき、確実に届く。

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import io.github.hanaguro.uimtoolbar

PlasmoidItem {
    id: root

    // モデル。インスタンスごとに1つ作られる。
    UimHelper {
        id: uimHelper
    }

    // パネルでは常にコンパクト表示にする
    preferredRepresentation: compactRepresentation

    // ポップアップに表示する branch。-1 は全 branch。
    // パネルの branch ボタンを押すと、その branch だけを表示する。
    // 具体的には、fullRepresentation の Repeater の model がこの値を
    // 見て、指された branch だけを [branch] という 1要素の配列にして
    // 表示する。-1 のときは uimHelper.branches をそのまま使う。
    // 値が変わると Repeater が作り直され、ポップアップの中身が
    // 入れ替わる。未接続時に "?" / "UIM" ボタンを押すと -1 になる。
    property int popupBranch: -1

    // ポップアップの開閉と、表示する branch の切り替え。
    // パネルのボタン (状態ボタン、branch ボタン) から呼ばれる。
    // 動作は次の通り:
    //  - ポップアップが開いていて、同じ branch のボタンなら閉じる
    //    (もう一度押すと閉じる、トグル動作)。
    //  - 違う branch のボタンなら、popupBranch を切り替えて
    //    開いたままにする (閉じて開き直すことはしない)。
    //  - ポップアップが閉じていれば、popupBranch を設定して開く。
    // branch には branch の index (0, 1, ...) を渡す。-1 は
    // 全 branch (未接続時の "?" / "UIM" ボタンが使う)。
    // 項目を選んでもポップアップは閉じない (選択は一覧の中で行う)。
    function togglePopup(branch) {
        if (root.expanded && root.popupBranch === branch) {
            root.expanded = false
        } else {
            root.popupBranch = branch
            root.expanded = true
        }
    }

    toolTipMainText: uimHelper.connected
        ? (uimHelper.currentTooltip !== "" ? uimHelper.currentTooltip : i18n("UIM Toolbar"))
        : i18n("UIM Toolbar")
    toolTipSubText: uimHelper.connected
        ? (uimHelper.currentLabel !== "" ? uimHelper.currentLabel : "")
        : i18n("Not connected to uim-helper-server")

    // パネルに表示する小さな姿。
    // branch ボタンはクリックでその branch だけの選択ポップアップを開く
    // (例: ▽ は入力メソッド一覧、あ は入力モード一覧)。
    // 右端のツールボタン群は uim-pref の「ツールバー」→「ボタン」
    // のチェックに連動して表示される
    // (uim-toolbar-qt5 の右端のボタン群に相当)。
    compactRepresentation: RowLayout {
        spacing: 0

        PlasmaComponents.ToolButton {
            visible: !uimHelper.connected || uimHelper.branches.length === 0
            text: !uimHelper.connected ? "?" : "UIM"
            flat: true
            onClicked: root.togglePopup(-1)
        }

        Repeater {
            model: uimHelper.branches

            PlasmaComponents.ToolButton {
                flat: true
                // アイコンが見つかれば画像、なければラベル文字
                icon.source: modelData.iconUrl !== "" ? modelData.iconUrl : ""
                icon.name: modelData.iconUrl !== "" ? "" : "input-keyboard"
                text: modelData.iconUrl !== "" ? "" : (modelData.label !== "" ? modelData.label : "UIM")
                // ボタンごとのツールチップは付けない。パネル全体の
                // ツールチップは上の PlasmoidItem が出す。
                // クリックでその branch の選択ポップアップを開く
                // (次へ進むのではなく、選ぶための一覧を出す)。
                onClicked: root.togglePopup(index)
            }
        }

        // ツールボタン (uim-toolbar-qt5 の右端のボタン群に相当)。
        // 表示は uim-pref の「ツールバー」→「ボタン」のチェックと
        // コマンドの有無で決まる。アプレット独自の設定はない。
        // 順序は uim-pref の表示順と同じ。
        PlasmaComponents.ToolButton {
            visible: uimHelper.showSwitcherButton && uimHelper.commandAvailable("uim-im-switcher-qt6")
            icon.name: "view-switch"
            flat: true
            onClicked: uimHelper.launchApp("uim-im-switcher-qt6")
        }
        PlasmaComponents.ToolButton {
            visible: uimHelper.showPreferenceButton && uimHelper.commandAvailable("uim-pref-qt6")
            icon.name: "configure"
            flat: true
            onClicked: uimHelper.launchApp("uim-pref-qt6")
        }
        PlasmaComponents.ToolButton {
            visible: uimHelper.showDictionaryButton && uimHelper.commandAvailable("uim-dict-gtk3")
            icon.name: "x-office-address-book"
            flat: true
            onClicked: uimHelper.launchApp("uim-dict-gtk3")
        }
        PlasmaComponents.ToolButton {
            visible: uimHelper.showInputPadButton && uimHelper.commandAvailable("uim-chardict-qt6")
            icon.name: "accessories-character-map"
            flat: true
            onClicked: uimHelper.launchApp("uim-chardict-qt6")
        }
        PlasmaComponents.ToolButton {
            visible: uimHelper.showHandwritingButton && uimHelper.commandAvailable("uim-tomoe-gtk")
            icon.name: "draw-freehand"
            flat: true
            onClicked: uimHelper.launchApp("uim-tomoe-gtk")
        }
        PlasmaComponents.ToolButton {
            visible: uimHelper.showHelpButton && uimHelper.commandAvailable("uim-help")
            icon.name: "help-contents"
            flat: true
            onClicked: uimHelper.launchApp("uim-help")
        }

    }

    // クリックで開くポップアップ。branch / leaf の一覧。
    fullRepresentation: ColumnLayout {
        Layout.minimumWidth: Kirigami.Units.gridUnit * 16
        Layout.minimumHeight: Kirigami.Units.gridUnit * 10
        spacing: Kirigami.Units.smallSpacing

        // 一覧のキーボードスクロール (下 / 上キー)。
        // ポップアップ内のどこかにフォーカスがあるときに効く。
        // マウスホイールはフォーカスがなくても ScrollView が受ける。
        Keys.onDownPressed: (event) => { branchVBar.increase(); event.accepted = true }
        Keys.onUpPressed: (event) => { branchVBar.decrease(); event.accepted = true }

        Kirigami.Heading {
            level: 2
            text: i18n("UIM Toolbar")
        }

        // 状態メッセージは1つにまとめる
        // (未接続 / 接続済みで一覧なし)。
        PlasmaComponents.Label {
            visible: !uimHelper.connected || uimHelper.branches.length === 0
            text: !uimHelper.connected
                  ? i18n("Not connected to uim-helper-server. Start UIM and try again.")
                  : i18n("Connected. Focus an application using UIM to see the input method list.")
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        // 接続失敗の診断情報。試したソケットの場所とエラーを出す。
        PlasmaComponents.Label {
            visible: !uimHelper.connected && uimHelper.socketPath !== ""
            text: "Socket: " + uimHelper.socketPath
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        PlasmaComponents.Label {
            visible: !uimHelper.connected && uimHelper.lastError !== ""
            text: uimHelper.lastError
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        PlasmaComponents.Button {
            visible: !uimHelper.connected
            text: i18n("Retry connection")
            onClicked: uimHelper.refresh()
        }

        // branch ごとの一覧。長い一覧はスクロールする
        // (入力メソッドが 20 個以上あるとポップアップに収まらないため)。
        // 高さは内容に合わせるが、16 gridUnit で頭打ちにする。
        QQC2.ScrollView {
            id: branchScroll
            Layout.fillWidth: true
            Layout.minimumHeight: Kirigami.Units.gridUnit * 4
            Layout.preferredHeight: Math.min(branchScroll.contentHeight,
                                             Kirigami.Units.gridUnit * 16)
            Layout.maximumHeight: Kirigami.Units.gridUnit * 16
            clip: true

            QQC2.ScrollBar.vertical: QQC2.ScrollBar { id: branchVBar }

            ColumnLayout {
                width: branchScroll.availableWidth
                spacing: 0

                Repeater {
                    // popupBranch が指す branch だけを表示する
                    // (-1 または範囲外なら全 branch)。
                    model: root.popupBranch >= 0 && root.popupBranch < uimHelper.branches.length
                           ? [uimHelper.branches[root.popupBranch]]
                           : uimHelper.branches

                    ColumnLayout {
                        spacing: 0
                        Layout.fillWidth: true

                        PlasmaComponents.Label {
                            text: modelData.label !== "" ? modelData.label : modelData.iconId
                            font.bold: true
                            visible: modelData.label !== ""
                        }

                        Repeater {
                            model: modelData.leaves

                            Item {
                                Layout.fillWidth: true
                                Layout.preferredHeight: Kirigami.Units.gridUnit * 1.4

                                RowLayout {
                                    anchors.fill: parent
                                    spacing: Kirigami.Units.smallSpacing

                                    PlasmaComponents.RadioButton {
                                        checked: modelData.checked
                                        onClicked: uimHelper.activateProp(modelData.command)
                                    }
                                    PlasmaComponents.Label {
                                        text: modelData.label
                                        Layout.fillWidth: true
                                    }
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: uimHelper.activateProp(modelData.command)
                                }
                            }
                        }

                        Kirigami.Separator {
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }

    }

    // パネル上では背景を描かず、アイコン/文字だけにする
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
}
