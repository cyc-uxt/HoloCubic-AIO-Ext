#!/usr/bin/env python3
"""打包"最小示例":只含 DeepSeek + SysInfo 两个 APP 目录,解压后直接拖进 src/app/。

用法:
    python tools/make_minimal_pkg.py

产物:
    integration/holocubic-minimal-ext.zip
        deepseek/      DeepSeek APP(含中文字体子集)
        sysinfo/       SysInfo APP(内存/温度)
        README.md      三步接入说明
"""
from __future__ import annotations

import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "integration" / "holocubic-minimal-ext.zip"

APPS = {
    "deepseek": ROOT / "src/app/deepseek",
    "sysinfo": ROOT / "src/app/sysinfo",
}

README = """# 最小示例:DeepSeek + SysInfo(不含 OTA)

解压后得到 `deepseek/`、`sysinfo/` 两个目录。

## 三步接入

1. 把 `deepseek/` 和 `sysinfo/` 两个目录整个复制到你的工程:
   `HoloCubic_AIO/src/app/` 下(与 weather、settings 等目录同级)。

2. 打开 `src/app/app_conf.h`,在文件末尾 `#endif` 之前加入:

```c
#define APP_DEEPSEEK_USE 1
#if APP_DEEPSEEK_USE
#include "app/deepseek/deepseek.h"
#endif

#define APP_SYSINFO_USE 1
#if APP_SYSINFO_USE
#include "app/sysinfo/sysinfo.h"
#endif
```

3. 打开 `src/HoloCubic_AIO.cpp`,在其它 `app_install(...)` 附近加入:

```c
#if APP_DEEPSEEK_USE
    app_controller->app_install(&deepseek_app);
#endif
#if APP_SYSINFO_USE
    app_controller->app_install(&sysinfo_app);
#endif
```

然后编译 + USB 烧录(分区表不用改):

```bash
python -m platformio run -e esp32-s3-devkitc-1
python -m platformio run -e esp32-s3-devkitc-1 -t upload --upload-port COM3
```

## DeepSeek 的数据

设备不联网查 DeepSeek,数字由电脑上的桥推送:

```bash
python tools/deepseek_bridge.py --device http://<设备IP>:8082 --interval 10
```

需要电脑装 DSH + dsh-cost-meter 插件;没有也只会显示"无数据",SysInfo 照常工作。

## 想加 WiFi OTA?

OTA 需要双槽分区表(每槽 3.13MB)且固件必须 ≤3.1MB,
本包不含 OTA 代码。看图完整版:
https://github.com/cyc-uxt/HoloCubic-AIO-Ext 的 `integration/README.md`(路径 B)。
"""


def main() -> int:
    if not all(p.exists() for p in APPS.values()):
        print("app 目录缺失, 请先确认工程完整")
        return 1

    OUT.parent.mkdir(parents=True, exist_ok=True)
    count = 0
    with zipfile.ZipFile(OUT, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for name, path in APPS.items():
            for f in sorted(path.rglob("*")):
                if not f.is_file():
                    continue
                if ".bak-" in f.name or f.name.endswith(".pyc"):
                    continue
                zf.write(f, f"{name}/{f.relative_to(path)}")
                count += 1
        zf.writestr("README.md", README)

    size = OUT.stat().st_size
    print(f"packed {count} files -> {OUT.relative_to(ROOT)} ({size/1024:.0f} KB)")
    with zipfile.ZipFile(OUT) as zf:
        for info in zf.infolist():
            print(f"  {info.file_size:8d} -> {info.filename}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
