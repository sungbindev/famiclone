// Floppy Emu 固件补丁构建脚本（功能核心：新增镜像类型 26，金字塔 40 磁道 14 扇区 DSK）。
// 流程：汇编 patch.s → 链接到 0x12F00 → 提取 .text 二进制 → 用 nm 取蹦床地址生成 jmp
//       → 把补丁拼回 femu.bin 副本 → 逐字节校验未改动区域与原固件一致 → 输出 build/femu.bin。
// 用法：node patch/build.mjs   （在 reference/bmow 目录下，或任意目录用绝对路径）
import { readFileSync, writeFileSync, mkdirSync, existsSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));      // .../reference/bmow/patch
const root = resolve(here, '..');                          // .../reference/bmow
const binDir = join(root, 'tools', 'avr-gcc-16.1.0-x64-windows', 'bin');
const tool = (n) => join(binDir, n + '.exe');
const origPath = join(root, 'bin', 'femu.bin');
const outDir = join(root, 'build');
const outPath = join(outDir, 'femu.bin');

const run = (exe, args) => execFileSync(exe, args, { encoding: 'utf8' });

// 1. 汇编 + 链接 + 提取二进制
const obj = join(here, 'patch.o');
const elf = join(here, 'patch.elf');
const blob = join(here, 'patch.bin');
// avr-as 的宏展开会把输入路径里的反斜杠当转义处理（带宏的源文件用绝对 Windows 路径会报错），
// 所以汇编时切到补丁目录、用相对文件名。
execFileSync(tool('avr-as'), ['-mmcu=atmega1284', '-o', 'patch.o', 'patch.s'], { encoding: 'utf8', cwd: here });
run(tool('avr-ld'), ['-m', 'avr51', '-T', join(here, 'patch.ld'), '-o', elf, obj]);
run(tool('avr-objcopy'), ['-O', 'binary', '-j', '.text', elf, blob]);
const code = readFileSync(blob);

// 2. 用 nm 取蹦床入口字节地址
const nm = run(tool('avr-nm'), [elf]);
const sym = {};
for (const line of nm.split(/\r?\n/)) {
  const m = line.match(/^([0-9a-fA-F]+)\s+[Tt]\s+(\S+)/);
  if (m) sym[m[2]] = parseInt(m[1], 16);
}
const need = ['T_disp', 'T_emu', 'T_compat', 'T_init', 'T_ident', 'T_wdisp', 'T_rdisp',
  'T_ilvW', 'T_ilvR', 'T_next', 'T_sinit', 'T_mul8', 'T_x8a', 'T_x8b',
  'T_menu', 'T_lookup', 'draw_far', 'T_clampA', 'T_clampB'];
for (const s of need) {
  if (!(s in sym)) throw new Error('缺少符号 ' + s);
}
const codeBase = sym['patch_start'];
if (codeBase !== 0x12F00) throw new Error('蹦床基址不是 0x12F00：' + codeBase.toString(16));

// 菜单扩项的高 flash 布局（都在原全 0 空闲区 0x12F00–0x1EFF7 内）
const ITEM7_AT = 0x13400;   // "9 Pyramid DSK\0"
const FONT_AT = 0x13500;    // 字库副本（原 0x1CB9–0x1FD7）
const CLONE_AT = 0x13900;   // 克隆的远地址字符串绘制器（原 0xE902–0xEA5A）
const PYR_ILV_AT = 0x13B00; // 金字塔交错表（物理扇区 → 文件扇区号，14 项）
const FONT_SRC = 0x1CB9;
const FONT_END = 0x1FD8;
const DRAWER_SRC = 0xE902;
const DRAWER_END = 0xEA5A;
// 克隆里两处字库基址 ldi 对，改成副本地址（RAMPZ=1，低 16 位）
const oledBase = FONT_AT + (0x1EA3 - FONT_SRC);   // 原 OLED 字库 0x1EA3
const nonOledBase = FONT_AT + (0x1CB9 - FONT_SRC); // 原非 OLED 字库 0x1CB9

