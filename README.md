# H_src — 32 位 x86 裸机内核

一个从零手写的 x86 裸机内核，目前处在 **VBE 图形显示 + 中断框架** 阶段。

做完的部分：能引导、能进保护模式、能设 VBE 模式、能在 1024×768×32bpp 下双缓冲画图。
中断层正在重写，暂未启用。

## 当前状态

| 模块 | 状态 | 说明 |
|---|---|---|
| 引导（boot1 / boot2） | ✅ | CHS 读盘，VBE 设模式，进保护模式 |
| 显存初始化 | ✅ | 只用 32bpp，参数从 BIOS 实测读取 |
| 图元绘制 | ✅ | `pixel` / `hline` / `vline` / `rect_fill` / `clear` |
| 双缓冲 | ✅ | 后台缓冲 3~6MB，`flush()` 整块拷贝到显存 |
| 计时器 / 中断 | ✅ | 已实现，`pit.cpp` 已完善 |
 🚧
## 目录结构

```
.
├── bootloader/
│   ├── boot1.asm                   # MBR，读 boot2 后跳转
│   └── boot2.asm                   # 设 VBE 模式、读内核、进保护模式
├── kernel/
│   ├── linker.ld                   # 内核链接脚本，起始 0x20000
│   ├── kernel.cpp                  # kernel_main
│   ├── vbe.hpp / vbe.cpp           # 显示层：颜色、双缓冲、图元
│   ├── io.hpp / io.cpp             # 端口读写
│   ├── pic.hpp / pic.cpp           # 8259A 重映射、mask、EOI
│   ├── pit.hpp / pit.cpp           # PIT 通道 0 设频率
|   ├── idt.hpp / idt.cpp           # 中断
|   └── isr.asm / isr.hpp / isr.cpp # 中断
└── build.sh                        # 构建脚本
```

## 关键约定

这三处地址是**一体**的，改一处必须三处一起改：

| 位置 | 值 |
|---|---|
| `kernel/linker.ld` | `. = 0x20000` |
| `boot2.asm` 读盘目标 | `0x2000:0x0000` = `0x20000` |
| `boot2.asm` 跳转 | `jmp 0x08:0x20000` |

其他地址约定：

| 用途 | 地址 |
|---|---|
| VBE 参数传递区 | `0x8000` LFB / `0x8004` pitch / `0x8008` 宽 / `0x800C` 高 |
| 后台缓冲 | `0x300000` ~ `0x600000`（3MB，其它东西别占） |
| 内核栈 | `esp = 0x90000` |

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

## 已经踩过的坑（改代码前先看）

这些是实际调试中验证过的，不是理论：

1. **本机 SeaBIOS 的软盘不支持 EDD** —— `int 13h AH=41h` 实测返回 CF=1，`AH=42h` 的 LBA 读必然失败，必须用 **CHS（`AH=02h`）**。
2. **DAP 的段:偏移要自己算准** —— `0xFFFF:0x8810` 实际是 `0x108800`，不是 `0x100000`。
3. **模式号要用 32bpp** —— `0x4144`（1024×768×32 + LFB）。24bpp 下按 `uint32_t` 写会红绿蓝错位。
4. **设完模式后要重新查** —— `0x4F02` 之后用 `0x4F03` 拿当前模式号，再 `0x4F01` 取真实的 pitch/宽/高，不能用设模式之前的旧值。
5. **`kernel_main` 必须是镜像里第一个函数** —— boot2 硬跳到镜像起始地址。
6. **boot2 读内核的扇区数要够** —— 内核对齐后是 5 扇区，现在读 8 扇区。
7. **QEMU 里 `rep movsb` 比 `rep movsl` 慢约 4 倍** —— TCG 逐字节模拟，不是真机的 ERMSB 快路径。
8. **后台缓冲按 `SCREEN_WIDTH` 寻址，不是 `pitch/4`** —— 普通内存没有行尾 padding。
9. **SSE 指令前要设 CR0.EM=0、CR0.MP=1、CR4.OSFXSR、CR4.OSXMMEXCPT**，否则 #UD。

## 已知问题

- **全屏重画时会撕裂** —— `flush()` 拷贝 3MB 期间显示器正在扫描。渐变画面尤其明显。
  可能的解法：vsync（轮询 `0x3DA`）、限制频率与显示器对齐、只刷脏区域。
  -***正在决策***

## 许可

[AGPL-3.0](LICENSE)
