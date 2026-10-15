#pragma once

#include "robot.hpp"
#include <opencv4/opencv2/opencv.hpp>

namespace util {

auto extract_channel(const cv::Mat& src, CampColor camp, cv::Mat& dst) -> void;

}