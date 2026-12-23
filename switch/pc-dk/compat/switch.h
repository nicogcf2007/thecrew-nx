// Lo poco de libnx que nombra el motor, para compilarlo en el PC
#pragma once
#include <chrono>
#include <cstdint>
#include <thread>
typedef uint32_t Result;
#define R_FAILED(r) ((r) != 0)
#define R_SUCCEEDED(r) ((r) == 0)
struct NWindow;
inline NWindow* nwindowGetDefault() { return nullptr; }
enum AppletOperationMode { AppletOperationMode_Handheld, AppletOperationMode_Console };
inline AppletOperationMode appletGetOperationMode() { return AppletOperationMode_Handheld; }
inline uint64_t armGetSystemTick() { return uint64_t(std::chrono::steady_clock::now().time_since_epoch().count()); }
inline uint64_t armTicksToNs(uint64_t t) { return t; }
inline void svcSleepThread(int64_t ns) { std::this_thread::sleep_for(std::chrono::nanoseconds(ns)); }
struct PadState {};
inline void padInitializeAny(PadState*) {}
inline void padUpdate(PadState*) {}
inline uint64_t padGetButtons(const PadState*) { return 0; }
enum : uint64_t { HidNpadButton_StickL = 1, HidNpadButton_StickR = 2 };
