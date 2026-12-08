# `rune::Detector::detect` 识别流程与目标特征

> 代码出处：`src/buff_module/detector.cpp`、`src/buff_module/detector.hpp`、
> `src/buff_module/rune_common.hpp`、`src/utility/imageProcess.cpp`、`config/test/detector.yaml`
>
> 全文行号对应当前仓库版本（`detector.cpp` 共 624 行）。

---

## 0. 代码地图

| 位置 | 内容 | 作用 |
| --- | --- | --- |
| `detector.cpp:512-624` | `Detector::detect(const cv::Mat&) const -> Elements` | 唯一对外入口，串起全部阶段 |
| `detector.cpp:307-510` | `find_contours(config, binary, icons, bullseyes)` | 尺度先验 + 轮廓几何筛选 + 同心聚类 |
| `detector.cpp:95-305` | `compute_bullseye_feature(roi, center, endpoints, score, thr)` | 靶心极坐标 4 重对称分析，产出 4 个臂端点 |
| `detector.cpp:10-93` | `compute_distance_with_icon(roi) -> double` | R 标骨架拓扑打分 |
| `imageProcess.cpp` | `util::extract_channel(src, camp, dst)` | 按阵营颜色二值化 |
| `rune_common.hpp:24-56` | `RuneBullseye` / `RuneIcon` / `Elements` / `Config` | 输出结构与阈值 |

输出结构（`rune_common.hpp`）：

```
Elements { std::vector<RuneBullseye> bullseyes; std::vector<RuneIcon> icons; }
RuneBullseye { Point2d center; std::array<Point2d,4> corners; bool active; double score; }
RuneIcon     { Point2d center; double score; }
```

`Detector` **无成员状态**：`detect` 是 `const`，一帧内每个候选彼此独立判定，不做时序关联、
不做位姿解算、不区分能量机关的具体语义（只区分"靶心/R 标"两类图元）。它读取的是全局
`rune::config`（`rune_common.hpp` 的 `inline config`），而不是构造参数。

---

## 1. 一句话概括

`detect` 做的是**"颜色分割 → 由相机内参反推的尺度窗口 → 椭圆几何筛选 → 同心聚类"得到
靶心候选，再用"极坐标能量的 4 重旋转对称性(PVD)"判定靶心是否激活并提取 4 个臂端点；
同时对另一路候选做"骨架拓扑判断"以识别 R 标**。它识别出来的东西是**几何图元 + 若干
拓扑/对称性标量**，而不是 6D 位姿或类别概率。

---

## 2. 总流程

```mermaid
flowchart TD
    A["cv::Mat 原图 (BGR, 单帧)"] --> B["extract_channel: 阵营颜色差分二值化 + dilate 3x3"]
    B --> C["find_contours: RETR_EXTERNAL 取外轮廓"]
    C --> D{"尺度窗口 + 椭圆几何判据"}
    D -->|"r_eq 落在靶心半径窗 且 aspect / area_ratio / circularity 通过"| E["靶心候选: Ellipse 列表"]
    D -->|"A 落在 R 标面积窗 且 aspect 通过"| F["R 标候选轮廓"]
    E --> G["同心聚类: 中心距 < 0.15·max(major)"]
    G --> H["每簇保留 major 最大的轮廓"]
    H --> I["masked ROI, bbox 外扩 20px"]
    I --> J["compute_bullseye_feature: 32x180 极坐标能量直方图"]
    J --> K["4 重相位 phase -> 4 峰 / 4 谷 -> PVD"]
    K -->|"PVD < 0.2"| L["未激活: 取径向能量峰值半径, 生成轴向 4 点"]
    K -->|"PVD >= 0.2"| M["激活: 沿 4 臂做 25% 阈值 + 线性插值求端点"]
    M --> N{"臂长 std <= 0.3·mean ?"}
    N -->|"否"| X["丢弃该候选"]
    N -->|"是"| O["RuneBullseye"]
    L --> O
    F --> P["bbox 外扩 5px -> 灰度 ROI"]
    P --> Q["Otsu 二值化 -> Zhang-Suen 骨架"]
    Q --> R{"单连通 且 端点>=1 且 下端点>=1 且 8<=分支点<=50 且 洞<=2"}
    R -->|"否"| Y["丢弃, score=0"]
    R -->|"是"| S["score = 0.5 + 0.1·端点数"]
    S --> T{"score >= match_threshold (0.5)"}
    T -->|"是"| U["RuneIcon: minAreaRect 中心 + score"]
```

