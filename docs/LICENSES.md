# 第三方组件许可声明

Crescendo 本体以 GNU General Public License 第 2 版发布，全文见仓库根目录 `LICENSE`。下列组件的版权与许可归各自原作者所有，本项目对其中部分文件做过适配性修改，修改处已注明。

| 组件 | 位置 | 许可 | 版权 |
| --- | --- | --- | --- |
| libmad 0.15.1b | `third_party/libmad/` | GPL-2.0 | Copyright (C) 2000-2004 Underbit Technologies, Inc. |
| speexdsp resampler | `third_party/speexdsp/` | BSD-3-Clause | Xiph.Org Foundation / Jean-Marc Valin |
| dr_flac | `third_party/dr_flac/` | MIT-0 / Public Domain | David Reid |
| Qt 4.7.3 (Symbian^1) / 4.8.7 (Desktop) | 运行时依赖，不随源码分发 | LGPL-2.1 | Copyright (C) Nokia Corporation |
| AutoEq 示例校准曲线 | `tools/calib_convert/samples/` | MIT | Copyright (c) 2018-2024 Jaakko Pasanen |

## 修改说明

- **libmad**：`mad.h` 与 `config.h` 中的 `FPM_64BIT` / `OPT_ACCURACY` 宏已用 `#if !defined(FPM_ARM)` 包裹，Symbian 构建改走 ARM32 定点乘法（`smull` / `smlal`），桌面构建保留 64 位路径。
- **speexdsp**：以 `FIXED_POINT` + `OUTSIDE_SPEEX` 配置编译，未启用 `RESAMPLE_FULL_SINC_TABLE` 以控制 RAM 占用。
- **RemCon 导入库**：`third_party/symbian_import_libs/` 下的两枚 `.dso` 由 Nokia Belle SDK 提取，用于链接 5800 XM 固件内建的 RemCon 接口，详见 `docs/TRADEOFFS.md`。

上述第三方代码均按各自许可原样分发，其许可全文分别见 `third_party/libmad/COPYING` 与 `third_party/speexdsp/COPYING`。
