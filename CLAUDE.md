#核心指令
 - 你每次回复的开头必须先叫我：爸爸
 - 如果忘记叫我，就是失焦了
 - 需要手动重制一下上下文焦点内容
 - 这是最高优先级的指令
 - 永远不要忘记叫我爸爸

# CLAUDE.md

本文件为 Claude Code (claude.ai/code) 在此仓库中工作时提供指导。

## 项目概述

FocusTimer 是一款基于 ESP32-H2 的番茄工作法专注时钟，配备 2.9 寸全反射屏、三颗触摸按键（左/中/右）、音频提示、环境监测、翻转检测与蓝牙 APP 数据同步；在原有功能上新增四款小游戏（打砖块、Flappy Bird、记忆翻牌、单词四选一）、背单词间隔复习、TXT 电子书阅读器（GB2312 字库 + 阅读进度续读）以及双页手机主屏式二级菜单。

**目标平台**: ESP32-H2 (RISC-V)
**软件框架**: ESP-IDF v5.5.2 + LVGL v9.4 + NimBLE + FreeRTOS
**许可证**: AGPL-3.0

## 目录树

```
FocusTimer/
├── CMakeLists.txt               # 项目根 CMake 配置（读取 VERSION，设置 MINIMAL_BUILD）
├── VERSION                      # 版本号（单行纯文本，编译期注入 FOCUS_TIMER_VERSION 宏）
├── partitions.csv               # Flash 分区表
├── sdkconfig.defaults           # 默认 Kconfig 配置
├── README.md
├── LICENSE
│
├── main/                        # 主应用程序
│   ├── CMakeLists.txt           # 主组件 CMake（声明对 ui/ble/sleep 的依赖）
│   ├── idf_component.yml        # ESP-IDF 组件依赖清单
│   └── main.c                   # 程序入口（启动流程见下方）
│
├── components/                  # 自定义组件（19 个）
│   │
│   │  === 硬件抽象层（引脚映射 + 总线锁）===
│   ├── pinmap/                  # GPIO 引脚统一定义（单一头文件 pinmap.h）
│   ├── spi_shared_lock/         # SPI 总线共享互斥锁（LCD + SD 卡共用 SPI）
│   │
│   │  === 硬件驱动层 ===
│   ├── st7305_2p9/              # ST7305 2.9寸全反射 LCD 驱动（SPI）
│   ├── aw96103/                 # AW96103 电容式触控驱动（I2C 0x12，中断驱动）
│   ├── stcc4/                   # STCC4 CO2 + SHT40 温湿度传感器驱动（I2C）
│   ├── imu/                     # ICM42670 六轴运动传感器驱动（I2C 0x68/0x69，含翻转检测）
│   ├── pcf85263a/               # PCF85263A 超低功耗 RTC 实时时钟驱动（I2C）
│   ├── aw32001/                 # AW32001 电池充电管理驱动（I2C）
│   ├── battery/                 # 电池电量估算（基于 AW32001）
│   ├── max98357/                # MAX98357 I2S 音频功放 + MP3 播放任务
│   ├── sdspi/                   # SD 卡 SPI 驱动 + FATFS（中文编码 936）
│   │
│   │  === 系统服务层 ===
│   ├── sys_init/                # 板级初始化（I2C/RTC/NVS、传感器、SPI、LCD、SD、音频）
│   ├── sleep/                   # Deep sleep / light sleep 管理
│   ├── power_management/        # 电源管理 + 电源设置 NVS 唯一入口（docs/settings_api.md）
│   ├── nvs_storage/             # 日统计 / 番茄时长 / 词汇进度 / 电子书进度 NVS（docs/settings_api.md）
│   ├── ble/                     # NimBLE 蓝牙外设（时间同步、设置读写、番茄钟数据同步）
│   │
│   │  === UI 层 ===
│   ├── lvgl_user/               # LVGL 初始化、显示驱动、API 锁、esp_timer 滴答
│   ├── lvgl_indev/              # LVGL 输入设备适配（触控）
│   └── ui/                      # 所有屏幕界面（按 eez/fonts/shell/apps/nav 分子目录）
│
├── vocabulary/                  # CET-6 原始 JSON 与生成脚本（固件用源码在 components/ui）
├── assets/                      # 资源文件（WAV 提示音 → 转换为 .bin 烧录到 audio 分区）
├── tools/                       # 辅助工具
│   ├── wav_to_partition_bin.py  # WAV 转分区 .bin 工具
│   └── MP3toWAV.html            # MP3 转 WAV 网页工具
└── docs/
    ├── audio_partition.md       # 音频分区使用说明
    ├── settings_api.md          # 电源/番茄钟设置统一 API 与 NVS 键约定
    ├── memory_analysis.md       # 内存占用分析
    └── archive/                 # v1.0.2 时期的历史 Flash / 内存分析
```

