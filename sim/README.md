# LVGL PC Simulator

把 LVGL v8.3.11 编译到 Windows PC，用 128×128 窗口模拟目标 1.44 寸 ST7735 TFT（4 倍放大显示）。
使用 Win32 GDI 做显示后端，不依赖 SDL2；鼠标左键已接入 LVGL 指针输入，后续可以直接加按钮/滑块调试。

## 目录

```
CMakeLists.txt          顶层 CMake
sim/
  CMakeLists.txt        获取/编译 LVGL，生成 lvgl_sim.exe
  lv_conf.h             PC 端 LVGL 配置（16 位色、128KB 内存池）
  src/
    main.c              128x128 八行界面示例 + 主循环
    win32_backend.c/.h  Win32 窗口、RGB565 -> RGB888 刷屏、鼠标输入、BMP 截图
```

## 构建（MinGW + Ninja）

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DLVGL_DIR=C:/learnlib/ZK_Lib/LVGL_H7/LVGL
cmake --build build
```

`LVGL_DIR` 指向本地已有的 LVGL v8.3.x 源码目录（含 `lvgl.h` 和 `src/`），离线可用。
不传 `-DLVGL_DIR` 时 CMake 会用 FetchContent 从 GitHub 拉取 `v8.3.11`。
如果本机 git 配置了 GitHub 代理导致失败，直接使用 `LVGL_DIR` 即可。

也可以使用 MinGW Makefiles：

```bash
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DLVGL_DIR=...
cmake --build build
```

## 运行

```bash
./build/sim/lvgl_sim.exe
```

- 窗口显示 128×128 界面（4 倍放大到 512×512），左上角标题栏显示；按 `ESC` 或关闭窗口退出。
- 界面里第二行人数和时间每秒自动变化，用于确认 LVGL 定时器/重绘正常。

无窗口渲染并导出截图（用于自动化检查）：

```bash
./build/sim/lvgl_sim.exe --screenshot preview.bmp
./build/sim/lvgl_sim.exe --headless
```

## 与嵌入式工程对齐

- 逻辑分辨率固定 `128 × 128`，RGB565（`LV_COLOR_DEPTH 16`），与 ST7735R 驱动一致；
- PC 端为了显示做了 RGB565→RGB888 转换，不涉及 `LV_COLOR_16_SWAP`；上板后按实际屏幕字节序再配置；
- 当前示例只用 Montserrat ASCII 字体；中文前缀需要后续用 LVGL 字体转换工具生成 16px 子集字库。
