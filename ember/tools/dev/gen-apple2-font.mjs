/*
 * ------------------------------------------------------------------------
 * 名称：gen-apple2-font.mjs
 * 说明：从苹果 II 类的视频 ROM 生成文本屏的字模源文件：node gen-apple2-font.mjs
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-29
 * 备注：输入是 reference/study_roms/apple2/Apple2e_Enhanced_Video.rom（4KB，位 0 在最左）
 *       与 Apple2_Video.rom（2KB，前 512 字节是 64 个字形，位 6 在最左）；
 *       输出两套字模：TEXT_FONT 是 ASCII $20-$7F 共 96 个字符（每行低 7 位，位 0 在最左），
 *       UPPER_TEXT_FONT 是字符码 $00-$3F 共 64 个大写字形（同样位 0 在最左），
 *       写入 core/src/logic/hardware/video-apple2/apple2-font.cpp。
 * ------------------------------------------------------------------------
 */
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const GLYPH_HEIGHT = 8;
const FIRST_CODE = 0x20;
const GLYPH_COUNT = 96;
const UPPER_COUNT = 64;

const here = path.dirname(fileURLToPath(import.meta.url));
const romDir = path.resolve(here, '../../../reference/study_roms/apple2');
const rom = fs.readFileSync(path.join(romDir, 'Apple2e_Enhanced_Video.rom'));
if (rom.length !== 4096) throw new Error('视频 ROM 的大小不对');
const upperRom = fs.readFileSync(path.join(romDir, 'Apple2_Video.rom'));
if (upperRom.length !== 2048) throw new Error('大写字形视频 ROM 的大小不对');

// ROM 里字符 $00-$3F 是 @、A-Z、符号与数字（对应字符码 $40-$7F 的前半与 $20-$3F），$60-$7F 是小写字母与符号。
const glyph = (code) => {
  const index = code >= 0x40 && code < 0x60 ? code - 0x40 : code;
  return Array.from({ length: GLYPH_HEIGHT }, (_, row) => rom[index * GLYPH_HEIGHT + row] & 0x7f);
};

// 大写字形 ROM：前 512 字节是 64 个字形（字符码 $00-$3F），每行位 6 在最左，翻转成位 0 在最左。
const reverse7 = (value) => {
  let result = 0;
  for (let bit = 0; bit < 7; bit += 1) result |= ((value >> bit) & 1) << (6 - bit);
  return result;
};
const upperGlyph = (code) => Array.from({ length: GLYPH_HEIGHT }, (_, row) => reverse7(upperRom[code * GLYPH_HEIGHT + row] & 0x7f));

const NAMES = [
  'space', '!', '"', '#', '$', '%', '&', "'", '(', ')', '*', '+', ',', '-', '.', '/',
  '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', ':', ';', '<', '=', '>', '?',
  '@', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O',
  'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', '[', 'backslash', ']', '^', '_',
  '`', 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o',
  'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z', '{', '|', '}', '~', 'DEL',
];
if (NAMES.length !== GLYPH_COUNT) throw new Error(`名称数量不对：${NAMES.length}`);
const UPPER_NAMES = [
  '@', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O',
  'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', '[', 'backslash', ']', '^', '_',
  'space', '!', '"', '#', '$', '%', '&', "'", '(', ')', '*', '+', ',', '-', '.', '/',
  '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', ':', ';', '<', '=', '>', '?',
];

const hexRow = (bytes) => bytes.map((byte) => `0x${byte.toString(16).toUpperCase().padStart(2, '0')}`).join(', ');
const lines = NAMES.map((name, index) => {
  const code = FIRST_CODE + index;
  return `    ${hexRow(glyph(code))},  // $${code.toString(16).toUpperCase()} ${name}`;
});
const upperLines = UPPER_NAMES.map((name, code) => `    ${hexRow(upperGlyph(code))},  // $${code.toString(16).toUpperCase().padStart(2, '0')} ${name}`);

const source = `/*
 * ------------------------------------------------------------------------
 * 名称：apple2-font.cpp
 * 说明：苹果 II 类文本屏的字模数据：ASCII $20 到 $7F 共 96 个字符，
 *       以及大写字形 64 个（字符码 $00 到 $3F）。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-29
 * 备注：由 tools/dev/gen-apple2-font.mjs 生成，不手改；每行只用低 7 位，位 0 在最左
 *       （5×7 点阵在第 1 到 5 列）。输入 ROM 在 reference/study_roms/apple2。
 * ------------------------------------------------------------------------
 */

#include "logic/hardware/video-apple2/apple2-font.hpp"

namespace ember::logic::hardware::apple2 {

const std::array<std::uint8_t, FONT_GLYPH_COUNT * FONT_GLYPH_HEIGHT> TEXT_FONT = {
${lines.join('\n')}
};

const std::array<std::uint8_t, UPPER_GLYPH_COUNT * FONT_GLYPH_HEIGHT> UPPER_TEXT_FONT = {
${upperLines.join('\n')}
};

}  // namespace ember::logic::hardware::apple2
`;

const target = path.resolve(here, '../../core/src/logic/hardware/video-apple2/apple2-font.cpp');
fs.writeFileSync(target, source, 'utf8');
console.log(`已写入 ${target}`);