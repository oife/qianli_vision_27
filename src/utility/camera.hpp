#pragma once

#include "linear.hpp"
#include <array>
#include <opencv4/opencv2/opencv.hpp>
#include <yaml-cpp/yaml.h>

namespace util {

struct CameraFeature {
    // Row Major — camera intrinsic matrix (3×3)
    std::array<std::array<double, 3>, 3> camera_matrix;

    // Distortion coefficients (k1, k2, p1, p2, k3)
    std::array<double, 5> distort_coeff;

    Orientation orientation { Orientation::kIdentity() };
    Translation translation { Translation::kZero() };

    auto from(std::array<double, 9>) -> void;
    auto from(std::array<double, 5>) -> void;

    auto cv_orientation() const -> cv::Mat;
    auto cv_translation() const -> cv::Vec3d;

    auto intrinsic() const -> cv::Mat;
    auto distortion() const -> cv::Mat;
};

auto compute_distance2cam_x(const Transform& cam, const Point3d& point) -> double;

} // namespace util

namespace YAML {

template<>
struct convert<util::CameraFeature> {
    static Node encode(const util::CameraFeature& camera) {
        auto node = Node { NodeType::Map };

        auto camera_matrix = Node { NodeType::Sequence };
        for (const auto& row: camera.camera_matrix) {
            auto row_node = Node { NodeType::Sequence };
            for (const auto value: row) {
                row_node.push_back(value);
            }
            camera_matrix.push_back(row_node);
        }
        node["camera_matrix"] = camera_matrix;

        auto distort_coeff = Node { NodeType::Sequence };
        for (const auto value: camera.distort_coeff) {
            distort_coeff.push_back(value);
        }
        node["distort_coeff"] = distort_coeff;

        auto orientation = Node { NodeType::Sequence };
        orientation.push_back(camera.orientation.x);
        orientation.push_back(camera.orientation.y);
        orientation.push_back(camera.orientation.z);
        orientation.push_back(camera.orientation.w);
        node["orientation"] = orientation;

        auto translation = Node { NodeType::Sequence };
        translation.push_back(camera.translation.x);
        translation.push_back(camera.translation.y);
        translation.push_back(camera.translation.z);
        node["translation"] = translation;

        return node;
    }

    static bool decode(const Node& node, util::CameraFeature& camera) {
        if (!node.IsMap()) {
            return false;
        }

        const auto camera_matrix = node["camera_matrix"];
        if (!camera_matrix.IsSequence() || camera_matrix.size() != 3) {
            return false;
        }
        for (std::size_t row_index = 0; row_index < 3; ++row_index) {
            const auto row = camera_matrix[row_index];
            if (!row.IsSequence() || row.size() != 3) {
                return false;
            }
            for (std::size_t column_index = 0; column_index < 3; ++column_index) {
                camera.camera_matrix[row_index][column_index] = row[column_index].as<double>();
            }
        }

        const auto distort_coeff = node["distort_coeff"];
        if (!distort_coeff.IsSequence() || distort_coeff.size() != 5) {
            return false;
        }
        for (std::size_t index = 0; index < 5; ++index) {
            camera.distort_coeff[index] = distort_coeff[index].as<double>();
        }

        const auto orientation = node["orientation"];
        if (!orientation.IsSequence() || orientation.size() != 4) {
            return false;
        }
        camera.orientation = Orientation {
            orientation[0].as<double>(),
            orientation[1].as<double>(),
            orientation[2].as<double>(),
            orientation[3].as<double>(),
        };

        const auto translation = node["translation"];
        if (!translation.IsSequence() || translation.size() != 3) {
            return false;
        }
        camera.translation = Translation {
            translation[0].as<double>(),
            translation[1].as<double>(),
            translation[2].as<double>(),
        };

        return true;
    }
};

} // namespace YAML