// stat_points_screen.h: the two pages that move an earned combat-stat point, opened from the
// item that pays for the move.
#pragma once

namespace mal {

class Framebuffer;

// Rollback stat picker: shed one earned combat-stat point (−1 level) to
// re-roll it. `points` are the 4 earned counts (power/defense/speed/max-Health);
// `cursor` is the focused row. Rows with 0 points read "can't reduce" and are
// ineligible (greyed): the cursor only ever lands on an eligible row. Dual-coded
// (cursor + `+n` / `can't reduce` text), grayscale-safe.
void drawRollbackPicker(Framebuffer& fb, const int points[4], int cursor);

// Repartition: move one earned stat point to another stat. Two steps, told apart by `from`: at -1
// it draws like the Rollback picker, where a 0-point row reads "none to move"; set, that row is
// marked with its pending -1 and every other is a legal destination.
void drawRepartitionPicker(Framebuffer& fb, const int points[4], int cursor, int from);

} // namespace mal
