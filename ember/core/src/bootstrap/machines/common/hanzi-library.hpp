/*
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
