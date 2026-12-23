# Waveshare ESP32-S3-LCD-1.54

独立板型，面向微雪 **ESP32-S3-LCD-1.54** 无触摸版本（SKU 33866，不带电池，Type-C 常供电）。

不要用现有的 `esp32-s3-touch-lcd-1.54` 固件刷这块板：触摸初始化、电池关机和 OTA 身份都不适合。

## 本板已实现

- 跳过 CST816 触摸
- 原创矢量表情首页，底部字幕显示对话
- 服务端 21 个 `emotion` 名映射到 12 种脸
- PLUS 双击切换表情页 / 时钟页
- QMI8658 摇晃后显示发晕脸约 2 秒
- 无电池：隐藏电量，关闭 300 秒自动关机，保留 60 秒降亮度
- 构建时用 `--language zh-CN` 固定中文界面

二期能力（待机生命感、TF 播放、天气等）未做。

## 编译

推荐 ESP-IDF `release/v6.1`。

```bash
python3 scripts/build.py waveshare/esp32-s3-lcd-1.54 --name esp32-s3-lcd-1.54 --language zh-CN
```

界面语言不要写进 `config.json`，用 `--language zh-CN`。

列出板型：

```bash
python3 scripts/build.py --list-boards
```

## Windows 本机烧录和看日志

1. 安装 ESP-IDF `release/v6.1`，打开 “ESP-IDF PowerShell”。
2. 用 USB 连接板子，在设备管理器确认 `COMx`。
3. 在仓库根目录执行：

```powershell
python scripts/build.py waveshare/esp32-s3-lcd-1.54 --name esp32-s3-lcd-1.54 --language zh-CN
idf.py -p COMx flash monitor
```

把 `COMx` 换成实际端口。退出监视器：`Ctrl+]`。

后续若要把这台 Windows 电脑注册成 My Machines，让云端 Agent 直接烧录，可以再加；当前不依赖这一步。

## 按键

| 按键 | 动作 |
| --- | --- |
| PLUS / BOOT 单击 | 音量加减 |
| PLUS 长按 | 最大音量 |
| BOOT 长按 | 静音 |
| PLUS 双击 | 表情首页 ↔ 时钟页 |
| BOOT 双击 | 空闲时开关设备端 AEC |
| PWR 单击 | 开始/停止对话；若在时钟页会先回到表情首页 |
| PWR 双击 | 开关背光 |
| PWR 长按 | 拉低电池使能脚；USB 常供电时可能关不掉电 |
| PWR 三击 | 进入 Wi-Fi 配网 |

## 调试日志

监视器里可过滤这些标签：

- `waveshare_esp32_s3_lcd_1_54`：板级启动、摇晃
- `FaceDisplay`：页面、表情、状态
- `Qmi8658`：IMU 探测结果

主机侧可先跑映射和摇晃算法：

```bash
python3 -m unittest scripts.tests.test_face_mapper scripts.tests.test_shake_detector -v
```

MCP 用户工具（便于以后联调，不进对话）：

- `self.display.face`
- `self.display.clock`
- `self.display.dizzy`

## 硬件注意

- 屏幕：ST7789，240x240，SPI mode 3，40 MHz，颜色反相
- IMU：QMI8658，优先地址 `0x6B`，失败再试 `0x6A`；探测失败时其余功能仍可用
- 本板无 RTC，时钟依赖联网后的服务器时间
- 编译通过不等于实机通过，屏幕方向、IMU 轴向和摇晃阈值需要在 Windows 上对着板子再调
