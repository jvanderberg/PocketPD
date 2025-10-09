#ifndef MOCK_U8G2_H
#define MOCK_U8G2_H

#include <string>
#include <sstream>
#include "../test/Arduino_mock.h"

// Mock image data (renderers reference these)
// Use inline to avoid duplicate symbol errors when linking multiple test files
inline const uint8_t image_PocketPD_Logo[] = {0};
inline const uint8_t* arrow_bitmapallArray[] = {image_PocketPD_Logo};

// Mock font data
inline const uint8_t u8g2_font_profont12_tr[] = {0};
inline const uint8_t u8g2_font_6x13_tr[] = {0};
inline const uint8_t u8g2_font_profont11_tr[] = {0};
inline const uint8_t u8g2_font_profont22_tr[] = {0};
inline const uint8_t u8g2_font_profont15_tr[] = {0};
inline const uint8_t u8g2_font_profont17_tr[] = {0};
inline const uint8_t u8g2_font_micro_tr[] = {0};

/**
 * @brief Mock U8G2 display for testing renderers
 *
 * Captures text content as strings instead of rendering pixels.
 * This allows testing that correct values are displayed without
 * caring about exact positioning or fonts.
 */
class MockU8G2 {
public:
    std::string rendered_text;      // All text drawn to display
    std::ostringstream text_stream; // Stream for print() operations

    // Buffer operations
    void clearBuffer() {
        rendered_text.clear();
        text_stream.str("");
        text_stream.clear();
    }

    void sendBuffer() {
        // Flush stream to rendered_text
        rendered_text += text_stream.str();
    }

    // Text drawing
    void drawStr(int x, int y, const char* str) {
        rendered_text += str;
        rendered_text += " ";
    }

    void setCursor(int x, int y) { /* ignore positioning */ }

    // Print interface (used by renderers)
    void print(const char* str) { text_stream << str; }
    void print(const std::string& str) { text_stream << str; }
    void print(int val) { text_stream << val; }
    void print(float val, int decimals = 2) {
        text_stream.precision(decimals);
        text_stream << std::fixed << val;
    }
    void print(double val, int decimals = 2) {
        text_stream.precision(decimals);
        text_stream << std::fixed << val;
    }

    // Font/display settings (no-ops for testing)
    void setFont(const uint8_t* font) { }
    void setFontMode(int mode) { }
    void setBitmapMode(int mode) { }
    void setDrawColor(int color) { }

    // Graphics primitives (record presence, not details)
    void drawBox(int x, int y, int w, int h) {
        rendered_text += "[BOX] ";
    }

    void drawFrame(int x, int y, int w, int h) {
        rendered_text += "[FRAME] ";
    }

    void drawLine(int x1, int y1, int x2, int y2) {
        rendered_text += "[LINE] ";
    }

    void drawBitmap(int x, int y, int w, int h, const uint8_t* bitmap) {
        rendered_text += "[BITMAP] ";
    }

    void drawXBMP(int x, int y, int w, int h, const uint8_t* bitmap) {
        rendered_text += "[XBMP] ";
    }

    // Measurement (return fake values)
    int getStrWidth(const char* str) { return 50; }

    // Test helpers
    bool contains(const std::string& text) const {
        return rendered_text.find(text) != std::string::npos;
    }

    void dump() const {
        printf("Rendered text: [%s]\n", rendered_text.c_str());
    }
};

#endif // MOCK_U8G2_H
