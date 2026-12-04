#pragma once
#include <stdint.h>

namespace cfg {
constexpr int W = 240;
constexpr int H = 135;
constexpr int Hud = 14;
constexpr int Ground = 124;
// User-confirmed correction: 180 degrees from original rotation 1.
// 3 keeps display in 240x135 landscape, with USB/buttons to the LEFT.
constexpr uint8_t Rotation = 3;
// Tetris in portrait with the two physical buttons below the LCD when
// the board is turned 90 degrees counter-clockwise from its landscape pose.
constexpr uint8_t TetrisRotation = 0;
constexpr int PortraitW = 135;
constexpr int PortraitH = 240;
constexpr int PinUpper = 0;  // GPIO0 boot strap, do not hold while powering on
constexpr int PinLower = 35; // input-only, board-level pullup needed
constexpr int PinBL = 4;
constexpr uint32_t DebounceMs = 28;
constexpr uint32_t InputGuardMs = 150;
constexpr uint32_t FrameMs = 33;
constexpr uint32_t ScreensaverAfterMs = 30000; // idle time since last user input (native build)
constexpr uint32_t DeepSleepAfterMs = 300000;  // five minutes: a long TCG turn; TOTAL idle time, not time after the saver
constexpr bool DeepSleepEnabled = true; // disable if clone cannot wake on GPIO0
constexpr uint32_t ScreensaverFrameMs = 125; // 8 FPS, low activity
constexpr float Step = 1.0f / 60.0f;

// Original ESP32 1.14-inch T-Display 1S LiPo battery sensing circuit.
// Verify GPIO34/14 on TENSTAR clones before trusting the displayed capacity.
constexpr bool BatterySenseEnabled = true;
constexpr int PinBatterySense = 34;     // ADC1 input (voltage divider midpoint)
constexpr int PinBatteryEnable = 14;    // HIGH to enable divider; LOW to conserve power
constexpr float BatteryDividerRatio = 2.0f;       // Original board is 1:2
constexpr float BatteryVoltageCalibration = 1.0f; // Adjust after multimeter check
constexpr uint32_t BatterySampleIntervalMs = 10000;

}
