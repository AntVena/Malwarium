#include "core/content/story.h"

#include "core/is_index.h"
#include "core/content/areas/area_defs.h"

namespace mal {

int storyZoneCount() { return kAreaCount + kEndlessZoneCount; }

const AreaStoryDef* storyZone(int sector) {
    if (const EndlessZoneDef* z = endlessZone(sector)) return &z->story;
    if (!isIndex(sector, kAreaCount)) return nullptr;
    return &area(sector).story;
}

const StoryChapterDef* storyChapter(int sector, StoryBeat beat) {
    const AreaStoryDef* z = storyZone(sector);
    if (!z) return nullptr;
    const int i = static_cast<int>(beat);
    if (!isIndex(i, kStoryBeats)) return nullptr;
    const StoryChapterDef& c = z->chapters[i];
    return c.authored() ? &c : nullptr;
}

int storyEntryCount() { return storyZoneCount() * kStoryBeats; }

StoryEntry storyEntryAt(int index) {
    if (!isIndex(index, storyEntryCount())) return {};
    StoryEntry e;
    e.sector = index / kStoryBeats;
    e.beat = static_cast<StoryBeat>(index % kStoryBeats);
    e.chapter = storyChapter(e.sector, e.beat);
    return e;
}

const char* storyBeatWord(StoryBeat beat) {
    switch (beat) {
        case StoryBeat::AreaIntro: return "ARRIVAL";
        case StoryBeat::BossIntro: return "GAUNTLET";
        case StoryBeat::BossOutro: return "CLEARED";
        case StoryBeat::AreaOutro: return "DEPARTURE";
    }
    return "";
}

const char* storyZoneBadge(int sector) {
    if (const EndlessZoneDef* z = endlessZone(sector)) return z->badge;
    if (!isIndex(sector, kAreaCount)) return "";
    // The same fallback AreaDef::badge documents: a row that authored no short name
    // reads as its display name whole, which fits only by luck and is measured by the
    // same gate that measures every other badge.
    const AreaDef& a = area(sector);
    return a.badge ? a.badge : a.name;
}

}  // namespace mal