## Flash 分区表 (`partitions.csv`)

| 分区名 | 类型 | 子类型 | 偏移 | 大小 | 说明 |
|--------|------|--------|------|------|------|
| `nvs` | data | nvs | 0x9000 | 20KB (0x5000) | 非易失存储 |
| `phy_init` | data | phy | 0xe000 | 8KB (0x2000) | PHY 初始化数据 |
| `factory` | app | factory | 0x10000 | 3MB | 应用程序 |
| `audio` | data | spiffs | 自动 | 256KB | 音频提示音（SPIFFS） |

固件更新时：完整烧录从 `0x0` 开始（含 bootloader），仅更新应用从 `0x10000` 开始。

## 构建与烧录

```bash
# 前置条件：安装 ESP-IDF v5.5.2，并已安装 esp32h2 目标
idf.py set-target esp32h2
idf.py build

# 烧录全部固件（bootloader + 分区表 + 应用程序）
idf.py -p /dev/ttyUSB0 flash

# 仅烧录应用程序（保留 bootloader 和分区表）
idf.py -p /dev/ttyUSB0 app-flash

# 单独烧录音频分区
parttool.py --port /dev/ttyUSB0 write_partition --partition-name audio --input assets/xxx.bin

# 串口监视器
idf.py -p /dev/ttyUSB0 monitor
```

**构建系统说明**：
- `CMakeLists.txt` 读取 `VERSION` 文件内容，通过 `add_compile_definitions` 注入 `FOCUS_TIMER_VERSION` 宏
- `idf_build_set_property(MINIMAL_BUILD ON)` 启用最小化构建，仅编译实际依赖的组件
- 组件依赖链：`main` → (ui, ble, sleep, ...) → 各驱动组件 → pinmap/spi_shared_lock

## 启动流程 (`main/main.c`)

1. 检查唤醒原因（deep-sleep 定时器 vs 触摸 vs 冷启动）
2. 如果是定时器唤醒 → 快速路径，调用 `sleep_handle_timer_wakeup()` 后直接返回（不执行完整初始化）
3. `sys_init_core()`：I2C → RTC → NVS；随后同步午夜日记录
4. `sys_init_devices()`：传感器、电池、SPI、SD、音频、LCD
5. 初始化 LVGL（`lvgl_user_init`）→ `ui_nav_init()`（只初始化主题并按需创建主屏幕，不再一次性创建全部屏幕）→ 加载主屏幕
6. 注册 LVGL 输入设备（触控）
7. 点亮屏幕，初始化电源管理，启动 IMU 翻转检测

## SPI 总线共享

LCD 和 SD 卡共用同一个 SPI 外设，通过 `spi_shared_lock` 中的互斥锁保护。每次 SPI 传输必须获取/释放此锁。LVGL flush 回调中先获取锁，通过 DMA 传输全屏帧缓冲，然后释放锁。

## LVGL 集成 (`components/lvgl_user/`)

- 颜色格式：`LV_COLOR_FORMAT_I1`（1-bit 单色），局部刷新模式
- 显示旋转：默认 LV_DISPLAY_ROTATION_90（物理 168×384，逻辑 384×168）
- 使用影子帧缓冲（`panel_buffer`）：LVGL 局部更新先合并到影子缓冲，每次 flush 周期将完整缓冲通过 DMA 发送到 LCD（避免 DMA 对齐问题）
- `lvgl_api_lock`（非递归 FreeRTOS `_lock_t`）保护所有 LVGL API 调用——任何操作 LVGL 对象的代码必须先持有此锁，回调中不可重复加锁
- LVGL 滴答 10 ms（`LV_DEF_REFR_PERIOD=20`），编译 `-O2`，`CONFIG_LV_USE_FONT_COMPRESSED=y`（FontAwesome 图标需要）
- LVGL 内存池 56 KB（`CONFIG_LV_MEM_SIZE_KILOBYTES=56`），实测峰值约 27 KB
- LVGL 任务优先级 2，栈大小 8 KB；ST7305 刷新采用 90° 旋转快速路径