// jmp 指令编码：0C 94 lo hi，(hi<<8|lo) = 目标字节地址 / 2
const jmp = (addr) => {
  if (addr & 1) throw new Error('jmp 目标非偶数：' + addr.toString(16));
  const w = addr >> 1;
  return Buffer.from([0x0C, 0x94, w & 0xFF, (w >> 8) & 0xFF]);
};

// 3. 拼回
const orig = readFileSync(origPath);
const out = Buffer.from(orig);
// jmp 后补 nop（0x0000）凑满被替换的原指令长度；被跳过的原指令字节保持原样。
const jmpNop = (addr, total) => Buffer.concat([jmp(addr), Buffer.alloc(total - 4)]);
const patches = [
  // ---- 模式 9 菜单基建（沿用，名称改 Pyramid DSK）----
  { at: 0x283A, bytes: jmp(sym.T_disp),   desc: '模式名显示分发：模式 9 同模式 4' },
  { at: 0x3342, bytes: jmp(sym.T_emu),    desc: 'emumode.txt 接受数字 9' },
  { at: 0x6414, bytes: jmp(sym.T_init),   desc: '磁盘初始化：模式 9 置 5.25 标志' },
  { at: 0x3DAE, bytes: Buffer.from([0x8A]), expect: [0x89], desc: 'main 模式范围 cpi 9 → cpi 10' },
  { at: 0x3142, bytes: jmp(sym.T_menu),   desc: '菜单构建循环出口：追加第 7 项（模式 9）' },
  { at: 0x31F2, bytes: Buffer.from([0x80, 0x91, 0x06, 0x3B]), expect: [0x80, 0x91, 0xD9, 0x03], desc: '菜单项数读取改到 RAM 0x3B06' },
  { at: 0x32B4, bytes: jmp(sym.T_lookup), desc: '状态栏名称查找：模式 9 远地址绘名称' },
  { at: 0x3114, bytes: Buffer.from([0xEE]), expect: [0xED], desc: '菜单行 1、2 存槽：subi 0x2D → 0x2E' },
  { at: 0x31C8, bytes: Buffer.from([0xEF]), expect: [0xEE], desc: 'PREV 读上一槽：subi 0x2E → 0x2F' },
  { at: 0x31FC, bytes: Buffer.from([0xEE]), expect: [0xED], desc: 'NEXT 读下一槽：subi 0x2D → 0x2E' },
  // ---- 类型 26 识别与兼容 ----
  { at: 0x5C34, bytes: jmp(sym.T_compat), expect: [0x87, 0x30, 0x91, 0xF0], desc: '模式兼容：模式 9 仅类型 26 合法' },
  { at: 0xC9D8, bytes: jmp(sym.T_ident),  expect: [0xFF, 0x27, 0xDE, 0x01], desc: '143360 识别：模式 9 认类型 26（金字塔 DSK）' },
  // ---- 扇区式读写分发挂类型 26（镜像类型 17 的 DOS 顺序路径）----
  { at: 0x5038, bytes: jmp(sym.T_wdisp),  expect: [0x24, 0x31, 0x09, 0xF4], desc: '写中断分发：类型 26/20 → DOS 扇区写' },
  { at: 0x86DC, bytes: jmp(sym.T_rdisp),  expect: [0x84, 0x31, 0x09, 0xF4], desc: '主循环扇区服务：类型 26/20 → DOS 顺序' },
  { at: 0x5222, bytes: jmp(sym.T_ilvW),   expect: [0xE0, 0x91, 0x0A, 0x38], desc: '写中断交错表：类型 26 查金字塔表' },
  { at: 0x8818, bytes: jmp(sym.T_ilvR),   expect: [0xE0, 0x91, 0x0A, 0x38], desc: '读合成/提交交错表：类型 26 查金字塔表' },
  // ---- 几何常量：14 扇区 / 7 块（类型 26），其余保持 16 扇区 / 8 块 ----
  { at: 0x6530, bytes: jmp(sym.T_next),   expect: [0x6F, 0x30, 0x19, 0xF0], desc: '下一扇区回绕：类型 26 用 13（14 扇区）' },
  { at: 0x6DE8, bytes: jmpNop(sym.T_sinit, 6), expect: [0x8F, 0xE0, 0x80, 0x93, 0x09, 0x34], desc: '待读扇区计数初值：类型 26 用 13' },
  { at: 0x85F8, bytes: jmp(sym.T_mul8),   expect: [0x08, 0xE0, 0x80, 0x9F], desc: '磁道读载 track×块数：类型 26 用 7' },
  { at: 0x6C78, bytes: jmpNop(sym.T_x8a, 6), expect: [0x88, 0x0F, 0x99, 0x1F, 0x88, 0x0F], desc: '提交扫描 track×8：类型 26 改 ×7' },
  { at: 0x6ED6, bytes: jmpNop(sym.T_x8b, 6), expect: [0x00, 0x0F, 0x11, 0x1F, 0x00, 0x0F], desc: '提交写回 track×8：类型 26 改 ×7' },
  // ---- 读头 40 道限幅：按类型（17/18/26）而非模式 ----
  { at: 0x8C78, bytes: jmp(sym.T_clampA), expect: [0x21, 0x51, 0x22, 0x30], desc: '读头限幅（主循环）：类型 26/17/18 → 40 道' },
  { at: 0x47D8, bytes: jmp(sym.T_clampB), expect: [0x31, 0x51, 0x32, 0x30], desc: '读头限幅（定时器中断）：类型 26/17/18 → 40 道' },
];
const changed = [];   // 记录所有被改动的字节偏移
const mark = (at, len) => { for (let i = 0; i < len; i++) changed.push(at + i); };
for (const p of patches) {
  if (p.expect) {
    for (let i = 0; i < p.expect.length; i++) {
      if (orig[p.at + i] !== p.expect[i]) {
        throw new Error(`补丁点 0x${p.at.toString(16)} 原字节不是预期值：0x${orig[p.at + i].toString(16)} ≠ 0x${p.expect[i].toString(16)}`);
      }
    }
  }
  p.bytes.copy(out, p.at);
  mark(p.at, p.bytes.length);
}
// 蹦床代码写入空闲区
code.copy(out, codeBase);
mark(codeBase, code.length);

