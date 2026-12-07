#include "profile/ProfileStore.hpp"

#include "skills/SkillCatalog.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <fstream>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace fc27 {
namespace {

using json = nlohmann::json;

json stickToJson(const StickSettings& stick) {
  return json{
      {"innerDeadzone", stick.innerDeadzone},
      {"outerDeadzone", stick.outerDeadzone},
      {"axialDeadzone", stick.axialDeadzone},
      {"antiDeadzone", stick.antiDeadzone},
      {"sensitivity", stick.sensitivity},
      {"curve", stick.curve},
      {"curveType", stick.curveType == CurveType::Dynamic ? "dynamic" : "power"},
      {"invertX", stick.invertX},
      {"invertY", stick.invertY},
  };
}

json triggerToJson(const TriggerSettings& trigger) {
  return json{
      {"deadzone", trigger.deadzone},
      {"antiDeadzone", trigger.antiDeadzone},
      {"curve", trigger.curve},
      {"range", trigger.range},
  };
}

float readFloat(const json& object, const char* key, float fallback, float minValue, float maxValue) {
  if (!object.contains(key) || !object[key].is_number()) {
    return fallback;
  }
  return std::clamp(object[key].get<float>(), minValue, maxValue);
}

void readStick(const json& object, StickSettings& stick) {
  if (!object.is_object()) {
    return;
  }
  stick.innerDeadzone = readFloat(object, "innerDeadzone", stick.innerDeadzone, 0.0f, 0.95f);
  stick.outerDeadzone = readFloat(object, "outerDeadzone", stick.outerDeadzone, 0.05f, 1.0f);
  stick.axialDeadzone = readFloat(object, "axialDeadzone", stick.axialDeadzone, 0.0f, 0.9f);
  stick.antiDeadzone = readFloat(object, "antiDeadzone", stick.antiDeadzone, 0.0f, 0.95f);
  stick.sensitivity = readFloat(object, "sensitivity", stick.sensitivity, 0.0f, 4.0f);
  stick.curve = readFloat(object, "curve", stick.curve, 0.05f, 8.0f);
  if (object.contains("curveType") && object["curveType"].is_string() && object["curveType"] == "dynamic") {
    stick.curveType = CurveType::Dynamic;
  } else if (object.contains("curveType")) {
    stick.curveType = CurveType::Power;
  }
  if (object.contains("invertX") && object["invertX"].is_boolean()) {
    stick.invertX = object["invertX"].get<bool>();
  }
  if (object.contains("invertY") && object["invertY"].is_boolean()) {
    stick.invertY = object["invertY"].get<bool>();
  }
}

void readTrigger(const json& object, TriggerSettings& trigger) {
  if (!object.is_object()) {
    return;
  }
  trigger.deadzone = readFloat(object, "deadzone", trigger.deadzone, 0.0f, 0.95f);
  trigger.antiDeadzone = readFloat(object, "antiDeadzone", trigger.antiDeadzone, 0.0f, 0.95f);
  trigger.curve = readFloat(object, "curve", trigger.curve, 0.05f, 8.0f);
  trigger.range = readFloat(object, "range", trigger.range, 0.0f, 1.0f);
}

uint8_t buttonFromName(const std::string& name, uint8_t fallback) {
  if (name == "Unbound" || name == "None") {
    return kButtonNone;
  }
  for (uint8_t index = 0; index < kButtonCount; ++index) {
    if (name == kButtonNames[index]) {
      return index;
    }
  }
  return fallback;
}

const char* buttonToName(uint8_t button) {
  if (button < kButtonCount) {
    return kButtonNames[button];
  }
  return "Unbound";
}

}  // namespace