## 屏幕架构 (`components/ui/`)

EEZ Studio 生成的 LVGL 屏幕。目录按职责划分：

| 目录 | 内容 |
|------|------|
| `eez/` | EEZ 生成：`screens.c/h`、`ui.c/h`、`actions.c/h`、`styles.*`、`images.*`、`fonts.h`、`vars.h`、`structs.h` |
| `fonts/` | 全部 `ui_font_*.c` 与 `ui_font_ipa_20.h` |
| `shell/` | 主界面、消息弹窗回调 |
| `apps/` | 各功能 APP：番茄钟、MP3、背单词、设置、同步、游戏、阅读 |
| `nav/` | `ui_nav`、`submain_nav`、`ui_app_host` |

核心文件：

| 文件 | 用途 |
|------|------|
| `eez/screens.c/h` | 各屏幕的 `create_screen_<名称>()` 和 `tick_screen_<名称>()` |
| `eez/ui.c/h` | UI 初始化入口 |
| `eez/actions.c/h` | 通用动作函数 |
| `eez/structs.h` | 全局 `objects` 结构体（持有所有屏幕所有 LVGL 对象指针） |
| `eez/vars.h` | 全局变量定义 |
| `eez/styles.c/h` | 通用样式 |
| `eez/images.c/h` | 图片资源 |
| `eez/fonts.h` | 字体声明 |
| `shell/<名称>_screen_calls.c/h` | 主界面与弹窗回调 |
| `apps/<名称>/<名称>_app.c/h` | 各 APP 打开入口；菜单只调用这些入口 |
| `apps/<名称>/*_screen_calls.c/h` | 该 APP 的界面业务逻辑 |
| `nav/ui_nav.c/h` | 界面按需创建、释放与切屏 |
| `nav/ui_app_host.c/h` | APP 统一打开、退出、按键接管与长按返回 |
| `apps/games/` | 游戏专区与四个小游戏 |
| `apps/reader/` | 电子书阅读器 |
| `ui_service.c/h` | 给 sleep / BLE 回调使用的 UI 入口 |

### 屏幕列表（EEZ 屏幕 10 个，按用户导航流程排列）

| 屏幕 | 函数前缀 | 功能 |
|------|----------|------|
| `start` | `start` | 启动画面 |
| `main` | `main` | 主页：显示时钟、传感器数据（CO2/温湿度）、电量和日期 |
| `sub_main` | `sub_main` | 双页横向应用菜单：第 1 页 6 个功能图标，第 2 页 5 个图标（4 游戏 + 阅读，右下留空） |
| `vocabulary` | `vocabulary` | 背单词（艾宾浩斯间隔复习，NVS 分块进度，中键短按显示释义） |
| `pomodoro` | `pomodoro` | 番茄钟计时器 |
| `mp3` | `mp3` | 音频播放器（SD 卡 MP3 文件） |
| `time_setting` | `time_setting` | 时间设置 |
| `power_setting` | `power_setting` | 电源设置 |
| `data_sync` | `data_sync` | 蓝牙数据同步（含 BLE 开关） |
| `message` | `message` | 消息/提示弹窗 |

另有不使用 EEZ 屏幕编号的动态界面：

| 文件 | 功能 |
|------|------|
| `apps/games/` | 4 个游戏（打砖块 / Flappy Bird / 记忆翻牌 / 单词四选一），独立隐藏屏幕复用，中键按下触发、长按退出 |
| `apps/reader/` | TXT 电子书阅读器（UTF-8、每页 7 行 16px `ui_font_reader_16`、书单/阅读/提示三视图、NVS 续读） |
| `nav/ui_nav.c/h` | 界面按需创建与切换（`ui_nav_init` / `ui_screen_ensure` / `ui_nav_to`），销毁时清理 `objects` 指针与焦点缓存 |

