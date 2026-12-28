#include "AIStudioPopup.hpp"
#include "DecoratorPopup.hpp"

#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/UndoObject.hpp>
#include <Geode/ui/Notification.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr float W = 500.f;
    constexpr float H = 340.f;
    constexpr float TILE = 30.f;
    constexpr float GROUND_Y = 15.f;

    constexpr std::array<char const*, 11> DIFFICULTIES = {
        "Beginner", "Easy", "Normal", "Hard", "Harder", "Insane",
        "Easy Demon", "Medium Demon", "Hard Demon", "Insane Demon", "Extreme Demon"
    };

    CCLabelBMFont* makeLabel(char const* value, float scale, CCPoint pos, CCNode* parent,
                             ccColor3B color = {235, 245, 255}) {
        auto label = CCLabelBMFont::create(value, "bigFont.fnt");
        if (!label) return nullptr;
        label->setScale(scale);
        label->setColor(color);
        label->setPosition(pos);
        parent->addChild(label);
        return label;
    }

    CCMenuItemSpriteExtra* makeButton(char const* value, float scale, CCPoint pos,
                                      CCObject* target, SEL_MenuHandler callback, CCMenu* menu,
                                      char const* frame = "GJ_button_04.png") {
        auto sprite = ButtonSprite::create(value, "bigFont.fnt", frame, scale);
        if (!sprite) return nullptr;
        auto item = CCMenuItemSpriteExtra::create(sprite, target, callback);
        if (!item) return nullptr;
        item->setPosition(pos);
        menu->addChild(item);
        return item;
    }

    bool objectExists(int id) {
        return id > 0 && GameObject::createWithKey(id) != nullptr;
    }

    void addMapObject(std::vector<DecoObject>& output, std::vector<SelectedObject>& anchors,
                      int id, float x, float y) {
        auto object = GameObject::createWithKey(id);
        if (!object) return;

        DecoObject deco;
        deco.id = id;
        deco.x = x;
        deco.y = y;
        output.push_back(deco);

        auto rect = object->getObjectRect();
        SelectedObject anchor{};
        anchor.id = id;
        anchor.x = x;
        anchor.y = y;
        anchor.rotation = 0.f;
        anchor.scaleX = 1.f;
        anchor.scaleY = 1.f;
        anchor.solid = object->m_objectType == GameObjectType::Solid;
        anchor.flipX = false;
        anchor.flipY = false;
        anchor.type = static_cast<int>(object->m_objectType);
        anchor.hbW = rect.size.width;
        anchor.hbH = rect.size.height;
        anchor.radius = object->m_objectRadius;
        anchor.isDeco = object->m_isDecoration || object->m_isDecoration2 || object->m_isNoTouch ||
                        object->m_isPassable || object->m_isTrigger;
        anchors.push_back(anchor);
    }

    struct MapProfile {
        int tiles;
        int hazardSpacing;
        int spikeRun;
        int gapSpacing;
        int gapSize;
    };

    MapProfile profileFor(size_t difficulty) {
        static constexpr MapProfile profiles[] = {
            {78, 22, 1, 0, 0},   // Beginner
            {82, 18, 1, 0, 0},   // Easy
            {86, 15, 1, 0, 0},   // Normal
            {90, 13, 1, 38, 1},  // Hard
            {94, 11, 2, 34, 1},  // Harder
            {98, 10, 2, 31, 1},  // Insane
            {102, 9, 2, 29, 1},  // Easy Demon
            {106, 8, 2, 27, 1},  // Medium Demon
            {110, 7, 3, 25, 2},  // Hard Demon
            {114, 6, 3, 23, 2},  // Insane Demon
            {118, 5, 3, 21, 2}   // Extreme Demon
        };
        return profiles[difficulty > 10 ? 10 : difficulty];
    }

    void placeUndoable(LevelEditorLayer* editor, CCArray* created) {
        if (!editor || !created || created->count() == 0) return;
        editor->addToUndoList(UndoObject::createWithArray(created, UndoCommand::Paste), false);
        if (editor->m_editorUI) {
            editor->m_editorUI->deselectAll();
            editor->m_editorUI->selectObjects(created, true);
            editor->m_editorUI->updateButtons();
        }
    }
}

