#include <Geode/Geode.hpp>
#include <Geode/modify/CommentCell.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/GJAccountManager.hpp>
#include <Geode/binding/GJComment.hpp>
#include <Geode/binding/Slider.hpp>
#include <Geode/binding/SliderThumb.hpp>
#include <GUI/CCControlExtension/CCControlColourPicker.h>
#include <GUI/CCControlExtension/ColorPickerDelegate.h>
#include <Geode/mapping/CCControlColourPicker.hpp>
#include <Geode/mapping/ColorPickerDelegate.hpp>

using namespace geode::prelude;

static constexpr ccColor3B DEFAULT_PURPLE = {0xB5, 0x7B, 0xFF};

static ccColor3B savedColor() {
    auto hex = Mod::get()->getSavedValue<std::string>("color", "B57BFF");
    return cc3bFromHexString(hex).unwrapOr(DEFAULT_PURPLE);
}

class PurplePopup : public Popup, public cocos2d::extension::ColorPickerDelegate {
protected:
    ccColor3B m_color;
    cocos2d::extension::CCControlColourPicker* m_wheel = nullptr;
    Slider* m_sliders[3] = {};
    TextInput* m_hex = nullptr;
    CCLabelBMFont* m_preview = nullptr;
    bool m_syncing = false;

    bool init() {
        if (!Popup::init(400.f, 260.f)) return false;
        this->setTitle("Comment Color");
        m_color = savedColor();

        m_wheel = cocos2d::extension::CCControlColourPicker::colourPicker();
        m_wheel->setDelegate(this);
        m_mainLayer->addChildAtPosition(m_wheel, Anchor::Center, {-95.f, 0.f});

        char const* names[3] = {"R", "G", "B"};
        for (int i = 0; i < 3; i++) {
            float y = 55.f - i * 35.f;
            auto label = CCLabelBMFont::create(names[i], "goldFont.fnt");
            label->setScale(.6f);
            m_mainLayer->addChildAtPosition(label, Anchor::Center, {15.f, y});

            m_sliders[i] = Slider::create(this, menu_selector(PurplePopup::onSlider), .6f);
            m_mainLayer->addChildAtPosition(m_sliders[i], Anchor::Center, {100.f, y});
        }

        m_hex = TextInput::create(110.f, "Hex");
        m_hex->setFilter("0123456789abcdefABCDEF");
        m_hex->setMaxCharCount(6);
        m_hex->setCallback([this](std::string const& text) {
            if (m_syncing || text.size() != 6) return;
            if (auto color = cc3bFromHexString(text)) this->apply(color.unwrap(), m_hex);
        });
        m_mainLayer->addChildAtPosition(m_hex, Anchor::Center, {90.f, -55.f});

        m_preview = CCLabelBMFont::create("st34kfries preview", "chatFont.fnt");
        m_mainLayer->addChildAtPosition(m_preview, Anchor::Bottom, {0.f, 30.f});

        this->apply(m_color, nullptr);
        return true;
    }

    // Updates every control except the one being used
    void apply(ccColor3B color, CCNode* source) {
        if (m_syncing) return;
        m_syncing = true;
        m_color = color;
        if (source != m_wheel) m_wheel->setColorValue(color);
        GLubyte values[3] = {color.r, color.g, color.b};
        for (int i = 0; i < 3; i++) {
            if (source != m_sliders[i]) {
                m_sliders[i]->setValue(values[i] / 255.f);
                m_sliders[i]->updateBar();
            }
        }
        if (source != m_hex) m_hex->setString(cc3bToHexString(color));
        m_preview->setColor(color);
        Mod::get()->setSavedValue<std::string>("color", cc3bToHexString(color));
        m_syncing = false;
    }

    void onSlider(CCObject* sender) {
        auto thumb = static_cast<SliderThumb*>(sender);
        auto color = m_color;
        auto value = static_cast<GLubyte>(thumb->getValue() * 255.f + .5f);
        for (int i = 0; i < 3; i++) {
            if (m_sliders[i]->getThumb() != thumb) continue;
            if (i == 0) color.r = value;
            if (i == 1) color.g = value;
            if (i == 2) color.b = value;
            this->apply(color, m_sliders[i]);
        }
    }

    void colorValueChanged(ccColor3B color) override {
        this->apply(color, m_wheel);
    }

public:
    static PurplePopup* create() {
        auto popup = new PurplePopup();
        if (popup->init()) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

class $modify(ColorMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        if (auto menu = this->getChildByID("bottom-menu")) {
            auto button = CCMenuItemSpriteExtra::create(
                ButtonSprite::create("Color"), this, menu_selector(ColorMenuLayer::onColor)
            );
            button->setID("color-button"_spr);
            menu->addChild(button);
            menu->updateLayout();
        }
        return true;
    }

    void onColor(CCObject*) {
        PurplePopup::create()->show();
    }
};

static void tint(CCNode* node, ccColor3B color) {
    if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(node)) rgba->setColor(color);
    for (auto child : node->getChildrenExt()) tint(child, color);
}

class $modify(CommentCell) {
    static void onModify(auto& self) {
        // run after node IDs are assigned
        (void)self.setHookPriorityPost("CommentCell::loadFromComment", Priority::Late);
    }

    void loadFromComment(GJComment* comment) {
        CommentCell::loadFromComment(comment);
        if (!comment || comment->m_commentDeleted) return;

        auto target = string::toLower(Mod::get()->getSettingValue<std::string>("username"));
        auto account = GJAccountManager::get();
        bool match = string::toLower(std::string(comment->m_userName)) == target;
        // profile posts don't always carry a name, so also check your own account
        if (!match && comment->m_accountID > 0 && comment->m_accountID == account->m_accountID) {
            match = string::toLower(std::string(account->m_username)) == target;
        }
        if (!match) return;

        for (auto id : {"comment-text-area-label", "comment-text-label"}) {
            if (auto text = m_mainLayer->getChildByID(id)) tint(text, savedColor());
        }
    }
};
