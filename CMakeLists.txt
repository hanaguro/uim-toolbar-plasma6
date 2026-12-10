# SPDX-License-Identifier: GPL-2.0-or-later
# uim-toolbar-plasma6 -- KDE Plasma 6 用 UIM ツールバーアプレット
#
# LXQt 版 (uim-toolbar-qt6-lxqtwidget) と同じ UIM の状態表示を、
# Plasma 6 の Plasmoid として実現するものです。
# Plasma 6 では QtWidgets ベースのアプレットは使えないため、
# UI は QML、UIM との通信は C++ (QML_ELEMENT) で行います。
# uim のソースツリーは不要で、インストール済みの libuim にリンクします。

cmake_minimum_required(VERSION 3.20)
project(uim-toolbar-plasma6 VERSION 0.2.19 LANGUAGES CXX)

set(PROJECT_ID "io.github.hanaguro.uimtoolbar")
set(QML_URI "io.github.hanaguro.uimtoolbar")

find_package(ECM 6.0.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMQmlModule)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Network Qml)

find_package(PkgConfig REQUIRED)
pkg_check_modules(UIM REQUIRED uim)

# ---------------------------------------------------------------------------
# C++ 部分: UIM と話す QML モジュール
# ---------------------------------------------------------------------------
add_library(uimtoolbar)

ecm_add_qml_module(uimtoolbar
    URI "${QML_URI}"
    VERSION 1.0
    GENERATE_PLUGIN_SOURCE
    PLUGIN_TARGET uimtoolbar
)

target_sources(uimtoolbar PRIVATE
    src/uimhelper.cpp
    src/uimhelper.h
)

target_include_directories(uimtoolbar PRIVATE
    src
    ${UIM_INCLUDE_DIRS}
)

target_link_libraries(uimtoolbar PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    ${UIM_LIBRARIES}
)

# pkg-config が -L/-l 以外のフラグ (例: -pthread) を返す場合に備える
target_compile_options(uimtoolbar PRIVATE ${UIM_CFLAGS_OTHER})

ecm_finalize_qml_module(uimtoolbar)

# ---------------------------------------------------------------------------
# QML 部分: Plasmoid パッケージ
# ---------------------------------------------------------------------------
install(DIRECTORY package/
    DESTINATION ${KDE_INSTALL_DATADIR}/plasma/plasmoids/${PROJECT_ID}
)

# ---------------------------------------------------------------------------
# アンインストール: cmake --build build --target uninstall
# (CMake に uninstall は標準で無いので、install_manifest.txt を読む
# スクリプトを用意する。/usr に入れた場合は sudo で実行すること)
# ---------------------------------------------------------------------------
if(NOT TARGET uninstall)
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake_uninstall.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake"
        @ONLY)
    add_custom_target(uninstall
        COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake)
endif()
