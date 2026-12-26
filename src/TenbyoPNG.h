// SPDX-License-Identifier: MIT
#pragma once
#include <stdio.h>
#include "Tenbyo.h"

namespace tenbyo {
namespace pngfile {
struct ChunkWriter {
  FILE* file; uint32_t crc; bool ok;
  void put(const void* data, size_t n) {
    if (fwrite(data, 1, n, file) != n) ok = false;
    for (const uint8_t* p = (const uint8_t*)data; n--; p++) {
      crc ^= *p;
      for (int bit = 0; bit < 8; bit++) crc = crc >> 1 ^ (0xEDB88320u & (0u - (crc & 1)));
    }
  }
  void u32(uint32_t v) { const uint8_t b[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v}; put(b, 4); }
  void begin(const char* type, uint32_t length) { u32(length); crc = 0xFFFFFFFFu; put(type, 4); }
  void end() { u32(~crc); }
};
}

inline bool savePNG(const Canvas& c, const char* path, int scale = 4) {
  constexpr int MaxScale = 16, MaxRowBytes = 1 + Width * MaxScale / 8;
  if (scale < 1 || scale > MaxScale) return false;
  FILE* file = fopen(path, "wb");
  if (!file) return false;
  const int width = Width * scale, height = Height * scale, rowBytes = 1 + width / 8;
  pngfile::ChunkWriter out = {file, 0, true};
  out.put("\x89PNG\r\n\x1a\n", 8);
  out.begin("IHDR", 13);
  out.u32((uint32_t)width); out.u32((uint32_t)height);
  const uint8_t oneBitGrey[5] = {1, 0, 0, 0, 0};
  out.put(oneBitGrey, 5);
  out.end();
  const uint32_t zlibHead = 2, blockHead = 5, adlerBytes = 4;
  out.begin("IDAT", zlibHead + (uint32_t)height * (blockHead + (uint32_t)rowBytes) + adlerBytes);
  out.put("\x78\x01", zlibHead);
  uint32_t adlerA = 1, adlerB = 0;
  for (int y = 0; y < height; y++) {
    uint8_t row[MaxRowBytes] = {};
    for (int x = 0; x < width; x++) if (c.get(x / scale, y / scale)) row[1 + x / 8] |= (uint8_t)(0x80 >> x % 8);
    const uint8_t storedBlock[blockHead] = {(uint8_t)(y == height - 1), (uint8_t)rowBytes, (uint8_t)(rowBytes >> 8), (uint8_t)~rowBytes, (uint8_t)(~rowBytes >> 8)};
    out.put(storedBlock, blockHead);
    out.put(row, (size_t)rowBytes);
    for (int i = 0; i < rowBytes; i++) { adlerA = (adlerA + row[i]) % 65521; adlerB = (adlerB + adlerA) % 65521; }
  }
  out.u32(adlerB << 16 | adlerA);
  out.end();
  out.begin("IEND", 0);
  out.end();
  return fclose(file) == 0 && out.ok;
}
}
