#include "core/app/game.h"
#include "core/app/game_internal.h"

#include <cstdio>

namespace mal {

void Game::openRollbackPicker(const ItemDef& item) {
    statPicker_.open(*this, item);
    show(Nav::RollbackPicker);
}

void Game::openRepartitionPicker(const ItemDef& item) {
    statPicker_.open(*this, item);
    show(Nav::RepartitionPicker);
}

void Game::rollBackStat(const ItemDef& item, int stat) {
    if (!player_.pet.shedLevel(stat)) return;
    player_.bag.remove(item.id, 1);
    char buf[28];
    // Surface the shed explicitly, which stat and by how much (
    // "show the -1 <stat> on a Rollback"). The stat WORD + signed number are
    // the non-colour channel, so it reads in a grayscale log.
    std::snprintf(buf, sizeof(buf), "ROLLBACK %s -1", levelStatName(stat));
    log_.push(LogEventType::ItemUsed, buf);
    markSaveDirty();
}

void Game::moveStatPoint(const ItemDef& item, int from, int to) {
    if (!player_.pet.movePoint(from, to)) return;
    player_.bag.remove(item.id, 1);
    char buf[28];
    // Both ends, in words: which stat paid and which one grew. The stat WORDS
    // are the non-colour channel, so the line reads in a grayscale log.
    std::snprintf(buf, sizeof(buf), "MOVED %s>%s", levelStatName(from), levelStatName(to));
    log_.push(LogEventType::ItemUsed, buf);
    markSaveDirty();
}

}  // namespace mal