std::string pathToUtf8(const std::filesystem::path& path) {
  const std::wstring wide = path.wstring();
  if (wide.empty()) {
    return {};
  }
  const int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
  if (size <= 1) {
    return {};
  }
  std::string utf8(static_cast<std::size_t>(size - 1), '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, utf8.data(), size, nullptr, nullptr);
  return utf8;
}

std::string ProfileStore::sanitize(std::string_view name) {
  std::string clean;
  clean.reserve(name.size());
  for (const char character : name) {
    const bool allowed = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                         (character >= '0' && character <= '9') || character == ' ' || character == '-' ||
                         character == '_';
    if (allowed) {
      clean.push_back(character);
    }
    if (clean.size() >= 40) {
      break;
    }
  }
  while (!clean.empty() && clean.back() == ' ') {
    clean.pop_back();
  }
  if (clean.empty()) {
    clean = "Default";
  }
  return clean;
}

ProfileStore::ProfileStore() {
  wchar_t localAppData[MAX_PATH]{};
  const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
  if (length > 0 && length < MAX_PATH) {
    root_ = std::filesystem::path(localAppData) / L"Fc27Macro";
  } else {
    wchar_t executable[MAX_PATH]{};
    GetModuleFileNameW(nullptr, executable, MAX_PATH);
    root_ = std::filesystem::path(executable).parent_path() / L"Fc27Macro";
  }
  std::filesystem::create_directories(profilesDirectory());
}

std::filesystem::path ProfileStore::fileFor(const std::string& name) const {
  return profilesDirectory() / (sanitize(name) + ".json");
}

std::vector<std::string> ProfileStore::list() const {
  std::vector<std::string> names;
  std::error_code error;
  for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(profilesDirectory(), error)) {
    if (error || !entry.is_regular_file()) {
      continue;
    }
    if (entry.path().extension() == L".json") {
      names.push_back(pathToUtf8(entry.path().stem()));
    }
  }
  std::sort(names.begin(), names.end());
  return names;
}

bool ProfileStore::save(const Profile& profile, std::string& error) const {
  const std::string name = sanitize(profile.name);
  json macros = json::array();
  for (const MacroSlot& slot : profile.macros) {
    json steps = json::array();
    const int count = std::clamp<int>(slot.stepCount, 0, kMaxMacroSteps);
    for (int index = 0; index < count; ++index) {
      const MacroStep& step = slot.steps[index];
      const char* op = "Pulse";
      if (step.op == MacroOp::Wait) {
        op = "Wait";
      } else if (step.op == MacroOp::Down) {
        op = "Down";
      } else if (step.op == MacroOp::Up) {
        op = "Up";
      } else if (step.op == MacroOp::Stick) {
        op = "Stick";
      }
      steps.push_back(json{
          {"op", op},
          {"button", buttonToName(step.button)},
          {"ms", step.durationMs},
          {"x", step.stickX},
          {"y", step.stickY},
          {"stick", step.stick == 0 ? "Right" : "Left"},
      });
    }
    const char* mode = "WhileHeld";
    if (slot.mode == MacroMode::Toggle) {
      mode = "Toggle";
    } else if (slot.mode == MacroMode::OnPress) {
      mode = "OnPress";
    }
    macros.push_back(json{
        {"name", slot.name},
        {"enabled", slot.enabled},
        {"trigger", buttonToName(slot.trigger)},
        {"mode", mode},
        {"suppressTrigger", slot.suppressTrigger},
        {"steps", std::move(steps)},
    });
  }

  json remap = json::object();
  for (int index = 0; index < kButtonCount; ++index) {
    remap[kButtonNames[index]] = buttonToName(profile.remap[index]);
  }

  json document = {
      {"version", 1},
      {"name", name},
      {"outputEnabled", profile.outputEnabled},
      {"swapSticks", profile.swapSticks},
      {"leftStick", stickToJson(profile.left)},
      {"rightStick", stickToJson(profile.right)},
      {"leftTrigger", triggerToJson(profile.l2)},
      {"rightTrigger", triggerToJson(profile.r2)},
      {"remap", std::move(remap)},
      {"macros", std::move(macros)},
  };

  json skillSets = json::array();
  for (int set = 0; set < kSkillSetCount; ++set) {
    json directions = json::array();
    for (int direction = 0; direction < kSkillDirectionCount; ++direction) {
      directions.push_back(skillName(profile.skills.sets[set][direction]));
    }
    skillSets.push_back(std::move(directions));
  }
  document["skills"] = {
      {"enabled", profile.skills.enabled},
      {"activeSet", profile.skills.activeSet},
      {"sets", std::move(skillSets)},
  };

  const std::filesystem::path path = fileFor(name);
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  if (!output) {
    error = "Could not write " + pathToUtf8(path);
    return false;
  }
  output << document.dump(2);
  if (!output.good()) {
    error = "Could not finish writing " + pathToUtf8(path);
    return false;
  }
  error.clear();
  return true;
}

