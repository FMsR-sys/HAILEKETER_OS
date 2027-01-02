# HAILEKETER OS — 32 位 x86 裸机内核

从零手写的 x86 裸机内核，目前处在 **VBE 图形显示 + 字符渲染 + 脏矩形 + 开机自检/控制台界面** 阶段。

## 当前状态

| 模块 | 状态 | 说明 |
|---|---|---|
| 引导（boot1 / boot2） | ✅ | CHS 读盘，VBE 设模式，进保护模式 |
| 显存初始化 | ✅ | 只用 32bpp，参数从 BIOS 实测读取 |
| 图元绘制 | ✅ | `pixel` / `hline` / `vline` / `rect_fill` / `rect` / `clear` |
| 双缓冲 | ✅ | 后台缓冲 `0x700000`（7~10MB），`flush()` 只刷脏区 |
| 拷贝 | ✅ | SSE2 `movntdq` + AVX `vmovntdq`（`cp_dispatch` 自动选） |
| 中断 | ✅ | IDT + PIC + ISR 分发 + PIT 60Hz + 垂直同步 |
| 字符渲染 | ✅ | 8×16 点阵，`vbe::draw::text::__char__` / `__string__` / `__clear__` / `__flush__` |
| 脏矩形 | ✅ | `dirty::mark/mark_all`；`flush` 按脏区 `each` 刷；局部变化 60Hz 零丢帧 |
| 开机自检 | ✅ | 6 项真检查（保护模式 / vbe / idt / avx / pic / pit） |
| 控制台界面 | ✅ | 状态栏 + 自检列表 + 分隔线 + 输入提示（暂无键盘） |
| 键盘 | ❌ | 待做（计划 USB 键盘） |

## 目录结构

```
.
├── bootloader/
│   ├── boot1.asm                   # MBR，读 boot2 后跳转
│   └── boot2.asm                   # 设 VBE 模式、读内核、进保护模式
├── kernel/
│   ├── linker.ld                   # 内核链接脚本，起始 0x20000，.text.entry 排最前
│   ├── kernel.cpp                  # kernel_main（.text.entry 段）+ 开机自检/控制台
│   ├── vbe.hpp / vbe.cpp           # 显示层：颜色、双缓冲、图元、字符、AVX 查询
│   ├── font.hpp                    # 8×16 点阵字模（95 个字符）
│   ├── dirty.hpp / dirty.cpp       # 脏矩形（mark / mark_all / each / clear）
│   ├── io.hpp / io.cpp             # 端口读写
│   ├── pic.hpp / pic.cpp           # 8259A 重映射、mask、EOI
│   ├── pit.hpp / pit.cpp           # PIT 通道 0 设频率 + tick 计数
│   ├── idt.hpp / idt.cpp           # IDT
│   └── isr.asm / isr.hpp / isr.cpp # 中断桩 + 分发
└── build.sh                        # 构建脚本
```

## 关键约定

这三处地址是**一体**的，改一处必须三处一起改：

| 位置 | 值 |
|---|---|
| `kernel/linker.ld` | `. = 0x20000` |
| `boot2.asm` 读盘目标 | `0x2000:0x0000` = `0x20000` |
| `boot2.asm` 跳转 | `jmp 0x08:0x20000` |

**`kernel_main` 被强制放进 `.text.entry` 段**（`__attribute__((section(".text.entry")))` + `linker.ld` 里 `*(.text.entry)` 排最前），防止 `-O3` 重排把这个入口挤到后面（见坑 #5）。

其他地址约定：

| 用途 | 地址 |
|---|---|
| VBE 参数传递区 | `0x8000` LFB / `0x8004` pitch / `0x8008` 宽 / `0x800C` 高 |
| 后台缓冲 | `0x700000` ~ `0xA00000`（3MB，其它东西别占） |
| 内核栈 | `esp = 0x90000` |

内存规划（远期）：

