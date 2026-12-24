// Browser entry points. The page draws with the same sources as a real board.
#include "../../examples/HotPlate/App.h"
#include "../../examples/Gallery/Demos.h"
#include "../../examples/Station/App.h"
#include "WebFont.h"
#define EX(n) extern "C" __attribute__((export_name(#n)))
bool station::japanese = false;
station::Data station::data;
static ::App hot; static station::App desk; static Demos demo[Demos::COUNT + 3]; static Canvas sc; static int which;
static const Theme* TH[] = {&theme::link, &theme::band, &theme::quiet};
EX(setup) void setup_(int ja) { useExtraFont(); hot.japanese = station::japanese = ja; for (Demos& d : demo) d.japanese = ja; }
EX(step) void step(float dt, int product, int theme, int mode, int mask, int detents) {
  setTheme(*TH[theme]);
  which = product; hot.input = (::App::Input)mode;
  Keys& k = product ? hot.keys : desk.shell.keys;
  if (mode == ::App::BUTTONS) k.buttons(mask & 1, mask & 2, mask & 4, dt);
  else if (mode == ::App::ENCODER) k.encoder(detents, mask & 4, dt);
  else k.single(mask & 4, dt);
  if (product) hot.frame(dt); else desk.frame(dt);
}
EX(fb) uint8_t* fb() { return which ? hot.c.buf : desk.shell.c.buf; }
EX(bright) int bright() { if (which) return hot.bright * 20; Power p = desk.shell.power(); return p == Power::Off ? 0 : p == Power::Active ? 80 : 25; }
EX(specimen) uint8_t* specimen(int slot, int id, int theme, float t, float dt) {
  setTheme(*TH[theme]); demo[slot].draw(sc, id, t, dt); return sc.buf;
}
