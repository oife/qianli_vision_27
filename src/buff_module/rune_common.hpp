#pragma once

#include "utility/camera.hpp"
#include "utility/linear.hpp"
#include "utility/robot.hpp"
#include <array>
#include <opencv2/ximgproc.hpp>
#include <opencv4/opencv2/opencv.hpp>
#include <yaml-cpp/yaml.h>

namespace rune {

struct Config {
    util::CameraFeature cam;
    CampColor color = CampColor::RED;

    double max_distance = 5.0;
    double min_distance = 1.7;

    double max_perspective = 60.;

    // 激活靶心判定阈值，使用 PVD（Peak-Valley Depth）指标：
    // PVD ≈ 0 表示角度投影各向均匀，为未激活圆环；
    // PVD 较大表示存在清晰的 4 个峰/谷结构，为已激活靶心。
    // PVD ≥ 0.2 时按 4 臂端点提取，PVD < 0.2 时退化为圆环处理。
    double active_threshold = 0.2;

    // R 标模板匹配阈值。采用骨架拓扑特征匹配，值越大表示 ROI 越像 R 标；
    // 分数 < 阈值时直接丢弃该候选。
    double match_threshold = 0.50;
} inline config;

struct RuneBullseye {
    Point2d center;
    std::array<Point2d, 4> corners;
    bool active;
    double score;
};

struct RuneIcon {
    Point2d center;
    double score;
};

struct Elements {
    std::vector<RuneBullseye> bullseyes;
    std::vector<RuneIcon> icons;
};

using RuneImage = cv::Mat;
} // namespace rune

namespace YAML {
#define YAML_FIELD(name) n[#name] = obj.name;
#define YAML_DECODE_FIELD(name, type) \
    if (n[#name]) \
        obj.name = n[#name].as<type>();

template<>
struct convert<rune::Config> {
    static Node encode(const rune::Config& cfg) {
        Node n;
        n["cam"] = cfg.cam; // 复用 CameraFeature 的 convert
        n["color"] = cfg.color; // 复用 CampColor 的 convert
        n["max_distance"] = cfg.max_distance;
        n["min_distance"] = cfg.min_distance;
        n["max_perspective"] = cfg.max_perspective;
        return n;
    }

    static bool decode(const Node& n, rune::Config& cfg) {
        if (!n.IsMap()) {
            return false;
        }

        // 可选字段：存在才覆盖，否则保留结构体默认值
        if (n["cam"]) {
            cfg.cam = n["cam"].as<util::CameraFeature>();
        }
        if (n["color"]) {
            cfg.color = n["color"].as<CampColor>();
        }
        if (n["max_distance"]) {
            cfg.max_distance = n["max_distance"].as<double>();
        }
        if (n["min_distance"]) {
            cfg.min_distance = n["min_distance"].as<double>();
        }
        if (n["max_perspective"]) {
            cfg.max_perspective = n["max_perspective"].as<double>();
        }
        return true;
    }
};

template<>
struct convert<CampColor> {
    static Node encode(const CampColor& c) {
        return Node(static_cast<int>(c)); // uint8_t 提升为 int 存 YAML
    }

    static bool decode(const Node& node, CampColor& c) {
        if (!node.IsScalar()) {
            return false;
        }
        int v = node.as<int>();
        if (v < static_cast<int>(CampColor::UNKNOWN) || v > static_cast<int>(CampColor::BLUE)) {
            return false;
        }
        c = static_cast<CampColor>(v);
        return true;
    }
};

} // namespace YAML
