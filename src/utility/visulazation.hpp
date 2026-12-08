#pragma once

#include "buff_module/rune_common.hpp"
#include <opencv4/opencv2/opencv.hpp>

namespace rune::draw {
void draw_rune_bullseye(cv::Mat& image, RuneBullseye target);
void draw_rune_icon(cv::Mat& image, RuneIcon target);
} // namespace rune::draw