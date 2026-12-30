# 变更说明（2026-12-30）：迷宫小游戏重做 + 开机卡死修复

本次共涉及 7 个文件改动，分为三块内容：迷宫小游戏（第一人称迷宫）全面重做、开机卡启动页/白屏 bug 修复、工程依赖补充。

---

## 一、迷宫小游戏重做（`components/ui/apps/games/game_maze.c`）

将原来的 90° 离散走廊视角重写为**实时光线投射（raycaster）**渲染，并重做了交互、材质和小地图。

### 1. 渲染

- **DDA 光线投射**：相机平面法投影（无鱼眼），水平 FOV 约 70°，192 条射线 × 每列 2px，任意角度连续渲染。
- **程序化墙面材质**：
  - 砖墙：灰缝 + 每块砖随机明暗 + 压边；
  - 出口栅栏门：门框 + 横梁 + 竖栏杆，距离雾衰减减半，远处仍可辨认。
- **空间辨识度**：侧面明暗（南北向墙面 ×165/256 变暗）、距离雾、4×4 Bayer 有序抖动在 1bpp 屏上模拟灰度；天/地渐变视平线最暗、越近越亮。
- **边缘描边**：
  - 垂直几何边：相邻射线命中面（朝向 / 墙面类型 / 平面坐标）任一不同时画 2px 黑竖线，连续墙面不误描；
  - 水平轮廓：墙顶/墙底与天地交界处 1px 黑线（贴视区边界侧不描）。
- **渲染管线**：自绘 384×168 1bpp 全屏静态帧缓冲（8KB），注册自定义 `lv_image_decoder` 零拷贝返回该缓冲，走 LVGL I1 位拷贝快路径（避免默认解码器把 I1 展开成 258KB ARGB8888 导致内存不足）。
- **极性修正**：统一 I1 帧缓冲"置 1 = 白、清 0 = 黑"，修正 `mz_fb_px` / `mz_fb_fill` / 背景生成三处画黑操作。

### 2. 交互与动画

- **转向**：左右键每次 30°，恒定角速度 + 缓出动画（约 150ms/次）；按住连发等于连续旋转。
- **前进**：中键平滑滑动动画（smoothstep，190ms）；转向/移动中按下会自动排队衔接。
- **撞墙反馈**：探出-弹回动画（探出深度 0.10 格）；修复撞墙后位置漂移穿墙 bug（撞墙动画结束必须回到起点而非探出最远点）。

### 3. 小地图

- 尺寸放大到 4px/格（64×64，右上角），箭头杆 k=3..7；
- 出口标记改为**闪烁脉冲**（空心 6×6 大方框 ↔ 实心 4×4 块交替，400ms 相位；空闲时定时器持续重绘保持闪烁）；
- 玩家标记为 5×5 小圆形 ⊙（白底 + 黑圆环 + 中心黑点），朝向为 XOR 箭头（黑底白箭/白底黑箭自动反色），随转向实时旋转。

### 4. 保留不变

- 迷宫生成算法（递归回溯 DFS 生成完美迷宫 + BFS 最远点选出口）、`game_zone` 框架接口与调用方式、`game_zone.c/h` 零改动。

---

## 二、开机卡启动页 / 白屏修复

### 现象

偶发（依赖指令时序）开机卡在启动页或白屏，无 panic、无重启，串口日志停在不同位置；改几行无关代码或重建都可能"时好时坏"。

### 根因 1：面板 SPI 并发访问（直接原因）

`main.c` 的 `esp_lcd_panel_disp_on_off` / `st7305_set_power_mode` 与 `power_management.c` 的 `set_screen_power_mode` 直接访问面板 SPI，**未持有 `spi_shared_lock`**；同一时刻 LVGL 任务正在 flush 切屏动画帧（持有该锁执行 `draw_bitmap`）。两个任务并发访问同一个 SPI 设备驱动导致偶发挂死（日志常停在 `AW32001 Power key interrupt initialized` 之后，即挂在 `disp_on_off` 调用上）。

**修复**：
- `main.c`：新增 `main_panel_set_power_mode()` / `main_panel_disp_on_off()` 包装函数，统一在 `spi_shared_lock` 保护下调用面板接口；
- `power_management/power_management.c`：`set_screen_power_mode()` 同样加 `spi_shared_lock_take/give`；
- `power_management/CMakeLists.txt`：REQUIRES 增加 `spi_shared_lock`。

### 根因 2：`vTaskDelete` 强杀运行中的任务（隐患）

- `stcc4.c` 的 `stcc4_stop_measurement_task()` 直接 `vTaskDelete` 测量任务。该任务所有 I2C 调用超时为 -1（永久等待），若被杀在 `i2c_master_transmit/receive` 传输中途会永久泄漏 I2C 总线锁，后续 RTC 等所有 I2C 访问永久阻塞（在 LVGL 锁内读 RTC 即导致 LVGL 卡死）；
- `main_screen_calls.c` 的 `main_screen_stop_update_task()` 同样直接 `vTaskDelete` 更新任务，若杀在 `update_main_screen_labels()` 持有 `lvgl_api_lock` 期间会永久泄漏 LVGL 锁。

**修复**：
- `stcc4.c`：测量任务改为**常驻**，停止仅置 `s_stcc4_suspended` 挂起标志，不再删任务、不删队列；`stcc4_start_measurement_task()` 开头清挂起标志；
- `main_screen_calls.c`：主屏更新任务改为**常驻** + `s_update_task_paused` 挂起标志，`stop` 只置标志并停删定时器，不再 `vTaskDelete`；`start` 支持重复调用（任务已存在时跳过创建、重建定时器并唤醒）；
- `main_screen_start_update_task()` / `main_screen_start_sensor_refresh()` 中改为**无条件调用** `stcc4_start_measurement_task()`，确保挂起标志被清除、测量恢复。

### 验证

修复后连续 3 次复位启动，串口日志三项检查全部通过：
- `main_task: Returned from app_main()` 正常输出；
- `Main screen update task started` 出现 2 次（初始加载 + 切回主屏）；
- `STCC4: Measurement taken` 正常输出（传感器数据恢复刷新）。

---

## 三、改动文件清单

| 文件 | 改动 |
|---|---|
| `components/ui/apps/games/game_maze.c` | 迷宫小游戏重做（光线投射渲染、动画、材质、描边、小地图） |
| `main/main.c` | 面板 SPI 调用加 `spi_shared_lock` 包装 |
| `components/power_management/power_management.c` | `set_screen_power_mode` 加 `spi_shared_lock` 保护 |
| `components/power_management/CMakeLists.txt` | 增加 `spi_shared_lock` 组件依赖 |
| `components/stcc4/stcc4.c` | 测量任务常驻化 + 挂起标志，停止不再 `vTaskDelete` |
| `components/ui/shell/main_screen_calls.c` | 更新任务常驻化 + 挂起标志，无条件恢复 STCC4 测量 |
| `docs/change_summary_2026-12-30.md` | 本变更说明 |
