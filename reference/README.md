# 参考资料

反汇编、验证和测试用到的原版文件，入库保留。开发中需要的机型资料先查下面的索引。

## 机型资料索引

| 机型 | 工程源码与研究文档（`machines/`） | 原版资料（`reference/`） |
| --- | --- | --- |
| 小霸王 SB2000 | `machines/sb2000/`：BIOS 源码工程、`docs/NES兼容模式研究.md`、`assets/` 里的 BIOS 切片 | `study_roms/小霸王/sb2000_bios.nes`（整机 BIOS）、`floppy-images/sb2000/`（官方 22 张软盘）、`nes-games/`（测试游戏） |
| 小霸王 SB97 | `machines/sb97/`：`disassembly/` 反汇编工程、`docs/README.md` | `study_roms/小霸王/sb97.nes`（整机 ROM）、`floppy-images/sb97/`（官方软盘） |
| 步步高 BBG | `machines/bbg/`：BIOS 源码工程、`docs/计划与进度.md`、`docs/DOS反汇编与开发库计划.md`（BBGDOS.SYS 与 COMMAND.CMD 的反汇编及开发库计划） | `docs/BBGDOS源代码/`（`Bios.asm`、`Command.asm`、`Smcdos.asm` 原厂源码，`Bbgdos.sys`、`Command.sys`、`Smdos.sys` 二进制）、`docs/步步高多媒体学生电脑 BIOS系统 DOS系统使用手册（可搜索）.pdf`（系统调用手册）、`study_roms/步步高/`（`bbg1_bios.nes`、`bbg98_bios.nes`）、`floppy-images/bbg/`（系统盘与游戏） |
| 金字塔 PEC-9588 / PEC-586 / PEC-686F | `machines/pyramid/`：`disassembly/` 反汇编工程、`docs/`（LM-DOS 命令与系统接口）、`README.md` | `study_roms/金字塔/`（卡带映像与修改版模拟器）、`floppy-images/pec9588/`（金字塔 5.25 英寸软盘镜像目录，`.dsk` 为 143360 字节，40 磁道 × 14 扇区，BMOW Floppy Emu 修改版固件与 Ember 都认；空盘用 Ember 媒体库的“新建空白镜像”生成）、`bmow/`（BMOW Floppy Emu 修改版固件与补丁工程，新增镜像类型 26／模式 9 支持金字塔 40 磁道 `.dsk`，用法与刷机见 [bmow/README.md](bmow/README.md)） |
| 裕兴 | 程序资料在 `vscode/docs/yuxing/`（无机型工程） | `study_roms/裕兴/`（V8.0-C、V8.2-D、V8.3-D、V9.0-98、V9.2-98、V9.2-F 的 NES 文件）、`floppy-images/裕兴/`（学习软件、工具软件、游戏软件） |
| 邦谷 | 无（机型在 `ember/core/src/bootstrap/machines/bung/`，规则见 `ember/docs/02-硬件模块.md` 第 6.16 节） | `study_roms/邦谷/`（`DrPCJrBIOS1.0a.NES`、`DrPCJrBIOS1.5a.NES`、`KW2000BIOS.nes`、`KW3000BIOS.nes` 是带文件头的 BIOS 映像，`DrPCJrBIOSv1.5.BIN` 是不带文件头的 V1.5a，去掉 16 字节文件头后得到 `ember/roms/bung_v1.0a.rom`、`bung_v1.5a.rom`、`bung_kw2000.rom`、`bung_kw3000.rom`）、`floppy-images/bung/`（官方软盘镜像） |
| 中华学习机 CEC-I | `machines/cec1/docs/ROM分析.md`（ROM 的结构、地址译码与软开关的推断，以及按手册核对后的结论，无机型工程）、`machines/cec1/docs/DOS3.3命令.md`（Apple DOS 3.3 的命令格式与启动画面） | `docs/中华学习机CEC-Ⅰ技术参考手册（硬件）.pdf`（电路、存储器与 MMU 软开关、键盘与字库、打印机接口卡；扫描件）、`docs/中华学习机CEC-Ⅰ技术参考手册（软件）.pdf`（监控、汉字系统与 BASIC；扫描件）、`docs/中华学习机改进系统软件：1.21版的使用介绍.pdf`、`study_roms/中华学习机/`（1.1a、1.21 两个版本的 U7、U35 芯片文件，`p6.bin`：苹果 Disk II 的 P6 状态机 ROM，以及取自 reinette-II-plus（MIT）CEC-I 转储的 `U33.MX231024-0059.bin`、`U34.MX231024-0060.bin`（汉字字库，各 128KB）、`U13.9433C-0202.RCL-ZH-32.bin`（显示码 ROM，4KB）、`U26.9433C-0201.RCL-ZH-16.bin`（键盘码表，2KB），这四个文件没有核对）、`study_roms/apple2/`（苹果 II 各机型系统 ROM 与视频 ROM：原版 II、II+、J-Plus、//e、增强 //e 的系统 ROM，II+ 的 `Apple2_Video.rom`（2KB）与增强 //e 的 `Apple2e_Enhanced_Video.rom`（4KB）字符点阵，以及 Disk II 接口卡的 `Disk2_13Sector.rom`、`Disk2_16Sector.rom` 引导 PROM（各 256 字节）；Ember 的苹果 II 机型用原版 II 与 II+ 的系统 ROM 与这两块引导 PROM，中华学习机与苹果 II 的文本屏字模都用增强 //e 的（含小写）；来源、校验值与核对结论见 [study_roms/apple2/README.md](study_roms/apple2/README.md)）、`floppy-images/cec1/`（苹果 II 软件与 CEC-I 专用软件的 `.dsk`、`.nib`、`.woz` 软盘镜像，写盘测试要先复制一份；其中 `Apple II/` 是合并后的苹果 II 软盘，按类别分目录、文件名为中文，`Apple II/对照表.tsv` 记录原路径与新路径） |
| 普里奇 | 无 | `study_roms/普里奇/`、`tapes/`（声像磁带） |
| 其他学习机（mapper 插件提供，没有内置机型） | 无（插件在 `ember/plugins/`，设计见 `ember/docs/10-学习机插件设计.md`） | `study_roms/其他学习机/`：62 个 NES 文件平铺在这一个目录里，不分子目录（插卡学习机的学习卡，以及带内置 ROM 的灵童 `SMART-128B-2M` 与 `BT-686` 三个版本），文件名按卡带实际名称命名，逐个文件的头信息、PRG 校验值与对应插件见 [study_roms/其他学习机/README.md](study_roms/其他学习机/README.md)；`floppy-images/batong/`（八通 BT-686 的软盘镜像） |
| 通用 | - | `docs/SH6578 8-bit Educational Computer Chipset.pdf`（SH6578 芯片手册）、`docs/nes-games/`（游戏分类） |

