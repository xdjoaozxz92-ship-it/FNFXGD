#include <Geode/Geode.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
using namespace geode::prelude;

static int s_lane = -1; // -1 = toque/espaco (vale em qualquer pista)
constexpr double WINDOW = 0.15, LEAD = 1.5;

class $modify(RitmoLayer, PlayLayer) {
    struct Fields {
        std::vector<double> notes;
        std::vector<bool> done;
        bool recording = true;
        int combo = 0;
        CCDrawNode* draw = nullptr;
        CCLabelBMFont* label = nullptr;
        std::string key;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        auto f = m_fields.self();
        f->key = fmt::format("chart-{}-{}", level->m_levelID.value(), std::string(level->m_levelName));
        f->notes = Mod::get()->getSavedValue<std::vector<double>>(f->key);
        f->recording = f->notes.empty() || Mod::get()->getSettingValue<bool>("record");
        if (f->recording) f->notes.clear();
        f->done.assign(f->notes.size(), false);

        auto size = CCDirector::get()->getWinSize();
        f->draw = CCDrawNode::create();
        this->addChild(f->draw, 1000);
        f->label = CCLabelBMFont::create(f->recording ? "GRAVANDO" : "RITMO", "bigFont.fnt");
        f->label->setPosition({size.width / 2, size.height - 40});
        f->label->setScale(0.5f);
        this->addChild(f->label, 1001);
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        auto f = m_fields.self();
        double now = m_gameState.m_levelTime;
        f->combo = 0;
        if (f->recording) {
            std::erase_if(f->notes, [now](double t) { return t >= now; });
        } else {
            for (size_t i = 0; i < f->notes.size(); i++) f->done[i] = f->notes[i] < now;
        }
    }

    void press() {
        auto f = m_fields.self();
        double now = m_gameState.m_levelTime;
        if (f->recording) {
            f->notes.push_back(now);
            return;
        }
        for (size_t i = 0; i < f->notes.size(); i++) {
            if (f->done[i] || std::abs(f->notes[i] - now) > WINDOW) continue;
            if (s_lane != -1 && s_lane != static_cast<int>(i % 4)) continue;
            f->done[i] = true;
            f->combo++;
            if (f->label) f->label->setString(fmt::format("Combo {}", f->combo).c_str());
            return;
        }
    }

    void levelComplete() {
        auto f = m_fields.self();
        if (f->recording) {
            Mod::get()->setSavedValue(f->key, f->notes);
            Mod::get()->setSettingValue<bool>("record", false);
        }
        PlayLayer::levelComplete();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto f = m_fields.self();
        if (!f->draw) return;
        f->draw->clear();
        if (f->recording) return;

        auto size = CCDirector::get()->getWinSize();
        float w = 34, left = size.width - 4 * w - 20, hitY = 50;
        double now = m_gameState.m_levelTime;
        ccColor4F colors[4] = {{0.2f,0.5f,1,1}, {1,0.9f,0.2f,1}, {1,0.3f,0.3f,1}, {0.3f,1,0.4f,1}};
        ccColor4F none = {0,0,0,0};

        f->draw->drawRect({left, 0}, {left + 4 * w, size.height}, {0,0,0,0.5f}, 0, none);
        f->draw->drawRect({left, hitY - 2}, {left + 4 * w, hitY + 2}, {1,1,1,1}, 0, none);

        for (size_t i = 0; i < f->notes.size(); i++) {
            if (f->done[i]) continue;
            double diff = f->notes[i] - now;
            if (diff < -WINDOW) {
                f->done[i] = true;
                f->combo = 0;
                if (f->label) f->label->setString("Errou");
                continue;
            }
            if (diff > LEAD) break;
            int lane = i % 4;
            float x = left + lane * w;
            float y = hitY + static_cast<float>(diff / LEAD) * (size.height - hitY);
            f->draw->drawRect({x + 2, y - 6}, {x + w - 2, y + 6}, colors[lane], 0, none);
        }
    }
};

class $modify(GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        auto pl = PlayLayer::get();
        if (down && button == 1 && isPlayer1 && pl && static_cast<GJBaseGameLayer*>(pl) == this) {
            static_cast<RitmoLayer*>(pl)->press();
        }
    }
};

$on_mod(Loaded) {
    for (int i = 0; i < 4; i++) {
        listenForKeybindSettingPresses(fmt::format("lane-{}", i + 1),
            [i](Keybind const&, bool down, bool repeat, double) {
                auto pl = PlayLayer::get();
                if (!pl || pl->m_isPaused || repeat) return;
                s_lane = i;
                pl->handleButton(down, 1, true);
                s_lane = -1;
            });
