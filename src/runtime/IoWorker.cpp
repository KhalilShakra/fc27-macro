#include "runtime/IoWorker.hpp"

#include "input/DualSenseReader.hpp"
#include "macro/MacroEngine.hpp"
#include "math/AxisMap.hpp"
#include "math/StickProcessor.hpp"
#include "math/TriggerProcessor.hpp"
#include "output/VirtualDs4.hpp"
#include "remap/RemapEngine.hpp"
#include "skills/SkillPlayer.hpp"

#include <chrono>
#include <utility>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <timeapi.h>

namespace fc27 {
namespace {

struct TimerResolution {
  explicit TimerResolution(UINT period) : period_(period) { timeBeginPeriod(period_); }
  ~TimerResolution() { timeEndPeriod(period_); }
  TimerResolution(const TimerResolution&) = delete;
  TimerResolution& operator=(const TimerResolution&) = delete;
  UINT period_;
};

void waitForTick(const LARGE_INTEGER& tickStart, const LARGE_INTEGER& frequency, std::stop_token stop,
                 bool& overrun) {
  const int64_t budget = frequency.QuadPart / 1000;
  for (;;) {
    if (stop.stop_requested()) {
      return;
    }
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    const int64_t spent = now.QuadPart - tickStart.QuadPart;
    if (spent >= budget) {
      overrun = spent > budget + (frequency.QuadPart / 5000);
      return;
    }
    if (budget - spent > frequency.QuadPart / 2500) {
      Sleep(0);
    }
  }
}

}  // namespace

IoWorker::IoWorker() {
  thread_ = std::jthread([this](std::stop_token stop) { threadMain(std::move(stop)); });
}

IoWorker::~IoWorker() = default;

void IoWorker::publishProfile(const Profile& profile) noexcept {
  profiles_.store(profile);
}

ControllerState IoWorker::telemetry() const noexcept {
  return telemetry_.load();
}

void IoWorker::threadMain(std::stop_token stop) noexcept {
  const TimerResolution resolution(1);
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

  DualSenseReader reader;
  VirtualDs4 pad;
  MacroEngine macros;
  SkillPlayer skills;

  Profile profile = makeDefaultProfile();
  uint32_t profileSequence = 0;
  PhysicalInput physical = neutralInput();
  bool wasConnected = false;

  LARGE_INTEGER frequency{};
  QueryPerformanceFrequency(&frequency);
  if (frequency.QuadPart <= 0) {
    return;
  }

  LARGE_INTEGER previous{};
  QueryPerformanceCounter(&previous);
  LARGE_INTEGER windowStart = previous;
  LARGE_INTEGER lastPacket{};
  double loopHz = 1000.0;
  double inputHz = 0.0;
  uint64_t ticks = 0;
  uint64_t overruns = 0;
  uint32_t packetsInWindow = 0;
  bool sawPacket = false;

  while (!stop.stop_requested()) {
    LARGE_INTEGER tickStart{};
    QueryPerformanceCounter(&tickStart);
    const auto chronoStart = std::chrono::high_resolution_clock::now();

    const int64_t elapsedTicks = tickStart.QuadPart - previous.QuadPart;
    previous = tickStart;
    double dtSeconds = static_cast<double>(elapsedTicks) / static_cast<double>(frequency.QuadPart);
    if (dtSeconds <= 0.0 || dtSeconds > 0.05) {
      dtSeconds = 0.001;
    }
    uint32_t dtMicros = static_cast<uint32_t>(dtSeconds * 1000000.0);
    if (dtMicros == 0) {
      dtMicros = 1000;
    } else if (dtMicros > 5000) {
      dtMicros = 5000;
    }

    try {
      const uint32_t sequence = profiles_.sequence();
      if (sequence != profileSequence) {
        profile = profiles_.load();
        profileSequence = profiles_.sequence();
      }

      const bool fresh = reader.poll(physical);
      if (!reader.connected()) {
        if (wasConnected) {
          macros.reset();
        }
        wasConnected = false;
        physical = neutralInput();
        sawPacket = false;
      } else {
        wasConnected = true;
        if (fresh) {
          ++packetsInWindow;
          QueryPerformanceCounter(&lastPacket);
          sawPacket = true;
        }
      }

      float outLx = 0.0f;
      float outLy = 0.0f;
      float outRx = 0.0f;
      float outRy = 0.0f;
      float outL2 = 0.0f;
      float outR2 = 0.0f;
      uint32_t outButtons = 0;
      char skillStatus[64] = "Skills off";
      char macroStatus[64] = "Macros idle";
      if (reader.connected()) {
        const Vec2 left = StickProcessor::process(physical.lx, physical.ly, profile.left);
        const Vec2 right = StickProcessor::process(physical.rx, physical.ry, profile.right);
        outL2 = TriggerProcessor::process(physical.l2, profile.l2);
        outR2 = TriggerProcessor::process(physical.r2, profile.r2);
        uint32_t added = 0;
        uint32_t suppress = 0;
        outLx = left.x;
        outLy = left.y;
        outRx = right.x;
        outRy = right.y;
        if (profile.swapSticks) {
          std::swap(outLx, outRx);
          std::swap(outLy, outRy);
        }
        const float faceX = outLx;
        const float faceY = outLy;
        const float aimX = outRx;
        const float aimY = outRy;
        macros.update(profile, physical.buttons, faceX, faceY, dtMicros, added, suppress, outLx, outLy, outRx, outRy,
                      macroStatus, sizeof(macroStatus));
        RemapEngine::apply(profile, physical.buttons, suppress, added, outL2, outR2, outButtons);
        const bool hadL2 = buttonDown(outButtons, Button::L2);
        const bool hadR2 = buttonDown(outButtons, Button::R2);
        skills.update(profile.skills, faceX, faceY, aimX, aimY, dtMicros, outRx, outRy, outLx, outLy, outButtons,
                      skillStatus, sizeof(skillStatus));
        // Skill buttons are applied after the trigger curve. A held L2 or R2 has to pull the analog axis too.
        if (buttonDown(outButtons, Button::L2) && !hadL2) {
          outL2 = 1.0f;
        }
        if (buttonDown(outButtons, Button::R2) && !hadR2) {
          outR2 = 1.0f;
        }
      }

      if (profile.outputEnabled && reader.connected()) {
        pad.submit(outLx, outLy, outRx, outRy, outL2, outR2, outButtons);
      } else {
        pad.submit(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0);
      }

      bool overrun = false;
      waitForTick(tickStart, frequency, stop, overrun);
      if (overrun) {
        ++overruns;
      }

      const auto chronoEnd = std::chrono::high_resolution_clock::now();
      const double tickMicros = std::chrono::duration<double, std::micro>(chronoEnd - chronoStart).count();
      loopHz = loopHz * 0.9 + (1.0 / dtSeconds) * 0.1;
      ++ticks;

      LARGE_INTEGER now{};
      QueryPerformanceCounter(&now);
      if (now.QuadPart - windowStart.QuadPart >= frequency.QuadPart) {
        inputHz = static_cast<double>(packetsInWindow) * static_cast<double>(frequency.QuadPart) /
                  static_cast<double>(now.QuadPart - windowStart.QuadPart);
        packetsInWindow = 0;
        windowStart = now;
      }

      ControllerState state{};
      state.physicalConnected = reader.connected();
      state.virtualConnected = pad.connected();
      state.outputEnabled = profile.outputEnabled;
      state.reportId = physical.reportId;
      state.sequence = physical.sequence;
      state.packetSequence = physical.sequence;
      state.ticks = ticks;
      state.overruns = overruns;
      state.loopHz = loopHz;
      state.inputHz = inputHz;
      state.tickMicros = tickMicros;
      if (sawPacket) {
        state.reportAgeMicros = static_cast<double>(now.QuadPart - lastPacket.QuadPart) * 1000000.0 /
                                static_cast<double>(frequency.QuadPart);
      }
      state.rawLx = physical.rawLx;
      state.rawLy = physical.rawLy;
      state.rawRx = physical.rawRx;
      state.rawRy = physical.rawRy;
      state.rawL2 = physical.rawL2;
      state.rawR2 = physical.rawR2;
      state.physLx = physical.lx;
      state.physLy = physical.ly;
      state.physRx = physical.rx;
      state.physRy = physical.ry;
      state.physL2 = physical.l2;
      state.physR2 = physical.r2;
      state.physButtons = reader.connected() ? physical.buttons : 0;
      state.outLx = outLx;
      state.outLy = outLy;
      state.outRx = outRx;
      state.outRy = outRy;
      state.outL2 = outL2;
      state.outR2 = outR2;
      state.outButtons = outButtons;
      state.outLxByte = toDs4Axis(outLx);
      state.outLyByte = toDs4AxisY(outLy);
      state.outRxByte = toDs4Axis(outRx);
      state.outRyByte = toDs4AxisY(outRy);
      state.outL2Byte = toDs4Trigger(outL2);
      state.outR2Byte = toDs4Trigger(outR2);
      copyText(state.physicalStatus, sizeof(state.physicalStatus), reader.status());
      copyText(state.virtualStatus, sizeof(state.virtualStatus), pad.status());
      copyText(state.skillStatus, sizeof(state.skillStatus), skillStatus);
      copyText(state.macroStatus, sizeof(state.macroStatus), macroStatus);
      telemetry_.store(state);
    } catch (...) {
      ControllerState state = telemetry_.load();
      copyText(state.physicalStatus, sizeof(state.physicalStatus), "Input thread caught an unexpected error");
      telemetry_.store(state);
      Sleep(1);
    }
  }
}

}  // namespace fc27