## 参考文件说明

| 目录 | 内容 |
| --- | --- |
| `study_roms/` | `SB2K_BIOS.NES`：SB2000 的 BIOS（512KB，含 16 字节 iNES 文件头），整个反汇编工程的对象，`machines/sb2000/` 用 FC Dev 构建的结果与它逐字节一致；`bbg1_bios.nes`（128KB）、`bbg98_bios.nes`（2MB）：小霸王其他版本的 BIOS，没有做分析 |
| `floppy-images/sb2000/` | 小霸王官方全部 22 张软盘（`FLPPY0`-`FLPPY21`），都是 1.44MB 的原始 `.img`，模拟器可直接挂载。`FLPPY1` 是 WPS 文字处理系统，`FLPPY18`-`FLPPY21` 是游戏集锦 |
| `floppy-images/bbg/` | 步步高（BBG）的软盘镜像，由 `machines/bbg` 使用 |
| `floppy-dos.img` | DOS 开机镜像：1.44MB 的 FAT12，不含 `AUTOEXEC.BAT`，开机停在 DOS 提示符，里面有 `HELLO.TXT`。 |
| `nes-games/` | 6 个 NES 游戏，用于 [NES 兼容模式研究](../machines/sb2000/docs/NES兼容模式研究.md) 里 `play` 程序的测试 |

## 官方软盘的内容

- `FLPPY1`（WPS 文字处理系统）是标准 FAT12，含 DOS 工具、`SB-WIN.EXE`、`WPS.EXE`、输入法模块 `WBX.BIN`/`BXM.BIN`/`RZM.BIN`；`AUTOEXEC.BAT` 依次执行 `install wbx` 与 `sb-win.exe`，启动后进入 SB-Win98 图形环境并自动进入 “SUBOR-WPS 2.00” 文字处理主菜单。
- 游戏集锦软盘（如 `FLPPY20`，“游戏集锦(027)”）只有 `GAME.EXE`（3456 字节）与 `AUTOEXEC.BAT`（内容 `game`），启动后显示游戏集锦菜单；游戏数据不在文件系统里，装载方式见 [NES 兼容模式研究](../machines/sb2000/docs/NES兼容模式研究.md) 第 3 节。
