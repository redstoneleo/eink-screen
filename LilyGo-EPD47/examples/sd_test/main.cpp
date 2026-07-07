/**
 * SD Card Diagnostic + E-Paper Display
 *
 * 功能：测试 SD 卡初始化、卡类型识别、根目录列举，
 *       并将结果同时输出到串口和墨水屏。
 *
 * 目标板：LilyGo T5 ePaper 4.7" S3 (ESP32-S3)
 *
 * platformio.ini 中设置：
 *   src_dir = examples/sd_test
 *   default_envs = T5-ePaper-S3-sd-test
 */

#ifndef BOARD_HAS_PSRAM
#error "Please enable PSRAM: Arduino IDE -> Tools -> PSRAM -> OPI PSRAM"
#endif

#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include "epd_driver.h"
#include "firasans.h"
#include "utilities.h"

// ── 墨水屏布局 ──────────────────────────────────────────────
// 屏幕：960 × 540，字体行高约 30px
#define MARGIN_X  20
#define MARGIN_Y  40
#define LINE_H    34   // 每行高度（像素）
#define MAX_LINES 14   // 屏幕最多显示行数

static uint8_t *framebuffer = nullptr;
static int      currentLine = 0;

// ── 在墨水屏 framebuffer 上写一行，并同步串口 ───────────────
static void epd_println(const char *text) {
    Serial.println(text);
    if (!framebuffer) return;

    int32_t x = MARGIN_X;
    int32_t y = MARGIN_Y + currentLine * LINE_H
                + FiraSans.advance_y + FiraSans.descender;
    writeln((GFXfont *)&FiraSans, text, &x, &y, framebuffer);
    currentLine++;
}

static void epd_printf(const char *fmt, ...) {
    char buf[128];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    epd_println(buf);
}

// ── 将 framebuffer 一次性推到屏幕 ───────────────────────────
static void flush_display() {
    epd_poweron();
    epd_clear();
    epd_draw_grayscale_image(epd_full_screen(), framebuffer);
    epd_poweroff();
}

// ════════════════════════════════════════════════════════════
void setup() {
    Serial.begin(115200);
    delay(1000);

    // ── 初始化墨水屏 ─────────────────────────────────────────
    framebuffer = (uint8_t *)ps_calloc(sizeof(uint8_t),
                                       EPD_WIDTH * EPD_HEIGHT / 2);
    if (!framebuffer) {
        Serial.println("PSRAM alloc failed!");
        while (1);
    }
    memset(framebuffer, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2); // 全白

    epd_init();
    epd_poweron();
    epd_clear();
    epd_poweroff();

    // ── 开始诊断 ─────────────────────────────────────────────
    epd_println("=== SD Card Diagnostic ===");
    epd_printf("Pins: SCLK=%d MISO=%d MOSI=%d CS=%d",
               SD_SCLK, SD_MISO, SD_MOSI, SD_CS);

    // ── 初始化 SPI + SD ──────────────────────────────────────
    SPI.begin(SD_SCLK, SD_MISO, SD_MOSI);

    bool sdOk = SD.begin(SD_CS, SPI);
    if (!sdOk) {
        epd_println("SD.begin(SPI) FAILED");
        delay(200);
        // 备选：使用默认总线
        sdOk = SD.begin(SD_CS);
        if (!sdOk) {
            epd_println("SD.begin(default) FAILED");
            epd_println("-> Check wiring / 3.3V / FAT32");
            epd_println("");
            epd_println("wifi_sync hint:");
            epd_println("Enable #define USE_SD");
            epd_println("comment out #define USE_FLASH");
            epd_println("then recompile & flash wifi_sync.");
            flush_display();
            return;
        }
        epd_println("SD.begin(default) OK");
    } else {
        epd_println("SD init SUCCESS");
    }

    // ── 卡类型 ───────────────────────────────────────────────
    uint8_t cardType = SD.cardType();
    const char *typeName = "Unknown";
    switch (cardType) {
        case CARD_NONE: typeName = "None";       break;
        case CARD_MMC:  typeName = "MMC";        break;
        case CARD_SD:   typeName = "SDSC";       break;
        case CARD_SDHC: typeName = "SDHC/SDXC";  break;
    }
    epd_printf("Card type: %s", typeName);

    // ── 根目录列表 ───────────────────────────────────────────
    epd_println("Root dir:");
    File root = SD.open("/");
    if (!root || !root.isDirectory()) {
        epd_println("  (failed to open root)");
    } else {
        root.rewindDirectory();
        File entry;
        int count = 0;
        while ((entry = root.openNextFile())) {
            if (currentLine >= MAX_LINES - 2) {
                epd_println("  ... (more files)");
                entry.close();
                break;
            }
            if (entry.isDirectory()) {
                epd_printf("  [DIR] %s", entry.name());
            } else {
                epd_printf("  %s  %u B", entry.name(), (unsigned)entry.size());
            }
            entry.close();
            count++;
        }
        root.close();
        if (count == 0) epd_println("  (empty)");
    }

    // ── wifi_sync 诊断提示 ───────────────────────────────────
    epd_println("");
    if (sdOk && cardType != CARD_NONE) {
        epd_println("SD OK -> wifi_sync: use #define USE_SD");
    } else {
        epd_println("SD FAIL -> check hardware first");
    }

    // ── 一次性刷屏 ───────────────────────────────────────────
    flush_display();
}

void loop() {
    delay(10000);
}
