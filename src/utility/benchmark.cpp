#include "benchmark.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <system_error>

namespace benchmark {
namespace {

using json = nlohmann::json;

constexpr int kJsonVersion = 1;

// 单个坐标分量：非有限值写 null，保证 dump() 不会抛异常。
json scalar_to_json(double v) {
    if (!std::isfinite(v)) {
        return nullptr;
    }
    return v;
}

json point_to_json(const ::Point2d& p) {
    return json { { "x", scalar_to_json(p.x) }, { "y", scalar_to_json(p.y) } };
}

json bullseye_to_json(const rune::RuneBullseye& b) {
    json corners = json::array();
    for (const auto& c: b.corners) {
        corners.push_back(point_to_json(c));
    }
    return json {
        { "center", point_to_json(b.center) },
        { "corners", std::move(corners) },
        { "active", b.active },
        { "score", scalar_to_json(b.score) },
    };
}

json icon_to_json(const rune::RuneIcon& icon) {
    return json {
        { "center", point_to_json(icon.center) },
        { "score", scalar_to_json(icon.score) },
    };
}

json elements_to_json(const rune::Elements& elements,
                      std::int64_t frame_id,
                      int image_width,
                      int image_height) {
    json bullseyes = json::array();
    for (const auto& b: elements.bullseyes) {
        bullseyes.push_back(bullseye_to_json(b));
    }
    json icons = json::array();
    for (const auto& icon: elements.icons) {
        icons.push_back(icon_to_json(icon));
    }

    return json {
        { "frame", frame_id },
        { "image_width", image_width },
        { "image_height", image_height },
        { "counts",
          json {
              { "bullseyes", elements.bullseyes.size() },
              { "icons", elements.icons.size() },
          } },
        { "bullseyes", std::move(bullseyes) },
        { "icons", std::move(icons) },
    };
}

// 读取已有文件；不存在、解析失败或结构不符时返回全新的文档。
json load_document(const std::filesystem::path& path, bool append) {
    if (!append) {
        return json::object();
    }

    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec) {
        return json::object();
    }

    std::ifstream in(path);
    if (!in.is_open()) {
        std::cerr << "[benchmark] 无法读取 " << path << "，将重新创建" << std::endl;
        return json::object();
    }

    json root;
    try {
        in >> root;
    } catch (const json::exception& e) {
        std::cerr << "[benchmark] 解析 " << path << " 失败（" << e.what() << "），将重新创建" << std::endl;
        return json::object();
    }

    if (!root.is_object()) {
        return json::object();
    }
    return root;
}

} // namespace

void target_to_json(const rune::Elements& elements,
                    std::int64_t frame_id,
                    int image_width,
                    int image_height,
                    const std::filesystem::path& output,
                    bool append) {
    json root = load_document(output, append);

    root["version"] = kJsonVersion;
    if (!root.contains("records") || !root["records"].is_array()) {
        root["records"] = json::array();
    }

    auto& records = root["records"];
    if (frame_id < 0) {
        frame_id = static_cast<std::int64_t>(records.size());
    }
    records.push_back(elements_to_json(elements, frame_id, image_width, image_height));

    std::error_code ec;
    if (output.has_parent_path()) {
        std::filesystem::create_directories(output.parent_path(), ec);
        if (ec) {
            std::cerr << "[benchmark] 创建目录 " << output.parent_path() << " 失败：" << ec.message()
                      << std::endl;
            return;
        }
    }

    std::ofstream out(output, std::ios::trunc);
    if (!out.is_open()) {
        std::cerr << "[benchmark] 无法写入 " << output << std::endl;
        return;
    }
    out << root.dump(2) << '\n';
    if (!out) {
        std::cerr << "[benchmark] 写入 " << output << " 时发生错误" << std::endl;
    }
}

} // namespace benchmark
