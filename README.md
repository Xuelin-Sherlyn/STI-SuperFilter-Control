# STI SuperFilter Control — WinUI 3

一个面向 **STI SuperFilter 低温恒温器控制器** 的 Windows 上位机，使用
[C++/WinRT](https://learn.microsoft.com/windows/apps/develop/cpp) +
[Windows App SDK](https://learn.microsoft.com/windows/apps/windows-app-sdk/)
+ **WinUI 3** 编写。

> 原厂上位机是 2004 年的 Java Swing 程序。这个版本用现代框架重写：
> 同样的串口协议、同样的硬件，但有了实时曲线、分区式布局，以及一个
> 可直接编辑的制造页（Manufacturing View）。

![screenshot](docs/screenshot-main.png)

---

## 功能

- **Status** — 温度、功率、电压/电流、频率、故障、固件版本、相位/阻抗等
- **Control** — 温度/功率设定、Mode (Auto/Manual)、State 状态机
  (Initial/Cooldown/Regulate/Bypass/Shutdown)、启停、频率、AutoFreq
- **System** — 状态标志（LNA/PReg/PAct/...）、限值、系数
- **Advanced** — Relay / LED / Cooldown Power
- **Diagnostics** — LNA 电流、运行时间、故障记录（Fault rec / First / Last）
- **实时曲线** — 温度 / 功率 / 排斥温度 / 相位
- **Manufacturing View** — 原厂隐藏的工厂页（密码 `TACIT`）：
  - Cooler Bounds（功率/电压/阻抗/频率边界，可编辑）
  - Cooler Limit Coefficients（电压/温度/相位限值）
  - Cooler Frequency Coefficients（二阶/一阶/常数）
  - Cooldown Table / Power Loop Coefficients
  - LNA Bounds / Temperature Loop Coef / Temperature Bound Data
  - 全部支持编辑、写入、回读确认
- **Log** — 原始 TX/RX 报文

## 架构

```
App (WinUI 3)
 └─ MainWindow（自定义标题栏 + ContentControl）
     ├─ MainPage        主界面：状态/控制/曲线/日志
     └─ ManufacturingPage  制造页（密码 TACIT）

sti::Session   串口会话（单例，独立于窗口生命周期）
 ├─ sti::SerialPort   19200 8N1，CRLF 帧
 ├─ Status            解析后的设备状态
 ├─ 轮询线程          约 50 ms/条，写优先
 └─ 发送队列          写优先于查询
sti::Protocol  协议编解码（mini-XML, OP=GT/ST/CL）
```

关键设计：
- 串口会话(`Session`)独立于窗口/页面，页面切换不会断开连接
- 写入走队列（写优先于轮询查询），避免命令与轮询冲突
- 设定值在写入后**回读确认**，界面刷新不覆盖用户正在编辑的输入框
- 关闭时先 `Session::Close()`，再保存配置、停 timer、释放页面

## 协议

串口：**19200, 8N1, CRLF** —— mini-XML 帧：

```
<NAME OP="GT" LC="MS"/>           读
<NAME OP="ST" LC="SP">1234</NAME> 写（hex 值）
<NAME OP="CL" LC="ST">…</NAME>    清
```

标签与地址定义见 [`sti_protocol.h`](STI%20Control/sti_protocol.h)。

## 构建

要求：
- Windows 10 (1809+) / Windows 11
- Visual Studio 2022（含 C++/WinRT、Windows App SDK C++ 模板）
- Windows App SDK **2.7.2**（NuGet，`packages.config` 已列出）

```powershell
# 还原 NuGet 包后
msbuild "STI Control.sln" /p:Configuration=Release /p:Platform=x64
```

或直接打开 `STI Control.sln`，在 Visual Studio 中生成。

## 配置文件

`%LOCALAPPDATA%\StiControl\config.json` —— 串口、温度/功率/频率设定、
Mode、AutoFreq。

## 许可证

[Apache License 2.0](LICENSE)

## 素材版权

- 界面背景图 `Assets/XuelinHardwareLab.jpg` 与 `Assets/Akie秋绘_0031.png`、
  `Assets/Haine0401.png` 为**同人插画 / 角色图**，版权归原作者所有；
  仅作为项目界面素材使用，**不随代码许可证授权**，请勿用于其他用途。
- `Assets/STIIcon.png`、`Assets/Image.ico` 为应用图标。

## 项目作者
- 作者：[雪琳Sherlyn/Xuelin-Sherlyn]

- 哔哩哔哩: [雪琳Sherlyn个人主页](https://space.bilibili.com/1815675515)
