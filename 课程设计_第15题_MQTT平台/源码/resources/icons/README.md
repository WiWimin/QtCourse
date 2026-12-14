# Lucide 图标资源

本目录的 SVG 来自 [Lucide](https://lucide.dev)（npm 包 `lucide-static`），许可协议 **ISC**，可免费用于商业项目，保留版权声明即可。

- 统一风格：24×24 视图框、`stroke-width="2"`、圆角端点，线条式单色图标；
- 下载脚本：`D:\qtwork\fetch_icons.ps1`，会把 SVG 里的 `stroke="currentColor"` 替换成具体色值，一次生成五套变体：

| 目录 | 色值 | 用途 |
|---|---|---|
| `gray/` | `#5b6270` | 常态按钮、未选中导航项、info 级事件 |
| `blue/` | `#2f6fed` | 主色强调（页面标题、选中导航项、统计卡） |
| `white/` | `#ffffff` | 蓝底主按钮上的图标 |
| `amber/` | `#c17a00` | warn 级告警（超标、延迟） |
| `red/` | `#c0392b` | error 级告警、非法报文 |

Qt 5.12 的 `QIcon` 不支持运行时染色，所以按颜色预生成五套；接入统一走 `src/ui/icons.h`：

```cpp
btn->setIcon(Icons::white(QStringLiteral("send")));     // 蓝底按钮
btn->setIcon(Icons::gray(QStringLiteral("trash-2")));   // 次要按钮
label->setPixmap(Icons::blue(QStringLiteral("cpu")).pixmap(18, 18));
item->setIcon(Icons::forLevel(QStringLiteral("bell-ring"), level));  // 按 info/warn/error 取色
```

SVG 依赖 Qt 的 `qsvgicon` 插件（`plugins/iconengines/qsvgicon.dll`），打包发布时用 `windeployqt` 会自动带上。

## 已收录图标

`layout-dashboard` `cpu` `messages-square` `terminal` `bell-ring` `wifi`
`plus` `pencil` `trash-2` `send` `rotate-ccw` `check-check` `circle-slash`
`list` `plug-zap` `radio-tower` `info`

共 17 个 × 5 色 = 85 个 SVG，`mqtt_monitor.qrc` 以 `/icons/<color>/<name>.svg` 别名打包。
