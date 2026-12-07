#include "app/Application.hpp"

#include <exception>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  try {
    return fc27::Application{}.run();
  } catch (const std::exception& exception) {
    MessageBoxA(nullptr, exception.what(), "FC27 Macro Studio", MB_ICONERROR);
    return 1;
  } catch (...) {
    MessageBoxA(nullptr, "FC27 Macro Studio failed to start.", "FC27 Macro Studio", MB_ICONERROR);
    return 1;
  }
}