---

## 3. 阶段 A：颜色分割（`extract_channel`）

输入被拆成 B/G/R 三通道（`cv::split`），对每个通道做 `CV_16S` 差分再 `convertTo(CV_8U)`
——负值饱和到 0，因此等价于 `max(diff, 0)`。

**红色**（`CampColor::RED`）：

```
m1 = [ (R - B)  > 40 ]      色差
m2 = [ (R - G)  > 20 ]      纯度（白色 R≈G 被排除）
m3 = [  R       > 80 ]      亮度下限
binary = m1 & m2 & m3
```

**蓝色**：把上式中的 R 换成 B（`B-R>40`、`B-G>20`、`B>80`）。其余阵营 → 空图，直接返回 `{}`。

最后 `dilate` 一次 3×3 椭圆核，把断裂的边缘接上（代价是相邻图元可能粘连成一个连通域，
这正是后面需要"同心聚类"和"面积上限"的原因之一）。

`find_contours` 首先检查 `mat.type() == CV_8UC1`（`detector.cpp:315`）。

---

## 4. 阶段 B：尺度先验 + 轮廓筛选（`find_contours`，`detector.cpp:307-510`）

### 4.1 由针孔模型反推像素尺寸窗口

焦距取内参均值，倾斜角取配置上限（固定值，不是逐轮廓估计）：

```
f   = (fx + fy) / 2
θ   = max_perspective · π/180,   cosθ = cos θ
```

薄透镜/针孔投影 `r ≈ f·R/d`。给 ±10% 余量（`kMargin = 0.1`）并考虑倾斜把圆压成椭圆：

```
半径窗：R_px ∈ [ f·R·cosθ / d_max · (1-m) ,  f·R / (d_min·cosθ) · (1+m) ]
面积窗：A    ∈ [ f²R²cosθ / d_max² · (1-m)·π·fill ,  f²R² / (d_min²·cosθ) · (1+m)·π ]
```

两个物理尺寸是硬编码常量（`detector.cpp:7-8`，注释里标了 TODO 要挪到 yaml）：

```
kBullseyeRadius = 0.15 m   靶心（含外环）物理半径
kRuneIconRadius  = 0.05 m  R 标物理半径, fill_ratio = 0.2
```

代入仓库配置（`fx=1722.23, fy=1724.88 → f=1723.55`，`d ∈ [1.7, 5.0] m`，`θ=60°`，`cosθ=0.5`）：

| 量 | 下界 | 上界 |
| --- | --- | --- |
| 靶心等价半径 `r_eq = sqrt(A/π)` | 23.27 px | 334.57 px |
| R 标面积 `A` | 83.99 px² | 17760.9 px² |
| R 标等价半径 | 5.17 px | 75.19 px |
| 圆度下限 `min_circularity` | 0.800 | —（生效值 `0.7×0.8 = 0.56`） |
| 长短轴比下限 `aspect_ratio` | 0.500 (`cosθ`) | 1 |

注意窗口的方向是**双向放宽**的：下界乘 `cosθ`（倾斜时投影变小，合理），上界除 `cosθ`
（倾斜时变大，方向相反，纯属保守放水）。所以 θ=60° 时窗口比名义 `[1.7, 5.0] m` 宽了
约 2 倍：正对镜头时等价半径 23–335 px 都进候选，对应 `d ≈ 0.77–11.1 m`
（`d ≈ f·R/r_eq`）。**尺度先验只用来滤掉"明显太小/太大"的斑点，不是距离测量。**

### 4.2 逐轮廓判据

`findContours(mat.clone(), RETR_EXTERNAL, CHAIN_APPROX_SIMPLE)`（只用外轮廓，环内孔洞不会被
单独取出）。对每个轮廓先做基本量：

```
n   = |contour|                    （要求 n >= 5，否则无法拟合椭圆）
A   = contourArea(contour)         （要求 > 0）
P   = arcLength(contour, true)     （要求 > 0）
r_eq= sqrt(A/π)
```

**靶心分支**（`r_eq ∈ 半径窗`，`detector.cpp:392-434`）依次要求：

