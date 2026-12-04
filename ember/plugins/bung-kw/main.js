// ------------------------------------------------------------------------
// 名称：main.js
// 说明：邦谷 KW2000 / KW3000 的寄存器逻辑：
//       装载模式下的程序 RAM 与内置 ROM 分页、图案 RAM 分页与镜像。
// 作者：sungbin
// 邮箱：sungbin@3578.cn
// 日期：2026-12-04
// 备注：寄存器 $4180-$41BF 存在 64 字节的存储区 regs 里（下标为地址低 6 位）；
//       装载模式（上电时）：$E000 与 $F000 是内置 ROM 的两个 4K 页，
//       $8000-$DFFF 读 $4190 选的 32K 程序 RAM 页，写 $4191 选的页，
//       $6000-$7FFF 是该页的后 8K，或 $4180 位 7 为 1 时的 8K 存档 RAM；
//       KW2000 写 $41A5 离开装载模式，KW3000 由 $41B5 位 5 决定；
//       KW3000 的窗口分三段：$8000-$BFFF 是 16K 程序 RAM，
//       $C000-$DFFF 是 $41B4 选的 8K 内置 ROM，$E000-$FFFF 是内置 ROM 的前两个 4K 页；
//       离开装载模式后 $8000-$BFFF 是内置 ROM 的前 16K、
//       $C000-$FFFF 是最后 16K，$4181 位 4-5 为 1 时整个窗口改读程序 RAM；
//       软驱控制器经 ctx.device('fdc') 访问（$4188 读写主状态与数据率、
//       $4189 数据、$418B 数字输出）；
//       AT 键盘经 ctx.device('keyboard')（写 $418E 控制线，读 $418E 状态，
//       读 $418F 清中断请求），键盘请求中断时拉低卡带的中断；
//       语音 $41AC 送半字节命令（邦谷变体）；并口打印机：$4184 是数据，
//       $4186 位 0 的上升沿送出，读 $4185 位 7 为 1 表示忙；
//       鼠标每帧取一次报告，系统模式下放进系统程序读的 $FFAB-$FFAD；行中断与游戏模式尚未接入。
// ------------------------------------------------------------------------

/** 程序 RAM 的容量，存档 RAM 紧跟在它后面。 */
const PROGRAM_RAM = 0x80000;
const SAVE_RAM = PROGRAM_RAM;
/** KW3000 内置 ROM 的校验值（宿主给的校验值是数字）。 */
const KW3000_CRC = 0xcff8f964;
const WINDOWS = ['w8', 'w9', 'wa', 'wb', 'wc', 'wd', 'we', 'wf'];
const CHR_WINDOWS = ['c0', 'c1', 'c2', 'c3', 'c4', 'c5', 'c6', 'c7'];
/** 一帧的 CPU 周期数（Dendy 制式：312 行，每行 341 点，3 点一个 CPU 周期）。 */
const FRAME_CYCLES = 35464;
/** 系统程序读鼠标报告的地址。 */
const MOUSE_REPORT = 0xffab;
/** 机器模式（$4181 位 4-5）为 1 时是系统模式：整个窗口读程序 RAM。 */
const SYSTEM_MODE = 1;
/** $4186 的选通位与 $4185 的忙位。 */
const STROBE = 0x01;
const BUSY = 0x80;
/** 并口状态寄存器里“不忙”的位。 */
const NOT_BUSY = 0x01;

/** 寄存器 $4180 + number 的值。 */
function reg(ctx, number) {
  return ctx.storage('regs').read(number);
}

/** 是不是 KW3000：复位时按内置 ROM 的校验值记进状态 kw3000。 */
function isKw3000(ctx) {
  return ctx.state.kw3000 !== 0;
}

/** $4183 位 4-7：程序页号的外层掩码。 */
function programMask(ctx) {
  return (reg(ctx, 0x03) >> 4) & 0x0f;
}

/** 离开装载模式、机器模式为系统模式。 */
function systemMode(ctx) {
  return ctx.state.loadMode === 0 && ((reg(ctx, 0x01) >> 4) & 0x03) === SYSTEM_MODE;
}

/** $41AF 低 2 位：内置 ROM 与存档 RAM 用哪一组。 */
function biosGroup(ctx) {
  return reg(ctx, 0x2f) & 0x03;
}

