#include <Geode/Geode.hpp>
#include <Geode/modify/GameObject.hpp>
#include <algorithm>

using namespace geode::prelude;

namespace {
bool enabled() {
    return Mod::get()->getSettingValue<bool>("enabled");
}

float strength() {
    return static_cast<float>(Mod::get()->getSettingValue<int64_t>("strength")) / 100.f;
}

ccColor3B shittyPalette(int objectID) {
    // One deliberately crude palette for every level. The object ID only
    // varies the tint slightly; it never selects a level-specific style.
    static constexpr ccColor3B colors[] = {
        {24, 18, 42}, {38, 28, 58}, {18, 42, 48},
        {54, 34, 42}, {36, 48, 24}, {48, 32, 62}
    };
    return colors[static_cast<unsigned int>(objectID < 0 ? -objectID : objectID) % 6];
}

ccColor3B mix(ccColor3B original, ccColor3B target, float amount) {
    amount = std::clamp(amount, 0.f, 1.f);
    return {
        static_cast<GLubyte>(original.r + (target.r - original.r) * amount),
        static_cast<GLubyte>(original.g + (target.g - original.g) * amount),
        static_cast<GLubyte>(original.b + (target.b - original.b) * amount)
    };
}

bool isDecoration(GameObject* object) {
    return object && (object->m_isDecoration || object->m_isDecoration2);
}
}

class $modify(ShittyDecoGameObject, GameObject) {
    void setObjectColor(ccColor3B const& color) {
        if (!enabled() || !isDecoration(this)) {
            GameObject::setObjectColor(color);
            return;
        }

        auto tint = shittyPalette(m_objectID);
        GameObject::setObjectColor(mix(color, tint, strength()));
    }

    void setGlowColor(ccColor3B const& color) {
        if (!enabled() || !isDecoration(this)) {
            GameObject::setGlowColor(color);
            return;
        }

        // Glow is intentionally muddy and subdued, like cheap old deco.
        auto tint = mix(shittyPalette(m_objectID), {92, 76, 48}, 0.35f);
        GameObject::setGlowColor(mix(color, tint, strength()));
    }

    void setChildColor(ccColor3B const& color) {
        if (!enabled() || !isDecoration(this)) {
            GameObject::setChildColor(color);
            return;
        }

        GameObject::setChildColor(mix(color, shittyPalette(m_objectID), strength()));
    }
};

$on_mod(Loaded) {
    log::info("Auto Shitty Deco loaded. Global decoration tint is {}.",
        enabled() ? "enabled" : "disabled");
}