```
1) 椭圆拟合 ok      : (major, minor) = fitEllipse 的长/短轴（直径）
2) 长短轴比         : minor / major >= cosθ            ← 透视/倾斜容忍
3) 面积一致性       : 0.7 <= A / (π·major·minor/4) <= 1.3   ← 轮廓须"填满"其拟合椭圆
4) 圆度             : circ = 4πA / P² >= 0.7 · 2cosθ/(1+cos²θ)
5) 质心             : (m10/m00, m01/m00)（cv::moments）
```

第 4 条的 `2cosθ/(1+cos²θ)` 是"一个圆被倾斜 θ 压成短轴/长轴 = cosθ 的椭圆后，其圆度
理论下界"的一个略偏保守的解析近似（真实椭圆圆度用 Ramanujan 周长算，见下表），
再乘 0.7 的容差：

| 短轴/长轴 | 真实椭圆圆度 | 代码用的 `2c/(1+c²)` |
| --- | --- | --- |
| 1.00 | 1.000 | 1.000 |
| 0.80 | 0.982 | 0.976 |
| 0.50 | 0.841 | 0.800 |
| 0.30 | 0.616 | 0.550 |

**R 标分支**（`detector.cpp:435-449`）：`A ∈ 面积窗`（且不满足上面的靶心半径条件，
因为是 `else if`），只需 `aspect_ratio >= cosθ`，就把整条轮廓原样塞进 `icons`。
R 标分支不看圆度、不看面积一致性——**它的判别全部推迟到阶段 D 的骨架拓扑**。

### 4.3 同心聚类（`detector.cpp:452-491`）

真实靶心是"外环 + 内环/靶心"多层嵌套，像素上被 `dilate` 抹平后常表现为几个**中心几乎
重合的独立轮廓**。于是把靶心候选按中心距贪心分组：

```
dist(center_i, center_j) < max(major_i, major_j) · 0.5 · 0.3
```

（`0.5·0.3 = 0.15`，即"中心距小于较大椭圆直径的 15%"，`kConcentricTolerance=0.3`）
每组只输出一个代表：**`major` 最大的那条轮廓**，进 `bullseyes`。单元素组也算通过
（`group.empty()` 永不成立），所以孤立的单个椭圆同样会成为候选。

实现上是"星形"分组而非传递闭包：新点只与组首 `visited[i]` 比较，不与组内其它成员比较，
且用 `seen[]` 保证每个点只被吞一次。

### 4.4 R 标候选去重

最后把"质心落在任一靶心轮廓内部"（`pointPolygonTest >= 0`）的 R 标候选剔除
（`detector.cpp:493-509`），避免把靶心内圈误当 R 标。

---

## 5. 阶段 C：靶心特征提取（`compute_bullseye_feature`，`detector.cpp:95-305`）

在 `detect` 中对每个靶心候选（`detector.cpp:526-596`）：

1. `roi = boundingRect(contour)` **外扩 20 px**（`kMargin=20`）并与图像求交；
2. `center_roi = 轮廓质心 - roi 原点`；
3. 用轮廓填充掩码，把 `mat(roi)` 中**轮廓内部**的像素拷到 `masked_roi`，外部置 0
   ——即后续分析只看靶心自身，抑制周围环境；
4. 送入 `compute_bullseye_feature`，失败（臂长不一致）则丢弃该候选。

### 5.1 极坐标能量直方图

先把 ROI 补成正方形（黑底，贴左上角），转灰度；令

```
max_radius = min(cols, rows) / 2
r_bin  = clamp( floor(r / max_radius · 32), 0, 31 )        # 32 个径向 bin
t_bin  = clamp( (θ + π)/(2π) · 180, 0, 179 )               # θ = atan2(dy,dx), 180 个角向 bin（2°/bin）
H[r][t] += gray(y, x)                                      # 累加强度（非归一化）
```

角向能量（**按半径加权**，外环权重大）：

```
A[t] = Σ_r H[r][t] · (r + 1)
```

### 5.2 4 重对称相位

靶心激活后是 4 条（近似正交、等长）的亮臂，能量在 `θ` 上呈 4 次周期振荡。用 4 阶傅里叶
分量求相位：

```
S_c = Σ_t A[t]·cos(4θ_t),  S_s = Σ_t A[t]·sin(4θ_t)
phase = atan2(S_s, S_c) / 4          ∈ (-π/4, π/4]
```

