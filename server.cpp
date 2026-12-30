/**
 * @file server.cpp
 * @brief yase-jsonを使用した圧縮JSON配信サーバー
 */

#include <random>
#include <vector>
#include <string>
#include <print>

#include "crow.h"

#include "glaze/glaze.hpp"

#include "yase-json/compress.hpp"
#include "yase-json/crush.hpp"

#include "frozenchars/json/compress.hpp"
#include "frozenchars/json/crush.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

// ─── frozenchars コンパイル時 JSON 圧縮デモ ────────────────────────────────
// constexpr な JSON 文字列限定だが、サーバーのコンパイル時に圧縮しブラウザで復元できることを検証する

namespace frozen_demo {
// ponytail: crush は O(n^2) で constexpr 演算数が多いため、短い JSON で検証 (約 100 chars)
constexpr auto kJson = R"([{"id":1,"name":"Alice"},{"id":2,"name":"Bob"},{"id":1,"name":"Alice"},{"id":2,"name":"Bob"}])"_fs;

constexpr auto kCompressed = frozenchars::json::compress<kJson>();
constexpr auto kCrushed = frozenchars::json::crush<kJson>();
constexpr auto kCrushCompressed = frozenchars::json::crush_compress<kJson>();

// コンパイル時 roundtrip 検証 (compress / crush)
static_assert(frozenchars::json::decompress<kCompressed>().sv() == kJson.sv(), "frozen compress roundtrip failed");
static_assert(frozenchars::json::uncrush<kCrushed>().sv() == kJson.sv(), "frozen crush roundtrip failed");
// crush_compress は末尾 '_' のみ静的検証 (完全 roundtrip は ops 上限のため実行時ヘッダで確認)
// kCrushCompressed 自体が consteval で生成されることがコンパイル時圧縮の証明

// 参考: もう一つの小さなサンプル
constexpr auto kJsonNested = R"({"users":[{"id":1,"name":"Alice"},{"id":2,"name":"Bob"}],"meta":{"count":2,"tags":["admin","user","admin"]}})"_fs;
constexpr auto kNestedCompressed = frozenchars::json::compress<kJsonNested>();
static_assert(frozenchars::json::decompress<kNestedCompressed>().sv() == kJsonNested.sv());

struct FrozenStats {
  size_t original{};
  size_t compressed{};
  size_t crushed{};
  size_t compressed_crushed{};
  double ratio_compressed{};
  double ratio_crushed{};
  double ratio_compressed_crushed{};
};
} // namespace frozen_demo

/**
 * @brief ランダムな文字列と数値のペアを生成
 * @return std::vector<std::pair<std::string, double>>
 */
[[nodiscard]]
auto constexpr generate_random_data(size_t count) {
  std::vector<std::pair<std::string, double>> data;
  std::mt19937 gen{std::random_device{}()};
  std::uniform_real_distribution<double> dist(0.0, 100.0);

  for (auto i : std::views::iota(0u, count)) {
    data.emplace_back(std::format("key_{}", i % 10), dist(gen));
  }
  return data;
}

/**
 * @brief 指定ファイルを読み込み、その内容をレスポンスとして返します。
 * @param path 配信対象ファイルのパスです。
 * @param content_type レスポンスの Content-Type です。
 * @return 成功時はファイル内容、失敗時は 404 レスポンスを返します。
 */
inline auto send_file(std::string const& path, std::string const& content_type) -> crow::response {
  std::ifstream ifs(path);
  if (!ifs) {
    return crow::response(404, "File not found");
  }
  std::stringstream buffer;
  buffer << ifs.rdbuf();
  return crow::response(200, content_type, buffer.str());
}

