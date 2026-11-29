// Bodmer's BMP renderer: draws a 24-bit uncompressed BMP from LittleFS with its top-left corner at x,y.

uint16_t read16(fs::File &f);   // declared here: PlatformIO doesn't generate prototypes for fs:: parameters
uint32_t read32(fs::File &f);

void drawBmp(const char *filename, int16_t x, int16_t y) {
  if ((x >= tft.width()) || (y >= tft.height())) return;

  fs::File bmpFS = LittleFS.open(filename, "r");
  if (!bmpFS) {
    Serial.print(F("File not found: ")); Serial.println(filename);
    return;
  }

  uint32_t startTime = millis();

  if (read16(bmpFS) == 0x4D42) {   // "BM"
    read32(bmpFS);                 // file size
    read32(bmpFS);                 // reserved
    uint32_t seekOffset = read32(bmpFS);
    read32(bmpFS);                 // header size
    uint16_t w = read32(bmpFS);
    uint16_t h = read32(bmpFS);

    // 1 plane, 24 bits per pixel, no compression
    if ((read16(bmpFS) == 1) && (read16(bmpFS) == 24) && (read32(bmpFS) == 0)) {
      y += h - 1;

      bool oldSwapBytes = tft.getSwapBytes();
      tft.setSwapBytes(true);
      bmpFS.seek(seekOffset);

      uint16_t padding = (4 - ((w * 3) & 3)) & 3;
      uint8_t lineBuffer[w * 3 + padding];

      for (uint16_t row = 0; row < h; row++) {
        bmpFS.read(lineBuffer, sizeof(lineBuffer));
        uint8_t *bptr = lineBuffer;
        uint16_t *tptr = (uint16_t *)lineBuffer;
        // Convert 24 to 16 bit colours in place
        for (uint16_t col = 0; col < w; col++) {
          uint8_t b = *bptr++;
          uint8_t g = *bptr++;
          uint8_t r = *bptr++;
          *tptr++ = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
        }
        // BMP rows are stored bottom up; pushImage crops the line if needed
        tft.pushImage(x, y--, w, 1, (uint16_t *)lineBuffer);
      }
      tft.setSwapBytes(oldSwapBytes);
      Serial.print(filename); Serial.print(F(" loaded in ")); Serial.print(millis() - startTime); Serial.println(F(" ms"));
    }
    else {
      Serial.println(F("BMP format not recognized."));
    }
  }
  bmpFS.close();
}

// BMP data is little-endian, like the ESP8266.
uint16_t read16(fs::File &f) {
  uint16_t result;
  f.read((uint8_t *)&result, sizeof(result));
  return result;
}

uint32_t read32(fs::File &f) {
  uint32_t result;
  f.read((uint8_t *)&result, sizeof(result));
  return result;
}