/** 第 index 个 4K 窗口接到内置 ROM 的第 page 个 4K 页。 */
function showRom(ctx, index, page) {
  const window = ctx.window(WINDOWS[index]);
  window.select('prg', page);
  window.setAccess('r');
}

/** 第 index 个 4K 窗口接到程序 RAM 的 offset 处。 */
function showRam(ctx, index, offset) {
  const window = ctx.window(WINDOWS[index]);
  window.select('pram', 0);
  window.setOffset(offset);
  window.setAccess('r');
}

/** 把 $8000 起的 count 个 4K 窗口接到程序 RAM 里从 offset 开始的一段。 */
function showRamRun(ctx, first, count, offset) {
  for (let step = 0; step < count; step += 1) showRam(ctx, first + step, offset + step * 0x1000);
}

/** KW2000 离开装载模式后整窗改读程序 RAM 时，地址对应的程序 RAM 偏移。 */
function systemOffset(ctx, addr) {
  const wide = (reg(ctx, 0x35) & 0x40) !== 0;
  const size = (reg(ctx, 0x01) >> 2) & 0x03;
  const mask = programMask(ctx);
  if (size === 0) {
    const bankMask = wide ? (mask << 3) | 7 : (mask << 2) | 3;
    return (reg(ctx, 0x10 + (((addr >> 13) & 0x03))) & bankMask) * 0x2000 + (addr & 0x1fff);
  }
  if (size === 1) {
    const bankMask = wide ? (mask << 2) | 3 : (mask << 1) | 1;
    return (reg(ctx, 0x10 + ((addr >> 13) & 0x02)) & bankMask) * 0x4000 + (addr & 0x3fff);
  }
  return (reg(ctx, 0x10) & mask) * 0x8000 + (addr & 0x7fff);
}

/** 按装载模式与机器模式重算 $6000-$FFFF 的窗口。 */
function updateProgram(ctx) {
  const kw3000 = isKw3000(ctx);
  const saveRam = ctx.window('w6');
  if (ctx.state.loadMode !== 0) {
    if (kw3000) {
      showRom(ctx, 6, 0);
      showRom(ctx, 7, 1);
      const romBank = reg(ctx, 0x34) & 0x0f;
      showRom(ctx, 4, romBank * 2);
      showRom(ctx, 5, romBank * 2 + 1);
      showRamRun(ctx, 0, 4, (reg(ctx, 0x10) & ((programMask(ctx) << 1) | 1)) * 0x4000);
    } else {
      showRom(ctx, 6, (biosGroup(ctx) << 3) | (reg(ctx, 0x00) & 0x07));
      showRom(ctx, 7, (biosGroup(ctx) << 3) | 7);
      const bankStart = (reg(ctx, 0x10) & 0x0f) * 0x8000;
      showRamRun(ctx, 0, 6, bankStart);
      saveRam.select('pram', 0);
      saveRam.setOffset((reg(ctx, 0x00) & 0x80) !== 0 ? SAVE_RAM + biosGroup(ctx) * 0x2000 : bankStart + 0x6000);
      return;
    }
  } else {
    const lastPage = ctx.storage('prg').size / 0x1000 - 1;
    for (let index = 0; index < 4; index += 1) {
      showRom(ctx, index, index);
      showRom(ctx, index + 4, lastPage - 3 + index);
    }
    if (((reg(ctx, 0x01) >> 4) & 0x03) === 1) {
      const size = (reg(ctx, 0x01) >> 2) & 0x03;
      if (size === 0) {
        for (let start = 0x8000; start < 0x10000; start += 0x2000) showRamRun(ctx, (start - 0x8000) >> 12, 2, systemOffset(ctx, start));
      } else if (size === 1) {
        showRamRun(ctx, 0, 4, systemOffset(ctx, 0x8000));
        showRamRun(ctx, 4, 4, systemOffset(ctx, 0xc000));
      } else {
        showRamRun(ctx, 0, 8, systemOffset(ctx, 0x8000));
      }
    }
  }
  saveRam.select('pram', 0);
  if (kw3000) saveRam.setOffset(SAVE_RAM + ((reg(ctx, 0x34) & 0x80) !== 0 ? (reg(ctx, 0x37) & 0x03) * 0x2000 : 0));
  else saveRam.setOffset(SAVE_RAM + biosGroup(ctx) * 0x2000);
}

