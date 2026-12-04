/*
 * ------------------------------------------------------------------------
 * 名称：mouse-ps2.cpp
 * 说明：直接接在输入口线上的 PS/2 鼠标的实现，见 mouse-ps2.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：时钟约 11 kHz，在 PS/2 的范围内；程序用循环等边沿，每圈约 14 个 CPU 周期，
 *       所以时钟的每半个周期取 80 个 CPU 周期，程序来得及在边沿之后响应。
 * ------------------------------------------------------------------------
 */

#include "logic/hardware/mouse-ps2/mouse-ps2.hpp"

#include <algorithm>

namespace ember::logic::hardware {

namespace {

/** 时钟半个周期与一个周期的 CPU 周期数。 */
constexpr std::uint64_t HALF_PERIOD = 80;
constexpr std::uint64_t PERIOD = HALF_PERIOD * 2;
/** 主机拉低数据线到鼠标给第一个时钟脉冲的间隔。 */
constexpr std::uint64_t REQUEST_DELAY = 40;
/** 应答之后到回应的第一个字节的间隔。 */
constexpr std::uint64_t REPLY_DELAY = 400;
/** 回应的字节之间的间隔。 */
constexpr std::uint64_t BYTE_GAP = 200;
/** 回应里一个字节占的 CPU 周期数：11 位加字节间隔。 */
constexpr std::uint64_t FRAME_CYCLES = PERIOD * 11 + BYTE_GAP;
/** 界面一次送来的位移放完所用的 CPU 周期数，约一帧。 */
constexpr std::uint64_t RELEASE_CYCLES = 29000;

constexpr std::uint8_t COMMAND_RESET = 0xFF;
constexpr std::uint8_t COMMAND_READ_DATA = 0xEB;
constexpr std::uint8_t COMMAND_GET_DEVICE_ID = 0xF2;
constexpr std::uint8_t ACKNOWLEDGE = 0xFA;

/** 数据字节的奇校验位：1 的个数为偶数时校验位为 1。 */
std::uint8_t oddParity(std::uint8_t value) {
  unsigned ones = 0;
  for (unsigned bit = 0; bit < 8; ++bit) ones += (value >> bit) & 1U;
  return (ones & 1U) != 0 ? 0 : 1;
}

}  // namespace

/** 总线回到空闲，位移、回应、按键全部清空。 */
void MousePs2::reset() {
  state_ = State::Idle;
  out_ = 0x05;
  requestAt_ = 0;
  requestPending_ = false;
  receiveStart_ = 0;
  receiveNext_ = 1;
  receiveBits_ = 0;
  transmitStart_ = 0;
  transmitLength_ = 0;
  transmitData_.fill(0);
  accumulatedX_ = 0;
  accumulatedY_ = 0;
  windowX_ = 0;
  windowY_ = 0;
  releasedX_ = 0;
  releasedY_ = 0;
  windowStart_ = 0;
  replyX_ = 0;
  replyY_ = 0;
  buttons_ = 0;
}

/** 新到的位移成为新的放出窗口，上一个窗口里还没放出的部分先并入累积。 */
void MousePs2::addMovement(int dx, int dy, std::uint64_t now) {
  if (dx == 0 && dy == 0) return;
  accumulatedX_ += windowX_ - releasedX_;
  accumulatedY_ += windowY_ - releasedY_;
  windowX_ = dx;
  windowY_ = dy;
  releasedX_ = 0;
  releasedY_ = 0;
  windowStart_ = now;
}

/** 按到达之后经过的时间比例，把窗口里的位移放进累积；时刻早于到达时刻时一点也不放。 */
void MousePs2::releaseMovement(std::uint64_t now) {
  const double part = now <= windowStart_ ? 0.0 : now >= windowStart_ + RELEASE_CYCLES ? 1.0 : static_cast<double>(now - windowStart_) / static_cast<double>(RELEASE_CYCLES);
  const int x = static_cast<int>(windowX_ * part);
  const int y = static_cast<int>(windowY_ * part);
  accumulatedX_ += x - releasedX_;
  accumulatedY_ += y - releasedY_;
  releasedX_ = x;
  releasedY_ = y;
}

void MousePs2::move(int dx, int dy, std::uint8_t buttons, std::uint64_t now) {
  addMovement(dx, dy, now);
  buttons_ = buttons;
}

/** 第 index 个时钟脉冲的下降沿时刻，index 从 1 数起。 */
std::uint64_t MousePs2::receiveFall(unsigned index) const { return receiveStart_ + static_cast<std::uint64_t>(index - 1) * PERIOD; }

/** 第 index 个时钟脉冲的上升沿时刻。 */
std::uint64_t MousePs2::receiveRise(unsigned index) const { return receiveFall(index) + HALF_PERIOD; }

/** 排一个回应：从 at 起逐个字节发送。 */
void MousePs2::reply(std::uint64_t at, std::initializer_list<std::uint8_t> bytes) {
  transmitLength_ = 0;
  for (const std::uint8_t byte : bytes) transmitData_[transmitLength_++] = byte;
  transmitStart_ = at;
  state_ = State::Transmit;
}

/** 取消还没送完的回应：它带着的位移退回累积。 */
void MousePs2::cancelReply() {
  if (state_ == State::Transmit) {
    accumulatedX_ += replyX_;
    accumulatedY_ += replyY_;
  }
  replyX_ = 0;
  replyY_ = 0;
}

/** 把累积的位移取一份（每个方向限在 -127 到 127）装成三字节的包，取走的部分从累积里扣掉。 */
void MousePs2::packReadData(std::array<std::uint8_t, 3>& packet) {
  const int dx = std::clamp(accumulatedX_, -127, 127);
  const int dy = std::clamp(-accumulatedY_, -127, 127);
  accumulatedX_ -= dx;
  accumulatedY_ += dy;
  replyX_ = dx;
  replyY_ = -dy;
  int first = dy;
  int second = dx;
  if (xFirst_) {
    first = -dx;
    second = -dy;
  }
  packet[0] = static_cast<std::uint8_t>(0x08 | ((buttons_ & BUTTON_RIGHT) != 0 ? 0x01 : 0) | ((buttons_ & BUTTON_LEFT) != 0 ? 0x02 : 0) | ((buttons_ & BUTTON_MIDDLE) != 0 ? 0x04 : 0) |
                                       (first < 0 ? 0x10 : 0) | (second < 0 ? 0x20 : 0));
  packet[1] = static_cast<std::uint8_t>(first);
  packet[2] = static_cast<std::uint8_t>(second);
}

/** 收到一个命令：按命令排回应，at 是命令收完的时刻，now 是现在。 */
void MousePs2::receiveCommand(std::uint8_t command, std::uint64_t at, std::uint64_t now) {
  at += REPLY_DELAY;
  replyX_ = 0;
  replyY_ = 0;
  switch (command) {
    case COMMAND_READ_DATA: {
      releaseMovement(now);
      std::array<std::uint8_t, 3> packet{};
      packReadData(packet);
      reply(at, {ACKNOWLEDGE, packet[0], packet[1], packet[2]});
      break;
    }
    case COMMAND_RESET:
      reply(at, {ACKNOWLEDGE, 0xAA, 0x00});
      break;
    case COMMAND_GET_DEVICE_ID:
      reply(at, {ACKNOWLEDGE, 0x00});
      break;
    default:
      reply(at, {ACKNOWLEDGE});
      break;
  }
}

/** 把总线推进到 now：处理主机的请求、收完命令、送完回应；主机的数据线取自上一次写之后的状态。 */
void MousePs2::advance(std::uint64_t now) {
  while (true) {
    switch (state_) {
      case State::Idle:
        if (requestPending_ && now >= requestAt_) {
          requestPending_ = false;
          state_ = State::Receive;
          receiveStart_ = requestAt_;
          receiveNext_ = 1;
          receiveBits_ = 0;
          continue;
        }
        return;

      case State::Receive:
        while (receiveNext_ <= 11 && receiveRise(receiveNext_) <= now) {
          const std::uint16_t bit = hostHoldsDataLow() ? 0 : 1;
          if (receiveNext_ == 1 && bit != 0) {
            // 第一个时钟之前主机就放开了数据线：没有东西要收。
            state_ = State::Idle;
            return;
          }
          receiveBits_ = static_cast<std::uint16_t>(receiveBits_ | (bit << (receiveNext_ - 1)));
          ++receiveNext_;
        }
        if (receiveNext_ > 11 && receiveRise(12) <= now) {
          const auto command = static_cast<std::uint8_t>(receiveBits_ >> 1);
          const std::uint8_t parity = static_cast<std::uint8_t>((receiveBits_ >> 9) & 1U);
          state_ = State::Idle;
          if (parity == oddParity(command)) receiveCommand(command, receiveRise(12), now);
          continue;
        }
        return;

      case State::Transmit:
        if (now >= transmitStart_ + FRAME_CYCLES * transmitLength_) {
          replyX_ = 0;
          replyY_ = 0;
          state_ = State::Idle;
          continue;
        }
        return;
    }
  }
}

/** 时钟线现在是否为低：收命令时在每个脉冲的低电平段，发回应时在每位的后半段。 */
bool MousePs2::isClockLow(std::uint64_t now) const {
  if (state_ == State::Receive) {
    for (unsigned index = 1; index <= 12; ++index) {
      if (now >= receiveFall(index) && now < receiveRise(index)) return true;
    }
  } else if (state_ == State::Transmit && now >= transmitStart_) {
    const std::uint64_t offset = (now - transmitStart_) % FRAME_CYCLES;
    return offset < PERIOD * 11 && (offset % PERIOD) >= HALF_PERIOD;
  }
  return false;
}

/** 鼠标现在是否把数据线拉低：收命令时第 12 个脉冲是应答，发回应时按起始位、数据位、校验位给出。 */
bool MousePs2::isMouseHoldingDataLow(std::uint64_t now) const {
  if (state_ == State::Receive) return now >= receiveFall(12) && now < receiveRise(12);
  if (state_ == State::Transmit && now >= transmitStart_) {
    const std::uint64_t elapsed = now - transmitStart_;
    const std::uint8_t byte = transmitData_[elapsed / FRAME_CYCLES];
    const auto bit = static_cast<unsigned>((elapsed % FRAME_CYCLES) / PERIOD);
    if (bit == 0) return true;
    if (bit <= 8) return ((byte >> (bit - 1)) & 1U) == 0;
    if (bit == 9) return oddParity(byte) == 0;
  }
  return false;
}

/** 主机写 $4016：先把鼠标推进到现在，再记下新的线电平；数据线被主机拉低就是一次发送请求。 */
void MousePs2::write(std::uint8_t value, std::uint64_t now) {
  advance(now);
  const bool wasLow = hostHoldsDataLow();
  out_ = value;
  if (hostHoldsDataLow() && !wasLow && state_ != State::Receive) {
    // 发送请求优先于鼠标本来要说的话。
    cancelReply();
    state_ = State::Idle;
    requestPending_ = true;
    requestAt_ = now + REQUEST_DELAY;
  } else if (!hostHoldsDataLow()) {
    requestPending_ = false;
  }
}

/** 主机读 $4017 位 0：位 2 为 0 读时钟线，为 1 读数据线（鼠标与主机谁拉低都算低）。 */
bool MousePs2::read(std::uint64_t now) {
  advance(now);
  return (out_ & 0x04U) != 0 ? (isMouseHoldingDataLow(now) || hostHoldsDataLow()) : isClockLow(now);
}

}  // namespace ember::logic::hardware
