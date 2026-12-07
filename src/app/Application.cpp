#include "app/Application.hpp"

#include "profile/ProfileStore.hpp"
#include "runtime/IoWorker.hpp"
#include "ui/Studio.hpp"

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include <d3d11.h>
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")

#include <filesystem>
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

namespace fc27 {
namespace {

ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
IDXGISwapChain* g_swapChain = nullptr;
ID3D11RenderTargetView* g_renderTarget = nullptr;
UINT g_resizeWidth = 0;
UINT g_resizeHeight = 0;
bool g_occluded = false;

struct Session {
  Profile profile = makeDefaultProfile();
  bool resetLayout = false;
  HWND hwnd = nullptr;
};

Session* g_session = nullptr;

void createRenderTarget() {
  ID3D11Texture2D* backBuffer = nullptr;
  g_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
  g_device->CreateRenderTargetView(backBuffer, nullptr, &g_renderTarget);
  backBuffer->Release();
}

void cleanupRenderTarget() {
  if (g_renderTarget != nullptr) {
    g_renderTarget->Release();
    g_renderTarget = nullptr;
  }
}

bool createDevice(HWND hwnd) {
  DXGI_SWAP_CHAIN_DESC description{};
  description.BufferCount = 2;
  description.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  description.BufferDesc.RefreshRate.Numerator = 60;
  description.BufferDesc.RefreshRate.Denominator = 1;
  description.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
  description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  description.OutputWindow = hwnd;
  description.SampleDesc.Count = 1;
  description.Windowed = TRUE;
  description.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

  const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
  D3D_FEATURE_LEVEL created = D3D_FEATURE_LEVEL_11_0;
  HRESULT result = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2,
                                                 D3D11_SDK_VERSION, &description, &g_swapChain, &g_device, &created,
                                                 &g_context);
  if (result == DXGI_ERROR_UNSUPPORTED) {
    result = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2, D3D11_SDK_VERSION,
                                           &description, &g_swapChain, &g_device, &created, &g_context);
  }
  if (result != S_OK) {
    return false;
  }

  IDXGIFactory* factory = nullptr;
  if (SUCCEEDED(g_swapChain->GetParent(IID_PPV_ARGS(&factory)))) {
    factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    factory->Release();
  }
  createRenderTarget();
  return true;
}

void cleanupDevice() {
  cleanupRenderTarget();
  if (g_swapChain != nullptr) {
    g_swapChain->Release();
    g_swapChain = nullptr;
  }
  if (g_context != nullptr) {
    g_context->Release();
    g_context = nullptr;
  }
  if (g_device != nullptr) {
    g_device->Release();
    g_device = nullptr;
  }
}

