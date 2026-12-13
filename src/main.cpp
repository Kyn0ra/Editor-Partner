#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/UndoObject.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <sstream>
#include <unordered_set>
#include <vector>

using namespace geode::prelude;

namespace {

constexpr float GROUND_OFFSET = 90.f;

enum class Style : int {
    Slaughterhouse = 0,
    TS2 = 1,
    Flamewall = 2
};

struct Palette {
    ccColor3B dark;
    ccColor3B accent;
    ccColor3B highlight;
};

Palette paletteFor(Style style) {
    switch (style) {
        case Style::TS2:
            return {{18, 5, 9}, {210, 24, 38}, {245, 230, 225}};
        case Style::Flamewall:
            return {{15, 5, 3}, {235, 48, 10}, {255, 145, 35}};
        case Style::Slaughterhouse:
        default:
            return {{4, 8, 24}, {28, 95, 220}, {235, 245, 255}};
    }
}

struct Anchor {
    GameObject* object = nullptr;
    CCPoint position;
    float rotation = 0.f;
    bool hazard = false;
};

bool isAnchor(GameObject* object, bool& hazard) {
    if (!object || object->m_isDecoration || object->m_isTrigger || object->m_isNoTouch) {
        return false;
    }

    switch (object->m_objectType) {
        case GameObjectType::Solid:
        case GameObjectType::Slope:
        case GameObjectType::Breakable:
            hazard = false;
            return true;
        case GameObjectType::Hazard:
        case GameObjectType::AnimatedHazard:
            hazard = true;
            return true;
        default:
            return false;
    }
}

std::string fmtObject(
    int objectID, float x, float y, float rotation, float scale,
    int mainChannel, int detailChannel, int zLayer
) {
    return fmt::format(
        "1,{},2,{:.2f},3,{:.2f},6,{:.2f},32,{:.3f},21,{},22,{},24,{},25,0;",
        objectID, x, y, rotation, scale, mainChannel, detailChannel, zLayer
    );
}

std::string fmtColorTrigger(int channel, ccColor3B color) {
    // Color Trigger (ID 899), assigned to the generated decoration's private channel.
    return fmt::format(
        "1,899,2,0,3,0,23,{},7,{},8,{},9,{},10,0,17,1,35,1;",
        channel,
        static_cast<int>(color.r),
        static_cast<int>(color.g),
        static_cast<int>(color.b)
    );
}

std::vector<Anchor> collectAnchors(LevelEditorLayer* editor) {
    std::vector<Anchor> anchors;
    for (auto object : CCArrayExt<GameObject*>(editor->m_objects)) {
        bool hazard = false;
        if (!isAnchor(object, hazard)) continue;
        auto pos = object->getPosition();
        pos.y -= GROUND_OFFSET;
        anchors.push_back({object, pos, object->getRotation(), hazard});
    }
    return anchors;
}

std::vector<int> allocatePrivateChannels(LevelEditorLayer* editor) {
    std::unordered_set<int> used;
    for (auto object : CCArrayExt<GameObject*>(editor->m_objects)) {
        auto raw = std::string(object->getSaveString(editor));
        std::stringstream stream(raw);
        std::string key, value;
        while (std::getline(stream, key, ',')) {
            if (!std::getline(stream, value, ',')) break;
            if (key != "19" && key != "21" && key != "22" && key != "23" && key != "50") {
                continue;
            }
            try {
                const int channel = std::stoi(value);
                if (channel >= 1 && channel <= 999) used.insert(channel);
            } catch (...) {
                // Ignore malformed or non-numeric property values.
            }
        }
    }

    std::vector<int> channels;
    for (int id = 999; id >= 900 && channels.size() < 3; --id) {
        if (!used.contains(id)) channels.push_back(id);
    }
    return channels;
}

CCArray* collectOldDecoration(LevelEditorLayer* editor) {
    auto result = CCArray::create();
    for (auto object : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (object->m_isDecoration) result->addObject(object);
    }
    return result;
}

void deleteWithEditor(LevelEditorLayer* editor, CCArray* objects) {
    if (!editor || !editor->m_editorUI || !objects || objects->count() == 0) return;
    auto ui = editor->m_editorUI;
    ui->deselectAll();
    ui->selectObjects(objects, true);
    ui->onDeleteSelected(nullptr);
    ui->updateButtons();
    ui->updateObjectInfoLabel();
}

std::string makeDecorationString(
    std::vector<Anchor> const& anchors,
    int mainChannel,
    int detailChannel,
    int darkChannel
) {
    std::string result;

    // Place simple, old-era decoration on the existing gameplay geometry.
    // These object IDs are legacy decorative bricks, spikes and gears.
    size_t blockIndex = 0;
    for (auto const& anchor : anchors) {
        auto const& p = anchor.position;

        if (anchor.hazard) {
            const int spikeID = (blockIndex % 3 == 0) ? 18 : ((blockIndex % 3 == 1) ? 19 : 20);
            result += fmtObject(spikeID, p.x, p.y, anchor.rotation, 0.72f, detailChannel, mainChannel, -1);

            if ((blockIndex % 2) == 0) {
                result += fmtObject(87, p.x + 20.f, p.y + 18.f, 0.f, 0.42f, mainChannel, detailChannel, -1);
            }
        } else {
            const int brickID = (blockIndex % 4 == 0) ? 113 : ((blockIndex % 2 == 0) ? 114 : 115);
            result += fmtObject(brickID, p.x, p.y, anchor.rotation, 0.56f, mainChannel, detailChannel, -1);

            if ((blockIndex % 3) == 0) {
                result += fmtObject(87, p.x + 14.f, p.y + 16.f, 0.f, 0.35f, detailChannel, mainChannel, -1);
            }
            if ((blockIndex % 5) == 0) {
                result += fmtObject(17, p.x - 14.f, p.y + 16.f, 90.f, 0.50f, mainChannel, darkChannel, -1);
            }
        }
        ++blockIndex;
    }

    // Sparse grid tiles behind the layout.
    if (anchors.size() >= 2) {
        float minX = anchors.front().position.x;
        float maxX = minX;
        float minY = anchors.front().position.y;
        float maxY = minY;
        for (auto const& a : anchors) {
            minX = std::min(minX, a.position.x);
            maxX = std::max(maxX, a.position.x);
            minY = std::min(minY, a.position.y);
            maxY = std::max(maxY, a.position.y);
        }

        minX = std::floor(minX / 120.f) * 120.f;
        maxX = std::ceil(maxX / 120.f) * 120.f;
        minY = std::floor(minY / 120.f) * 120.f;
        maxY = std::ceil(maxY / 120.f) * 120.f;

        float step = 120.f;
        auto estimate = static_cast<size_t>(
            ((maxX - minX) / step + 1.f) * ((maxY - minY) / step + 1.f)
        );
        if (estimate > 1600) step = 240.f;

        size_t placed = 0;
        for (float x = minX; x <= maxX && placed < 1600; x += step) {
            for (float y = minY; y <= maxY && placed < 1600; y += step) {
                result += fmtObject(114, x, y, 0.f, 0.24f, darkChannel, mainChannel, -3);
                ++placed;
            }
        }
    }

    return result;
}

bool validateGeneratedObjects(CCArray* created) {
    if (!created || created->count() == 0) return false;
    for (auto object : CCArrayExt<GameObject*>(created)) {
        // Never accept a generated object with a solid or hazard hitbox.
        if (!object->m_isDecoration && !object->m_isNoTouch && !object->m_isTrigger) {
            return false;
        }
    }
    return true;
}

bool applyStyle(LevelEditorLayer* editor, Style style) {
    if (!editor || !editor->m_editorUI) {
        Notification::create("Open a level in the editor first.", NotificationIcon::Info)->show();
        return false;
    }
    if (editor->m_playbackMode == PlaybackMode::Playing) {
        Notification::create("Stop playtesting before converting.", NotificationIcon::Error)->show();
        return false;
    }

    auto anchors = collectAnchors(editor);
    if (anchors.empty()) {
        Notification::create("No blocks or hazards found to decorate.", NotificationIcon::Error)->show();
        return false;
    }

    auto palette = paletteFor(style);
    // Pick three unused custom channels so the palette cannot recolor existing level objects.
    auto channels = allocatePrivateChannels(editor);
    if (channels.size() < 3) {
        Notification::create("No free custom color channels were found (900-999).", NotificationIcon::Info)->show();
        return false;
    }
    const int mainChannel = channels[0];
    const int detailChannel = channels[1];
    const int darkChannel = channels[2];

    std::string raw;
    raw += fmtColorTrigger(mainChannel, palette.accent);
    raw += fmtColorTrigger(detailChannel, palette.highlight);
    raw += fmtColorTrigger(darkChannel, palette.dark);
    raw += makeDecorationString(anchors, mainChannel, detailChannel, darkChannel);

    auto maxObjects = static_cast<size_t>(
        Mod::get()->getSettingValue<int64_t>("max-generated-objects")
    );
    size_t proposed = static_cast<size_t>(std::count(raw.begin(), raw.end(), ';'));
    if (proposed > maxObjects) {
        Notification::create(
            fmt::format("This conversion needs {} objects; limit is {}.", proposed, maxObjects),
            NotificationIcon::Error
        )->show();
        return false;
    }

    // Create first and validate actual game object types before deleting anything.
    auto created = editor->createObjectsFromString(gd::string(raw), true, true);
    if (!validateGeneratedObjects(created)) {
        deleteWithEditor(editor, created);
        Notification::create(
            "The game classified a generated piece as non-decoration. Nothing was replaced.",
            NotificationIcon::Error
        )->show();
        return false;
    }

    editor->addToUndoList(UndoObject::createWithArray(created, UndoCommand::Paste), false);

    if (Mod::get()->getSettingValue<bool>("replace-existing-deco")) {
        auto oldDecoration = collectOldDecoration(editor);
        deleteWithEditor(editor, oldDecoration);
    }

    editor->m_editorUI->deselectAll();
    editor->m_editorUI->selectObjects(created, true);
    editor->m_editorUI->updateButtons();
    editor->m_editorUI->updateObjectInfoLabel();

    Notification::create(
        fmt::format("Auto Shitty Deco added {} objects. Undo twice to restore the previous decoration.", created->count()),
        NotificationIcon::Success
    )->show();
    return true;
}

} // namespace

