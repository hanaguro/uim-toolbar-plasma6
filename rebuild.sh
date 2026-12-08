#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# uim-toolbar-plasma6 の再ビルド + インストール + plasmashell 再起動を
# 1コマンドでやるスクリプト。毎回 README の手順を打ち直す代わりに:
#
#   ./rebuild.sh            # 構成 (初回のみ) → ビルド → インストール → 再起動
#   ./rebuild.sh --clean    # build を消して最初から構成し直す
#   ./rebuild.sh --uninstall # インストール済みファイルを消すだけ
#   ./rebuild.sh --no-restart # 再起動だけしない (パネルを触りたくないとき)
#
# インストール先は既定で /usr (今までと同じ)。~/.local に入れたい
# 場合は ./rebuild.sh --prefix "$HOME/.local" のように指定する。
# その場合は sudo は使われない。
set -eu

PREFIX="/usr"
CLEAN=0
UNINSTALL=0
RESTART=1

while [ $# -gt 0 ]; do
    case "$1" in
        --clean)     CLEAN=1 ;;
        --uninstall) UNINSTALL=1 ;;
        --no-restart) RESTART=0 ;;
        --prefix)    PREFIX="$2"; shift ;;
        --prefix=*)  PREFIX="${1#--prefix=}" ;;
        -h|--help)
            sed -n '2,12p' "$0"
            exit 0 ;;
        *) echo "不明なオプション: $1 (./rebuild.sh --help を参照)" >&2; exit 1 ;;
    esac
    shift
done

cd "$(dirname "$0")"

SUDO=""
[ "$PREFIX" = "/usr" ] && SUDO="sudo"

if [ "$CLEAN" -eq 1 ]; then
    rm -rf build
fi

if [ ! -f build/CMakeCache.txt ]; then
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX="$PREFIX"
fi

if [ "$UNINSTALL" -eq 1 ]; then
    $SUDO cmake --build build --target uninstall
    exit 0
fi

cmake --build build -j"$(nproc)"
$SUDO cmake --install build

if [ "$RESTART" -eq 1 ]; then
    systemctl --user restart plasma-plasmashell
fi

echo "完了しました。パネルに UIM ツールバーが表示されるか確認してください。"