// 第 7 项名称（首字符模式号 9，+1 起是显示名）
const item7 = Buffer.from('9 Pyramid DSK\0', 'ascii');
item7.copy(out, ITEM7_AT);
mark(ITEM7_AT, item7.length);

// 金字塔交错表：物理扇区 → 文件扇区号（14 项），= Ember PYRAMID_FORMAT.logicalToPhysical 的逆。
// 蹦床用 elpm + RAMPZ=1 读取（低 16 位 0x3B00）。
const pyrIlv = Buffer.from([0x00, 0x06, 0x0C, 0x05, 0x0B, 0x04, 0x0A, 0x03, 0x09, 0x02, 0x08, 0x01, 0x07, 0x0D]);
pyrIlv.copy(out, PYR_ILV_AT);
mark(PYR_ILV_AT, pyrIlv.length);

// 字库副本（OLED 3 字节/字 @0x1EA3、非 OLED 5 字节/字 @0x1CB9，整段搬过去保持相对布局）
const font = orig.subarray(FONT_SRC, FONT_END);
font.copy(out, FONT_AT);
mark(FONT_AT, font.length);

// 克隆字符串绘制器：lpm r24,Z(0x9184) → elpm r24,Z(0x9186，无自增)，改两处字库基址，尺寸不变
const clone = Buffer.from(orig.subarray(DRAWER_SRC, DRAWER_END));
let lpmCount = 0;
for (let i = 0; i + 1 < clone.length; i += 2) {
  if (clone[i] === 0x84 && clone[i + 1] === 0x91) { clone[i] = 0x86; lpmCount++; }
}
if (lpmCount !== 5) throw new Error('克隆绘制器 lpm 站点数应为 5，实际 ' + lpmCount);
// ldi r26,lo ; ldi r27,hi 编码：1110 KKKK dddd KKKK，r26 d=0xA，r27 d=0xB
const ldiPair = (val) => {
  const lo = val & 0xFF, hi = (val >> 8) & 0xFF;
  const w26 = 0xE000 | ((lo >> 4) << 8) | (0xA << 4) | (lo & 0xF);
  const w27 = 0xE000 | ((hi >> 4) << 8) | (0xB << 4) | (hi & 0xF);
  return Buffer.from([w26 & 0xFF, w26 >> 8, w27 & 0xFF, w27 >> 8]);
};
ldiPair(oledBase).copy(clone, 0xE954 - DRAWER_SRC);
ldiPair(nonOledBase).copy(clone, 0xEA44 - DRAWER_SRC);
clone.copy(out, CLONE_AT);
mark(CLONE_AT, clone.length);

