# LOOM — 模块化合成器 VST3

**32 个模块 · 140 个插孔 · 78 个参数控件 · 任意接线**

LOOM 是一款完全自由的模块化合成器：任何输出都可以接到任何输入，音频、CV、门信号在同一个
patch bay 里流动。没有预设信号链，只有振荡器、发生器、音序器、滤波器、延迟和一堆工具模块，
以及一条可以随手拉出来、随手剪掉的线。

![Loom UI](docs/loom-ui.png)

- 插件格式：VST3（64-bit）+ 独立运行版
- 宿主：Ableton Live / Bitwig / Cubase / Reaper / Studio One 等支持 VST3 的 DAW
- 平台：Windows x64（源码同时兼容 macOS，见构建说明）
- 版本：v1.0.3
- 作者：Seater Saturn

**下载**：[Releases](https://github.com/SeatrrrSaturn/Loom/releases) 里有 `Loom-Modular-Setup.exe`
（带卸载项、自动装进系统 VST3 目录）和免安装的 `Loom-Modular-1.0.3-win64.zip`。

---

## 目录

- [快速开始](#快速开始)
- [操作方式](#操作方式)
- [模块总览](#模块总览)
- [信号与接线规则](#信号与接线规则)
- [内置 patch](#内置-patch)
- [架构](#架构)
- [构建](#构建)
- [状态与工程保存](#状态与工程保存)
- [许可](#许可)

---

## 快速开始

1. 运行 `Loom-Modular-Setup.exe`，VST3 会被装进系统 VST3 目录。
2. 在 DAW 里插入 **Loom Modular**，新建一个乐器轨道。
3. 打开插件窗口：默认 patch 已经接好一条音序器驱动的合成链路，点一下播放就能出声。
4. 右键空白处 → *Add module* 开始加模块；从插孔拖到另一个插孔即可连线。

独立版 `Loom Modular.exe` 可以直接双击运行，不需要宿主。

## 操作方式

| 操作 | 结果 |
| --- | --- |
| 右键空白处 | 按分类添加模块 / Fit view / 清空 patch |
| 从输出插孔拖到输入插孔 | 建立一根线 |
| 从已连线的输入插孔拖出 | 拔掉这根线，并把它挂回鼠标上 |
| 右键插孔 | 断开该插孔的全部连线 |
| 右键电缆 | 删除该电缆 |
| 拖动模块标题或卡片 | 移动模块（自动置顶） |
| 拖动旋钮上下 | 改参数，`Shift` 精调 |
| 滚轮 | 以鼠标为中心缩放（35%–240%） |
| 拖动空白处 | 平移画布 |
| 右键模块 | 重置参数 / 删除模块 |

所有连线都允许“输出 → 输入”的任意组合，包括自反馈和环路（见下文的 1-sample 反馈规则）。

顶栏按钮：

| 按钮 | 结果 |
| --- | --- |
| 预设 | 5 个内置 patch（含 32 模块全铺开的 全模块），以及你自己保存的 `.loompatch`，最后一项是 保存预设… |
| 随机 | 现场生成一套随机音色（振荡器 / 滤波器 / 时钟 / 包络参数随机，接线固定），点一下立刻能响 |
| 主题 | 扁平 / 白天 / 拟物 三套配色，选择会记在 `%APPDATA%\Loom Modular\theme.txt` |
| 全览 | 缩放到刚好装下整张 patch |
| 复位 | 回到 Init patch |


## 模块总览

### Sources — 源

| 模块 | 输入 | 输出 | 说明 |
| --- | --- | --- | --- |
| MIDI IN | — | Gate, Pitch, Vel, Trig | 把 MIDI 键盘转成电压：Pitch 为 V/oct，C3 = 0 |
| NOISE | Rate | White, Pink, Metal | 白噪、粉噪、按采样保持的金属噪 |
| RANDOM | Rate, Trig | Smooth, Step | 平滑随机与阶跃随机，可按触发重掷 |
| S&H | In, Trig | Out | 经典采样保持，带 Slew |

### Oscillators — 振荡器

| 模块 | 输入 | 输出 | 说明 |
| --- | --- | --- | --- |
| VCO | Pitch, FM, Sync | Sine, Tri, Saw, Sqr | 模拟风格振荡器，polyBLEP 抗锯齿、硬同步、脉宽 |
| WT OSC | Pitch, FM, Morph | Out, Sub | 8 张程序化波表连续变形，带 Sub 方波 |
| FM OP | Pitch, FM, Ratio | Out, Quad | 相位调制算子，输出正弦与余弦（可组 FM 链） |

### Modulation — 调制

| 模块 | 输入 | 输出 | 说明 |
| --- | --- | --- | --- |
| LFO | Rate, Reset | Sine, Tri, Sqr, S&H | 每周期重掷的随机 S&H 输出 |
| ENVELOPE | Gate, Trig, Time | Env, Inv | ADSR，Time 输入整体缩放假音时间 |
| QUANTIZER | CV | Out, Trig | 按 1–24 格/oct 量化，值变化时出脉冲 |
| SLEW | CV | Out | 上升/下降时间独立的斜率限制器 |
| ATTEN | CV | Out | 双极性衰减/反相 |
| OFFSET | A, B, C | Sum | 三路带增益的加法器 |

### Sequencing — 音序

| 模块 | 输入 | 输出 | 说明 |
| --- | --- | --- | --- |
| CLOCK | Sync, Rate | Clk, /2, /4, /8 | 主机时钟源，同步输入可复位相位 |
| SEQ-8 | Clock, Reset, Transpose | CV, Gate, EOC | 8 步旋律音序，步值以半音计，带 Glide |
| TRIG SEQ | Clock, Reset | 1–8 | 8 条独立门轨道，每轨开关 + 门长 |

### Filters — 滤波与塑形

| 模块 | 输入 | 输出 | 说明 |
| --- | --- | --- | --- |
| SVF | In, Cutoff, Res | LP, BP, HP, Notch | TPT 状态变量滤波器，四路同时输出 |
| LADDER | In, Cutoff, Res | LP, HP | 四级梯形滤波器，带非线性饱和 |
| WAVEFOLDER | In, Fold | Out | 三角折叠波器 |
| DECIMATOR | In, Rate | Out | 采样率降级 + 位深压缩 |
| RING MOD | A, B | Out | 环形调制，Depth 混干 |
| DELAY | In, Time, FB | Out, Tap | 2 秒延迟，Tap 为半时抽头 |
| REVERB | In, Decay | L, R | Schroeder 网络，Size/Decay/Damp/Mix |
| DRIVE | In, Drive | Out | tanh 饱和与音色低通 |

### Utilities — 工具

| 模块 | 输入 | 输出 | 说明 |
| --- | --- | --- | --- |
| LOGIC | A, B | AND, OR, XOR, NOT | 门信号逻辑 |
| MULT | In | 1–4 | 无源四路复制 |
| MIXER | 1–4 | Out | 四路带增益的混音 |
| VCA | In, CV | Out | 线性/指数响应 VCA，未接线时 CV 默认 1 |
| COMPARATOR | A, B | Gate, Inv | 带滞回的阈值比较 |
| XFADE | A, B, XF | Out | 交叉淡化 |
| SCOPE | In | Thru | 直通 + 电平表 |

### Output

| 模块 | 输入 | 输出 | 说明 |
| --- | --- | --- | --- |
| OUTPUT | L, R | — | 主输出，R 未接线时自动取 L，Master 增益 |

## 信号与接线规则

- **所有插孔都是 float 信号**。类型只决定颜色和默认值语义：音频（teal）、CV（amber）、
  门（coral）、触发（violet）。
- **一根输入可以接多根线**：它们在输入处相加，等于一个无源 multiples。
- **未接线的输入取模块声明的默认值**。例如 VCA 的 CV 默认 1.0（全开），OUTPUT 的 R 默认取 L。
- **环路**：图按拓扑序逐样本执行；回路上的边读到的是源模块上一采样的输出，这等价于模块化
  合成器里的 1-sample 延迟，因此任何反馈接法都稳定可控。
- 每个参数在音频线程内做约 8 ms 的平滑，改旋钮不会有拉链噪声。

## 内置 patch

| 名称 | 内容 |
| --- | --- |
| Init / Seq Voice | CLOCK → SEQ-8 → VCO → SVF → VCA → OUTPUT，LFO 轻微调制 FM |
| Acid Line | 高共振 LADDER + 快包络 + 反馈延迟 |
| Drone Fold | WT OSC → WAVEFOLDER → SVF → REVERB，LFO 慢速扫折叠量 |
| Chaos Ring | RANDOM/S&H 调制 VCO，NOISE 与振荡器做 RING MOD，SCOPE 观察 |
| 全模块 / All 32 | 32 个模块全部铺开、140 个插孔全部插满（72 根线），用来一次看完整张图的接线全貌 |

预设菜单里还会列出 `%APPDATA%\Loom Modular\Presets\` 下的自定义预设；点 保存预设… 会弹系统保存框，
存成 `.loompatch`（XML），下次开插件就能直接加载。随机按钮不落盘，每次点击都是一套新音色。

## 架构

```
Source/
  Patch.h/.cpp       数据模型（模块描述、patch spec、XML 序列化、预设）
  Module.h           模块基类 + 每样本上下文 + DSP 辅助函数
  Modules.cpp        32 个模块的实现与注册表
  Engine.h/.cpp      图编译（拓扑排序/环处理）、参数平滑、MIDI、电平
  PluginProcessor.*  VST3 入口、状态存取
  ui/
    Theme.*          配色、字体、旋钮与数值映射
    PatchCanvas.*    自绘画布：模块卡片、插孔、电缆、拖拽接线
  PluginEditor.*     顶栏 / 底栏 / 预设菜单
```

要点：

1. **逐样本执行**。整张图每采样跑一遍，模块之间没有块缓冲，所以任意调制都能即时生效。
2. **编辑即重编译**。UI 改动会生成新的 patch 描述，音频线程在下一个 block 边界原子地换图；
   同一个 `instanceId` 且类型不变的模块会被原地保留（延迟尾巴、滤波器状态不会断）。
3. **参数无锁**。UI 只写 `atomic<float>`，音频线程读并平滑，不做任何加锁或分配。
4. **状态可序列化**。patch 存成 XML 塞进 `getStateInformation`，随 DAW 工程一起保存。

## 构建

依赖 JUCE 8（源码根目录旁的 `JUCE/`，或用 `-DJUCE_LOCAL=` 指定）。

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

产物：

- `build/Loom_artefacts/Release/VST3/Loom Modular.vst3`
- `build/Loom_artefacts/Release/Standalone/Loom Modular.exe`

Windows 安装包（NSIS 3）：

```cmd
installer\build_setup.cmd
```

会生成 `dist/Loom-Modular-Setup.exe`。

macOS 需要把 `IS_SYNTH` 相关格式改为 `AU/VST3` 并设置 `CMAKE_OSX_ARCHITECTURES`，源码本身无平台依赖。

## 状态与工程保存

- 所有模块位置、参数、连线都会写入 DAW 工程。
- 预设菜单只切换 patch，不改变工程里的其他设置。
- 卸载/重装不会删除工程中的 patch 数据（数据在宿主工程文件里）。

## 许可

代码以 **AGPL-3.0** 发布；JUCE 8 采用 AGPLv3 / 商业双许可，本项目按 AGPLv3 使用。