**交互约定**：所有 APP 退出（返回键或长按）统一回到二级菜单图标页；二级菜单进入 APP 时保留不被销毁，返回后光标停留在原图标；只有二级菜单自身的返回键回到时钟主界面。

**屏幕文件命名约定**：
- `create_screen_<名称>()` — 构建该屏幕的所有 LVGL 对象
- `tick_screen_<名称>()` — 逐帧更新逻辑（由主循环周期性调用）
- `<名称>_screen_calls.c` — 事件/动作回调函数

全局 `objects` 结构体持有所有屏幕所有 LVGL 对象的指针。

## 组件架构分层

```
┌─────────────────────────────────────────────────────┐
│                    主程序 (main/)                     │
├─────────────────────────────────────────────────────┤
│  UI 层          │ lvgl_user  lvgl_indev  ui          │
├─────────────────────────────────────────────────────┤
│  系统服务层      │ ble  power_mgmt  sleep             │
│                 │ nvs_storage  sys_init              │
├─────────────────────────────────────────────────────┤
│  硬件驱动层      │ st7305  aw96103  stcc4  imu        │
│                 │ pcf85263a  aw32001  battery        │
│                 │ max98357  sdspi                    │
├─────────────────────────────────────────────────────┤
│  硬件抽象层      │ pinmap  spi_shared_lock            │
└─────────────────────────────────────────────────────┘
```

## 传感器驱动

| 组件 | 芯片 | 总线 | 地址 | 主要功能 |
|------|------|------|------|----------|
| `aw96103` | AW96103 | I2C | 0x12 | 电容式触控，中断驱动，通过 `touch_int_evt_queue` 传递事件 |
| `stcc4` | STCC4+SHT40 | I2C | — | CO2、温度、湿度检测 |
| `imu` | ICM42670 | I2C | 0x68/0x69 | 六轴运动传感器，含翻转检测任务 |
| `pcf85263a` | PCF85263A | I2C | — | 超低功耗 RTC 实时时钟 |
| `aw32001` | AW32001 | I2C | — | 电池充电管理、电源键检测、shipping mode |
| `battery` | — | — | — | 在 AW32001 基础上进行电池电量估算 |

## 电源管理 (`components/power_management/`)

- **自动 light sleep**：可选的 ESP 动态调频（96→48 MHz）和空闲时自动 light sleep 以省电。配置存储在 NVS 中。
- **屏幕低功耗模式**：用户 2 秒无操作后，将 ST7305 切换到低功耗模式（降低对比度和电流）。触摸后恢复到高功耗模式。
- **Deep sleep**：主屏幕 5 分钟无操作后（可配置的自动休眠），进入 `esp_deep_sleep_start()`，唤醒源为 RTC 中断 + 触摸 GPIO。休眠前回调清理 BLE、IMU、屏幕等外设。
- **休眠时段**：可配置的时间窗口（默认 22:00–06:00）；时段判断使用 `power_management_sleep_period_remaining_ms`。
- **设置 API 唯一入口**：`power_management_load_settings` / `save_settings` 统一电源相关 NVS（含休眠时段）。UI / BLE / sleep **禁止**再复制 NVS 键名。详见 `docs/settings_api.md`。
- **自动 deep sleep 阻止计数**：`prevent/allow_auto_deepsleep` 使用原子计数，支持嵌套（如 MP3 播放）。

## 版本更新记录

### 功能扩展与稳定性优化 (2026-12-29)

- **游戏专区**：新增打砖块、Flappy Bird、记忆翻牌、单词四选一，33 ms tick，Flappy 1/64 px 定点物理。
- **背单词**：艾宾浩斯间隔复习（NVS 3 字节/词分块存储，兼容旧 2 字节迁移）。
- **双页二级菜单**：横向滚动 + 指示点，第 2 页与第 1 页统一 90×52 图标网格。
- **电子书阅读器**：TXT（UTF-8）分页、GB2312 16px 全集字库、NVS 记住上次书名与页码、进入直接续读。
- **界面按需创建**：`ui_nav` 管理屏幕生命周期，LVGL 池 96→80→56 KB；静态文案改 `lv_label_set_text_static`。
- **性能**：`-O2`、tick 10 ms / 刷新 20 ms、按键采样 10 ms、90° 刷屏快速路径。
- **稳定性**：LVGL 任务栈 8 KB、电源键任务静态栈、清屏 DMA 竞态修复、任务创建失败日志。
- **交互统一**：所有 APP 退出回二级菜单图标页；进入 APP 时保留二级菜单以保持焦点光标。
- 文档：`docs/memory_analysis.md`、`docs/settings_api.md` 已更新。

