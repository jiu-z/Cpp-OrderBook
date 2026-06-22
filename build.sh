#!/usr/bin/env bash
# OrderBook プロジェクトのビルドスクリプト
# 使用方法:
#   ./build.sh          — デバッグビルド + テスト実行
#   ./build.sh release  — リリースビルド
#   ./build.sh clean    — ビルドディレクトリ削除
set -euo pipefail

BUILD_DIR="build"
BUILD_TYPE="${1:-debug}"

case "$BUILD_TYPE" in
    clean)
        echo "[INFO] Cleaning build directory..."
        rm -rf "$BUILD_DIR"
        echo "[INFO] Done."
        exit 0
        ;;
    release)
        CMAKE_BUILD_TYPE="Release"
        ;;
    debug|*)
        CMAKE_BUILD_TYPE="Debug"
        ;;
esac

echo "[INFO] Build type: $CMAKE_BUILD_TYPE"

# ビルドディレクトリ作成
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

# CMake configure: Google Test のダウンロードも実行される
echo "[INFO] Running cmake configure..."
cmake .. \
    -DCMAKE_BUILD_TYPE="$CMAKE_BUILD_TYPE" \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON

# ビルド (並列: CPU コア数を使用)
NPROC=$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
echo "[INFO] Building with $NPROC parallel jobs..."
cmake --build . --parallel "$NPROC"

# テスト実行
echo "[INFO] Running tests..."
ctest --output-on-failure --parallel "$NPROC"

echo "[INFO] All done!"
echo "Executables:"
echo "  ./$BUILD_DIR/OrderBookMain  — デモ実行"
echo "  ./$BUILD_DIR/OrderBookTest  — Google Test"
