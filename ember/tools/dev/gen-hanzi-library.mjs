// 生成中华学习机用的汉字库卡预装数据：
//   node gen-hanzi-library.mjs <U33 文件> <U34 文件> <码表 json> <输出目录>
// 码表 json 是“两字节汉字码 -> 汉字”：键是 4 位十六进制，
// 前两位是第 1 字节（$80-$9F），后两位是第 2 字节；
// 字模取自 U33、U34 两块字库芯片（GB2312 点阵，布局与 gen-cec1-font.mjs 相同）。
// 输出 hanzi-library.hpp/.cpp：每个汉字码一条记录（槽号 + 32 字节字模），
// 槽号由汉字程序的寻址规则决定：
//   E = 第 1 字节，D = 第 2 字节；槽号 = 组 × 512 + 段 × 128 + 行 × 4 + 序，
//   组 = (E & $1F) >> 2，段 = (E & $1F) & 3，行 = D & $1F，序 = (D >> 5) & 3；
//   每个槽 32 字节，共 4096 槽（128KB）。
// 字模记录是列优先：每列 2 个字节，先上半 8 行、再下半 8 行，位 0 是最上一行；
// 画字例程跳过记录前 2 字节再取 30 字节，所以记录第 c + 1 列放字模第 c 列，
// 记录第 0 列留空。
import fs from 'node:fs';
import path from 'node:path';

const [u33Path, u34Path, codesPath, outDir] = process.argv.slice(2);
if (!u33Path || !u34Path || !codesPath || !outDir) {
  console.error('用法：node gen-hanzi-library.mjs <U33 文件> <U34 文件> <码表 json> <输出目录>');
  process.exit(1);
}

const CHIP_SIZE = 128 * 1024;
const GLYPH_BYTES = 32;
const ROW_COUNT = 16;
const u33 = fs.readFileSync(u33Path);
const u34 = fs.readFileSync(u34Path);
const codes = JSON.parse(fs.readFileSync(codesPath, 'utf8'));
for (const [name, chip] of [['U33', u33], ['U34', u34]]) {
  if (chip.length !== CHIP_SIZE) {
    console.error(`${name} 的大小应为 ${CHIP_SIZE} 字节，实际 ${chip.length}`);
    process.exit(1);
  }
}

// GB2312 的汉字 -> 字模序号 N（见 gen-cec1-font.mjs 的说明）
const decoder = new TextDecoder('gb2312');
const glyphIndexOf = new Map();
for (let high = 0xa1; high <= 0xf7; high += 1) {
  for (let low = 0xa1; low <= 0xfe; low += 1) {
    const char = decoder.decode(Uint8Array.of(high, low));
    if (char.length !== 1 || char === '\ufffd') continue;
    const zone = high - 0xa0;
    const position = low - 0xa0;
    const zoneIndex = zone <= 9 ? zone - 1 : zone - 7;
    glyphIndexOf.set(char, 256 + 94 * zoneIndex + position - 1);
  }
}

const reverseBits = (value) => {
  let result = 0;
  for (let bit = 0; bit < 8; bit += 1) if ((value >> bit) & 1) result |= 0x80 >> bit;
  return result;
};

/** 取字模第 row 行的 16 个点（位 0 在最左，先左半后右半）。 */
const glyphRow = (index, row) => {
  const left = reverseBits(u33[index * ROW_COUNT + row]);
  const right = reverseBits(u34[index * ROW_COUNT + row]);
  return left | (right << 8);
};

const entries = [];
const usedSlots = new Map();
for (const [key, char] of Object.entries(codes)) {
  const first = parseInt(key.slice(0, 2), 16);
  const second = parseInt(key.slice(2, 4), 16);
  const index = glyphIndexOf.get(char);
  if (index === undefined) {
    console.error(`码 ${key} 的字“${char}”不在 GB2312 里`);
    process.exit(1);
  }
  const slot = (((first & 0x1f) >> 2) << 9) | (((first & 0x1f) & 3) << 7) | ((second & 0x1f) << 2) | ((second >> 5) & 3);
  if (usedSlots.has(slot)) {
    console.error(`码 ${key} 与 ${usedSlots.get(slot)} 的槽号相同`);
    process.exit(1);
  }
  usedSlots.set(slot, key);
  const record = new Uint8Array(GLYPH_BYTES);
  for (let column = 0; column < 15; column += 1) {
    let top = 0;
    let bottom = 0;
    for (let row = 0; row < 8; row += 1) {
      if ((glyphRow(index, row) >> column) & 1) top |= 1 << row;
      if ((glyphRow(index, row + 8) >> column) & 1) bottom |= 1 << row;
    }
    record[(column + 1) * 2] = top;
    record[(column + 1) * 2 + 1] = bottom;
  }
  entries.push({ slot, char, record });
}
entries.sort((a, b) => a.slot - b.slot);

const header = `/*
 * ------------------------------------------------------------------------
 * 名称：hanzi-library.hpp
 * 说明：中西文 dBASE II 用的汉字库：槽 4 的 128K 内存卡出厂预装的字模。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-03
 * 备注：数据在 hanzi-library.cpp，由 tools/dev/gen-hanzi-library.mjs 按
 *       tools/dev/hanzi-library-codes.json 的汉字码表和 U33、U34 字库芯片生成，不手改；
 *       只有汉字程序用到的汉字有字模。槽号是汉字码在 128KB 卡里的字模序号（每槽 32 字节），
 *       记录是列优先点阵，细节见生成脚本。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace ember::bootstrap::hanzi_library {

/** 一个汉字的预装字模：槽号与 32 字节记录。 */
struct Glyph {
  std::uint16_t slot;
  std::array<std::uint8_t, 32> record;
};

/** 全部预装字模，按槽号从小到大排列。 */
extern const std::span<const Glyph> GLYPHS;

}  // namespace ember::bootstrap::hanzi_library
`;

const rows = entries.map(({ slot, char, record }) => {
  const bytes = Array.from(record, (value) => `0x${value.toString(16).padStart(2, '0')}`).join(', ');
  return `    // ${char}\n    {${slot}, {${bytes}}},`;
});
const source = `/*
 * ------------------------------------------------------------------------
 * 名称：hanzi-library.cpp
 * 说明：中西文 dBASE II 用的汉字库预装数据（共 ${entries.length} 个汉字）。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-03
 * 备注：由 tools/dev/gen-hanzi-library.mjs 生成，不手改。
 * ------------------------------------------------------------------------
 */

#include "hanzi-library.hpp"

namespace ember::bootstrap::hanzi_library {

namespace {

const std::array<Glyph, ${entries.length}> TABLE{{
${rows.join('\n')}
}};

}  // namespace

const std::span<const Glyph> GLYPHS{TABLE};

}  // namespace ember::bootstrap::hanzi_library
`;

fs.mkdirSync(outDir, { recursive: true });
fs.writeFileSync(path.join(outDir, 'hanzi-library.hpp'), header);
fs.writeFileSync(path.join(outDir, 'hanzi-library.cpp'), source);
console.log(`已生成 ${entries.length} 个汉字`);
