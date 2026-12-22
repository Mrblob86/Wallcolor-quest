// WallColors - customize the color and brightness of walls, with a button in the Mods menu.
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

#include "scotland2/shared/loader.hpp"
#include "paper2_scotland2/shared/logger.hpp"
#include "beatsaber-hook/shared/utils/il2cpp-functions.hpp"
#include "beatsaber-hook/shared/utils/hooking.hpp"
#include "custom-types/shared/register.hpp"
#include "bsml/shared/BSML.hpp"
#include "bsml/shared/BSML-Lite.hpp"

#include "GlobalNamespace/StretchableObstacle.hpp"
#include "HMUI/ViewController.hpp"
#include "UnityEngine/Camera.hpp"
#include "UnityEngine/Color.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/Object.hpp"
#include "UnityEngine/Quaternion.hpp"
#include "UnityEngine/RectTransform.hpp"
#include "UnityEngine/Transform.hpp"
#include "UnityEngine/Vector3.hpp"
#include "UnityEngine/UI/VerticalLayoutGroup.hpp"

using namespace UnityEngine;

static modloader::ModInfo modInfo{MOD_ID, VERSION, 0};
static constexpr auto logger = Paper::ConstLoggerContext("WallColors");

// ---- config ----
static const char* cfgDir = "/sdcard/ModData/com.beatgames.beatsaber/Configs";
static const char* cfgFile = "/sdcard/ModData/com.beatgames.beatsaber/Configs/WallColors.txt";
static bool enabled = true;
static float brightness = 1.0f;
static Color wallColor(1, 0, 0.2f, 1);

static void SaveCfg() {
    std::error_code ec;
    std::filesystem::create_directories(cfgDir, ec);
    std::ofstream out(cfgFile, std::ios::trunc);
    out << "enabled " << enabled << "\nbrightness " << brightness
        << "\nr " << wallColor.r << "\ng " << wallColor.g << "\nb " << wallColor.b << '\n';
}
static void LoadCfg() {
    std::ifstream in(cfgFile);
    if (!in) { SaveCfg(); return; }
    std::string k; float v;
    while (in >> k >> v) {
        if (k == "enabled") enabled = v != 0;
        else if (k == "brightness") brightness = std::clamp(v, 0.0f, 5.0f);
        else if (k == "r") wallColor.r = v;
        else if (k == "g") wallColor.g = v;
        else if (k == "b") wallColor.b = v;
    }
}

// ---- walls ----
MAKE_HOOK_MATCH(WallProperties, &GlobalNamespace::StretchableObstacle::SetAllProperties, void, GlobalNamespace::StretchableObstacle* self,
                float width, float height, float length, Color color, float uvOffset) {
    if (enabled) {
        // brighter than 1 makes the wall glow more, below 1 makes it darker
        color = Color(wallColor.r * brightness, wallColor.g * brightness, wallColor.b * brightness, color.a);
    }
    WallProperties(self, width, height, length, color, uvOffset);
}

// ---- the panel opened by the Mods menu button ----
static UnityW<GameObject> panel;

static void ResetDefaults() {
    enabled = true;
    brightness = 1.0f;
    wallColor = Color(1, 0, 0.2f, 1);
    SaveCfg();
}

static void BuildPanel() {
    auto cam = Camera::get_main();
    Vector3 pos(0, 1.5f, 2.0f);
    if (cam) {
        auto t = cam->get_transform();
        Vector3 f = t->get_forward();
        f.y = 0;
        float len = std::sqrt(f.x * f.x + f.z * f.z);
        if (len > 0.01f) { f.x /= len; f.z /= len; }
        Vector3 p = t->get_position();
        pos = Vector3(p.x + f.x * 2.0f, p.y, p.z + f.z * 2.0f);
    }
    auto screen = BSML::Lite::CreateFloatingScreen(Vector2(80, 85), pos, Vector3(0, 0, 0), 0.0f, true, true);
    if (!screen) { logger.error("Could not create the panel"); return; }
    panel = screen->get_gameObject();
    if (cam) {
        auto t = cam->get_transform();
        Vector3 f = t->get_forward();
        panel->get_transform()->set_rotation(Quaternion::LookRotation(Vector3(f.x, 0, f.z)));
    }

    auto layout = BSML::Lite::CreateVerticalLayoutGroup(screen->get_transform());
    auto rect = layout->GetComponent<RectTransform*>();
    rect->set_anchoredPosition(Vector2(0, 0));
    rect->set_sizeDelta(Vector2(74, 78));
    Transform* p = layout->get_transform();

    BSML::Lite::CreateText(p, "Wall Colors", 7.0f);
    BSML::Lite::CreateToggle(p, "Enabled", enabled, [](bool v) { enabled = v; SaveCfg(); });
    BSML::Lite::CreateColorPicker(p, "Wall Color", wallColor, [](Color c) { wallColor = Color(c.r, c.g, c.b, 1); SaveCfg(); });
    BSML::Lite::CreateSliderSetting(p, "Brightness", 0.1f, brightness, 0, 5, [](float v) { brightness = v; SaveCfg(); });
    BSML::Lite::CreateUIButton(p, "Reset To Default", []() { ResetDefaults(); if (panel) { Object::Destroy(panel.ptr()); panel = nullptr; } });
    BSML::Lite::CreateUIButton(p, "Close", []() { if (panel) { Object::Destroy(panel.ptr()); panel = nullptr; } });
    BSML::Lite::CreateText(p, "Changes apply to walls from the next song", 3.5f);
}

static void TogglePanel() {
    try {
        if (panel) { Object::Destroy(panel.ptr()); panel = nullptr; return; }
        BuildPanel();
    } catch (...) {
        logger.error("Could not open the panel");
    }
}

// ---- Mod Settings entry (same controls) ----
static void SettingsActivated(HMUI::ViewController* self, bool firstActivation, bool, bool) {
    if (!firstActivation) return;
    auto box = BSML::Lite::CreateScrollableSettingsContainer(self->get_transform());
    Transform* p = box->get_transform().ptr();
    BSML::Lite::CreateToggle(p, "Enabled", enabled, [](bool v) { enabled = v; SaveCfg(); });
    BSML::Lite::CreateColorPicker(p, "Wall Color", wallColor, [](Color c) { wallColor = Color(c.r, c.g, c.b, 1); SaveCfg(); });
    BSML::Lite::CreateSliderSetting(p, "Brightness", 0.1f, brightness, 0, 5, [](float v) { brightness = v; SaveCfg(); });
    BSML::Lite::CreateText(p, "You can also open a panel from the Wall Colors button in the Mods menu", 4.0f);
}

extern "C" __attribute__((visibility("default"))) void setup(CModInfo* info) {
    *info = modInfo.to_c();
    Paper::Logger::RegisterFileContextId(MOD_ID);
    LoadCfg();
}

extern "C" __attribute__((visibility("default"))) void late_load() {
    il2cpp_functions::Init();
    custom_types::Register::AutoRegister();
    BSML::Init();
    BSML::Register::RegisterSettingsMenu("Wall Colors", SettingsActivated, false);
    BSML::Register::RegisterMenuButton("Wall Colors", "Change the color and brightness of walls", []() { TogglePanel(); });
    INSTALL_HOOK(logger, WallProperties);
    logger.info("WallColors ready");
}