| 范围 | 用途 |
|---|---|
| 0 ~ 10MB | 内核 |
| 10 ~ 20MB | 将来给 Ring3 专用核 |
| 20 ~ 40MB | 堆 |
| 40MB+ | Ring3 用户空间（需要 `-m 64M` 以上） |

## 构建

依赖：

- `i686-elf-g++` / `i686-elf-ld` / `i686-elf-objcopy`（i686-elf 交叉工具链）
- `nasm`
- `qemu-system-i386`
- bash（MSYS / Git Bash / WSL 均可）

```bash
./build.sh
```

脚本会编译内核、汇编引导扇区、拼出 `os.img`，然后直接在 QEMU 里运行。
QEMU 参数带 `-accel tcg,thread=multi -cpu max`。

## 已经踩过的坑（改代码前先看）

这些是实际调试中验证过的，不是理论：

1. **本机 SeaBIOS 的软盘不支持 EDD** —— `int 13h AH=41h` 实测返回 CF=1，`AH=42h` 的 LBA 读必然失败，必须用 **CHS（`AH=02h`）**。
2. **DAP 的段:偏移要自己算准** —— `0xFFFF:0x8810` 实际是 `0x108800`，不是 `0x100000`。
3. **模式号要用 32bpp** —— `0x4144`（1024×768×32 + LFB）。24bpp 下按 `uint32_t` 写会红绿蓝错位。
4. **设完模式后要重新查** —— `0x4F02` 之后用 `0x4F03` 拿当前模式号，再 `0x4F01` 取真实的 pitch/宽/高，不能用设模式之前的旧值。
5. **`kernel_main` 必须是镜像里第一个函数** —— boot2 硬跳到镜像起始地址。踩过 3 次（`hlt_forever`、`show32`、`-O3` 的 `post_line`），现在用 `.text.entry` 段固定。
6. **boot2 读内核的扇区数要够** —— 现在读 16 扇区（8KB），内核涨了要记得调。
7. **QEMU 里 `rep movsb` 比 `rep movsl` 慢约 4 倍** —— TCG 逐字节模拟，不是真机的 ERMSB 快路径。
8. **后台缓冲按 `SCREEN_WIDTH` 寻址，不是 `pitch/4`** —— 普通内存没有行尾 padding。
9. **SSE 指令前要设 CR0.EM=0、CR0.MP=1、CR4.OSFXSR、CR4.OSXMMEXCPT**，否则 #UD。
10. **AVX（YMM）前要设 `CR4.OSXSAVE` + `xgetbv` 置 XCR0 的 x87/SSE/AVX 位**，否则 #UD；用完要 `vzeroupper`。
11. **字符网格是 `[行][列]`** —— 对外参数是 `(x, y)` = `(列, 行)`，数组访问写 `g_cells[y][x]`。
12. **VBE 图形模式下 `0xB8000` 读回 0xFFFF** —— 文本显存不再映射，调试标记别写那里。
13. **`rep stosl` 不走 `pixel`** —— hline/vline/clear 自己标 `dirty::mark`，靠 `pixel` 标会漏。
14. **32 位没有 `__udivdi3`** —— 64 位除法要避开（右移代替）。
15. **`xmm0` 不能进 clobber** —— 32 位 GCC 报错，去掉即可。

## 性能记录

- 全屏渐变（3MB 全脏）：QEMU 里 D≈1.22（丢帧），3MB 拷贝 ~19ms 是模拟器极限，接受。
- 局部变化（只改 1 个字符，8×16 格子）：**D:0.00**，60Hz 稳。
- 帧率测试办法：主循环每帧改字符，统计 500 帧内跨过的 tick 数，`D` = 平均每帧丢几个 tick。

## 已知问题

- 全屏重画时仍有撕裂（换 vsync 轮询 `0x3DA` 后缓解）。

## 许可

[AGPL-3.0](LICENSE)