// 布局不重叠断言（高 flash 用到 0x13A58 为止，其后保持全 0）
if (codeBase + code.length > ITEM7_AT) throw new Error('蹦床代码与第 7 项数据重叠');
if (ITEM7_AT + item7.length > FONT_AT) throw new Error('第 7 项与字库副本重叠');
if (FONT_AT + font.length > CLONE_AT) throw new Error('字库副本与克隆绘制器重叠');
if (CLONE_AT + clone.length > PYR_ILV_AT) throw new Error('克隆绘制器与金字塔交错表重叠');
if (PYR_ILV_AT + pyrIlv.length > 0x13C00) throw new Error('金字塔交错表超出预留区');

// 4. 校验
const errors = [];
if (out.length !== orig.length) errors.push(`长度变化：${orig.length} → ${out.length}`);
// 所有写入区（蹦床/第 7 项/字库副本/克隆）原本必须全 0
for (const [base, len, name] of [[codeBase, code.length, '蹦床'], [ITEM7_AT, item7.length, '第7项'], [FONT_AT, font.length, '字库'], [CLONE_AT, clone.length, '克隆'], [PYR_ILV_AT, pyrIlv.length, '金字塔交错表']]) {
  for (let i = base; i < base + len; i++) {
    if (orig[i] !== 0) { errors.push(`${name}区 0x${i.toString(16)} 原本非 0（0x${orig[i].toString(16)}）`); break; }
  }
}
// 除改动点外逐字节一致
const changedSet = new Set(changed);
let diffOutside = 0;
for (let i = 0; i < orig.length; i++) {
  if (changedSet.has(i)) continue;
  if (out[i] !== orig[i]) { diffOutside++; if (diffOutside <= 5) errors.push(`未授权差异 0x${i.toString(16)}`); }
}
if (diffOutside) errors.push(`未授权差异共 ${diffOutside} 字节`);
// CPLD 段（0x20000 起）必须完全不动
for (let i = 0x20000; i < orig.length; i++) {
  if (out[i] !== orig[i]) { errors.push(`CPLD 段被改 0x${i.toString(16)}`); break; }
}
if (errors.length) {
  console.error('校验失败：\n' + errors.join('\n'));
  process.exit(1);
}

// 5. 输出
if (!existsSync(outDir)) mkdirSync(outDir, { recursive: true });
writeFileSync(outPath, out);

console.log('构建成功：' + outPath);
console.log(`蹦床代码 ${code.length} 字节 @ 0x${codeBase.toString(16).toUpperCase()}，原固件 ${orig.length} 字节，输出 ${out.length} 字节`);
console.log('补丁点：');
for (const p of patches) {
  console.log('  0x' + p.at.toString(16).toUpperCase() + '  ' + p.desc);
}
console.log(`菜单扩项：第7项 @0x${ITEM7_AT.toString(16).toUpperCase()}，字库副本 @0x${FONT_AT.toString(16).toUpperCase()}（${font.length}B），克隆绘制器 @0x${CLONE_AT.toString(16).toUpperCase()}（${clone.length}B，${lpmCount} 处 lpm→elpm）。`);
console.log('校验：未改动区域逐字节一致；CPLD 段不动；所有写入区原为全 0；总长不变。');