# element.json 格式说明

本文档与 `src/utility/benchmark.cpp` 中 `benchmark::target_to_json()` 的实际输出**逐字段对齐**，
用于记录检测器的逐帧输出，作为后续准确性 benchmark 的预测（prediction）数据。

| 项目 | 说明 |
| --- | --- |
| 生成函数 | `benchmark::target_to_json()`（声明见 `src/utility/benchmark.hpp`） |
| 数据来源 | 每帧 `detector.detect(frame)` 返回的 `rune::Elements` |
| 默认路径 | `test/benchmark/element.json`（相对进程工作目录，即项目根目录） |
| JSON 库 | nlohmann/json，UTF-8 文本，2 空格缩进，文件末尾一个换行 |
| 时间戳 | **不写入**。跨帧对齐只依赖 `frame`，同一视频内 `frame` 与读帧计数一致 |

## 1. 完整示例

两帧数据：第 0 帧检测到 1 个靶心 + 1 个图标，第 1 帧无目标。

```json
{
  "records": [
    {
      "bullseyes": [
        {
          "active": false,
          "center": { "x": 648.5, "y": 512.0 },
          "corners": [
            { "x": 648.5, "y": 448.2 },
            { "x": 712.8, "y": 512.0 },
            { "x": 648.5, "y": 575.9 },
            { "x": 584.1, "y": 512.0 }
          ],
          "score": 0.13
        }
      ],
      "counts": { "bullseyes": 1, "icons": 1 },
      "frame": 0,
      "icons": [
        { "center": { "x": 320.25, "y": 240.5 }, "score": 0.87 }
      ],
      "image_height": 1024,
      "image_width": 1280
    },
    {
      "bullseyes": [],
      "counts": { "bullseyes": 0, "icons": 0 },
      "frame": 1,
      "icons": [],
      "image_height": 1024,
      "image_width": 1280
    }
  ],
  "version": 1
}
```

> 实际落盘为 2 空格缩进的完整展开格式；上例为便于阅读压缩了行宽。
> 对象键顺序无任何语义：`nlohmann::json` 以 `std::map` 存储，按键名字母序输出
> （`bullseyes` → `counts` → `frame` → `icons` → `image_height` → `image_width`），
> 解析时请按字段名取值，不要依赖顺序。

## 2. 顶层字段

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `version` | int | 结构版本号，当前固定为 `1`；结构不兼容变更时递增 |
| `records` | array\<object\> | 逐帧记录，按写入顺序追加。**数组下标不是 frame**，对齐必须用记录内的 `frame` |

## 3. 单帧记录（`records[i]`）

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `frame` | int (\>=0) | 视频帧号。与 `cv::VideoCapture` 的读帧计数一致，即 `detectorTest.cpp` 中的 `frame_cnt`；同一视频内唯一且稳定，是 benchmark 的对齐键 |
| `image_width` | int (\>=0) | 该帧原始图像宽度（像素）；`0` 表示调用时未提供尺寸 |
| `image_height` | int (\>=0) | 该帧原始图像高度（像素）；`0` 表示未提供 |
| `counts` | object | `{ "bullseyes": int, "icons": int }`，恒等于 `bullseyes.size()` 与 `icons.size()`，便于快速筛选空帧 |
| `bullseyes` | array\<object\> | 本帧检测到的靶心，可能为空数组 |
| `icons` | array\<object\> | 本帧检测到的图标，可能为空数组 |

## 4. 靶心对象（`records[i].bullseyes[j]`）

对应 `struct rune::RuneBullseye`。

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `center` | object | 靶心中心，见第 6 节坐标对象 |
| `corners` | array\<object\> | 固定 **4** 个角点/臂端点，同样为坐标对象 |
| `active` | bool | 激活标志，见下方注意事项 |
| `score` | double \| null | PVD（Peak-Valley Depth）分值；阈值见 `rune::Config::active_threshold`（默认 `0.2`） |

- `corners` 的顺序：按极角递增排列，相邻点间隔 90°；**不保证**从某个固定轴（如正上方）开始，做角点误差统计时建议与真值做最近点匹配，或先按相位排序。
- 当 PVD `< active_threshold`（圆环未激活）时，`corners` 退化为圆环上 **正上、正右、正下、正左** 四个方向的点，此时它代表的是圆环半径端点，不是真实四臂端点。

## 5. 图标对象（`records[i].icons[j]`）

对应 `struct rune::RuneIcon`。

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `center` | object | 图标中心（来自 `cv::minAreaRect` 的中心），见第 6 节坐标对象 |
| `score` | double \| null | 骨架拓扑特征匹配分数：满足端点/分支点/孔洞判据时返回 `0.5 + 0.1 * 骨架端点数`（可能略大于 `1`），否则返回 `0.0`；仅当 `score >= Config::match_threshold`（默认 `0.50`）时该图标才会被写入 |

## 6. 坐标对象

`center` 与 `corners` 中的元素共用同一结构：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `x` | double \| null | 像素列坐标，向右增大，原点在图像左上角 |
| `y` | double \| null | 像素行坐标，向下增大 |