void applyTheme(float scale) {
  ImGuiStyle& style = ImGui::GetStyle();
  ImGui::StyleColorsDark();

  style.WindowRounding = 8.0f;
  style.ChildRounding = 8.0f;
  style.FrameRounding = 6.0f;
  style.GrabRounding = 6.0f;
  style.PopupRounding = 8.0f;
  style.ScrollbarRounding = 8.0f;
  style.TabRounding = 6.0f;
  style.WindowBorderSize = 1.0f;
  style.ChildBorderSize = 1.0f;
  style.FrameBorderSize = 0.0f;
  style.PopupBorderSize = 1.0f;
  style.TabBorderSize = 0.0f;
  style.TabBarBorderSize = 0.0f;
  style.TabBarOverlineSize = 2.0f;
  style.WindowPadding = ImVec2(16.0f, 14.0f);
  style.FramePadding = ImVec2(12.0f, 7.0f);
  style.ItemSpacing = ImVec2(10.0f, 8.0f);
  style.ItemInnerSpacing = ImVec2(8.0f, 6.0f);
  style.CellPadding = ImVec2(8.0f, 6.0f);
  style.ScrollbarSize = 12.0f;
  style.GrabMinSize = 14.0f;
  style.DockingSeparatorSize = 8.0f;
  style.WindowMenuButtonPosition = ImGuiDir_None;
  style.WindowTitleAlign = ImVec2(0.0f, 0.5f);

  const ImVec4 canvas(0.055f, 0.058f, 0.070f, 1.0f);
  const ImVec4 panel(0.086f, 0.090f, 0.110f, 1.0f);
  const ImVec4 elevated(0.120f, 0.128f, 0.152f, 1.0f);
  const ImVec4 line(0.20f, 0.21f, 0.25f, 1.0f);
  const ImVec4 gold(0.878f, 0.694f, 0.353f, 1.0f);
  const ImVec4 goldHot(0.95f, 0.80f, 0.48f, 1.0f);
  const ImVec4 goldSoft(0.28f, 0.22f, 0.13f, 1.0f);

  ImVec4* colors = style.Colors;
  colors[ImGuiCol_Text] = ImVec4(0.94f, 0.95f, 0.96f, 1.0f);
  colors[ImGuiCol_TextDisabled] = ImVec4(0.58f, 0.60f, 0.66f, 1.0f);
  colors[ImGuiCol_WindowBg] = panel;
  colors[ImGuiCol_ChildBg] = ImVec4(0.10f, 0.105f, 0.125f, 1.0f);
  colors[ImGuiCol_PopupBg] = ImVec4(0.10f, 0.11f, 0.13f, 0.98f);
  colors[ImGuiCol_Border] = line;
  colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
  colors[ImGuiCol_FrameBg] = elevated;
  colors[ImGuiCol_FrameBgHovered] = ImVec4(0.16f, 0.15f, 0.13f, 1.0f);
  colors[ImGuiCol_FrameBgActive] = goldSoft;
  colors[ImGuiCol_TitleBg] = canvas;
  colors[ImGuiCol_TitleBgActive] = ImVec4(0.07f, 0.075f, 0.09f, 1.0f);
  colors[ImGuiCol_TitleBgCollapsed] = canvas;
  colors[ImGuiCol_MenuBarBg] = canvas;
  colors[ImGuiCol_ScrollbarBg] = ImVec4(0.06f, 0.065f, 0.08f, 1.0f);
  colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.24f, 0.26f, 0.31f, 1.0f);
  colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.34f, 0.32f, 0.26f, 1.0f);
  colors[ImGuiCol_ScrollbarGrabActive] = gold;
  colors[ImGuiCol_CheckMark] = goldHot;
  colors[ImGuiCol_SliderGrab] = gold;
  colors[ImGuiCol_SliderGrabActive] = goldHot;
  colors[ImGuiCol_Button] = elevated;
  colors[ImGuiCol_ButtonHovered] = ImVec4(0.30f, 0.24f, 0.14f, 1.0f);
  colors[ImGuiCol_ButtonActive] = ImVec4(0.40f, 0.30f, 0.14f, 1.0f);
  colors[ImGuiCol_Header] = ImVec4(0.22f, 0.18f, 0.11f, 1.0f);
  colors[ImGuiCol_HeaderHovered] = ImVec4(0.32f, 0.25f, 0.13f, 1.0f);
  colors[ImGuiCol_HeaderActive] = ImVec4(0.40f, 0.30f, 0.14f, 1.0f);
  colors[ImGuiCol_Separator] = line;
  colors[ImGuiCol_SeparatorHovered] = gold;
  colors[ImGuiCol_SeparatorActive] = goldHot;
  colors[ImGuiCol_ResizeGrip] = ImVec4(0.24f, 0.26f, 0.31f, 0.4f);
  colors[ImGuiCol_ResizeGripHovered] = gold;
  colors[ImGuiCol_ResizeGripActive] = goldHot;
  colors[ImGuiCol_Tab] = canvas;
  colors[ImGuiCol_TabHovered] = goldSoft;
  colors[ImGuiCol_TabSelected] = panel;
  colors[ImGuiCol_TabSelectedOverline] = gold;
  colors[ImGuiCol_TabDimmed] = canvas;
  colors[ImGuiCol_TabDimmedSelected] = panel;
  colors[ImGuiCol_TabDimmedSelectedOverline] = ImVec4(0.45f, 0.38f, 0.22f, 1.0f);
  colors[ImGuiCol_DockingPreview] = ImVec4(0.878f, 0.694f, 0.353f, 0.35f);
  colors[ImGuiCol_DockingEmptyBg] = canvas;
  colors[ImGuiCol_PlotLines] = gold;
  colors[ImGuiCol_PlotLinesHovered] = goldHot;
  colors[ImGuiCol_PlotHistogram] = gold;
  colors[ImGuiCol_TextSelectedBg] = ImVec4(0.878f, 0.694f, 0.353f, 0.28f);
  colors[ImGuiCol_NavCursor] = gold;
  colors[ImGuiCol_TableHeaderBg] = ImVec4(0.07f, 0.075f, 0.09f, 1.0f);
  colors[ImGuiCol_TableBorderStrong] = line;
  colors[ImGuiCol_TableBorderLight] = ImVec4(0.16f, 0.17f, 0.20f, 1.0f);
  colors[ImGuiCol_TableRowBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
  colors[ImGuiCol_TableRowBgAlt] = ImVec4(1.0f, 1.0f, 1.0f, 0.025f);
  style.ScaleAllSizes(scale);
  style.FontScaleDpi = scale;
}