`phase` 就是 4 条臂所在的公共方向（模 90°，天然对"哪条臂是第一条"免疫）。

### 5.3 PVD：峰值–谷值深度

```
θ_peak(p)   = phase + p·π/2            p = 0..3
θ_valley(p) = θ_peak(p) + π/4
peak(p), valley(p)  = 角向能量在 5 个角向 bin（±2 bin = ±4°）上的均值
PVD = (mean_peak - mean_valley) / (mean_peak + mean_valley + 1e-10)   ∈ (-1, 1)
```

物理含义（与 `rune_common.hpp` 注释一致）：

* `PVD ≈ 0` → 各向能量均匀，**未激活圆环**；
* `PVD` 大 → 存在清晰的 4 峰 / 4 谷结构，**已激活靶心**（4 扇叶）。

阈值 `config.active_threshold = 0.2`。

### 5.4 未激活分支（退化处理，`detector.cpp:203-222`）

`PVD < active_threshold` 时不做臂端点提取，而是：

```
radial_total[r] = Σ_t H[r][t]
r* = argmax_r radial_total[r]                    （外环能量最集中的半径 bin）
radius = max_radius · (r* + 1) / 32
corners = center ± (radius, 0), center ± (0, radius)     （图像坐标轴对齐的 4 点）
```

即"用一个外接圆代替 4 臂"，返回 `true`（候选保留）。

### 5.5 已激活分支：4 臂端点（`detector.cpp:224-280`）

对每臂 `p`（方向 `θ_p = phase + p·π/2`）：

```
径向剖面  prof[r] = Σ_{|dt|<=3} H[r][(t_p + dt) mod 180]     （±3 bin = ±6° 扇区求和）
阈值      thr     = 0.25 · max(prof)
由外向内找第一个满足 prof[r] >= thr 的 bin  b
```

亚 bin 精化（对阈值穿越点做线性插值）：

```
e_in = prof[b] >= thr,  e_out = prof[b+1] < thr
frac    = (thr - e_out) / (e_in - e_out)
exact_r = (b + 1 - frac) / 32              ∈ [0, 1]      # 归一化半径
arm_len = max_radius · exact_r
tip[p]  = center + arm_len · (cos θ_p, sin θ_p)
```

边界情况：`b >= 31` → `exact_r = 1`；`b < 0`（整条剖面都低于阈值）→ 退化为
`argmax(prof)/32`。

### 5.6 臂长一致性校验（`detector.cpp:282-300`）

```
L_i = |tip_i - center|,  μ = mean(L),  σ = std(L)
σ > 0.3·μ  (kArmLengthStddevMax)  →  return false，候选被丢弃
```

真实靶心的 4 臂近似等长，这条把"4 条边凑出的伪对称结构"（例如十字形干扰）挡掉。

最终 `score = PVD`、`corners = tips`，端点从 ROI 坐标加回图像坐标后写入 `RuneBullseye`。
注意 `RuneBullseye::center` 用的是**轮廓质心**（`cv::moments`），不是 PVD 的相位中心，
也不是拟合椭圆中心。

---

## 6. 阶段 D：R 标识别（`compute_distance_with_icon`，`detector.cpp:10-93`）

对每个 R 标候选（`detector.cpp:597-619`）：`boundingRect` **外扩 5 px**（`kIconMargin=5`），
取**原图** ROI 并转灰度（注意：不是二值图），然后走"形状拓扑"判定：

1. **Otsu 二值化**：`threshold(roi, binary, 0, 255, THRESH_BINARY + THRESH_OTSU)`；
2. **Zhang-Suen 细化**：`ximgproc::thinning(binary, skel, THINNING_ZHANGSUEN)` → 1 px 骨架；
3. **连通性**：`connectedComponents(skel, 8) - 1 == 1`，骨架必须**恰好一个连通域**，否则 `score = 0`；
4. **端点 / 分支点统计**（8 邻域计数，只扫内部像素）：

```
neighbors == 1  → 端点，total_ep += 1；若 y >= h/2（下半平面）则 lower_ep += 1
neighbors >= 3  → 分支点，branch_points += 1
```