class ShittyDecoPopup : public geode::Popup {
protected:
    int m_style = 0;
    CCLabelBMFont* m_status = nullptr;

    bool init() {
        if (!Popup::init(340.f, 210.f)) return false;
        this->setTitle("Auto Shitty Deco");

        auto description = CCLabelBMFont::create(
            "Keeps gameplay objects. Replaces decoration with simple legacy-style pieces.",
            "chatFont.fnt"
        );
        description->setScale(0.42f);
        description->setPosition({170.f, 163.f});
        m_mainLayer->addChild(description);

        const char* names[] = {
            "Shitty Slaughterhouse",
            "Shitty TS2",
            "Shitty Flamewall"
        };
        const char* hints[] = {
            "Blue grid / white",
            "Red / black",
            "Ember red / orange"
        };

        for (int i = 0; i < 3; ++i) {
            auto label = CCLabelBMFont::create(names[i], "bigFont.fnt");
            label->setScale(0.43f);
            auto item = CCMenuItemLabel::create(label, this, menu_selector(ShittyDecoPopup::onStyle));
            item->setTag(i);
            item->setPosition({170.f, 125.f - i * 32.f});
            m_buttonMenu->addChild(item);

            auto hint = CCLabelBMFont::create(hints[i], "chatFont.fnt");
            hint->setScale(0.34f);
            hint->setPosition({170.f, 112.f - i * 32.f});
            m_mainLayer->addChild(hint);
        }

        auto convertLabel = CCLabelBMFont::create("CONVERT FULL LEVEL", "bigFont.fnt");
        convertLabel->setScale(0.52f);
        auto convert = CCMenuItemLabel::create(
            convertLabel, this, menu_selector(ShittyDecoPopup::onConvert)
        );
        convert->setPosition({170.f, 28.f});
        m_buttonMenu->addChild(convert);

        m_status = CCLabelBMFont::create("Make a copy of your level first.", "chatFont.fnt");
        m_status->setScale(0.38f);
        m_status->setPosition({170.f, 52.f});
        m_mainLayer->addChild(m_status);

        return true;
    }

