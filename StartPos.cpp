#include "StartPos.hpp"
#include "Hacks.hpp"
#include "Util.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <vector>

using namespace geode::prelude;

namespace startpos {

namespace {
double g_lastSwitch = -100.0;

// the level's start positions, left to right
std::vector<StartPosObject*> sorted(PlayLayer* pl) {
    std::vector<StartPosObject*> out;
    if (!pl || !pl->m_startPosObjects) return out;
    auto arr = pl->m_startPosObjects;
    for (unsigned i = 0; i < arr->count(); i++) {
        auto o = geode::cast::typeinfo_cast<StartPosObject*>(arr->objectAtIndex(i));
        if (o) out.push_back(o);
    }
    std::stable_sort(out.begin(), out.end(), [](StartPosObject* a, StartPosObject* b) {
        return a->getPositionX() < b->getPositionX();
    });
    return out;
}
}  // namespace

int count() { return static_cast<int>(sorted(hacks::playLayer()).size()); }

int index() {
    auto pl = hacks::playLayer();
    if (!pl || !pl->m_startPosObject) return 0;
    auto list = sorted(pl);
    for (size_t i = 0; i < list.size(); i++)
        if (list[i] == pl->m_startPosObject) return static_cast<int>(i) + 1;
    return 0;
}

void go(int idx) {
    auto pl = hacks::playLayer();
    if (!pl) return;
    auto list = sorted(pl);
    if (list.empty()) return;
    int n = static_cast<int>(list.size());
    idx = ((idx % (n + 1)) + (n + 1)) % (n + 1);
    StartPosObject* target = idx == 0 ? nullptr : list[static_cast<size_t>(idx - 1)];
    if (pl->m_isPracticeMode) pl->removeAllCheckpoints();
    pl->switchToStartPosObject(target);
    g_lastSwitch = util::now();
}

void step(int dir) { go(index() + (dir < 0 ? -1 : 1)); }

float shownFor() { return static_cast<float>(util::now() - g_lastSwitch); }

}  // namespace startpos
