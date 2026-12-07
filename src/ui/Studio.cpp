#include "ui/Studio.hpp"

#include "math/StickProcessor.hpp"
#include "math/TriggerProcessor.hpp"
#include "skills/SkillCatalog.hpp"

#include "imgui.h"
#include "imgui_internal.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace fc27 {
namespace {

void tooltip(const char* text) {
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
    ImGui::SetTooltip("%s", text);
  }
}

bool slider(const char* label, float& value, float minimum, float maximum, const char* tip) {
  const bool changed = ImGui::SliderFloat(label, &value, minimum, maximum, "%.3f");
  tooltip(tip);
  return changed;
}

bool buttonCombo(const char* label, uint8_t& value, bool allowUnbound) {
  const char* preview = value < kButtonCount ? kButtonNames[value] : "Unbound";
  bool changed = false;
  if (!ImGui::BeginCombo(label, preview)) {
    return false;
  }
  if (allowUnbound) {
    if (ImGui::Selectable("Unbound", value >= kButtonCount)) {
      value = kButtonNone;
      changed = true;
    }
  }
  for (uint8_t index = 0; index < kButtonCount; ++index) {
    if (ImGui::Selectable(kButtonNames[index], value == index)) {
      value = index;
      changed = true;
    }
  }
  ImGui::EndCombo();
  return changed;
}

void pushStep(MacroSlot& slot, MacroOp op, uint8_t button, int milliseconds, int8_t stickX = 0, int8_t stickY = 0,
              uint8_t stick = 0) {
  if (slot.stepCount >= kMaxMacroSteps) {
    return;
  }
  MacroStep& step = slot.steps[slot.stepCount];
  step.op = op;
  step.button = button;
  step.durationMs = static_cast<uint16_t>(std::clamp(milliseconds, 0, 60000));
  step.stickX = stickX;
  step.stickY = stickY;
  step.stick = stick;
  ++slot.stepCount;
}

void beginRecipe(MacroSlot& slot, const char* name) {
  slot.stepCount = 0;
  slot.enabled = true;
  slot.suppressTrigger = true;
  slot.mode = MacroMode::OnPress;
  std::snprintf(slot.name, sizeof(slot.name), "%s", name);
}

bool recipeButton(const char* label) {
  const bool clicked = ImGui::SmallButton(label);
  tooltip("Replaces the steps in this slot. The trigger button stays as it is.");
  return clicked;
}

void drawLamps(const char* prefix, uint32_t buttons) {
  ImGui::PushID(prefix);
  const float width = ImGui::GetContentRegionAvail().x;
  float used = 0.0f;
  ImDrawList* draw = ImGui::GetWindowDrawList();
  for (int index = 0; index < kButtonCount; ++index) {
    const char* name = kButtonNames[index];
    const ImVec2 text = ImGui::CalcTextSize(name);
    const ImVec2 pad(10.0f, 4.0f);
    const ImVec2 chip(text.x + pad.x * 2.0f, text.y + pad.y * 2.0f);
    if (used > 0.0f && used + chip.x + 6.0f > width) {
      ImGui::NewLine();
      used = 0.0f;
    }
    const bool down = buttonDown(buttons, static_cast<uint8_t>(index));
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float rounding = chip.y * 0.5f;
    draw->AddRectFilled(origin, ImVec2(origin.x + chip.x, origin.y + chip.y),
                        down ? IM_COL32(62, 48, 24, 255) : IM_COL32(26, 28, 36, 255), rounding);
    draw->AddRect(origin, ImVec2(origin.x + chip.x, origin.y + chip.y),
                  down ? IM_COL32(224, 177, 90, 255) : IM_COL32(52, 56, 66, 255), rounding, 0, 1.0f);
    draw->AddText(ImVec2(origin.x + pad.x, origin.y + pad.y),
                  down ? IM_COL32(247, 224, 176, 255) : IM_COL32(154, 158, 168, 255), name);
    ImGui::Dummy(chip);
    ImGui::SameLine(0.0f, 6.0f);
    used += chip.x + 6.0f;
  }
  ImGui::NewLine();
  ImGui::PopID();
}

void drawStick(const char* label, float rawX, float rawY, float outX, float outY, const StickSettings& settings,
               float side) {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const ImVec2 center(origin.x + side * 0.5f, origin.y + side * 0.5f);
  const float radius = side * 0.40f;
  draw->AddCircleFilled(center, radius + 10.0f, IM_COL32(16, 18, 24, 255), 72);
  draw->AddCircle(center, radius + 10.0f, IM_COL32(42, 46, 56, 255), 72, 1.0f);
  draw->AddCircleFilled(center, radius, IM_COL32(22, 24, 32, 255), 72);
  draw->AddCircle(center, radius, IM_COL32(224, 177, 90, 180), 72, 1.6f);
  draw->AddCircle(center, radius * std::clamp(settings.outerDeadzone, 0.0f, 1.0f), IM_COL32(96, 150, 126, 160), 64, 1.2f);
  draw->AddCircle(center, radius * std::clamp(settings.innerDeadzone, 0.0f, 1.0f), IM_COL32(196, 140, 64, 200), 48, 1.2f);
  draw->AddLine(ImVec2(center.x - radius, center.y), ImVec2(center.x + radius, center.y), IM_COL32(255, 255, 255, 18), 1.0f);
  draw->AddLine(ImVec2(center.x, center.y - radius), ImVec2(center.x, center.y + radius), IM_COL32(255, 255, 255, 18), 1.0f);

  const auto dot = [&](float x, float y, ImU32 color, float dotRadius) {
    const ImVec2 point(center.x + x * radius, center.y - y * radius);
    draw->AddCircleFilled(point, dotRadius + 3.0f, IM_COL32(0, 0, 0, 70));
    draw->AddCircleFilled(point, dotRadius, color);
  };
  dot(rawX, rawY, IM_COL32(176, 182, 194, 255), 4.5f);
  dot(outX, outY, IM_COL32(242, 190, 96, 255), 6.0f);
  ImGui::BeginGroup();
  const float columnLeft = ImGui::GetCursorPosX();
  ImGui::Dummy(ImVec2(side, side));
  const float textWidth = ImGui::CalcTextSize(label).x;
  ImGui::SetCursorPosX(columnLeft + std::max(0.0f, (side - textWidth) * 0.5f));
  ImGui::TextUnformatted(label);
  ImGui::EndGroup();
}

