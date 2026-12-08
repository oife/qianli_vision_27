#include "rune_common.hpp"

namespace rune {

class Detector {
public:
    auto detect(const cv::Mat& mat) const -> Elements;
    /**
     * @brief SZU 模型
     * 
     * @param mat 原图像和图像
     * @return Elements 符靶心数组和R标数组的集合体
     */
    auto detect_yolo_szu(const cv::Mat& mat) const -> Elements;
};

} // namespace rune
