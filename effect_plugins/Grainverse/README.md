# Grainverse

Melancholy Dolphin · 0.1.0 · Windows x64 VST3

Grainverse 是一款实时粒子效果器。它从最近 8 秒的输入中取出短片段，在立体声场里变调、倒放和重叠播放。拖动星云中的黑洞，可以把连贯的吉他、人声或钢琴逐渐拆成节奏切片和飘散的音粒。插件支持单声道、单声道转立体声和立体声处理。

## 首次使用

1. 解压发布包，将完整的 `Grainverse.vst3` 文件夹放到 `C:\Program Files\Common Files\VST3\` 下。保留其中的 Contents 目录。
2. 在 FL Studio 的 Manage plugins 中重新扫描，在有声音的 Mixer 轨道上插入 Grainverse。常规使用无需 Python 脚本。
3. 选择 Tidal Bloom，播放一段旋律。将 DRY / WET 调到 50%，先左右移动黑洞，再向上拖动。需要完全听湿声时将其调到 100%。
4. 试试 Abyssal Choir 的八度叠加或 Event Horizon 的低八度倒放。发布包中的 Grainverse-demo.wav 每段 4 秒，依次为原声、Tidal Bloom、Abyssal Choir、Polar Fragments 和 Event Horizon。

## XY 与轨迹

- 在粒子场里拖动以改变 Macro X 和 Macro Y。X 从左向右增加，Y 从下向上增加。按住 Shift 拖动可微调，双击粒子场恢复当前预设的中心。点击上方数字直接输入 0 到 100 的百分比。
- GRAINS 显示 12 个基础值。X DEPTH 与 Y DEPTH 分别编辑每个轴对这 12 个参数的调制量。旋钮旁的白点代表调制后的位置。宿主自动化中的基础值独立于调制。
- 两轴在 50% 时都不产生偏移。调制深度以目标参数归一化范围的百分比计。例如 X 对 Grain Size 的深度为 −36%，从中心移至最右会将粒长旋钮的位置减少 36 个百分点。合并两轴后将位置限制到有效范围。
- MOTION 提供手动、圆形、椭圆、八字、漂移和手绘轨迹。点击 DRAW，再按住鼠标画一条线。松开后轨迹自动闭合，按等距离采样为 128 个点，中心复位到 50%，深度变为 100%。拖动可改变轨迹中心，REV 反转方向，DEPTH 缩放轨迹。宿主提供位置时，播放中的轨迹跟随工程拍位。
- 旋钮双击恢复参数出厂值。RANDOM 随机调整粒子的时间、音高、方向、声像和形状，保留反馈、滤波、混合比例和已画的轨迹。
- FREEZE 暂停写入，已录下的片段继续形成粒子。建议先播放足够长的声音再冻结。工程保存参数、预设编号及手绘轨迹，音频缓冲区不随工程保存。空缓冲区在冻结时会先捕获一秒输入，较早的历史位置仍可能静音。
- SYNC 以音符间隔触发粒子，选 Free 时使用 Density。T 表示三连音。SCALE 对相对于输入的移调音程进行量化，无需检测输入基音。最终音高范围限制在上下各 24 个半音。

## FL Studio Python 控制

将发布包里的 `FLStudio\Grainverse` 整个文件夹复制到 FL Studio 用户数据目录下的 `Settings\Hardware\`。默认位置为 `文档\Image-Line\FL Studio\Settings\Hardware\Grainverse\device_Grainverse.py`。在 MIDI Settings 选中并启用输入，将 Controller type 设为 Grainverse (user)。脚本由 [FL Studio MIDI Scripting](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/midi_scripting.htm) 加载。

脚本默认控制当前选中 Mixer 轨道上唯一的 Grainverse。若一条轨道上有多个实例，可设置脚本顶部的 SLOT，或调用函数时指定 slot。第一个插槽为 0。脚本核对插件原名并在每次操作时按宿主参数名查找索引。目标缺失、参数重名、实例不唯一时跳过写入，未处理的 CC 会留给宿主。

| MIDI CC | 目标 |
| --- | --- |
| 20、21 | Macro X、Macro Y |
| 22、23 | Dry Wet、Freeze |
| 24、25 | Grain Size、Density |
| 26、27 | Position、Spray |
| 28、29 | Pitch、Feedback |
| 30、31 | Motion Depth、Motion |

在脚本回调中可直接使用以下函数。示例按 Mixer 索引 5、第 3 个插槽编写。

```python
set_xy(0.90, 1.0, track=5, slot=2)
set_normalized("mix", 0.70, track=5, slot=2)
set_value("size", 120, track=5, slot=2)       # ms
set_value("motion", 3, track=5, slot=2)       # Figure 8
set_value("y_feedback", 12, track=5, slot=2)  # %
x = get_normalized("x", track=5, slot=2)
```

`set_normalized` 和 `set_xy` 使用 0–1，`set_value` 接收实际单位或从 0 开始的选项序号。读取失败返回 None，设置失败返回 False。可用 [parameters.json](parameters.json) 查阅全部 47 个 ID、宿主名称、曲线及单位。插件直接嵌入该清单创建 JUCE APVTS 参数，无需单独部署 JSON。

## 构建和验证

在 AudioPlugins 工作区根目录使用同一 PowerShell 会话运行以下命令。

```powershell
./Enter-DevShell.ps1
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DGRAINVERSE_TESTS=ON
cmake --build build --config Release --target Grainverse_VST3 GrainverseChecks GrainverseHost --parallel 1 -- /nr:false
$dir = "build/effect_plugins/Grainverse"
& "$dir/Release/GrainverseChecks.exe"
& "$dir/GrainverseHost_artefacts/Release/GrainverseHost.exe" "$dir/Grainverse_artefacts/Release/VST3/Grainverse.vst3" effect_plugins/Grainverse/parameters.json
python -B effect_plugins/Grainverse/Tests/test_controller.py
python -B effect_plugins/Grainverse/Tests/test_vst3_controller.py
```

离线测试覆盖 44.1、48、96 kHz、冻结、环形缓冲区回绕、调制、宿主拍位与反向轨迹、旁通、状态恢复和界面重开。独立 JUCE 宿主检查实际 VST3 的扫描、三种通道布局、音频输出和自动化参数。Python 测试包括模拟 FL 接口的异常情况，以及经本地测试宿主读写实际 VST3 的 47 个参数。

本次测试环境没有 MIDI 输入设备。尚未在 FL Studio 中实测控制器回调、宿主枚举名、自动化回放和工程重载。联调时可先用 CC 20 和 21 核对两轴，记录自动化后关闭插件窗口播放，再保存并重开工程确认参数和手绘轨迹。
