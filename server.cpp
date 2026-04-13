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
    // yase::encode は internal な辞書を作成してシリアライズする想定
    auto comp = yase_json::Compressor{};
    auto compressed = comp.compress(json_str);

    // LOG_INFO(logger, "Data sent. Raw size: {}, Compressed size: {}", json_str.size(), compressed.size());

    crow::response res(compressed);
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
    auto crushed = yase_json::crush(json_str);

    crow::response res(crushed);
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
    // yase::encode は internal な辞書を作成してシリアライズする想定
    auto comp = yase_json::Compressor{};
    auto compressed = comp.compress(json_str);

    // LOG_INFO(logger, "Data sent. Raw size: {}, Compressed size: {}", json_str.size(), compressed.size());
    auto crushed = yase_json::crush(compressed);

    crow::response res(crushed);
    res.add_header("Content-Type", "application/octet-stream");
    res.add_header("Access-Control-Allow-Origin", "*");
    return res;
  });

  app.port(8081).multithreaded().run();
}
