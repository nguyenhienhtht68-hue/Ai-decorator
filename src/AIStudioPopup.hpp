#pragma once

#include <Geode/Geode.hpp>
#include "Decorator.hpp"
#include "StyleDecorator.hpp"

class AIStudioPopup final : public geode::Popup {
public:
    static AIStudioPopup* create(std::vector<SelectedObject> selection, cocos2d::CCArray* nodes);

protected:
    bool init(std::vector<SelectedObject> selection, cocos2d::CCArray* nodes);
    void onClose(cocos2d::CCObject* sender) override;

private:
    enum class Mode { Decorate, CreateMap };

    std::vector<SelectedObject> m_selection;
    geode::Ref<cocos2d::CCArray> m_selectedNodes;
    geode::TextInput* m_prompt = nullptr;
    cocos2d::CCLabelBMFont* m_modeLabel = nullptr;
    cocos2d::CCLabelBMFont* m_summary = nullptr;
    cocos2d::CCLabelBMFont* m_difficultyLabel = nullptr;
    cocos2d::CCLabelBMFont* m_status = nullptr;
    cocos2d::CCMenu* m_difficultyMenu = nullptr;
    cocos2d::CCMenuItemSpriteExtra* m_applyButton = nullptr;

    Mode m_mode = Mode::Decorate;
    size_t m_difficulty = 1;
    int m_variant = 0;
    bool m_busy = false;
    bool m_closed = false;
    bool m_isMapDraft = false;
    size_t m_geometryCount = 0;

    std::vector<DecoObject> m_generated;
    styles::Result m_styleResult;

    void setMode(Mode mode);
    void setStatus(std::string const& text, bool error = false);
    void refreshDifficulty();
    void onDecorateTab(cocos2d::CCObject*);
    void onMapTab(cocos2d::CCObject*);
    void onDifficultyPrev(cocos2d::CCObject*);
    void onDifficultyNext(cocos2d::CCObject*);
    void onGenerate(cocos2d::CCObject*);
    void onApply(cocos2d::CCObject*);
    void onClassic(cocos2d::CCObject*);
    bool generateMap(std::string const& prompt);
    void applyStyleEffects(cocos2d::CCArray* created);
};