- 坐标均为 **原图坐标系**（已加回 ROI 偏移），不是 ROI 局部坐标。
- 值为 `NaN`/`Inf` 时写入 `null`（避免 JSON 序列化失败）。benchmark 遇到 `null` 应视为无效值，跳过该目标或该维度。
- 坐标不做取整，保留 `double` 精度。

## 7. 生成规则与写入语义

| 行为 | 说明 |
| --- | --- |
| 逐帧追加 | 每次调用 `target_to_json()` 向 `records` 末尾追加**一条**记录（对应一帧），已有记录保持不变 |
| `frame_id < 0` | 自动取当前 `records.size()` 作为帧号（仅用于无帧号的快速测试） |
| `append = true` | 默认；读取已有文件后追加 |
| `append = false` | 丢弃已有内容，重新写入只含本次记录的新文件（新一轮采集开始时使用） |
| 文件/目录不存在 | 自动创建父目录与文件 |
| 文件损坏或结构不符 | 在 `std::cerr` 打印 `[benchmark] ...` 警告并重建，不抛异常 |
| 写入失败 | 仅在 `std::cerr` 打印警告，不抛异常，不阻断检测主循环 |
| 并发 | 不做加锁，多线程/多进程写同一文件不安全 |

### 与 C++ 结构体的对应关系

```text
rune::Elements
├── bullseyes : std::vector<rune::RuneBullseye>  →  records[i].bullseyes[]
│   ├── center  : Point2d                  →  .center { x, y }
│   ├── corners : std::array<Point2d, 4>   →  .corners[0..3] { x, y }
│   ├── active  : bool                     →  .active
│   └── score   : double                   →  .score
└── icons     : std::vector<rune::RuneIcon>      →  records[i].icons[]
    ├── center  : Point2d                  →  .center { x, y }
    └── score   : double                   →  .score
```

### 调用方式

```cpp
#include "utility/benchmark.hpp"

// detectorTest.cpp 主循环内，frame_cnt 为视频读帧计数
benchmark::target_to_json(elements, frame_cnt, frame.cols, frame.rows);

// 新一轮采集：覆盖旧文件；自定义输出路径时最后一个参数为 append
benchmark::target_to_json(elements, frame_cnt, frame.cols, frame.rows,
                          "test/benchmark/element.json", false);
```

函数签名（`src/utility/benchmark.hpp`）：

```cpp
void target_to_json(const rune::Elements& elements,
                    std::int64_t frame_id = -1,
                    int image_width = 0,
                    int image_height = 0,
                    const std::filesystem::path& output = kElementJsonPath,
                    bool append = true);
```

## 8. 按 frame 对齐做准确性 benchmark

1. **配对**：读取 `records`，用 `frame` 去匹配真值标注（真值文件建议同样以 `frame` 为键）。
   `records` 的数组下标与 `frame` 无关，禁止用下标对齐。
2. **注意起始帧**：`frame` 完全由调用方传入。`detectorTest.cpp` 当前是先读帧再
   `frame_cnt++`，若直接传 `frame_cnt` 则从 1 开始；已有采集数据从 0 开始
   （调用时做了偏移或提前自增）。真值必须与预测使用同一套编号，否则会整体错一帧。
3. **重复帧**：同一 `frame` 出现多次（续跑、重跑后追加）时，按“取最后一条”或自行去重，
   避免同一帧被重复计入指标。
4. **空帧**：`counts.bullseyes == 0 && counts.icons == 0` 表示该帧无检测，可快速统计漏检。
5. **匹配规则**（建议，非强制）：靶心用 `center` 欧氏距离 + `corners` 平均距离；
   图标用 `center` 欧氏距离；可先做贪心最近匹配再统计。
6. **指标**：逐帧漏检/误检数、中心误差均值与分位数（px）、角点误差、`active` 分类准确率、
   按 `score` 阈值扫描的 P-R 曲线。
7. **跨视频**：`frame` 只在单个视频内可比。多视频请为每个视频传不同的 `output` 路径
   （如 `test/benchmark/element_video1.json`），或事后按文件/来源分组。

## 9. 注意事项

- **`active` 语义**：当前 `detector.cpp` 写入的是
  `active = (score < Config::active_threshold)`，即 PVD 低、退化为圆环时为 `true`；
  这与 `rune::Config::active_threshold` 注释中“PVD ≥ 0.2 为已激活”的描述相反。
  benchmark 时如需可靠判断激活状态，建议直接用 `score` 与阈值比较，或先统一 detector 的语义。
- **`image_width`/`image_height` 为 0**：表示调用时未传入原图尺寸（当前已采集的数据即如此）。
  若 benchmark 需要按分辨率归一化中心/角点误差，请在下次采集时传入 `frame.cols`、`frame.rows`。
- **`null` 值**：只出现在数值字段（`x`、`y`、`score`），表示该分量非有限；
  数组长度、`frame`、`counts` 等结构字段不会为 `null`。
- **版本兼容**：新增字段属于向后兼容变更，`version` 不变；重命名/删除字段会递增 `version`。
- **文件可手工处理**：标准 JSON，可直接用 Python `json.load`、`jq` 或 nlohmann/json 读取；
  也可安全地用 `append = false` 或删除文件重新采集。

