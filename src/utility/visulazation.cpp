#include "utility/visulazation.hpp"

namespace rune::draw {
void draw_rune_bullseye(cv::Mat& image, RuneBullseye target) {
    if (image.empty()) {
        return;
    }

    const cv::Scalar color = target.active ? cv::Scalar(0, 255, 0) : cv::Scalar(255, 180, 0);
    const cv::Point center {
        cvRound(target.center.x),
        cvRound(target.center.y),
    };

    std::array<cv::Point, 4> corners;
    for (std::size_t index = 0; index < target.corners.size(); ++index) {
        corners[index] = cv::Point {
            cvRound(target.corners[index].x),
            cvRound(target.corners[index].y),
        };
    }

    cv::polylines(image, corners, true, color, 2, cv::LINE_AA);
    for (const auto& corner: corners) {
        cv::line(image, center, corner, color, 1, cv::LINE_AA);
        cv::circle(image, corner, 4, color, cv::FILLED, cv::LINE_AA);
    }
    cv::circle(image, center, 6, cv::Scalar(0, 0, 255), 2, cv::LINE_AA);

    const auto label =
        cv::format("active: %s score: %.3f", target.active ? "true" : "false", target.score);
    cv::putText(
        image,
        label,
        center + cv::Point { 8, -8 },
        cv::FONT_HERSHEY_SIMPLEX,
        0.5,
        color,
        1,
        cv::LINE_AA
    );
}

void draw_rune_icon(cv::Mat& image, RuneIcon target) {
    if (image.empty()) {
        return;
    }

    const cv::Scalar color { 255, 0, 255 };
    const cv::Point center {
        cvRound(target.center.x),
        cvRound(target.center.y),
    };

    cv::circle(image, center, 10, color, 2, cv::LINE_AA);
    cv::line(
        image,
        center + cv::Point { -14, 0 },
        center + cv::Point { 14, 0 },
        color,
        1,
        cv::LINE_AA
    );
    cv::line(
        image,
        center + cv::Point { 0, -14 },
        center + cv::Point { 0, 14 },
        color,
        1,
        cv::LINE_AA
    );

    const auto label = cv::format("icon score: %.3f", target.score);
    cv::putText(
        image,
        label,
        center + cv::Point { 12, -12 },
        cv::FONT_HERSHEY_SIMPLEX,
        0.5,
        color,
        1,
        cv::LINE_AA
    );
}
} // namespace rune::draw