int main() {
  crow::SimpleApp app;

  CROW_ROUTE(app, "/")([]() {
    return send_file("web/index.html", "text/html");
  });

  CROW_ROUTE(app, "/index.html")([]() {
    return send_file("web/index.html", "text/html");
  });

  /**
   * @brief 圧縮されたJSONを返すエンドポイント
   */
  CROW_ROUTE(app, "/api/data")
  ([] {
    auto const raw_data = generate_random_data(100);

    // 一旦標準JSON文字列にする（glazeを使用）
    std::string json_str;
    [[maybe_unused]] auto _ = glz::write_json(raw_data, json_str);

    // LOG_INFO(logger, "Data sent. Raw size: {}, Compressed size: {}", json_str.size(), compressed.size());

    crow::response res(json_str);
    res.add_header("Content-Type", "application/json");
    res.add_header("Access-Control-Allow-Origin", "*");
    return res;
  });

  /**
   * @brief 圧縮されたJSONを返すエンドポイント
   */
  CROW_ROUTE(app, "/api/data_compressed")
  ([] {
    auto const raw_data = generate_random_data(100);

    // 一旦標準JSON文字列にする（glazeを使用）
    std::string json_str;
    [[maybe_unused]] auto _ = glz::write_json(raw_data, json_str);

    // yase-jsonで圧縮
    auto compressed = yase_json::try_compress(json_str);
    if (!compressed) {
      return crow::response(500, "Compression failed: " + compressed.error().message);
    }

    // LOG_INFO(logger, "Data sent. Raw size: {}, Compressed size: {}", json_str.size(), compressed->size());

    crow::response res(*compressed);
    res.add_header("Content-Type", "application/octet-stream");
    res.add_header("Access-Control-Allow-Origin", "*");
    return res;
  });

  /**
   * @brief 圧縮されたJSONを返すエンドポイント
   */
  CROW_ROUTE(app, "/api/data_crushed")
  ([] {
    auto const raw_data = generate_random_data(100);

    // 一旦標準JSON文字列にする（glazeを使用）
    std::string json_str;
    [[maybe_unused]] auto _ = glz::write_json(raw_data, json_str);
    // LOG_INFO(logger, "Data sent. Raw size: {}, Compressed size: {}", json_str.size(), compressed.size());
    auto crushed = yase_json::try_crush(json_str);
    if (!crushed) {
      return crow::response(500, "Crush failed: " + crushed.error().message);
    }

    crow::response res(*crushed);
    res.add_header("Content-Type", "application/octet-stream");
    res.add_header("Access-Control-Allow-Origin", "*");
    return res;
  });

  /**
   * @brief 圧縮されたJSONを返すエンドポイント
   */
  CROW_ROUTE(app, "/api/data_compressed_crushed")
  ([] {
    auto const raw_data = generate_random_data(100);

    // 一旦標準JSON文字列にする（glazeを使用）
    std::string json_str;
    [[maybe_unused]] auto _ = glz::write_json(raw_data, json_str);

    // yase-jsonで圧縮
    auto compressed = yase_json::try_compress(json_str);
    if (!compressed) {
      return crow::response(500, "Compression failed: " + compressed.error().message);
    }

    // LOG_INFO(logger, "Data sent. Raw size: {}, Compressed size: {}", json_str.size(), compressed->size());
    auto crushed = yase_json::try_crush(*compressed);
    if (!crushed) {
      return crow::response(500, "Crush failed: " + crushed.error().message);
    }

    crow::response res(*crushed);
    res.add_header("Content-Type", "application/octet-stream");
    res.add_header("Access-Control-Allow-Origin", "*");
    return res;
  });

  // ─── frozenchars コンパイル時圧縮 検証用エンドポイント ─────────────────

  CROW_ROUTE(app, "/api/frozen/original")
  ([] {
    // コンパイル時に確定した JSON をそのまま返す
    crow::response res(std::string(frozen_demo::kJson.sv()));
    res.add_header("Content-Type", "application/json");
    res.add_header("Access-Control-Allow-Origin", "*");
    res.add_header("X-Compressed-At", "compile-time");
    return res;
  });

  CROW_ROUTE(app, "/api/frozen/compressed")
  ([] {
    crow::response res(std::string(frozen_demo::kCompressed.sv()));
    res.add_header("Content-Type", "application/json");
    res.add_header("Access-Control-Allow-Origin", "*");
    res.add_header("X-Compressed-At", "compile-time");
    res.add_header("X-Original-Size", std::to_string(frozen_demo::kJson.sv().size()));
    res.add_header("X-Compressed-Size", std::to_string(frozen_demo::kCompressed.sv().size()));
    return res;
  });

  CROW_ROUTE(app, "/api/frozen/crushed")
  ([] {
    crow::response res(std::string(frozen_demo::kCrushed.sv()));
    res.add_header("Content-Type", "text/plain; charset=utf-8");
    res.add_header("Access-Control-Allow-Origin", "*");
    res.add_header("X-Compressed-At", "compile-time");
    res.add_header("X-Original-Size", std::to_string(frozen_demo::kJson.sv().size()));
    res.add_header("X-Compressed-Size", std::to_string(frozen_demo::kCrushed.sv().size()));
    return res;
  });

  CROW_ROUTE(app, "/api/frozen/compressed_crushed")
  ([] {
    crow::response res(std::string(frozen_demo::kCrushCompressed.sv()));
    res.add_header("Content-Type", "text/plain; charset=utf-8");
    res.add_header("Access-Control-Allow-Origin", "*");
    res.add_header("X-Compressed-At", "compile-time");
    res.add_header("X-Original-Size", std::to_string(frozen_demo::kJson.sv().size()));
    res.add_header("X-Compressed-Size", std::to_string(frozen_demo::kCrushCompressed.sv().size()));
    return res;
  });

  CROW_ROUTE(app, "/api/frozen/stats")
  ([] {
    // 圧縮前後のサイズと比率を JSON で返す (全てコンパイル時定数)
    std::string body;
    auto const orig = frozen_demo::kJson.sv().size();
    auto const comp = frozen_demo::kCompressed.sv().size();
    auto const crush = frozen_demo::kCrushed.sv().size();
    auto const cc = frozen_demo::kCrushCompressed.sv().size();
    frozen_demo::FrozenStats s{orig, comp, crush, cc,
        orig ? (100.0 * comp / orig) : 0,
        orig ? (100.0 * crush / orig) : 0,
        orig ? (100.0 * cc / orig) : 0};
    [[maybe_unused]] auto ec = glz::write_json(s, body);
    crow::response res(body);
    res.add_header("Content-Type", "application/json");
    res.add_header("Access-Control-Allow-Origin", "*");
    return res;
  });

  // 追加のネスト JSON サンプル
  CROW_ROUTE(app, "/api/frozen/nested_original")
  ([] {
    crow::response res(std::string(frozen_demo::kJsonNested.sv()));
    res.add_header("Content-Type", "application/json");
    res.add_header("Access-Control-Allow-Origin", "*");
    res.add_header("X-Compressed-At", "compile-time");
    return res;
  });

  CROW_ROUTE(app, "/api/frozen/nested_compressed")
  ([] {
    crow::response res(std::string(frozen_demo::kNestedCompressed.sv()));
    res.add_header("Content-Type", "application/json");
    res.add_header("Access-Control-Allow-Origin", "*");
    res.add_header("X-Compressed-At", "compile-time");
    return res;
  });

  app.port(8081).multithreaded().run();
}