LRESULT WINAPI windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  if (ImGui_ImplWin32_WndProcHandler(hwnd, message, wParam, lParam)) {
    return 1;
  }
  switch (message) {
    case WM_HOTKEY:
      if (wParam == 1 && g_session != nullptr) {
        g_session->profile.outputEnabled = !g_session->profile.outputEnabled;
      }
      return 0;
    case WM_SIZE:
      if (wParam == SIZE_MINIMIZED) {
        return 0;
      }
      g_resizeWidth = LOWORD(lParam);
      g_resizeHeight = HIWORD(lParam);
      return 0;
    case WM_SYSCOMMAND:
      if ((wParam & 0xfff0) == SC_KEYMENU) {
        return 0;
      }
      break;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      break;
  }
  return DefWindowProcW(hwnd, message, wParam, lParam);
}

void updateTitle(HWND hwnd, bool outputEnabled) {
  SetWindowTextW(hwnd, outputEnabled ? L"FC27 Macro Studio - virtual DS4 live" : L"FC27 Macro Studio - virtual DS4 muted");
}

}  // namespace

int Application::run() {
  ImGui_ImplWin32_EnableDpiAwareness();
  const float scale = ImGui_ImplWin32_GetDpiScaleForMonitor(MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY));

  WNDCLASSEXW windowClass{};
  windowClass.cbSize = sizeof(windowClass);
  windowClass.style = CS_CLASSDC;
  windowClass.lpfnWndProc = windowProc;
  windowClass.hInstance = GetModuleHandleW(nullptr);
  windowClass.lpszClassName = L"Fc27MacroStudio";
  RegisterClassExW(&windowClass);

  HWND hwnd = CreateWindowW(windowClass.lpszClassName, L"FC27 Macro Studio", WS_OVERLAPPEDWINDOW, 80, 60,
                            static_cast<int>(1480 * scale), static_cast<int>(920 * scale), nullptr, nullptr,
                            windowClass.hInstance, nullptr);
  if (hwnd == nullptr || !createDevice(hwnd)) {
    cleanupDevice();
    UnregisterClassW(windowClass.lpszClassName, windowClass.hInstance);
    MessageBoxW(nullptr, L"DirectX 11 could not start.", L"FC27 Macro Studio", MB_ICONERROR);
    return 1;
  }

  ShowWindow(hwnd, SW_SHOWDEFAULT);
  UpdateWindow(hwnd);
  const BOOL useDarkTitle = TRUE;
  DwmSetWindowAttribute(hwnd, 20, &useDarkTitle, sizeof(useDarkTitle));
  DwmSetWindowAttribute(hwnd, 19, &useDarkTitle, sizeof(useDarkTitle));
  const COLORREF caption = RGB(14, 15, 18);
  const COLORREF captionText = RGB(240, 242, 245);
  const COLORREF border = RGB(51, 54, 64);
  DwmSetWindowAttribute(hwnd, 35, &caption, sizeof(caption));
  DwmSetWindowAttribute(hwnd, 36, &captionText, sizeof(captionText));
  DwmSetWindowAttribute(hwnd, 34, &border, sizeof(border));
  SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
  RegisterHotKey(hwnd, 1, MOD_NOREPEAT, VK_F8);

  ProfileStore store;
  Session session;
  session.hwnd = hwnd;
  g_session = &session;

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
  io.ConfigDpiScaleFonts = true;
  io.ConfigDpiScaleViewports = true;
  ImFontConfig fontConfig;
  fontConfig.OversampleH = 3;
  fontConfig.OversampleV = 2;
  fontConfig.PixelSnapH = false;
  ImFont* uiFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 17.0f, &fontConfig);
  if (uiFont == nullptr) {
    ImFontConfig fallback;
    fallback.SizePixels = 17.0f;
    uiFont = io.Fonts->AddFontDefaultVector(&fallback);
  }
  if (uiFont != nullptr) {
    io.FontDefault = uiFont;
  }
  applyTheme(scale);

  const std::filesystem::path iniFile = store.root() / L"fc27_layout.ini";
  const std::string iniPath = pathToUtf8(iniFile);
  io.IniFilename = iniPath.c_str();
  const bool buildInitialLayout = !std::filesystem::exists(iniFile);

  ImGui_ImplWin32_Init(hwnd);
  ImGui_ImplDX11_Init(g_device, g_context);

  IoWorker worker;
  worker.publishProfile(session.profile);
  Studio studio;
  bool buildLayout = buildInitialLayout;
  bool outputEnabled = session.profile.outputEnabled;
  updateTitle(hwnd, outputEnabled);

  bool running = true;
  while (running) {
    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
      TranslateMessage(&message);
      DispatchMessageW(&message);
      if (message.message == WM_QUIT) {
        running = false;
      }
    }
    if (!running) {
      break;
    }

    if (g_occluded && g_swapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED) {
      Sleep(10);
      worker.publishProfile(session.profile);
      continue;
    }
    g_occluded = false;

    if (g_resizeWidth != 0 && g_resizeHeight != 0) {
      cleanupRenderTarget();
      g_swapChain->ResizeBuffers(0, g_resizeWidth, g_resizeHeight, DXGI_FORMAT_UNKNOWN, 0);
      g_resizeWidth = 0;
      g_resizeHeight = 0;
      createRenderTarget();
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    studio.draw(worker.telemetry(), session.profile, store, session.resetLayout, buildLayout);
    buildLayout = false;
    worker.publishProfile(session.profile);
    if (outputEnabled != session.profile.outputEnabled) {
      outputEnabled = session.profile.outputEnabled;
      updateTitle(hwnd, outputEnabled);
    }

    ImGui::Render();
    const float clearColor[4] = {0.055f, 0.058f, 0.070f, 1.0f};
    g_context->OMSetRenderTargets(1, &g_renderTarget, nullptr);
    g_context->ClearRenderTargetView(g_renderTarget, clearColor);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    g_occluded = g_swapChain->Present(1, 0) == DXGI_STATUS_OCCLUDED;
  }

  UnregisterHotKey(hwnd, 1);
  g_session = nullptr;

  ImGui_ImplDX11_Shutdown();
  ImGui_ImplWin32_Shutdown();
  ImGui::DestroyContext();
  cleanupDevice();
  DestroyWindow(hwnd);
  UnregisterClassW(windowClass.lpszClassName, windowClass.hInstance);
  return 0;
}

}  // namespace fc27
