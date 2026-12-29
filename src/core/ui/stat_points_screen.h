// stat_points_screen.h: the two pages that move an earned combat-stat point, opened from the
// item that pays for the move.
#pragma once

namespace mal {

class Framebuffer;

// Rollback's picker: shed one earned stat point (a level with it) to roll it again. `points` are
// the four earned counts, and the cursor only lands on a stat with one to give.
void drawRollbackPicker(Framebuffer& fb, const int points[4], int cursor);

// Repartition: move one earned stat point to another stat. Two steps, told apart by `from`: at -1
// it draws like the Rollback picker, where a 0-point row reads "none to move"; set, that row is
// marked with its pending -1 and every other is a legal destination.
void drawRepartitionPicker(Framebuffer& fb, const int points[4], int cursor, int from);

} // namespace mal