/** 按 $4181 低 2 位的图案页大小重算 8 个 1K 图案窗口。 */
function updateCharacter(ctx) {
  if (ctx.state.loadMode !== 0) {
    const bank = (reg(ctx, 0x18) & 0x3f) * 8;
    CHR_WINDOWS.forEach((id, index) => ctx.window(id).setBank(bank + index));
    return;
  }
  const mask = reg(ctx, 0x03) & 0x0f;
  CHR_WINDOWS.forEach((id, index) => {
    let page;
    switch (reg(ctx, 0x01) & 0x03) {
      case 0:
        page = reg(ctx, 0x18 + index) & ((mask << 5) | 31);
        break;
      case 1:
        page = (reg(ctx, 0x18 + (index & ~1)) & ((mask << 4) | 15)) * 2 + (index & 1);
        break;
      case 2:
        page = (reg(ctx, 0x18 + (index & ~3)) & ((mask << 3) | 7)) * 4 + (index & 3);
        break;
      default:
        page = (reg(ctx, 0x18) & ((mask << 2) | 3)) * 8 + index;
        break;
    }
    ctx.window(id).setBank(page);
  });
}

/** 按 $4182 位 4-6 与名称表排列选镜像。 */
function updateMirroring(ctx) {
  const value = reg(ctx, 0x02);
  const arrangement = ctx.state.arrangement;
  const single = (page) => (page & 1) !== 0 ? 'single1' : 'single0';
  switch ((value >> 4) & 0x07) {
    case 0:
      ctx.nametable.set('single0');
      break;
    case 1:
      ctx.nametable.set('single1');
      break;
    case 2:
      ctx.nametable.set((value & 0x80) !== 0 && (value & 1) === 0 ? 'horizontal' : 'vertical');
      break;
    case 3:
      ctx.nametable.set('horizontal');
      break;
    case 4:
      ctx.nametable.set(single(arrangement));
      break;
    case 5:
      ctx.nametable.set((arrangement & 1) !== 0 ? 'horizontal' : 'vertical');
      break;
    default:
      ctx.nametable.set(['single0', 'single1', 'vertical', 'horizontal'][arrangement]);
      break;
  }
}

/** 重算程序与图案窗口。 */
function update(ctx) {
  updateProgram(ctx);
  updateCharacter(ctx);
}

/** 程序在控制器还在复位状态时写命令字节，主板先放开复位。 */
function releaseFloppyReset(ctx) {
  const fdc = ctx.device('fdc');
  const dor = fdc.peek('r2');
  if ((dor & 0x04) === 0) fdc.write('r2', dor | 0x04);
}

/** 写 $6000-$FFFF：按模式写进程序 RAM 或存档 RAM，内置 ROM 的位置不可写。 */
function writeProgramRam(ctx, addr, value) {
  const ram = ctx.storage('pram');
  if (isKw3000(ctx)) {
    if (addr < 0x8000) {
      if ((reg(ctx, 0x34) & 0x80) !== 0) ram.write(SAVE_RAM + (reg(ctx, 0x37) & 0x03) * 0x2000 + (addr & 0x1fff), value);
      return;
    }
    if (ctx.state.loadMode !== 0) {
      if (addr <= 0xbfff) ram.write((reg(ctx, 0x10) & ((programMask(ctx) << 1) | 1)) * 0x4000 + (addr & 0x3fff), value);
      return;
    }
  }
  if (ctx.state.loadMode !== 0) {
    if (addr >= 0xe000) return;
    if (addr < 0x8000 && (reg(ctx, 0x00) & 0x80) !== 0) ram.write(SAVE_RAM + biosGroup(ctx) * 0x2000 + (addr & 0x1fff), value);
    else ram.write((reg(ctx, 0x11) & 0x0f) * 0x8000 + (addr < 0x8000 ? addr : addr - 0x8000), value);
  } else if (addr < 0x8000) {
    ram.write(SAVE_RAM + biosGroup(ctx) * 0x2000 + (addr & 0x1fff), value);
  } else if (((reg(ctx, 0x01) >> 4) & 0x03) === SYSTEM_MODE) {
    const offset = systemOffset(ctx, addr);
    if (offset < ram.size) ram.write(offset, value);
  }
}

