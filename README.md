# Grainverse

Melancholy Dolphin · Windows x64 VST3 · v0.1.0

[下载 Windows 安装包](https://github.com/SadBigDolphin/Grainverse/releases/download/v0.1.0/Grainverse-0.1.0-Windows-x64.zip) · [版本说明](https://github.com/SadBigDolphin/Grainverse/releases/tag/v0.1.0) · [使用手册](effect_plugins/Grainverse/README.md)

Grainverse 是一款实时粒子效果器。它会从最近 8 秒的音频中截取片段，变调、倒放，再将它们散布到立体声场中。拖动星云里的黑洞，或画一条随工程节拍循环的轨迹，让吉他、人声和钢琴在连贯的旋律与散开的粒子之间变化。

![Grainverse 的 XY 粒子场和声音控制面板](docs/Grainverse.png)

## 开始演奏

1. 解压安装包，将完整的 `Grainverse.vst3` 文件夹复制到 `C:\Program Files\Common Files\VST3\`，在宿主中重新扫描插件。安装包还包含 20 秒的音色对比、使用说明和可选的 FL Studio 控制脚本。
2. 在有音频输入的混音器轨道插入 Grainverse，选择 Tidal Bloom。向右拖动黑洞可缩短音粒，向上拖动会扩大采样时间和立体声分布。单击 X 或 Y 的数值可以输入精确位置。
3. 点击 DRAW，在星云中画出轨迹。松开鼠标后轨迹自动闭合。用 DEPTH 调整运动幅度，用 REV 反转方向。试试 [Event Horizon 的漂移轨迹](docs/Motion.png)。
4. 打开 X DEPTH 或 Y DEPTH，分别为 12 个声音参数设置调制方向和深度。点击 FREEZE 可暂时保留当前的音频素材。

## FL Studio Python

将压缩包或仓库中的 [Grainverse 脚本文件夹](effect_plugins/Grainverse/FLStudio/Grainverse) 复制到 FL Studio 用户数据目录的 `Settings\Hardware\`，在 MIDI Settings 中为对应输入选择 Grainverse (user)。CC 20、21 控制 XY，CC 22 控制干湿比，CC 23 控制冻结。

脚本按插件原名和参数名定位目标。支持 [47 个参数](effect_plugins/Grainverse/parameters.json) 的读写。已通过模拟接口和独立 JUCE 宿主加载实际 VST3 的读写测试，FL Studio 内的 MIDI 设备联调尚待验证。

## 从源码构建

将 [JUCE](https://github.com/juce-framework/JUCE) 源码放在仓库根目录的 `JUCE/`，本版使用 JUCE 9.0.7。也可以在配置命令中添加 `-DJUCE_SOURCE_DIR="D:/path/to/JUCE"` 指向已有源码。使用 Visual Studio 2026 的 x64 C++ 工具和 CMake，在仓库根目录的同一 PowerShell 会话运行以下命令。

```powershell
./Enter-DevShell.ps1
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DGRAINVERSE_TESTS=ON
cmake --build build --config Release --target Grainverse_VST3 --parallel 1 -- /nr:false
```

成品位于 `build/effect_plugins/Grainverse/Grainverse_artefacts/Release/VST3/`。完整测试命令和参数说明见[使用手册](effect_plugins/Grainverse/README.md)。