bool ProfileStore::load(const std::string& name, Profile& profile, std::string& error) const {
  const std::filesystem::path path = fileFor(name);
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    error = "Could not open " + pathToUtf8(path);
    return false;
  }

  json document;
  try {
    input >> document;
  } catch (const std::exception& exception) {
    error = exception.what();
    return false;
  }

  Profile loaded = makeDefaultProfile();
  if (document.contains("name") && document["name"].is_string()) {
    const std::string clean = sanitize(document["name"].get<std::string>());
    std::snprintf(loaded.name, sizeof(loaded.name), "%s", clean.c_str());
  } else {
    std::snprintf(loaded.name, sizeof(loaded.name), "%s", sanitize(name).c_str());
  }
  if (document.contains("outputEnabled") && document["outputEnabled"].is_boolean()) {
    loaded.outputEnabled = document["outputEnabled"].get<bool>();
  }
  if (document.contains("swapSticks") && document["swapSticks"].is_boolean()) {
    loaded.swapSticks = document["swapSticks"].get<bool>();
  }
  if (document.contains("leftStick")) {
    readStick(document["leftStick"], loaded.left);
  }
  if (document.contains("rightStick")) {
    readStick(document["rightStick"], loaded.right);
  }
  if (document.contains("leftTrigger")) {
    readTrigger(document["leftTrigger"], loaded.l2);
  }
  if (document.contains("rightTrigger")) {
    readTrigger(document["rightTrigger"], loaded.r2);
  }
  if (document.contains("remap") && document["remap"].is_object()) {
    for (int index = 0; index < kButtonCount; ++index) {
      const char* key = kButtonNames[index];
      if (document["remap"].contains(key) && document["remap"][key].is_string()) {
        loaded.remap[index] = buttonFromName(document["remap"][key].get<std::string>(), loaded.remap[index]);
      }
    }
  }
  if (document.contains("macros") && document["macros"].is_array()) {
    int slotIndex = 0;
    for (const json& macro : document["macros"]) {
      if (slotIndex >= kMaxMacros || !macro.is_object()) {
        break;
      }
      MacroSlot& slot = loaded.macros[slotIndex];
      if (macro.contains("name") && macro["name"].is_string()) {
        std::snprintf(slot.name, sizeof(slot.name), "%s", macro["name"].get<std::string>().c_str());
      }
      if (macro.contains("enabled") && macro["enabled"].is_boolean()) {
        slot.enabled = macro["enabled"].get<bool>();
      }
      if (macro.contains("trigger") && macro["trigger"].is_string()) {
        slot.trigger = buttonFromName(macro["trigger"].get<std::string>(), slot.trigger);
        if (slot.trigger == kButtonNone) {
          slot.trigger = static_cast<uint8_t>(Button::R1);
        }
      }
      if (macro.contains("mode") && macro["mode"].is_string()) {
        const std::string mode = macro["mode"].get<std::string>();
        if (mode == "Toggle") {
          slot.mode = MacroMode::Toggle;
        } else if (mode == "OnPress") {
          slot.mode = MacroMode::OnPress;
        } else {
          slot.mode = MacroMode::WhileHeld;
        }
      }
      if (macro.contains("suppressTrigger") && macro["suppressTrigger"].is_boolean()) {
        slot.suppressTrigger = macro["suppressTrigger"].get<bool>();
      }
      slot.stepCount = 0;
      if (macro.contains("steps") && macro["steps"].is_array()) {
        for (const json& stepJson : macro["steps"]) {
          if (slot.stepCount >= kMaxMacroSteps || !stepJson.is_object()) {
            break;
          }
          MacroStep& step = slot.steps[slot.stepCount];
          step.op = MacroOp::Pulse;
          if (stepJson.contains("op") && stepJson["op"].is_string()) {
            const std::string op = stepJson["op"].get<std::string>();
            if (op == "Wait") {
              step.op = MacroOp::Wait;
            } else if (op == "Down") {
              step.op = MacroOp::Down;
            } else if (op == "Up") {
              step.op = MacroOp::Up;
            } else if (op == "Stick") {
              step.op = MacroOp::Stick;
            }
          }
          if (stepJson.contains("button") && stepJson["button"].is_string()) {
            step.button = buttonFromName(stepJson["button"].get<std::string>(), step.button);
            if (step.button == kButtonNone && step.op != MacroOp::Wait && step.op != MacroOp::Stick) {
              step.button = static_cast<uint8_t>(Button::Cross);
            }
          }
          if (stepJson.contains("ms") && stepJson["ms"].is_number_integer()) {
            const int milliseconds = std::clamp(stepJson["ms"].get<int>(), 0, 60000);
            step.durationMs = static_cast<uint16_t>(milliseconds);
          }
          if (stepJson.contains("x") && stepJson["x"].is_number_integer()) {
            step.stickX = static_cast<int8_t>(std::clamp(stepJson["x"].get<int>(), -100, 100));
          }
          if (stepJson.contains("y") && stepJson["y"].is_number_integer()) {
            step.stickY = static_cast<int8_t>(std::clamp(stepJson["y"].get<int>(), -100, 100));
          }
          if (stepJson.contains("stick") && stepJson["stick"].is_string()) {
            step.stick = stepJson["stick"].get<std::string>() == "Left" ? 1 : 0;
          }
          ++slot.stepCount;
        }
      }
      ++slotIndex;
    }
  }

  if (document.contains("skills") && document["skills"].is_object()) {
    const json& skills = document["skills"];
    if (skills.contains("enabled") && skills["enabled"].is_boolean()) {
      loaded.skills.enabled = skills["enabled"].get<bool>();
    }
    if (skills.contains("activeSet") && skills["activeSet"].is_number_integer()) {
      loaded.skills.activeSet =
          static_cast<uint8_t>(std::clamp(skills["activeSet"].get<int>(), 0, kSkillSetCount - 1));
    }
    if (skills.contains("sets") && skills["sets"].is_array()) {
      int setIndex = 0;
      for (const json& set : skills["sets"]) {
        if (setIndex >= kSkillSetCount || !set.is_array()) {
          break;
        }
        int direction = 0;
        for (const json& skill : set) {
          if (direction >= kSkillDirectionCount) {
            break;
          }
          if (skill.is_string()) {
            loaded.skills.sets[setIndex][direction] =
                skillIdFromName(skill.get<std::string>().c_str(), loaded.skills.sets[setIndex][direction]);
          }
          ++direction;
        }
        ++setIndex;
      }
    }
  }

  profile = loaded;
  error.clear();
  return true;
}

bool ProfileStore::remove(const std::string& name, std::string& error) const {
  const std::filesystem::path path = fileFor(name);
  std::error_code failure;
  if (!std::filesystem::remove(path, failure) || failure) {
    error = "Could not delete " + pathToUtf8(path);
    return false;
  }
  error.clear();
  return true;
}

}  // namespace fc27
