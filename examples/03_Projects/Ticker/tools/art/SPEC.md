# JogDeck Ticker · Direction B: Terminal Grid. Spec

## Colours (RGB565-quantized)

- BG 背景: `#000808`
- RULE 分隔线/网格: `#182831`
- TEXT 价格: `#EFF3FF`
- MUTE 休市/过期价格: `#94A2AD`
- DIM 次要文字: `#5A6D7B`
- AMBER 代号/警示: `#FF9E18`
- CYAN 走势/时间/选中: `#5ACBFF`
- UP 涨（默认）: `#00D36B`
- DOWN 跌（默认）: `#FF3C39`
- INK 色块上的深色字: `#001008`
- UPBG 大涨底色: `#002C18`
- DNBG 大跌底色: `#291010`
- FLASH UP 4 帧: `#00D36B → #008242 → #004521 → #000808`
- FLASH DOWN 4 帧: `#FF3C39 → #9C2421 → #4A1810 → #000808`

## Elements

| 画面 | 元素 | x | y | 宽 | 高 | 颜色 | 字体 | 备注 |
|---|---|---|---|---|---|---|---|---|
| 通用 | 画布 | 0 | 0 | 284 | 76 | #000808 | — | 安全边距 4px；所有颜色已量化为 RGB565 可精确显示的值 |
| 通用 | 字体 | — | — | — | — | — | JetBrains Mono 500 / 800（OFL） | 只用 12 / 24 / 26 / 28 px 四档；数字等宽 |
| 跑马灯 | 标的格 | 滚动 | 0 | 16+max(价格字数×14.6, (代号+1+涨跌幅字数)×7.2)；大涨跌再+8 | 76 | #000808 | — | 右边 2px RULE 分隔 |
| 跑马灯 | 代号 | 格+8 | 5 | 自适应 | 12 | #FF9E18 | JetBrains Mono 800 12px | 最多 6 字符 |
| 跑马灯 | 涨跌幅 | 右对齐到格宽−10 | 5 | 自适应 | 12 | UP / DOWN | JetBrains Mono 800 12px | 休市显示 CLOSED，DIM 色 |
| 跑马灯 | 价格 | 格+8 | 20 | 自适应 | 28 | TEXT | JetBrains Mono 800 26px，行高 28，字距 −1 | 最多 7 字符：≥10000 取整，≥1000 一位小数，≥10 两位，≥1 三位，否则五位 |
| 跑马灯 | 涨跌色条 | 格+8 | 60 | 格宽−18 | 4 | UP / DOWN | — | 休市 DIM |
| 跑马灯 | 大涨跌：底色 + 顶线 + 色块 | 格 | 0 | 格宽−2 | 76 / 顶线 2 | UPBG / DNBG；顶线 UP / DOWN | 涨跌幅色块 h14，字 INK | |涨跌幅| ≥ 5%（阈值在手机端设置） |
| 跑马灯 | 右侧栏 | 262 | 0 | 22 | 76 | #000808 | — | 左边 1px RULE；栏内不滚动 |
| 跑马灯 | Wi-Fi 图标 | 267 | 4 | 12 | 10 | #5A6D7B | — | 断网时换 wifi_off（红色斜线） |
| 跑马灯 | 时间（竖排） | 267 | 22 | 12 | 36 | #5ACBFF | JetBrains Mono 800 12px | 竖排 HH:MM |
| 跑马灯 | 电量 | 266 | 64 | 14 | 8 | #5A6D7B | — | 4 档帧条；0 格时为红色 |
| 详情 | 左栏 | 0 | 0 | 132 | 76 | #000808 | — | 右边 1px RULE；大涨跌时底色 UPBG/DNBG + 2px 顶线 |
| 详情 | 代号 | 6 | 5 | 自适应 | 12 | #FF9E18 | JetBrains Mono 800 12px |  |
| 详情 | 标签 | 代号后+6 | 4 | 自适应 | 14 | DIM 文字 / AMBER 色块 | 12px | 24H · 1W · 1M；CLOSED；BIG MOVE；STALE hh:mm |
| 详情 | 价格 | 6 | 22 | ≤120 | 32 | TEXT | JetBrains Mono 800 28px，行高 32，字距 −1 | 7 字符时宽约 118px |
| 详情 | 涨跌幅色块 | 6 | 58 | 自适应 | 14 | UP / DOWN 底，INK 字 | JetBrains Mono 800 12px | 含 8×6 三角 |
| 详情 | 涨跌额 | 色块后+5 | 59 | 自适应 | 12 | #94A2AD | JetBrains Mono 500 12px | 小数位跟价格一致；休市时显示下次开盘时间 |
| 详情 | 走势网格 | 132 | 0 | 130 | 76 | #182831 | — | 每 19px 一条 1px 横线 |
| 详情 | 走势线 | 136 | 16 | 120 | 44 | #5ACBFF | 2px 折线 | 48 点；末端 4×4 TEXT 色方点；休市为 DIM 虚线 3/2 |
| 详情 | 最高 / 最低 | 136 | 3 / 63 | 自适应 | 12 | #5A6D7B | JetBrains Mono 500 12px | H xxx / L xxx |
| 详情 | D / W / M 范围栏 | 263 | 1 + 25×n | 21 | 24 | 选中：CYAN 底、BG 字；未选：DIM 字 | JetBrains Mono 800 12px | 贴着拨轮 |
| 失败 | STALE 块 | 0 | 0 | 92 | 76 | #FF9E18 | 24px / 12px，INK | 后面的价格用 MUTE；Wi-Fi 图标变为断开 |
| 更新中 | 扫描线 | 0 | 0 | 262 | 2 | 底 RULE，40px CYAN 段 | — | 右上角换成旋转方块 |
| 设置 | 二维码区 | 1 | 1 | 74 | 74 | #FFFFFF | — | QR v1 ECC-L，21 模块 × 3px，偏移 6px；内容在设备上生成 |
| 设置 | 琥珀竖线 | 81 | 4 | 2 | 68 | #FF9E18 | — |  |
| 设置 | 标题 | 90 | 12 | ≈173 | 26 | #EFF3FF | JetBrains Mono 800 24px | SET UP WI-FI |
| 设置 | 说明两行 | 90 | 46 / 60 | ≤190 | 12 | DIM / CYAN | JetBrains Mono 500 / 800 12px | Scan, or join / JOGDECK-xxxx |