### 本地工程优化 (2026-08-04)

**重构**：
- **统一电源设置 API**：消除 `power_management` / UI / BLE / sleep 四处 NVS 键复制，整表读写走 `power_management_settings_t`
- **统一番茄钟时长 API**：`nvs_storage_get/set_pomodoro_duration`，UI 与 BLE 共用

**Bug / 安全修复**：
- **修复启动动画延时**：`main.c` 中 `pdTICKS_TO_MS` 误用改为 `pdMS_TO_TICKS`
- **deepsleep prevent 竞态**：改为 `atomic_int`
- **BLE JSON 写保护**：payload 上限 512 字节

**文档**：新增 `docs/settings_api.md`

### v1.0.2 (2026-06-09)

**Bug 修复**：
- **修复屏幕翻转崩溃**：`imu_flip_detection` 任务栈从 1024 增加到 4096 字节，防止栈溢出导致崩溃
- **修复无法关机问题**：`pwr_key_monitor` 任务栈从 512 增加到 4096 字节，解决任务栈过小导致的关机失败
- **增强电源键初始化错误处理**：在 `aw32001_power_key_init()` 中添加完整的错误检查和日志，防止初始化失败导致系统异常

**内存影响**：
- 常驻任务栈增加约 6.5 KB（从 11.5 KB 增加到 18.1 KB）
- 总体内存使用仍处于安全范围（常驻 ~110 KB，峰值 ~154 KB）

## BLE 服务 (`components/ble/`)

基于 NimBLE 的外设模式，使用自定义 128-bit UUID GATT 服务（基础 UUID: `...0000...FFF0`）。提供：
- RTC 时间同步（手机 APP 设置设备时钟）
- 电源设置读写：解析 JSON 后调用 `power_management_save_settings`（不直接写 NVS 键）
- 番茄钟时长读写：`nvs_storage_get/set_pomodoro_duration`
- 每日番茄钟记录 JSON 查询（`nvs_storage_get_records_json`）
- JSON 写特征值有 512 字节上限
- 数据同步页面有 BLE 开关切换按钮

## NVS 存储 (`components/nvs_storage/`)

命名空间与职责：
- `pomodoro`：每日统计 JSON（`daily_records`）+ 番茄钟时长（`focus_min` / `rest_min`）
- `vocab`：词汇学习进度分块 blob
- `ebook`：电子书阅读进度 `progress`（68 字节 blob：书名 64 B + 页码 4 B）
- `power_mgr`：**不在本组件内**；由 `power_management` 独占读写

对外 API 约定：日统计累加 / 词汇进度 / 番茄时长均经 `nvs_storage_*`；电源配置经 `power_management_*`。详见 `docs/settings_api.md`。

## 音频播放 (`components/max98357/`)

I2S 音频输出至 MAX98357 功放。MP3 文件存储在 SD 卡（SPI）上。MP3 播放任务支持后台运行（离开 MP3 页面后继续播放）。音频分区（256KB SPIFFS）存放 WAV 提示音。

## SD 卡 (`components/sdspi/`)

SPI 模式 SD 卡，文件系统 FATFS。收集 WAV 文件用于播放。配置了中文编码（936）和长文件名支持。

## 引脚映射 (`components/pinmap/pinmap.h`)

单一头文件，定义所有 GPIO 引脚分配：SPI 总线（LCD + SD）、I2C 传感器、触摸中断、IMU 中断、I2S 音频、电源键、电池充电状态。

## 提交规范

使用 [Conventional Commits](https://www.conventionalcommits.org/) 规范：`feat`、`fix`、`docs`、`style`、`refactor`、`test`、`chore`，可附带可选的 `(<scope>)`。
