#pragma once

#include "buff_module/rune_common.hpp"

#include <cstdint>
#include <filesystem>

namespace benchmark {

// element.json 的默认输出位置。与 detectorTest 读取 config/test/detector.yaml 的
// 约定一致，使用相对项目根目录的路径。
inline constexpr auto kElementJsonPath = "test/benchmark/element.json";

// 将一帧的检测结果（rune::RuneBullseye / rune::RuneIcon）写入 JSON 文件，
// 作为后续准确性 benchmark 的预测记录。
//
// 落盘结构（顶层为对象，records 为按帧追加的数组）：
// {
//   "version": 1,
//   "records": [
//     {
//       "frame": 12,                // 视频帧号，用于跨记录对齐；<0 时自动编号
//       "image_width": 1280,
//       "image_height": 1024,
//       "counts": { "bullseyes": 1, "icons": 2 },
//       "bullseyes": [
//         {
//           "center": { "x": 650.0, "y": 480.0 },
//           "corners": [ { "x": .., "y": .. }, ... 共 4 个 ],
//           "active": true,
//           "score": 0.93
//         }
//       ],
//       "icons": [
//         { "center": { "x": 320.0, "y": 240.0 }, "score": 0.87 }
//       ]
//     }
//   ]
// }
//
// 非有限浮点数（NaN/Inf）会写为 null，避免 JSON 序列化失败。

// 不记录时间戳：同一视频内 frame 与 VideoCapture 的读帧计数一致，
// 后续 benchmark 直接按 frame 对齐预测与真值即可。
//
// @param elements     当前帧的检测结果
// @param frame_id     视频帧号（与 detectorTest 的 frame_cnt 一致）；<0 时按已有记录数自动编号
// @param image_width  原图宽度，0 表示未知
// @param image_height 原图高度，0 表示未知
// @param output       输出路径，默认 test/benchmark/element.json
// @param append       true 追加到已有 records；false 覆盖为新文件
void target_to_json(
    const rune::Elements& elements,
    std::int64_t frame_id = -1,
    int image_width = 0,
    int image_height = 0,
    const std::filesystem::path& output = kElementJsonPath,
    bool append = true
);

} // namespace benchmark