void legendItem(ImU32 color, const char* text) {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const float line = ImGui::GetTextLineHeight();
  const float radius = 5.0f;
  draw->AddCircleFilled(ImVec2(origin.x + radius, origin.y + line * 0.5f), radius, color);
  ImGui::Dummy(ImVec2(radius * 2.0f, line));
  ImGui::SameLine(0.0f, 8.0f);
  ImGui::TextUnformatted(text);
}

void drawStickLegend() {
  const float width = ImGui::GetContentRegionAvail().x;
  const float total = 10.0f + 8.0f + ImGui::CalcTextSize("Raw").x + 22.0f + 10.0f + 8.0f + ImGui::CalcTextSize("Shaped").x;
  const float lead = std::max(0.0f, (width - total) * 0.5f);
  if (lead > 1.0f) {
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + lead);
  }
  legendItem(IM_COL32(176, 182, 194, 255), "Raw");
  ImGui::SameLine(0.0f, 22.0f);
  legendItem(IM_COL32(242, 190, 96, 255), "Shaped");
}

bool outputPill(bool live) {
  const char* label = live ? "LIVE" : "MUTED";
  const ImVec2 text = ImGui::CalcTextSize(label);
  const float height = std::max(8.0f, ImGui::GetFrameHeight() - 2.0f);
  const ImVec2 size(text.x + 32.0f, height);
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const bool clicked = ImGui::InvisibleButton("##output-pill", size);
  const bool hovered = ImGui::IsItemHovered();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const float rounding = height * 0.5f;
  const ImU32 fill = live ? (hovered ? IM_COL32(84, 64, 30, 255) : IM_COL32(62, 48, 24, 255))
                          : (hovered ? IM_COL32(48, 42, 36, 255) : IM_COL32(28, 30, 38, 255));
  const ImU32 border = live ? IM_COL32(224, 177, 90, 255) : IM_COL32(96, 84, 68, 255);
  const ImU32 foreground = live ? IM_COL32(247, 224, 176, 255) : IM_COL32(186, 174, 156, 255);
  const ImU32 dot = live ? IM_COL32(242, 190, 96, 255) : IM_COL32(122, 112, 98, 255);
  draw->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + size.y), fill, rounding);
  draw->AddRect(origin, ImVec2(origin.x + size.x, origin.y + size.y), border, rounding, 0, 1.0f);
  const float midY = origin.y + size.y * 0.5f;
  draw->AddCircleFilled(ImVec2(origin.x + 12.0f, midY), 3.5f, dot);
  draw->AddText(ImVec2(origin.x + 20.0f, origin.y + (height - text.y) * 0.5f), foreground, label);
  tooltip(live ? "Virtual pad is live. Click or press F8 to mute." : "Virtual pad is muted. Click or press F8 to go live.");
  return clicked;
}

void pushPanelAir() {
  const ImGuiStyle& style = ImGui::GetStyle();
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(style.WindowPadding.x + 6.0f, style.WindowPadding.y + 4.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(style.ItemSpacing.x, style.ItemSpacing.y + 3.0f));
}