## Motion

| 动画 | 时长 | 缓动 | 区域 |
|---|---|---|---|
| 跑马灯滚动 | 每帧 2px，20 帧/秒 = 40px/s | 线性，循环 | 左侧 262×76（只重画这一条，右侧栏不动） |
| 价格跳动闪光 | 4 种颜色 × 每色 100ms = 400ms | 逐级变暗（FLASH 表）；第 1 帧价格字为 INK | 价格框 124×32，约 30 帧/秒 |
| 涨跌色切换提示 | 显示 1.5 秒后消失 | 直接切入 / 直接切出 | x140–261，122×76 |
| 更新扫描线 | 从 0 移到 222 用 1200ms | 线性 | 262×2 |
| 更新旋转方块 | 4 帧 × 120ms | 逐帧 | 12×12，见 spinner_strip |
| 切换标的 / 范围 | 直接切换，不做滑动 | — | 整屏 1 帧 / 走势区 130×76 |
| 大涨跌提示音（可选） | 两声，每声 80ms，间隔 60ms | 涨：1200→1600Hz；跌：1600→1200Hz | — |

## Asset files

- screens/*.png — every state, 284×76, 1×
- bg/*.png — static backgrounds 284×76
- icons_transparent/*.png — transparent; strips are horizontal: battery 14×8 ×4 frames (0–3 bars, static), spinner 12×12 ×4 frames @120ms
- qr/qr_placeholder_74x74.png — sample only; generate the real code on device
- Font: JetBrains Mono 500/800 (SIL OFL), render to bitmap at 12/24/26/28 px