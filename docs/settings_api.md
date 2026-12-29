# 设置存储 API 说明

> 文档日期：2026-08-04  
> 相关重构：统一电源 / 番茄钟配置读写，消除 NVS 键多处复制

## 1. 背景

重构前，同一组 NVS 键在多个模块各自 `#define` 并直接 `nvs_open`：

- `power_management.c`
- `power_setting_screen_calls.c`
- `sleep.c`
- `ble.c`
- `pomodoro_screen_calls.c`（番茄钟时长）

键名或默认值一旦改动，容易漏改导致 UI / BLE / 休眠行为不一致。

重构后约定：

| 配置类型 | 唯一真相源 | 消费者 |
|----------|------------|--------|
| 电源设置（含休眠时段） | `components/power_management/` | UI 电源页、BLE、sleep |
| 番茄钟时长 | `components/nvs_storage/` | UI 番茄钟页、BLE |
| 每日番茄统计 / 词汇进度 / 电子书进度 | `components/nvs_storage/` | UI（含电子书阅读器）、BLE、sleep |

**UI / BLE / sleep 不得再直接读写上述 NVS 键字符串。**

---

## 2. 电源设置（`power_management`）

### 2.1 数据结构

```c
typedef struct {
    bool auto_lightsleep;      /* 自动 light sleep */
    bool auto_sleep;           /* 空闲自动 deep sleep */
    uint8_t charge_threshold;  /* 充电截止阈值 0–100 */
    uint8_t sleep_start_hour;
    uint8_t sleep_start_minute;
    uint8_t sleep_end_hour;
    uint8_t sleep_end_minute;
} power_management_settings_t;

typedef struct {
    uint8_t start_hour;
    uint8_t start_minute;
    uint8_t end_hour;
    uint8_t end_minute;
} power_management_sleep_period_t;
```

### 2.2 公共 API

| API | 作用 |
|-----|------|
| `power_management_get_default_settings` | 填充编译期默认值 |
| `power_management_load_settings` | 从 NVS 加载整表（缺键用默认） |
| `power_management_save_settings` | 整表落盘 + 应用运行时副作用（light sleep 等） |
| `power_management_load_sleep_period` | 仅加载休眠时段 |
| `power_management_sleep_period_remaining_ms` | 纯函数：当前是否在休眠窗内及剩余 ms |
| `power_management_set_auto_lightsleep` 等 | 单字段更新（写单键 + 更新运行时） |
| `power_management_prevent/allow_auto_deepsleep` | 引用计数阻止自动 deep sleep（`atomic_int`） |

### 2.3 NVS 键（仅允许在 `power_management.c` 定义）

命名空间：`power_mgr`

| 键 | 类型 | 默认 |
|----|------|------|
| `pm_auto_lpm` | u8 bool | `false` |
| `pm_auto_sleep` | u8 bool | `false` |
| `pm_chg_thr` | u8 | `90` |
| `pm_sleep_sh` | u8 | `22` |
| `pm_sleep_sm` | u8 | `0` |
| `pm_sleep_eh` | u8 | `6` |
| `pm_sleep_em` | u8 | `0` |

头文件中的默认宏：`POWER_MGMT_DEFAULT_*`。

### 2.4 休眠时段语义

- `start == end`：视为**禁用**休眠时段。
- `start < end`：同日窗口（如 06:00–22:00）。
- `start > end`：跨日窗口（如 22:00–06:00）。
- RTC 快速唤醒路径在窗内时：落盘日记录 → 关屏 → `enter_deepsleep_until_rtc_time(end)`。

`power_management_sleep_period_remaining_ms` 为无 I/O 纯逻辑，适合 host 单测。

### 2.5 调用方约定

| 模块 | 推荐用法 |
|------|----------|
| 电源设置 UI | load 填充控件；unload 组结构体后 `save_settings` **一次** |
| BLE 写特征值 | 解析 JSON → `save_settings` → 通知 UI 回调 |
| BLE 读特征值 | `load_settings` → 拼 JSON |
| sleep | `load_sleep_period` + `sleep_period_remaining_ms` |

---

## 3. 番茄钟时长（`nvs_storage`）

### 3.1 数据结构与 API

```c
typedef struct {
    uint8_t focus_min;
    uint8_t rest_min;
} nvs_storage_pomodoro_duration_t;

esp_err_t nvs_storage_get_pomodoro_duration(nvs_storage_pomodoro_duration_t *out);
esp_err_t nvs_storage_set_pomodoro_duration(const nvs_storage_pomodoro_duration_t *duration);
```

默认：`NVS_STORAGE_DEFAULT_FOCUS_MIN = 25`，`NVS_STORAGE_DEFAULT_REST_MIN = 5`。  
读取时 `0` 或键缺失会回退到默认。

### 3.2 NVS 键（仅允许在 `nvs_storage.c` 定义）

命名空间：`pomodoro`（与每日记录同一 namespace，不同 key）

| 键 | 类型 | 默认 |
|----|------|------|
| `focus_min` | u8 | 25 |
| `rest_min` | u8 | 5 |

同 namespace 另有：`daily_records`（JSON 日统计）。词汇进度使用独立命名空间 `vocab`。

### 3.3 电子书阅读进度（`nvs_storage`）

命名空间：`ebook`，键：`progress`

```c
#define NVS_STORAGE_EBOOK_NAME_LEN 64

typedef struct __attribute__((packed)) {
    char book[NVS_STORAGE_EBOOK_NAME_LEN]; /* 上次阅读的文件名（含扩展名） */
    uint32_t page;                          /* 上次阅读的页码（0 起） */
} nvs_storage_ebook_progress_t;

esp_err_t nvs_storage_load_ebook_progress(nvs_storage_ebook_progress_t *progress);
esp_err_t nvs_storage_save_ebook_progress(const nvs_storage_ebook_progress_t *progress);
```

- blob 固定 68 字节；无记录时返回 `ESP_ERR_NVS_NOT_FOUND`。
- 由 `ebook_reader.c` 在打开/翻页/返回书单/退出时调用，仅在 `nvs_storage.c` 内定义键名。

---

## 4. 其它相关修复（同次改动）

| 项 | 说明 |
|----|------|
| `main.c` 启动动画延时 | `pdTICKS_TO_MS` 误用改为 `pdMS_TO_TICKS(1000)` |
| deepsleep prevent 计数 | `atomic_int`，避免多任务竞态 |
| BLE JSON 写 | `BLE_JSON_WRITE_MAX_LEN`（512）上限，防止异常大包 |

---

## 5. 兼容性

- NVS **键名、命名空间、默认值均未变更**。
- 已烧录设备上的既有配置可无感继续使用。
- BLE JSON 字段名与协议未变（`low_power` / `auto_sleep` / `charge_thresh` / `start_time` / `stop_time` / `focus_min` / `rest_min`）。

---

## 6. 扩展指南

新增电源相关配置时：

1. 仅在 `power_management.c` 增加 NVS 键宏。  
2. 扩展 `power_management_settings_t` 与 load/save。  
3. UI / BLE 只通过结构体与 API 访问。  
4. 更新本文档与 `CLAUDE.md` 对应章节。

新增番茄钟相关配置时：走 `nvs_storage` API，勿在 UI/BLE 内直接 `nvs_set_u8`。
