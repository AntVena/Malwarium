// stat_frame.h: what every STAT page shares (stat_pages.h), the header with its page dots and
// the band it ends with.
#pragma once

namespace mal {

class Framebuffer;
struct StatPager;

// The title at left and a dot per page at right, the open one lit. Where the lit dot stands
// says which page this is without colour.
void drawStatHeader(Framebuffer& fb, const char* title, StatPager pager);

// Two facts belong on the band and they are not the same kind: what the key under the reader's
// thumb does right now, and that the INDEX exists at all. The second is why it is drawn even on
// a page with nothing to scroll: a hold gesture nothing names is a gesture nobody finds.
//
// `window` of `windows` is how much of the page is open, 1-based for the reader. A scrollbar
// thumb says roughly how far down they are, and "2/5" says how much is left, which is what they
// are asking before deciding to keep pressing.
void drawStatHintBand(Framebuffer& fb, int window = 1, int windows = 1);

}  // namespace mal