bool editStick(const char* title, StickSettings& settings) {
  bool changed = false;
  ImGui::PushID(title);
  ImGui::SeparatorText(title);
  if (ImGui::Button("Linear")) {
    settings.curveType = CurveType::Power;
    settings.curve = 1.0f;
    settings.innerDeadzone = 0.05f;
    settings.antiDeadzone = 0.0f;
    settings.sensitivity = 1.0f;
    changed = true;
  }
  ImGui::SameLine();
  if (ImGui::Button("Precision")) {
    settings.curveType = CurveType::Power;
    settings.curve = 1.8f;
    settings.innerDeadzone = 0.08f;
    settings.sensitivity = 1.0f;
    changed = true;
  }
  ImGui::SameLine();
  if (ImGui::Button("Aggressive")) {
    settings.curveType = CurveType::Power;
    settings.curve = 0.55f;
    settings.innerDeadzone = 0.02f;
    settings.sensitivity = 1.15f;
    changed = true;
  }
  ImGui::SameLine();
  if (ImGui::Button("Dynamic")) {
    settings.curveType = CurveType::Dynamic;
    settings.curve = 1.0f;
    changed = true;
  }

  int curveType = static_cast<int>(settings.curveType);
  if (ImGui::Combo("Curve", &curveType, "Power\0Dynamic\0")) {
    settings.curveType = curveType == 1 ? CurveType::Dynamic : CurveType::Power;
    changed = true;
  }
  tooltip("Power is a direct exponent. Dynamic eases the middle of the throw.");
  changed |= slider("Exponent", settings.curve, 0.30f, 3.00f, "1.00 is linear. Higher is finer near the center.");
  changed |= slider("Inner deadzone", settings.innerDeadzone, 0.0f, 0.40f, "Radial deadzone. Movement inside this circle is dropped.");
  changed |= slider("Outer clamp", settings.outerDeadzone, 0.50f, 1.0f, "Reach full output before the physical stick bottoms out.");
  changed |= slider("Axial deadzone", settings.axialDeadzone, 0.0f, 0.30f, "Zeros a nearly-horizontal or nearly-vertical axis.");
  changed |= slider("Anti-deadzone", settings.antiDeadzone, 0.0f, 0.50f, "Skips the game's own deadzone once the stick leaves the inner zone.");
  changed |= slider("Sensitivity", settings.sensitivity, 0.10f, 2.00f, "Scales the shaped magnitude.");
  changed |= ImGui::Checkbox("Invert X", &settings.invertX);
  ImGui::SameLine();
  changed |= ImGui::Checkbox("Invert Y", &settings.invertY);
  ImGui::PopID();
  return changed;
}

void plotStick(const char* label, const StickSettings& settings) {
  float samples[128];
  for (int index = 0; index < 128; ++index) {
    const float deflection = static_cast<float>(index) / 127.0f;
    samples[index] = StickProcessor::process(deflection, 0.0f, settings).x;
  }
  ImGui::PlotLines(label, samples, 128, 0, nullptr, -1.0f, 1.0f, ImVec2(-1.0f, 84.0f));
}

void plotTrigger(const char* label, const TriggerSettings& settings) {
  float samples[128];
  for (int index = 0; index < 128; ++index) {
    const float deflection = static_cast<float>(index) / 127.0f;
    samples[index] = TriggerProcessor::process(deflection, settings);
  }
  ImGui::PlotLines(label, samples, 128, 0, nullptr, 0.0f, 1.0f, ImVec2(-1.0f, 110.0f));
}

bool editTrigger(const char* title, TriggerSettings& settings) {
  ImGui::PushID(title);
  ImGui::SeparatorText(title);
  bool changed = false;
  changed |= slider("Deadzone", settings.deadzone, 0.0f, 0.40f, "Trigger travel ignored before output begins.");
  changed |= slider("Anti-deadzone", settings.antiDeadzone, 0.0f, 0.50f, "Minimum output once the trigger leaves the deadzone.");
  changed |= slider("Exponent", settings.curve, 0.30f, 3.00f, "1.00 is linear.");
  changed |= slider("Range", settings.range, 0.0f, 1.0f, "Caps the trigger output.");
  ImGui::PopID();
  return changed;
}

void statusCard(const char* title, bool active, const char* text) {
  ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.105f, 0.112f, 0.135f, 1.0f));
  const ImVec2 pad = ImGui::GetStyle().FramePadding;
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad.x + 2.0f, pad.y));
  ImGui::BeginChild(title, ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
  const char* stateLabel = active ? "Connected" : "Waiting";
  ImGui::TextDisabled("%s", title);
  const float stateWidth = ImGui::CalcTextSize(stateLabel).x;
  ImGui::SameLine();
  const float aligned = ImGui::GetWindowContentRegionMax().x - stateWidth;
  if (aligned > ImGui::GetCursorPosX()) {
    ImGui::SetCursorPosX(aligned);
  }
  ImGui::TextColored(active ? ImVec4(0.55f, 0.82f, 0.58f, 1.0f) : ImVec4(0.86f, 0.58f, 0.36f, 1.0f), "%s", stateLabel);
  ImGui::TextWrapped("%s", text);
  ImGui::EndChild();
  ImGui::PopStyleVar();
  ImGui::PopStyleColor();
}

void metric(const char* label, const char* value, float width, const char* sub) {
  ImGui::PushID(label);
  const ImVec2 pad = ImGui::GetStyle().FramePadding;
  ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.105f, 0.112f, 0.135f, 1.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad.x, pad.y));
  ImGui::BeginChild("card", ImVec2(width, 0.0f), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
  ImGui::TextDisabled("%s", label);
  ImGui::TextUnformatted(value);
  if (sub != nullptr && sub[0] != '\0') {
    ImGui::TextDisabled("%s", sub);
  }
  ImGui::EndChild();
  ImGui::PopStyleVar();
  ImGui::PopStyleColor();
  ImGui::PopID();
}

void metricRow(const char* a, const char* av, const char* as, const char* b, const char* bv, const char* bs, const char* c,
               const char* cv, const char* cs) {
  const float gap = ImGui::GetStyle().ItemSpacing.x;
  const float width = std::max(1.0f, ImGui::GetContentRegionAvail().x);
  const float column = std::max(1.0f, (width - gap * 2.0f - 2.0f) / 3.0f);
  metric(a, av, column, as);
  ImGui::SameLine(0.0f, gap);
  metric(b, bv, column, bs);
  ImGui::SameLine(0.0f, gap);
  metric(c, cv, column, cs);
}

}  // namespace