    void onStyle(CCObject* sender) {
        m_style = static_cast<CCNode*>(sender)->getTag();
        const char* names[] = {
            "Selected: Shitty Slaughterhouse",
            "Selected: Shitty TS2",
            "Selected: Shitty Flamewall"
        };
        m_status->setString(names[std::clamp(m_style, 0, 2)]);
    }

    void onConvert(CCObject*) {
        auto editor = LevelEditorLayer::get();
        if (applyStyle(editor, static_cast<Style>(m_style))) {
            this->onClose(nullptr);
        }
    }

public:
    static ShittyDecoPopup* create() {
        auto ret = new ShittyDecoPopup();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(AutoShittyDecoEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto label = CCLabelBMFont::create("SHITTY", "bigFont.fnt");
        label->setScale(0.42f);
        auto button = CCMenuItemLabel::create(
            label, this, menu_selector(AutoShittyDecoEditorUI::onAutoShittyDeco)
        );

        auto menu = CCMenu::create();
        menu->setID("auto-shitty-deco-menu");
        menu->addChild(button);
        this->addChild(menu, 100);

        auto win = CCDirector::get()->getWinSize();
        CCPoint position = {95.f, win.height / 2.f + 75.f};
        if (auto playback = this->getChildByID("playback-menu")) {
            if (auto music = playback->getChildByID("music-playback-button")) {
                auto world = playback->convertToWorldSpace(music->getPosition());
                position = {world.x + music->getScaledContentWidth() / 2.f + 35.f, world.y};
            }
        }
        menu->setPosition(position);
        return true;
    }

    void onAutoShittyDeco(CCObject*) {
        if (auto popup = ShittyDecoPopup::create()) popup->show();
    }
};

$on_mod(Loaded) {
    log::info("Auto Shitty Deco loaded. The converter only targets decoration objects.");
}
