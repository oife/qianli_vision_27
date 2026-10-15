#include "rune_common.hpp"

namespace rune {

class Detector {
public:
    auto detect(const cv::Mat& mat) const -> Elements;
};

} // namespace rune