5. **洞检测**：`findContours(binary, RETR_TREE)`，取**无父节点且面积最大**的外层轮廓，
   统计其直接子轮廓个数 → `holes`；
6. **判据与分数**：

```
if (total_ep >= 1 && lower_ep >= 1 && 8 <= branch_points <= 50 && holes <= 2)
        score = 0.5 + 0.1 · total_ep
else    score = 0
```

再与 `config.match_threshold = 0.50` 比较：`score < 0.5` 直接丢弃。由于通过拓扑判据时
`score >= 0.5 + 0.1 = 0.6`，**实际生效的过滤器就是那 4 条拓扑布尔判据，阈值只挡 0 分**。

这些判据对应的字形特征（"R"）：笔画末端（至少一个、且有一个在下半部）、笔画交点
（R 的竖干与上半圆、与斜腿交汇，8–50 个分支点）、闭口孔洞（R 上半圆的"肚子"，
≤2 个）。`RuneIcon.center` 取 `minAreaRect(contour).center`，`score` 即上面的分数。

---

## 7. "识别到的东西"到底具备哪些特征

### 7.1 `RuneBullseye`（符靶心）

| 字段 | 数学含义 | 附加性质 |
| --- | --- | --- |
| `center` | 该靶心**外层轮廓的质心** `(m10/m00, m01/m00)`（亚像素，`double`） | 来自被聚类选为 `major` 最大的那条轮廓 |
| `corners[0..3]` | 4 个**臂端点/能量峰方向**上的点，沿 `θ_p = phase + p·π/2` 方向，距离 `max_radius·exact_r` | 若未激活则为轴对齐 4 点 `(±r,0),(0,±r)` |
| `active` | 布尔（`detector.cpp:592` 处写的是 `score < active_threshold`） | 见 §9 缺陷 1：与内部语义相反 |
| `score` | `PVD = (峰均值-谷均值)/(峰均值+谷均值)` | 旋转对称度指标，越大越像 4 臂激活态 |

几何/拓扑层面的"特征描述"：

1. **尺度合法**：等价半径 23.3–334.6 px（当前配置），物理半径按 0.15 m 建模；
2. **近圆/凸椭圆**：拟合椭圆长短轴比 ≥ cosθ(=0.5)、轮廓填充其拟合椭圆的程度 0.7–1.3、
   圆度 ≥ 0.56 —— 即"被透视压扁的圆环"；
3. **同心多层**：与同组候选中心距 < 0.15·较大椭圆直径，取最外层那条为代表；
4. **4 重旋转对称**：角向能量以 90° 为周期，用 `phase` 描述朝向（模 90°），
   用 `PVD` 描述"臂有多突出"；
5. **四臂等长**：`σ(L)/μ(L) ≤ 0.3`；
6. `corners` 的**顺序是循环的、起点任意**：`p` 沿 `phase + p·90°` 递增，在图像坐标
   （y 向下 `atan2(dy,dx)`）里表现为屏幕上顺时针排列，但"第一条臂"由 `phase` 决定
   （模 90°）。tracker 若要做目标跟踪，必须自行消解这个 4 重方向歧义（例如用相邻帧
   角速度符号加 unwrap），不能假定 `corners[0]` 是固定那条臂。

### 7.2 `RuneIcon`（R 标）

| 字段 | 含义 |
| --- | --- |
| `center` | `minAreaRect(原轮廓).center` |
| `score` | `0.5 + 0.1·骨架端点数`（未通过则 0，且被丢弃） |

特征：**面积 84–17761 px²（等价半径 5.2–75.2 px）、长短轴比 ≥ 0.5 的连通块，且其灰度图
经 Otsu + Zhang-Suen 细化后得到单连通骨架，骨架含 ≥1 个端点（其中 ≥1 个在下半平面）、
8–50 个分支点、二值图的孔洞数 ≤ 2** —— 也就是"字形带一个闭口、一处主干与两处分叉、
还有笔画末梢"的图案，与字母 `R` 的拓扑一致。

### 7.3 共同特征（"它只保证这些"）

* 全部坐标都是**像素坐标 + 亚像素质心**，没有反投影/`solvePnP`，没有 3D 姿态；
* 每个元素都带一个**标量质量分**（靶心 = PVD，R 标 = 骨架端点分），语义不同、不可互比；
* 候选之间**互不绑定**：`Elements` 里没有"哪枚 R 标配哪个靶心"的关系字段
  （唯一的交互是"落在靶心内 → 从 icons 删除"）；
