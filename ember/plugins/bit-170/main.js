/*
 * ------------------------------------------------------------------------
 * 名称：main.js
 * 说明：比特学习卡的寄存器逻辑：$5000 的页选择（整页或每 1K 换位）、镜像与位图文字开关。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：$8000-$FFFF 分成 32 个 1K 窗口，每个窗口单独换页：位 4 为 1 时是下半 256K 的 32K 页，位 4 为 0 时是上半 256K 里
 *       每个 8K 块的最后 1K；位 4 为 0 且位 6 为 1 时前 8 个窗口换成一个 8K 页。寄存器按地址位 8-10 译码，只有第 0 号生效；
 *       读 $5000-$5FFF 返回 $28。
 * ------------------------------------------------------------------------
 */

const WINDOW_COUNT = 32;

function update(ctx) {
  const reg = ctx.state.reg;
  const blocks = ctx.storage('prg').size >> 10;
  for (let i = 0; i < WINDOW_COUNT; i++) {
    let block;
    if ((reg & 0x10) !== 0) {
      block = (reg & 0x07) * 32 + i;
    } else if ((reg & 0x40) !== 0 && i < 8) {
      block = (((reg & 0x0f) | 0x20 | ((reg & 0x20) >> 1)) * 8) + i;
    } else {
      block = 0x107 | (i << 3);
    }
    ctx.window('prg-' + i).setBank(block % blocks);
  }
  ctx.nametable.set((reg & 0x18) === 0x18 ? 'horizontal' : 'vertical');
  ctx.circuit('text').write(0, reg & 0x80);
}

export default {
  reset(ctx) {
    ctx.state.reg = 0;
    update(ctx);
  },
  read() {
    return 0x28;
  },
  write(ctx, bus, addr, value) {
    if (((addr >> 8) & 0x07) !== 0) return;
    ctx.state.reg = value;
    update(ctx);
  }
};
