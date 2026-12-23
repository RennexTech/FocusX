#!/usr/bin/env bash
# FocusX build for Linux and macOS.  Needs Qt 6 (with Quick Controls 2, Multimedia, Widgets) + CMake + Ninja.
#   Linux (Ubuntu):  sudo apt install cmake ninja-build qt6-base-dev qt6-declarative-dev qt6-multimedia-dev \
#                    qml6-module-qtquick-controls qml6-module-qtquick-layouts qml6-module-qtquick-window \
#                    qml6-module-qtquick-shapes qml6-module-qtquick-templates
#   macOS:           brew install qt cmake ninja   (or point QT_PREFIX at your Qt kit)
set -e
cd "$(dirname "$0")"
PREFIX="${QT_PREFIX:-}"
[ -z "$PREFIX" ] && [ -d "$HOME/Qt/6.12.1/macos" ] && PREFIX="$HOME/Qt/6.12.1/macos"
[ -z "$PREFIX" ] && [ -d "$HOME/Qt/6.12.1/gcc_64" ] && PREFIX="$HOME/Qt/6.12.1/gcc_64"
ARGS=(-S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release)
[ -n "$PREFIX" ] && ARGS+=(-DCMAKE_PREFIX_PATH="$PREFIX")
cmake "${ARGS[@]}"
cmake --build build --parallel
if [ "$(uname)" = "Darwin" ] && [ -n "$PREFIX" ] && [ -x "$PREFIX/bin/macdeployqt" ]; then
  "$PREFIX/bin/macdeployqt" build/FocusX.app -qmldir=qml
  echo "Built build/FocusX.app"
else
  echo "Built build/FocusX"
fi
