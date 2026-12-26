// SPDX-License-Identifier: MIT
#include <Tenbyo.h>
#include <TenbyoEntry.h>
#include <TenbyoQR.h>
#include <TenbyoShell.h>
using namespace tenbyo;

Canvas c;
Keys k;
List list;
InfoList info;
Carousel carousel;
TextEntry text;
FieldEntry fields;
Hold hold;
Message message;
Toast toast;
QR qr;
extern Shell shell;
Item items[7] = {};
Row rows[7] = {};
const char* labels[7] = {};
const char* steps[5] = {};
const Icon stops[3] = {};
const uint8_t MOON[8] = {};
const int MOON_W = 8, MOON_H = 8;
Field f[4];
float dt, v, pan, level;
int x, y, w, ms, page, ppm, current, failed, brokenAfter, sec, secondsLeft, idleMs, volume;
bool on, paused;
char buf[17], ssid[8], pass[8];
uint8_t cells[168];
void erase();
void wifiOff(Shell&);
