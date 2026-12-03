/*
 * ------------------------------------------------------------------------
 * 名称：main.js
 * 说明：八通 BT-686 的寄存器逻辑：锁存器、$4500 页号、$8000-$FFFF 的来源（内置 ROM、系统卡、RAM 卡）、镜像与分带。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：程序区的前 512K 是内置 ROM，其后是系统卡（槽 2），系统卡在时 RAM 卡（槽 3）也在；
 *       锁存器 0 与 1 选 $8000-$FFFF：都为 0 内置 ROM，仅 1 为 1 系统卡槽，仅 0 为 1 RAM 卡槽，都为 1 什么也没有；
 *       锁存器 2（或旧主板的锁存器 11）为 1 时分带，锁存器 3 为 1 时水平镜像，锁存器 4 为 1 时写 $8000-$FFFF 装入 $4500；
 *       锁存器 5 为 1 时 RAM 卡的 $C000-$FFFF 固定在卡的最后 16K；
 *       RAM 卡映射在 $8000-$FFFF 时，写这个范围的数据经寄存器截获后由脚本写进 RAM 卡；
 *       软驱控制器由清单声明（$4200 起写、$4300 起读）；语音、打印机尚未接入，$4600 读出 $80（语音就绪）。
 * ------------------------------------------------------------------------
 */

const MASK_ROM_SIZE = 0x80000;
const PAGE_BYTES = 0x8000;
const HALF_BYTES = 0x4000;
const RAM_SIZE = 0x20000;

function latch(ctx, number) {
  return number < 8 ? (ctx.state.latches >> number) & 1 : (ctx.state.latches2 >> (number - 8)) & 1;
}

/** 把 $8000-$FFFF 的两个 16K 窗口都挂到程序区的某两个 16K 页。 */
function showRom(ctx, low, high) {
  const lowWindow = ctx.window('prg-8000');
  const highWindow = ctx.window('prg-c000');
  lowWindow.select('prg', low);
  lowWindow.setAccess('r');
  highWindow.select('prg', high);
  highWindow.setAccess('r');
  ctx.state.ramActive = 0;
}

function showRam(ctx) {
  const page = ctx.state.page & 0x0f;
  const lower = ((page & 0x03) * PAGE_BYTES + ((page & 0x04) !== 0 ? HALF_BYTES : 0)) % RAM_SIZE;
  const upper = latch(ctx, 5) !== 0 ? RAM_SIZE - HALF_BYTES : (page * PAGE_BYTES + HALF_BYTES) % RAM_SIZE;
  const lowWindow = ctx.window('prg-8000');
  const highWindow = ctx.window('prg-c000');
  lowWindow.select('ram', 0);
  lowWindow.setOffset(lower);
  lowWindow.setAccess('rw');
  highWindow.select('ram', 0);
  highWindow.setOffset(upper);
  highWindow.setAccess('rw');
  ctx.state.ramActive = 1;
  ctx.state.ramLow = lower;
  ctx.state.ramHigh = upper;
}

function update(ctx) {
  const romSize = ctx.storage('prg').size;
  const cardPages = romSize > MASK_ROM_SIZE ? (romSize - MASK_ROM_SIZE) / PAGE_BYTES : 0;
  const page = ctx.state.page & 0x0f;
  const slotTwo = latch(ctx, 1) !== 0;
  const slotThree = latch(ctx, 0) !== 0;
  if (slotTwo && slotThree) {
    ctx.window('prg-8000').unmap();
    ctx.window('prg-c000').unmap();
    ctx.state.ramActive = 0;
  } else if (slotTwo) {
    if (cardPages === 0) {
      ctx.window('prg-8000').unmap();
      ctx.window('prg-c000').unmap();
      ctx.state.ramActive = 0;
    } else {
      const first = (MASK_ROM_SIZE / HALF_BYTES) + 2 * (page & (cardPages - 1));
      showRom(ctx, first, first + 1);
    }
  } else if (slotThree) {
    if (cardPages === 0) {
      ctx.window('prg-8000').unmap();
      ctx.window('prg-c000').unmap();
      ctx.state.ramActive = 0;
    } else {
      showRam(ctx);
    }
  } else {
    showRom(ctx, page * 2, page * 2 + 1);
  }
  ctx.nametable.set(latch(ctx, 3) !== 0 ? 'horizontal' : 'vertical');
  ctx.circuit('band').write(0, latch(ctx, 2) !== 0 || latch(ctx, 11) !== 0 ? 1 : 0);
}

function setLatch(ctx, addr) {
  const bit = 1 << ((addr >> 1) & 0x07);
  const key = (addr & 0x10) !== 0 ? 'latches2' : 'latches';
  const current = ctx.state[key];
  const next = (addr & 0x01) !== 0 ? current | bit : current & ~bit;
  if (next === current) return;
  ctx.state[key] = next;
  update(ctx);
}

export default {
  reset(ctx) {
    ctx.state.latches = 0;
    ctx.state.latches2 = 0;
    ctx.state.page = 0;
    update(ctx);
  },
  read(ctx, bus, addr) {
    if (addr <= 0x41ff) {
      setLatch(ctx, addr);
      return addr >> 8;
    }
    return addr === 0x4600 ? 0x80 : 0;
  },
  write(ctx, bus, addr, value) {
    if (addr >= 0x8000) {
      if (latch(ctx, 4) !== 0) {
        ctx.state.page = value;
        update(ctx);
      } else if (ctx.state.ramActive !== 0) {
        const base = addr < 0xc000 ? ctx.state.ramLow + (addr - 0x8000) : ctx.state.ramHigh + (addr - 0xc000);
        ctx.storage('ram').write(base % RAM_SIZE, value);
      }
    } else if (addr <= 0x41ff) {
      setLatch(ctx, addr);
    } else if (addr === 0x4500) {
      ctx.state.page = value;
      update(ctx);
    }
  }
};
