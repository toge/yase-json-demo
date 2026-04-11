# yase-json-demo

C++製の軽量JSON圧縮ライブラリ [yase-json](https://github.com/toge/yase-json) のデモアプリケーションです。
サーバー側（C++）で圧縮したJSONデータを、ブラウザ側（JavaScript）で展開して表示する機能を提供します。

## 概要

このデモでは、以下のライブラリを使用して構築されたC++サーバーからデータを配信します。

- **Crow**: 高速なC++ Webマイクロフレームワーク
- **glaze**: 超高速なJSONシリアライズライブラリ
- **yase-json**: C++によるJSON圧縮（compress-json / JSONCrush 互換）
- **quill**: 低遅延ロギングライブラリ

ブラウザ側では、サーバーから受信した圧縮データを JavaScript の `compress-json` および `JSONCrush` を用いて展開し、圧縮率や受信サイズの比較を行うことができます。

## 動作環境

- **C++ コンパイラ**: C++20 以降をサポートするもの（C++26推奨）
  - GCC 11+, Clang 13+, MSVC 2022+
- **CMake**: 3.25 以上
- **vcpkg**: 依存関係の管理に使用

## ビルド方法

このプロジェクトは `vcpkg` を使用して依存関係を解決します。

1. **リポジトリのクローン**
   ```bash
   git clone <repository-url>
   cd yase-json-demo
   ```

2. **ビルド**
   CMake プリセットを使用する場合（推奨）:
   ```bash
   cmake --preset=default
   cmake --build --preset=default
   ```

   手動でビルドする場合:
   ```bash
   mkdir build && cd build
   cmake .. -DCMAKE_TOOLCHAIN_FILE=[vcpkgインストールパス]/scripts/buildsystems/vcpkg.cmake
   cmake --build .
   ```

## 実行方法

1. **サーバーの起動**
   ビルドされた `server` バイナリを実行します。
   ```bash
   ./build/server
   ```
   ※ `web/index.html` を参照するため、プロジェクトのルートディレクトリで実行してください。

2. **ブラウザでアクセス**
   以下のURLを開きます。
   [http://localhost:8081](http://localhost:8081)

## API エンドポイント

サーバーは以下のエンドポイントを提供しています。

- `GET /api/data`: 通常のJSONデータを返します。
- `GET /api/data_compressed`: `compress-json` 互換方式で圧縮されたデータを返します。
- `GET /api/data_compressed_crushed`: `compress-json` + `JSONCrush` 互換方式で圧縮されたデータを返します。

## テストの実行

```bash
cd build
ctest
```