* 无置信度校准、无 NMS、无时间连续性——同一帧内同一目标可能多检/漏检，
  需要上层 tracker（`tracker.cpp` 目前是空文件，`buff_main/main.cpp` 只有一行注释表示
  `detector -> tracker -> aimer` 的流水线规划）。

### 7.4 它*不*具备的特征

* 不属于"分类器"：没有类别标签/概率，`active` 只是 PVD 的比较结果；
* 不做透视校正（`max_perspective` 只进尺度窗口与 aspect 门限），`corners` 是原图像素点，
  倾斜时不是正方形四角；
* 不估计旋转角度数值（`phase` 只内部使用，未输出）；
* 不处理多帧/延迟/命中判定。

---

## 8. 复杂度

* `find_contours`：`O(N_pix + Σ n_i)`（轮廓提取 + 每条轮廓的 `fitEllipse`/`moments`），
  聚类是 `O(k²)`（k = 靶心候选数）。
* `compute_bullseye_feature`：每个候选对 ROI 全像素扫一遍建直方图
  （`O(W_roi·H_roi)`），之后是 32×180 的常数级运算。
* `compute_distance_with_icon`：`O(W_roi·H_roi)` 的 Otsu + 细化（Zhang-Suen 迭代次数依赖
  笔画宽度）+ 一次骨架扫描。

整体单帧开销由"候选数 × ROI 面积"主导，20 px / 5 px 的外扩直接放大了这一项。

---

## 9. 实现细节与疑似缺陷（阅读时的注意事项）

1. **`active` 语义疑似取反**（`detector.cpp:592`）：内部逻辑是
   `PVD < active_threshold` → 当作**圆环（未激活）**处理并返回轴向点；
   但写入时用的是 `.active = score < config.active_threshold`，
   于是"未激活圆环"被标成 `active = true`，"4 臂激活态"被标成 `active = false`。
   与 `rune_common.hpp` 的注释（"PVD ≥ 0.2 → 已激活"）矛盾；`active` 应写作
   `score >= config.active_threshold`（或反过来统一内部判定）。
2. **`else if` 吞掉中尺寸 R 标**（`detector.cpp:392`/`435`）：只有等价半径**不落在**
   靶心半径窗内的轮廓才可能成为 R 标候选。当前配置下半径窗下界 23.3 px，而 R 标面积窗
   上界对应半径 75.2 px —— **等价半径 23.3–75.2 px 的 R 标永远不会进入 R 标分支**：
   若它同时通过椭圆判据会被误判成靶心，不通过则被彻底丢弃。
3. **面积窗上下界不对称**：`a_max` 未乘 `fill_ratio`（`detector.cpp:350`），
   与 `a_min` 的 `fill_ratio` 处理不一致，上界因此更松。
4. **`cosθ` 固定为配置上限**，不是逐轮廓透视估计；上界处 `÷cosθ` 的方向与"倾斜使投影变小"
   相反，使窗口在 θ=60° 时放宽约 2 倍（见 §4.1），尺度先验实际很弱。
5. **同心分组是星形而非传递闭包**（只与组首比较 + `seen` 标记），候选顺序会影响分组结果。
6. `detect_yolo_szu` 在头文件声明但**没有实现**（`detector.cpp` 中无定义），一旦被调用
   会链接失败。
7. 阈值依赖全局 `inline config`；`kBullseyeRadius`/`kRuneIconRadius`/`kMargin=20`/
   `kIconMargin=5` 硬编码，`Config` 里没有对应字段。
8. `extract_channel` 假设输入是 3 通道（`channels[0..2]`），灰度图会越界。
9. `find_contours` 用 `RETR_EXTERNAL`：只拿外轮廓，所以"环内孔洞"永远不会作为独立候选，
   同心聚类能起作用的前提是不同环在像素上已经断开。
10. `compute_distance_with_icon` 名字里带 "distance"，实现与距离无关，只是拓扑打分。
11. `extract_channel` 在 `color == UNKNOWN` 时把 `dst` 置为空 `cv::Mat`，紧接着仍无条件执行
    `cv::dilate(dst, dst, ...)`——对空图膨胀会抛异常，缺少提前返回。