AIStudioPopup* AIStudioPopup::create(std::vector<SelectedObject> selection, CCArray* nodes) {
    auto ret = new AIStudioPopup();
    if (ret && ret->init(std::move(selection), nodes)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool AIStudioPopup::init(std::vector<SelectedObject> selection, CCArray* nodes) {
    if (!Popup::init(W, H)) return false;
    m_selection = std::move(selection);
    m_selectedNodes = nodes ? Ref<CCArray>(nodes) : Ref<CCArray>(CCArray::create());
    this->setTitle("AI DECORATOR STUDIO");

    auto panel = CCScale9Sprite::create("square02b_001.png");
    if (panel) {
        panel->setContentSize({W - 20.f, H - 40.f});
        panel->setColor({8, 18, 38});
        panel->setOpacity(235);
        panel->setPosition({W / 2.f, H / 2.f - 2.f});
        m_mainLayer->addChild(panel, -2);
    }

    makeLabel("OFFLINE ENGINE  |  NEURAL + EXEMPLAR + STYLE DATA", .34f,
              {W / 2.f, 292.f}, m_mainLayer, {115, 205, 235});

    auto tabMenu = CCMenu::create();
    tabMenu->setPosition({0, 0});
    m_mainLayer->addChild(tabMenu);
    makeButton("DECO AI", .50f, {150.f, 255.f}, this,
               menu_selector(AIStudioPopup::onDecorateTab), tabMenu, "GJ_button_01.png");
    makeButton("CREATE MAP", .50f, {350.f, 255.f}, this,
               menu_selector(AIStudioPopup::onMapTab), tabMenu, "GJ_button_04.png");

    auto inputBg = CCScale9Sprite::create("square02b_001.png");
    if (inputBg) {
        inputBg->setContentSize({W - 54.f, 58.f});
        inputBg->setColor({2, 8, 20});
        inputBg->setOpacity(220);
        inputBg->setPosition({W / 2.f, 198.f});
        m_mainLayer->addChild(inputBg);
    }

    m_prompt = TextInput::create(W - 82.f,
        "Ý tưởng: neon cyan, dark castle, warm sunset, mechanical...", "chatFont.fnt");
    if (!m_prompt) return false;
    m_prompt->setMaxCharCount(200);
    m_prompt->setCommonFilter(CommonFilter::Any);
    m_prompt->hideBG();
    m_prompt->setAlignment(Label::Alignment::Left);
    m_prompt->setString(Mod::get()->getSavedValue<std::string>("offline-last-prompt", ""));
    m_prompt->setPosition({W / 2.f, 198.f});
    m_mainLayer->addChild(m_prompt, 2);

    m_modeLabel = makeLabel("DECORATE YOUR SELECTION", .48f, {W / 2.f, 151.f},
                            m_mainLayer, {85, 220, 255});
    m_summary = makeLabel("Selected objects: 0", .40f, {W / 2.f, 129.f},
                           m_mainLayer, {190, 215, 240});

    m_difficultyMenu = CCMenu::create();
    m_difficultyMenu->setPosition({0, 0});
    m_mainLayer->addChild(m_difficultyMenu);
    makeButton("<", .42f, {105.f, 91.f}, this,
               menu_selector(AIStudioPopup::onDifficultyPrev), m_difficultyMenu);
    makeButton(">", .42f, {395.f, 91.f}, this,
               menu_selector(AIStudioPopup::onDifficultyNext), m_difficultyMenu);
    m_difficultyLabel = makeLabel("MAP DIFFICULTY: EASY", .45f, {W / 2.f, 91.f},
                                  m_mainLayer, {255, 220, 125});

    m_status = makeLabel("Ready. Everything runs locally; no API key or internet is needed.",
                         .36f, {W / 2.f, 58.f}, m_mainLayer, {165, 225, 190});
    if (m_status) m_status->limitLabelWidth(W - 54.f, .36f, .20f);

    auto actionMenu = CCMenu::create();
    actionMenu->setPosition({0, 0});
    m_mainLayer->addChild(actionMenu);
    makeButton("CLASSIC", .42f, {82.f, 22.f}, this,
               menu_selector(AIStudioPopup::onClassic), actionMenu, "GJ_button_04.png");
    makeButton("GENERATE", .48f, {270.f, 22.f}, this,
               menu_selector(AIStudioPopup::onGenerate), actionMenu, "GJ_button_01.png");
    m_applyButton = makeButton("APPLY", .48f, {424.f, 22.f}, this,
                               menu_selector(AIStudioPopup::onApply), actionMenu, "GJ_button_02.png");
    if (!m_applyButton) return false;
    m_applyButton->setVisible(false);

    refreshDifficulty();
    setMode(Mode::Decorate);
    return true;
}

void AIStudioPopup::onClose(CCObject* sender) {
    m_closed = true;
    Popup::onClose(sender);
}

void AIStudioPopup::setStatus(std::string const& text, bool error) {
    if (!m_status) return;
    m_status->setString(text.c_str());
    m_status->setColor(error ? ccColor3B{255, 110, 120} : ccColor3B{165, 225, 190});
    m_status->limitLabelWidth(W - 54.f, .36f, .20f);
}

void AIStudioPopup::refreshDifficulty() {
    if (m_difficultyLabel) {
        m_difficultyLabel->setString(fmt::format("MAP DIFFICULTY: {}", DIFFICULTIES[m_difficulty]).c_str());
    }
}

void AIStudioPopup::setMode(Mode mode) {
    m_mode = mode;
    m_generated.clear();
    m_styleResult = {};
    m_geometryCount = 0;
    m_isMapDraft = mode == Mode::CreateMap;
    m_applyButton->setVisible(false);

    if (mode == Mode::Decorate) {
        m_modeLabel->setString("DECORATE YOUR SELECTION");
        m_summary->setString(fmt::format("Selected objects: {}", m_selection.size()).c_str());
        m_difficultyLabel->setVisible(false);
        m_difficultyMenu->setVisible(false);
        setStatus(m_selection.empty()
            ? "Select blocks or gameplay structures first, then use DECO AI."
            : "Offline style engine will decorate hitboxes; original gameplay objects stay untouched.");
    } else {
        m_modeLabel->setString("CREATE A NEW LEVEL SECTION");
        m_summary->setString("Creates a route plus style-based deco; existing objects are not deleted.");
        m_difficultyLabel->setVisible(true);
        m_difficultyMenu->setVisible(true);
        setStatus("Choose a difficulty and describe the theme. Generate creates an editable draft.");
    }
}

void AIStudioPopup::onDecorateTab(CCObject*) {
    if (!m_busy) setMode(Mode::Decorate);
}

void AIStudioPopup::onMapTab(CCObject*) {
    if (!m_busy) setMode(Mode::CreateMap);
}

void AIStudioPopup::onDifficultyPrev(CCObject*) {
    if (m_busy || m_mode != Mode::CreateMap) return;
    m_difficulty = (m_difficulty + DIFFICULTIES.size() - 1) % DIFFICULTIES.size();
    refreshDifficulty();
}

void AIStudioPopup::onDifficultyNext(CCObject*) {
    if (m_busy || m_mode != Mode::CreateMap) return;
    m_difficulty = (m_difficulty + 1) % DIFFICULTIES.size();
    refreshDifficulty();
}

bool AIStudioPopup::generateMap(std::string const& prompt) {
    if (!objectExists(1)) {
        setStatus("This GD installation does not expose standard block ID 1.", true);
        return false;
    }
    if (!objectExists(8)) {
        setStatus("This GD installation does not expose standard spike ID 8.", true);
        return false;
    }

    auto profile = profileFor(m_difficulty);
    float startX = 15.f;
    if (!m_selection.empty()) {
        float maxX = -INFINITY;
        for (auto const& object : m_selection) maxX = std::max(maxX, object.x);
        startX = std::ceil((maxX + 180.f) / TILE) * TILE + 15.f;
    }

    std::vector<DecoObject> geometry;
    std::vector<SelectedObject> anchors;
    geometry.reserve(static_cast<size_t>(profile.tiles + 36));
    anchors.reserve(static_cast<size_t>(profile.tiles + 36));

    size_t gapCount = 0;
    size_t hazardCount = 0;
    int run = std::clamp(profile.spikeRun, 1, 3);
    for (int i = 0; i < profile.tiles; ++i) {
        float x = startX + static_cast<float>(i) * TILE;
        bool inGap = profile.gapSpacing > 0 &&
                     (i % profile.gapSpacing) >= profile.gapSpacing - profile.gapSize;
        if (inGap) {
            if (i == 0 || (i % profile.gapSpacing) == profile.gapSpacing - profile.gapSize) ++gapCount;
        } else {
            addMapObject(geometry, anchors, 1, x, GROUND_Y);
        }

        bool hazardStep = i > 8 && i < profile.tiles - 7 &&
                          (i % profile.hazardSpacing) == (profile.hazardSpacing - 2);
        if (hazardStep && !inGap) {
            bool safeAhead = true;
            for (int k = 1; k <= run; ++k) {
                int next = i + k;
                if (next >= profile.tiles - 5) { safeAhead = false; break; }
                if (profile.gapSpacing > 0 &&
                    (next % profile.gapSpacing) >= profile.gapSpacing - profile.gapSize) {
                    safeAhead = false;
                    break;
                }
            }
            if (safeAhead) {
                for (int k = 0; k < run; ++k) {
                    addMapObject(geometry, anchors, 8, x + static_cast<float>(k) * TILE, GROUND_Y + TILE);
                    ++hazardCount;
                }
                i += run - 1;
            }
        }
    }

    if (geometry.empty() || anchors.empty()) {
        setStatus("The offline map generator could not create a valid route.", true);
        return false;
    }

    m_generated = std::move(geometry);
    m_geometryCount = m_generated.size();

    // Reuse the original trained Neural / Exemplar / Style engine to style the new route.
    // This is local generation; no request is sent to any online service.
    auto styled = styles::generateFromPrompt(prompt, anchors, m_variant++);
    if (styled) {
        m_styleResult = std::move(styled).unwrap();
        m_generated.insert(m_generated.end(), m_styleResult.objects.begin(), m_styleResult.objects.end());
        setStatus(fmt::format("{} | {} route objects + {} style objects; {} gaps, {} hazards. Review before Apply.",
            DIFFICULTIES[m_difficulty], m_geometryCount, m_styleResult.objects.size(), gapCount, hazardCount));
    } else {
        m_styleResult = {};
        setStatus(fmt::format("Route draft ready: {} blocks/hazards. Style pass skipped: {}",
            m_geometryCount, styled.unwrapErr()));
    }

    m_applyButton->setVisible(true);
    m_summary->setString(fmt::format("Draft length: {} tiles | Difficulty: {}",
        profile.tiles, DIFFICULTIES[m_difficulty]).c_str());
    return true;
}

void AIStudioPopup::onGenerate(CCObject*) {
    if (m_busy) return;
    std::string prompt = m_prompt ? m_prompt->getString() : std::string{};
    if (prompt.empty()) {
        setStatus("Enter an idea first, for example: neon cyan city, dark mechanical ruins, warm sunset.", true);
        return;
    }
    Mod::get()->setSavedValue<std::string>("offline-last-prompt", prompt);
    m_generated.clear();
    m_styleResult = {};
    m_applyButton->setVisible(false);

    if (m_mode == Mode::Decorate) {
        if (m_selection.empty()) {
            setStatus("No structure selected. Select blocks first or switch to CREATE MAP.", true);
            return;
        }
        auto result = styles::generateFromPrompt(prompt, m_selection, m_variant++);
        if (!result) {
            setStatus(result.unwrapErr(), true);
            return;
        }
        m_styleResult = std::move(result).unwrap();
        m_generated = m_styleResult.objects;
        if (m_generated.empty()) {
            setStatus("The offline style engine found no suitable decoration for this selection.", true);
            return;
        }
        m_geometryCount = 0;
        setStatus(fmt::format("Offline Neural/Exemplar style match: {} decoration objects. Review, then Apply.",
                              m_generated.size()));
        m_summary->setString(fmt::format("{} selected objects | {} generated decorations",
            m_selection.size(), m_generated.size()).c_str());
        m_applyButton->setVisible(true);
        return;
    }

    m_busy = true;
    bool ok = generateMap(prompt);
    m_busy = false;
    if (!ok) m_applyButton->setVisible(false);
}

void AIStudioPopup::applyStyleEffects(CCArray* created) {
    if (!created || created->count() == 0 || m_styleResult.objects.empty()) return;
    if (!m_styleResult.colors.empty()) styles::applyColors(m_styleResult.colors);

    auto editor = LevelEditorLayer::get();
    if (!editor) return;

    if (styles::options().pulses && m_styleResult.pulse.channel > 0) {
        float minX = INFINITY, maxX = -INFINITY, maxY = -INFINITY;
        for (auto const& d : m_styleResult.objects) {
            minX = std::min(minX, d.x);
            maxX = std::max(maxX, d.x);
            maxY = std::max(maxY, d.y);
        }
        auto const& p = m_styleResult.pulse;
        std::string triggers;
        float gap = std::max(p.gap, (maxX - minX) / 16.f);
        for (float x = minX - 30.f; x <= maxX; x += gap) {
            triggers += fmt::format("1,1006,2,{},3,{},51,{},52,0,45,{},46,{},47,{},7,{},8,{},9,{};",
                decorator::fmtNum(x), decorator::fmtNum(maxY + 90.f), p.channel,
                decorator::fmtNum(p.fadeIn), decorator::fmtNum(p.hold), decorator::fmtNum(p.fadeOut),
                static_cast<int>(p.color.r), static_cast<int>(p.color.g), static_cast<int>(p.color.b));
        }
        if (!triggers.empty()) {
            if (auto pulses = editor->createObjectsFromString(triggers, true, true)) {
                created->addObjectsFromArray(pulses);
            }
        }
    }

    if (m_styleResult.shift.enabled && m_styleResult.shift.channel > 0) {
        float minX = INFINITY, maxX = -INFINITY, maxY = -INFINITY;
        for (auto const& d : m_styleResult.objects) {
            minX = std::min(minX, d.x);
            maxX = std::max(maxX, d.x);
            maxY = std::max(maxY, d.y);
        }
        auto const& shift = m_styleResult.shift;
        auto colorTrigger = [&](float x, ccColor3B color) {
            return fmt::format("1,899,2,{},3,{},23,{},7,{},8,{},9,{},10,{},17,1,35,1;",
                decorator::fmtNum(x), decorator::fmtNum(maxY + 120.f), shift.channel,
                static_cast<int>(color.r), static_cast<int>(color.g), static_cast<int>(color.b),
                decorator::fmtNum(shift.duration));
        };
        auto triggers = colorTrigger((minX + maxX) / 2.f, shift.to) +
                        colorTrigger(maxX + 30.f, shift.back);
        if (auto shifts = editor->createObjectsFromString(triggers, true, true)) {
            created->addObjectsFromArray(shifts);
        }
    }
}

void AIStudioPopup::onApply(CCObject*) {
    if (m_busy || m_generated.empty()) return;
    auto editor = LevelEditorLayer::get();
    if (!editor || !editor->m_editorUI) {
        setStatus("Level Editor is unavailable. Reopen the editor and try again.", true);
        return;
    }

    auto created = editor->createObjectsFromString(decorator::toObjectString(m_generated), true, true);
    if (!created || created->count() == 0) {
        setStatus("Geometry Dash rejected the generated object string. Nothing was placed.", true);
        return;
    }
    applyStyleEffects(created);
    placeUndoable(editor, created);
    Notification::create(fmt::format("Placed {} objects as one Undo step.", created->count()),
                         NotificationIcon::Success)->show();
    m_generated.clear();
    m_applyButton->setVisible(false);
    setStatus("Applied. Use Undo once to revert the complete generated set.");
}

void AIStudioPopup::onClassic(CCObject*) {
    if (m_busy) return;
    if (m_selection.empty()) {
        setStatus("Classic Style needs selected objects. Select a structure first.", true);
        return;
    }
    auto popup = DecoratorPopup::create(m_selection, m_selectedNodes.data());
    if (!popup) {
        setStatus("Classic Style window could not be opened.", true);
        return;
    }
    popup->show();
}