void Studio::save(Profile& profile, ProfileStore& store) {
  const std::string clean = ProfileStore::sanitize(profile.name);
  std::snprintf(profile.name, sizeof(profile.name), "%s", clean.c_str());
  if (!store.save(profile, message_)) {
    return;
  }
  message_ = "Saved " + clean;
  selectedFile_ = clean;
  files_ = store.list();
  listReady_ = true;
}

void Studio::load(Profile& profile, ProfileStore& store, const std::string& name) {
  if (!store.load(name, profile, message_)) {
    return;
  }
  message_ = "Loaded " + std::string(profile.name);
  selectedFile_ = profile.name;
  selectedMacro_ = 0;
}

void Studio::draw(const ControllerState& state, Profile& profile, ProfileStore& store, bool& resetLayout,
                  bool buildInitialLayout) {
  if (!listReady_) {
    files_ = store.list();
    listReady_ = true;
  }

  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(viewport->WorkPos);
  ImGui::SetNextWindowSize(viewport->WorkSize);
  ImGui::SetNextWindowViewport(viewport->ID);
  const ImGuiWindowFlags hostFlags = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
                                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
                                     ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_MenuBar |
                                     ImGuiWindowFlags_NoBackground;
  const ImVec2 menuFramePad = ImGui::GetStyle().FramePadding;
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(menuFramePad.x, menuFramePad.y + 4.0f));
  ImGui::Begin("DockHost", nullptr, hostFlags);
  ImGui::PopStyleVar(3);

  if (ImGui::BeginMenuBar()) {
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 12.0f);
    ImGui::TextColored(ImVec4(0.878f, 0.694f, 0.353f, 1.0f), "FC27");
    ImGui::TextDisabled("Studio");
    ImGui::Dummy(ImVec2(12.0f, 1.0f));
    const ImVec2 rule = ImGui::GetCursorScreenPos();
    const float textTop = rule.y + ImGui::GetStyle().FramePadding.y;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(rule.x, textTop + 2.0f),
                                        ImVec2(rule.x, textTop + ImGui::GetFontSize() - 2.0f), IM_COL32(224, 177, 90, 150),
                                        1.0f);
    ImGui::Dummy(ImVec2(12.0f, 1.0f));
    if (ImGui::BeginMenu("File")) {
      if (ImGui::MenuItem("Save profile", "Ctrl+S")) {
        save(profile, store);
      }
      if (ImGui::MenuItem("Reset layout")) {
        resetLayout = true;
      }
      ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Output")) {
      ImGui::MenuItem("Virtual controller", "F8", &profile.outputEnabled);
      tooltip("F8 releases the virtual pad immediately. Processed telemetry stays visible.");
      ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Help")) {
      if (ImGui::MenuItem("What this is")) {
        message_ =
            "Physical DualSense in, tuned state out to a virtual DualShock 4. Macros run on the 1 ms thread and never block it.";
      }
      ImGui::EndMenu();
    }

    const char* profileLabel = profile.name[0] != '\0' ? profile.name : "Untitled";
    const float pillWidth = ImGui::CalcTextSize(profile.outputEnabled ? "LIVE" : "MUTED").x + 32.0f;
    const float nameWidth = ImGui::CalcTextSize(profileLabel).x;
    const float pillX = ImGui::GetWindowWidth() - 16.0f - pillWidth;
    const float nameX = pillX - 16.0f - nameWidth;
    if (nameX > ImGui::GetCursorPosX() + 8.0f) {
      ImGui::SetCursorPosX(nameX);
      ImGui::TextDisabled("%s", profileLabel);
    }
    ImGui::SetCursorPosX(std::max(pillX, ImGui::GetCursorPosX()));
    if (outputPill(profile.outputEnabled)) {
      profile.outputEnabled = !profile.outputEnabled;
    }
    const float ruleY = ImGui::GetWindowPos().y + ImGui::GetFrameHeight() - 1.0f;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(ImGui::GetWindowPos().x, ruleY),
                                        ImVec2(ImGui::GetWindowPos().x + ImGui::GetWindowWidth(), ruleY),
                                        IM_COL32(224, 177, 90, 90), 1.0f);
    ImGui::EndMenuBar();
  }
  ImGui::PopStyleVar();

  if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S)) {
    save(profile, store);
  }

  const ImGuiDockNodeFlags dockFlags = ImGuiDockNodeFlags_None;
  const ImGuiID dockId = ImGui::GetID("Fc27Dock4");
  ImGui::DockSpace(dockId, ImVec2(0.0f, 0.0f), dockFlags);
  ImGuiDockNode* dockNode = ImGui::DockBuilderGetNode(dockId);
  // Older ini files describe Fc27Dock / Fc27Dock2. A new id stays empty until this split is built.
  const bool dockMissing = dockNode == nullptr || dockNode->IsEmpty();
  const bool buildLayout = buildInitialLayout || resetLayout || dockMissing;
  bool builtThisFrame = false;
  resetLayout = false;
  if (buildLayout) {
    builtThisFrame = true;
    ImGui::DockBuilderRemoveNode(dockId);
    ImGui::DockBuilderAddNode(dockId, dockFlags | ImGuiDockNodeFlags_DockSpace);
    const ImVec2 dockSize(viewport->WorkSize.x, std::max(120.0f, viewport->WorkSize.y - ImGui::GetFrameHeight()));
    ImGui::DockBuilderSetNodeSize(dockId, dockSize);
    ImGuiID center = dockId;
    ImGuiID left = 0;
    ImGuiID right = 0;
    ImGuiID bottom = 0;
    ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.26f, &left, &center);
    ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.32f, &right, &center);
    ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.34f, &bottom, &center);
    ImGui::DockBuilderDockWindow("Device", left);
    ImGui::DockBuilderDockWindow("Profiles", left);
    ImGui::DockBuilderDockWindow("Sticks", center);
    ImGui::DockBuilderDockWindow("Curves", bottom);
    ImGui::DockBuilderDockWindow("Triggers", bottom);
    ImGui::DockBuilderDockWindow("Remap", right);
    ImGui::DockBuilderDockWindow("Macros", right);
    ImGui::DockBuilderDockWindow("Skills", right);
    ImGui::DockBuilderFinish(dockId);
    const auto pinTab = [](ImGuiID nodeId, const char* name) {
      if (ImGuiDockNode* node = ImGui::DockBuilderGetNode(nodeId)) {
        node->SelectedTabId = ::ImHashStr("#TAB", 0, ::ImHashStr(name));
      }
    };
    pinTab(left, "Device");
    pinTab(center, "Sticks");
    pinTab(bottom, "Curves");
    pinTab(right, "Remap");
  }
  ImGui::End();

  const ImGuiWindowFlags panelFlags = ImGuiWindowFlags_NoFocusOnAppearing;
  if (ImGui::Begin("Device", nullptr, panelFlags)) {
    statusCard("Physical pad", state.physicalConnected, state.physicalStatus);
    statusCard("Virtual DS4", state.virtualConnected, state.virtualStatus);
    ImGui::SeparatorText("Timing");
    char loopText[16];
    char tickText[16];
    char inputText[16];
    std::snprintf(loopText, sizeof(loopText), "%.0f", state.loopHz);
    std::snprintf(tickText, sizeof(tickText), "%.0f", state.tickMicros);
    std::snprintf(inputText, sizeof(inputText), "%.0f", state.inputHz);
    metricRow("Loop Hz", loopText, nullptr, "Tick us", tickText, nullptr, "Input Hz", inputText, nullptr);

    char axisValue[6][8];
    char axisOut[6][16];
    const unsigned axes[6] = {state.rawLx, state.rawLy, state.rawRx, state.rawRy, state.rawL2, state.rawR2};
    const unsigned outs[6] = {state.outLxByte, state.outLyByte, state.outRxByte, state.outRyByte, state.outL2Byte,
                              state.outR2Byte};
    for (int index = 0; index < 6; ++index) {
      std::snprintf(axisValue[index], sizeof(axisValue[index]), "%u", axes[index]);
      std::snprintf(axisOut[index], sizeof(axisOut[index]), "out %u", outs[index]);
    }
    ImGui::SeparatorText("Axes");
    metricRow("LX", axisValue[0], axisOut[0], "LY", axisValue[1], axisOut[1], "RX", axisValue[2], axisOut[2]);
    metricRow("RY", axisValue[3], axisOut[3], "L2", axisValue[4], axisOut[4], "R2", axisValue[5], axisOut[5]);

    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.88f);
    ImGui::TextDisabled("Overruns %llu    age %.0f us    seq %u    id 0x%02X",
                        static_cast<unsigned long long>(state.overruns), state.reportAgeMicros, state.sequence,
                        state.reportId);
    ImGui::TextDisabled("Raw   LX %3u   LY %3u   RX %3u   RY %3u   L2 %3u   R2 %3u", state.rawLx, state.rawLy,
                        state.rawRx, state.rawRy, state.rawL2, state.rawR2);
    ImGui::TextDisabled("Out   LX %3u   LY %3u   RX %3u   RY %3u   L2 %3u   R2 %3u", state.outLxByte, state.outLyByte,
                        state.outRxByte, state.outRyByte, state.outL2Byte, state.outR2Byte);
    ImGui::PopFont();

    ImGui::SeparatorText("Physical");
    drawLamps("phys", state.physButtons);
    ImGui::SeparatorText("Virtual");
    drawLamps("virt", state.outButtons);
  }
  ImGui::End();

  if (ImGui::Begin("Sticks", nullptr, panelFlags)) {
    if (ImGui::Button("Copy left to right")) {
      profile.right = profile.left;
    }
    tooltip("Copies deadzone, curve, and invert from the left stick onto the right.");
    ImGui::SameLine();
    ImGui::Checkbox("Swap sticks", &profile.swapSticks);
    tooltip("The left physical stick drives the right virtual stick, and the reverse.");

    ImGui::Spacing();
    const float availW = ImGui::GetContentRegionAvail().x;
    const float availH = ImGui::GetContentRegionAvail().y;
    const float gap = 28.0f;
    const float maxSide = std::min(300.0f, std::max(168.0f, availH * 0.50f));
    const float side = std::clamp((availW - gap) * 0.5f, 140.0f, maxSide);
    const float lead = std::max(0.0f, (availW - (side * 2.0f + gap)) * 0.5f);
    if (lead > 1.0f) {
      ImGui::SetCursorPosX(ImGui::GetCursorPosX() + lead);
    }
    drawStick("Left physical", state.physLx, state.physLy, profile.swapSticks ? state.outRx : state.outLx,
              profile.swapSticks ? state.outRy : state.outLy, profile.left, side);
    ImGui::SameLine(0.0f, gap);
    drawStick("Right physical", state.physRx, state.physRy, profile.swapSticks ? state.outLx : state.outRx,
              profile.swapSticks ? state.outLy : state.outRy, profile.right, side);
    ImGui::Spacing();
    drawStickLegend();
    ImGui::Spacing();
    ImGui::BeginChild("stick-editors", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    if (ImGui::BeginTable("stick-edit", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_PadOuterX)) {
      ImGui::TableNextColumn();
      editStick("Left stick", profile.left);
      ImGui::TableNextColumn();
      editStick("Right stick", profile.right);
      ImGui::EndTable();
    }
    ImGui::EndChild();
  }
  ImGui::End();

  if (ImGui::Begin("Curves", nullptr, panelFlags)) {
    ImGui::TextDisabled("Horizontal axis is physical deflection. The line is virtual output.");
    ImGui::TextDisabled("Left response");
    plotStick("##left-response", profile.left);
    ImGui::TextDisabled("Right response");
    plotStick("##right-response", profile.right);
  }
  ImGui::End();

  if (ImGui::Begin("Triggers", nullptr, panelFlags)) {
    editTrigger("L2", profile.l2);
    plotTrigger("##l2curve", profile.l2);
    editTrigger("R2", profile.r2);
    plotTrigger("##r2curve", profile.r2);
    ImGui::TextWrapped(
        "Analog travel always stays on L2 and R2. Mapping another button onto L2 or R2 forces that trigger full. "
        "A macro that suppresses L2 or R2 mutes the analog axis while it owns the button.");
  }
  ImGui::End();

  pushPanelAir();
  if (ImGui::Begin("Remap", nullptr, panelFlags)) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("Mute has no DualShock 4 equivalent, so it starts unbound.");
    ImGui::PopStyleColor();
    if (ImGui::BeginTable("remap", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV)) {
      ImGui::TableSetupColumn("Physical");
      ImGui::TableSetupColumn("Virtual");
      ImGui::TableSetupScrollFreeze(0, 1);
      ImGui::TableHeadersRow();
      for (int index = 0; index < kButtonCount; ++index) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        const bool down = buttonDown(state.physButtons, static_cast<uint8_t>(index));
        ImGui::TextColored(down ? ImVec4(0.96f, 0.74f, 0.31f, 1.0f) : ImGui::GetStyleColorVec4(ImGuiCol_Text), "%s",
                           kButtonNames[index]);
        ImGui::TableSetColumnIndex(1);
        ImGui::PushID(index);
        ImGui::SetNextItemWidth(-1.0f);
        buttonCombo("##dest", profile.remap[index], true);
        ImGui::PopID();
      }
      ImGui::EndTable();
    }
  }
  ImGui::End();
  ImGui::PopStyleVar(2);

  pushPanelAir();
  if (ImGui::Begin("Macros", nullptr, panelFlags)) {
    ImGui::TextDisabled("%s", state.macroStatus);
    ImGui::TextWrapped(
        "A macro plays a timed combo from one button. Tap, hold, and release are buttons. A stick step moves with the "
        "way you are running. Recipes use the normal PlayStation shot buttons, and every step stays editable.");
    ImGui::BeginChild("macro-list", ImVec2(150.0f, 0.0f), ImGuiChildFlags_Borders);
    for (int index = 0; index < kMaxMacros; ++index) {
      ImGui::PushID(index);
      const bool enabled = profile.macros[index].enabled;
      if (enabled) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.96f, 0.74f, 0.31f, 1.0f));
      }
      if (ImGui::Selectable(profile.macros[index].name, selectedMacro_ == index)) {
        selectedMacro_ = index;
      }
      if (enabled) {
        ImGui::PopStyleColor();
      }
      ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("macro-edit", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
    selectedMacro_ = std::clamp(selectedMacro_, 0, kMaxMacros - 1);
    MacroSlot& slot = profile.macros[selectedMacro_];
    ImGui::Checkbox("Enabled", &slot.enabled);
    ImGui::SameLine();
    ImGui::Checkbox("Suppress trigger", &slot.suppressTrigger);
    tooltip("Drops the physical trigger from the remap while this macro is running.");
    ImGui::InputText("Name", slot.name, sizeof(slot.name));
    buttonCombo("Trigger", slot.trigger, false);
    int mode = static_cast<int>(slot.mode);
    if (ImGui::Combo("Mode", &mode, "While held\0Toggle\0On press\0")) {
      slot.mode = static_cast<MacroMode>(mode);
    }

    ImGui::Separator();
    ImGui::TextDisabled("Recipes");
    if (recipeButton("Fake shot")) {
      beginRecipe(slot, "Fake shot");
      pushStep(slot, MacroOp::Pulse, static_cast<uint8_t>(Button::Circle), 55);
      pushStep(slot, MacroOp::Wait, kButtonNone, 35);
      pushStep(slot, MacroOp::Pulse, static_cast<uint8_t>(Button::Cross), 55);
    }
    ImGui::SameLine();
    if (recipeButton("Fake pass")) {
      beginRecipe(slot, "Fake pass");
      pushStep(slot, MacroOp::Pulse, static_cast<uint8_t>(Button::Square), 55);
      pushStep(slot, MacroOp::Wait, kButtonNone, 35);
      pushStep(slot, MacroOp::Pulse, static_cast<uint8_t>(Button::Cross), 55);
    }
    ImGui::SameLine();
    if (recipeButton("Finesse")) {
      beginRecipe(slot, "Finesse");
      pushStep(slot, MacroOp::Down, static_cast<uint8_t>(Button::R1), 0);
      pushStep(slot, MacroOp::Pulse, static_cast<uint8_t>(Button::Circle), 120);
      pushStep(slot, MacroOp::Up, static_cast<uint8_t>(Button::R1), 0);
    }
    ImGui::SameLine();
    if (recipeButton("Chip")) {
      beginRecipe(slot, "Chip");
      pushStep(slot, MacroOp::Down, static_cast<uint8_t>(Button::L1), 0);
      pushStep(slot, MacroOp::Pulse, static_cast<uint8_t>(Button::Circle), 120);
      pushStep(slot, MacroOp::Up, static_cast<uint8_t>(Button::L1), 0);
    }
    if (recipeButton("Flair")) {
      beginRecipe(slot, "Flair");
      pushStep(slot, MacroOp::Down, static_cast<uint8_t>(Button::L2), 0);
      pushStep(slot, MacroOp::Pulse, static_cast<uint8_t>(Button::Circle), 110);
      pushStep(slot, MacroOp::Up, static_cast<uint8_t>(Button::L2), 0);
    }
    ImGui::SameLine();
    if (recipeButton("Power")) {
      beginRecipe(slot, "Power");
      pushStep(slot, MacroOp::Down, static_cast<uint8_t>(Button::L1), 0);
      pushStep(slot, MacroOp::Down, static_cast<uint8_t>(Button::R1), 0);
      pushStep(slot, MacroOp::Pulse, static_cast<uint8_t>(Button::Circle), 240);
      pushStep(slot, MacroOp::Up, static_cast<uint8_t>(Button::R1), 0);
      pushStep(slot, MacroOp::Up, static_cast<uint8_t>(Button::L1), 0);
    }
    ImGui::SameLine();
    if (recipeButton("Heel flick")) {
      beginRecipe(slot, "Heel flick");
      pushStep(slot, MacroOp::Stick, kButtonNone, 60, 0, 100, 0);
      pushStep(slot, MacroOp::Stick, kButtonNone, 80, 0, -100, 0);
    }

    ImGui::Separator();
    for (uint8_t stepIndex = 0; stepIndex < slot.stepCount; ++stepIndex) {
      MacroStep& step = slot.steps[stepIndex];
      ImGui::PushID(stepIndex);
      int op = static_cast<int>(step.op);
      ImGui::SetNextItemWidth(90.0f);
      if (ImGui::Combo("##op", &op, "Pause\0Hold\0Release\0Tap\0Stick\0")) {
        step.op = static_cast<MacroOp>(std::clamp(op, 0, 4));
      }
      ImGui::SameLine();
      if (step.op == MacroOp::Stick) {
        int stick = step.stick == 0 ? 0 : 1;
        ImGui::SetNextItemWidth(110.0f);
        if (ImGui::Combo("##stick", &stick, "Right stick\0Left stick\0")) {
          step.stick = static_cast<uint8_t>(stick);
        }
        int side = step.stickX;
        int forward = step.stickY;
        ImGui::SetNextItemWidth(140.0f);
        if (ImGui::SliderInt("Side", &side, -100, 100)) {
          step.stickX = static_cast<int8_t>(side);
        }
        tooltip("Player's right is positive. The move faces the way the left stick is running.");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(160.0f);
        if (ImGui::SliderInt("Forward", &forward, -100, 100)) {
          step.stickY = static_cast<int8_t>(forward);
        }
        ImGui::SetNextItemWidth(130.0f);
        buttonCombo("Also hold", step.button, true);
      } else if (step.op != MacroOp::Wait) {
        ImGui::SetNextItemWidth(130.0f);
        buttonCombo("##btn", step.button, false);
      }
      if (step.op == MacroOp::Wait || step.op == MacroOp::Pulse || step.op == MacroOp::Stick) {
        ImGui::SameLine();
        int milliseconds = step.durationMs;
        ImGui::SetNextItemWidth(90.0f);
        if (ImGui::InputInt("ms", &milliseconds)) {
          step.durationMs = static_cast<uint16_t>(std::clamp(milliseconds, 0, 60000));
        }
      } else {
        ImGui::SameLine();
        ImGui::TextDisabled("instant");
      }
      ImGui::SameLine();
      if (ImGui::SmallButton("Up") && stepIndex > 0) {
        std::swap(slot.steps[stepIndex], slot.steps[stepIndex - 1]);
      }
      ImGui::SameLine();
      if (ImGui::SmallButton("Down") && stepIndex + 1 < slot.stepCount) {
        std::swap(slot.steps[stepIndex], slot.steps[stepIndex + 1]);
      }
      ImGui::SameLine();
      if (ImGui::SmallButton("Delete")) {
        for (uint8_t shift = stepIndex; shift + 1 < slot.stepCount; ++shift) {
          slot.steps[shift] = slot.steps[shift + 1];
        }
        --slot.stepCount;
        ImGui::PopID();
        break;
      }
      ImGui::PopID();
    }
    if (slot.stepCount < kMaxMacroSteps && ImGui::Button("Add step")) {
      pushStep(slot, MacroOp::Pulse, static_cast<uint8_t>(Button::Cross), 40);
    }

    ImGui::Separator();
    ImGui::TextDisabled("Turbo pattern");
    buttonCombo("Output", turboButton_, false);
    ImGui::InputInt("On ms", &turboOnMs_);
    ImGui::InputInt("Off ms", &turboOffMs_);
    turboOnMs_ = std::clamp(turboOnMs_, 1, 1000);
    turboOffMs_ = std::clamp(turboOffMs_, 0, 1000);
    if (ImGui::Button("Apply turbo to this slot") && slot.stepCount <= kMaxMacroSteps) {
      slot.stepCount = 2;
      slot.steps[0].op = MacroOp::Pulse;
      slot.steps[0].button = turboButton_ < kButtonCount ? turboButton_ : static_cast<uint8_t>(Button::Cross);
      slot.steps[0].durationMs = static_cast<uint16_t>(turboOnMs_);
      slot.steps[0].stickX = 0;
      slot.steps[0].stickY = 0;
      slot.steps[0].stick = 0;
      slot.steps[1].op = MacroOp::Wait;
      slot.steps[1].button = slot.steps[0].button;
      slot.steps[1].durationMs = static_cast<uint16_t>(turboOffMs_);
      slot.steps[1].stickX = 0;
      slot.steps[1].stickY = 0;
      slot.steps[1].stick = 0;
      slot.mode = MacroMode::WhileHeld;
      slot.suppressTrigger = true;
      slot.enabled = true;
    }
    ImGui::EndChild();
  }
  ImGui::End();
  ImGui::PopStyleVar(2);

  pushPanelAir();
  if (ImGui::Begin("Skills", nullptr, panelFlags)) {
    ImGui::Checkbox("Right-stick skills", &profile.skills.enabled);
    ImGui::TextDisabled("%s", state.skillStatus);
    ImGui::TextWrapped(
        "Flick the right stick up, right, down, or left. That plays the skill in the matching slot. "
        "The move faces the way the left stick is running. A diagonal still aims normally. The player needs enough skill stars.");
    ImGui::Separator();
    for (int set = 0; set < kSkillSetCount; ++set) {
      ImGui::PushID(set);
      if (ImGui::RadioButton(skillSetName(set), profile.skills.activeSet == set)) {
        profile.skills.activeSet = static_cast<uint8_t>(set);
      }
      if (set + 1 < kSkillSetCount) {
        ImGui::SameLine();
      }
      ImGui::PopID();
    }
    const int activeSet = std::clamp<int>(profile.skills.activeSet, 0, kSkillSetCount - 1);
    for (int direction = 0; direction < kSkillDirectionCount; ++direction) {
      uint8_t& selected = profile.skills.sets[activeSet][direction];
      if (selected >= skillCount()) {
        selected = 0;
      }
      const SkillDef& current = skillDefinition(selected);
      char preview[64];
      std::snprintf(preview, sizeof(preview), "%s  (%u*)", current.name, current.stars);
      ImGui::PushID(direction);
      if (ImGui::BeginCombo(skillDirectionName(direction), preview)) {
        for (uint8_t id = 0; id < skillCount(); ++id) {
          const SkillDef& skill = skillDefinition(id);
          char label[64];
          std::snprintf(label, sizeof(label), "%s  (%u*)", skill.name, skill.stars);
          if (ImGui::Selectable(label, selected == id)) {
            selected = id;
          }
        }
        ImGui::EndCombo();
      }
      ImGui::PopID();
    }
  }
  ImGui::End();
  ImGui::PopStyleVar(2);

  if (ImGui::Begin("Profiles", nullptr, panelFlags)) {
    ImGui::SeparatorText("Current");
    ImGui::InputText("Name", profile.name, sizeof(profile.name));
    if (ImGui::Button("Save")) {
      save(profile, store);
    }
    ImGui::SameLine();
    if (ImGui::Button("Load") && !selectedFile_.empty()) {
      load(profile, store, selectedFile_);
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete") && !selectedFile_.empty()) {
      requestDelete_ = true;
    }
    if (!message_.empty()) {
      ImGui::TextWrapped("%s", message_.c_str());
    }
    ImGui::TextDisabled("%s", pathToUtf8(store.profilesDirectory()).c_str());
    ImGui::SeparatorText("Library");
    for (const std::string& file : files_) {
      if (ImGui::Selectable(file.c_str(), selectedFile_ == file)) {
        selectedFile_ = file;
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
          load(profile, store, file);
        }
      }
    }
  }
  ImGui::End();

  if (builtThisFrame) {
    if (ImGuiWindow* deviceWindow = ImGui::FindWindowByName("Device")) {
      if (deviceWindow->DockNode != nullptr) {
        deviceWindow->DockNode->SelectedTabId = deviceWindow->TabId;
        if (deviceWindow->DockNode->TabBar != nullptr) {
          deviceWindow->DockNode->TabBar->SelectedTabId = deviceWindow->TabId;
          deviceWindow->DockNode->TabBar->NextSelectedTabId = deviceWindow->TabId;
        }
      }
    }
    ImGui::SetWindowFocus("Device");
  }

  if (requestDelete_) {
    ImGui::OpenPopup("Delete profile");
    requestDelete_ = false;
  }
  if (ImGui::BeginPopupModal("Delete profile", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
    ImGui::Text("Delete \"%s\"?", selectedFile_.c_str());
    if (ImGui::Button("Delete")) {
      if (store.remove(selectedFile_, message_)) {
        message_ = "Deleted " + selectedFile_;
        selectedFile_.clear();
        files_ = store.list();
      }
      ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
      ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }
}

}  // namespace fc27