/** 取走鼠标的报告；只在系统模式里放进 $FFAB-$FFAD，别的模式里那里是游戏自己的内容。 */
function depositMouseReport(ctx) {
  const mouse = ctx.device('mouse');
  mouse.write('take', 0);
  if (!systemMode(ctx)) return;
  const ram = ctx.storage('pram');
  ['report0', 'report1', 'report2'].forEach((name, index) => {
    const offset = systemOffset(ctx, MOUSE_REPORT + index);
    if (offset < ram.size) ram.write(offset, mouse.read(name));
  });
}

/** $4186 位 0 的上升沿把 $4184 的字节送给打印机。 */
function writePrinterControl(ctx, previous, value) {
  if ((value & STROBE) !== 0 && (previous & STROBE) === 0) ctx.device('printer').write('data', reg(ctx, 0x04));
}

export default {
  /** 复位：寄存器清零，回到装载模式，按内置 ROM 认出 KW3000，开始每帧取鼠标报告。 */
  reset(ctx) {
    for (let number = 0; number < 0x40; number += 1) ctx.storage('regs').write(number, 0);
    ctx.state.loadMode = 1;
    ctx.state.kw3000 = ctx.header.crc32Prg === KW3000_CRC ? 1 : 0;
    ctx.state.arrangement = 0;
    update(ctx);
    ctx.timer.after('frame', FRAME_CYCLES);
  },
  /** 每帧一次：登记下一帧，取走鼠标报告。 */
  onTimer(ctx, name) {
    if (name !== 'frame') return;
    ctx.timer.after('frame', FRAME_CYCLES);
    depositMouseReport(ctx);
  },
  /** 键盘请求或撤销中断时拉低或释放卡带的中断。 */
  onDevice(ctx, id, event) {
    if (id !== 'keyboard') return;
    if (event === 'irq') ctx.irq.assert();
    else ctx.irq.release();
  },
  /** 读寄存器：打印机、软驱、键盘、语音的寄存器转给设备，其余读出写入的值。 */
  read(ctx, bus, addr) {
    switch (addr) {
      case 0x4185:
        return (ctx.device('printer').read('status') & NOT_BUSY) !== 0 ? 0 : BUSY;
      case 0x4188:
        return ctx.device('fdc').read('r4');
      case 0x4189:
        return ctx.device('fdc').read('r5');
      case 0x418b:
        return ctx.device('fdc').read('r2');
      case 0x418e:
        return ctx.device('keyboard').read('status');
      case 0x418f:
        return ctx.device('keyboard').read('clear');
      case 0x41ac:
        return ctx.device('speech').peek('status');
      default:
        return reg(ctx, addr & 0x3f);
    }
  },
  /** 写寄存器与程序 RAM：记下寄存器的值，按地址重算窗口或转给设备。 */
  write(ctx, bus, addr, value) {
    if (addr >= 0x6000) {
      writeProgramRam(ctx, addr, value);
      return;
    }
    if (addr >= 0x42fc) {
      ctx.state.arrangement = value & 0x03;
      updateMirroring(ctx);
      return;
    }
    const previous = reg(ctx, addr & 0x3f);
    ctx.storage('regs').write(addr & 0x3f, value);
    switch (addr) {
      case 0x4180:
      case 0x4181:
      case 0x4183:
      case 0x4190:
      case 0x4191:
      case 0x4192:
      case 0x4193:
      case 0x41af:
      case 0x41b4:
      case 0x41b7:
        update(ctx);
        break;
      case 0x4182:
        updateMirroring(ctx);
        break;
      case 0x4186:
        writePrinterControl(ctx, previous, value);
        break;
      case 0x4188:
        ctx.device('fdc').write('r7', value);
        break;
      case 0x4189:
        releaseFloppyReset(ctx);
        ctx.device('fdc').write('r5', value);
        break;
      case 0x418b:
        ctx.device('fdc').write('r2', value);
        break;
      case 0x418e:
        ctx.device('keyboard').write('control', value);
        break;
      case 0x41a4:
        ctx.state.arrangement = value & 0x03;
        updateMirroring(ctx);
        break;
      case 0x41a5:
        if (!isKw3000(ctx)) {
          ctx.state.loadMode = 0;
          update(ctx);
        }
        break;
      case 0x41ac:
        ctx.device('speech').write('pe', value);
        break;
      case 0x41b5:
        if (isKw3000(ctx)) {
          ctx.state.loadMode = (value & 0x20) !== 0 ? 1 : 0;
          update(ctx);
        }
        break;
      default:
        if (addr >= 0x4198 && addr <= 0x419f) updateCharacter(ctx);
        break;
    }
  }
};
