/**
 * @copyright Copyright (c) 2024  Shenzhen Xin Yuan Electronic Technology Co., Ltd
 * @date      2024-04-05
 * @note      Arduino Setting
 *            Tools ->
 *                  Board:"ESP32S3 Dev Module"
 *                  USB CDC On Boot:"Enable"
 *                  USB DFU On Boot:"Disable"
 *                  Flash Size : "16MB(128Mb)"
 *                  Flash Mode"QIO 80MHz
 *                  Partition Scheme:"16M Flash(3M APP/9.9MB FATFS)"
 *                  PSRAM:"OPI PSRAM"
 *                  Upload Mode:"UART0/Hardware CDC"
 *                  USB Mode:"Hardware CDC and JTAG"
 * 
 * @note      API Usage Examples:
 *            
 *            1. 显示图片（POST 二进制数据，无需文件系统）：
 *               curl -X POST --data-binary @image.jpg "http://lilygo.local/show"
 *               或指定显示区域：
 *               curl -X POST --data-binary @image.jpg "http://lilygo.local/show?x=100&y=50&width=400&height=300"
 *            
 *            2. 显示图片（GET 从 SD 卡读取）：
 *               curl "http://lilygo.local/show?path=/image.jpg"
 *            
 *            3. 清屏：
 *               curl -X POST "http://lilygo.local/clean"
 *            
 *            4. 列出文件：
 *               curl "http://lilygo.local/list?dir=/"
 *            
 *            5. 上传文件到 SD 卡：
 *               curl -X POST -F "file=@image.jpg" "http://lilygo.local/edit"
 *  
 */

#ifndef BOARD_HAS_PSRAM
#error "Please enable PSRAM, Arduino IDE -> tools -> PSRAM -> OPI !!!"
#endif

#include <WiFi.h>
#include <WiFiClient.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Arduino.h>
#include "epd_driver.h"
#include "libjpeg/libjpeg.h"
#include "firasans.h"
#include "esp_adc_cal.h"
#include <FS.h>
#include <SPI.h>
#include <SD.h>
#include <FFat.h>
#include "logo.h"
#include "utilities.h"


#define USE_SD
// #define USE_FLASH

#if defined(USE_SD)
#define FILE_SYSTEM SD
#elif defined(USE_FLASH)
#define FILE_SYSTEM FFat
#endif

#define DBG_OUTPUT_PORT Serial

const char *ssid = "Oscar";
const char *password = "";
const char *host = "lilygo";

WebServer server(80);
static bool hasFILE_SYSTEM = false;
File uploadFile;
EventGroupHandle_t handleServer;
String pic_path;
uint8_t *framebuffer;
char buf[128];
const Rect_t line1Area = {
    .x = 0,
    .y = 387,
    .width = 960,
    .height = 51,
};
const Rect_t line2Area = {
    .x = 0,
    .y = 438,
    .width = 960,
    .height = 51,
};

const Rect_t line3Area = {
    .x = 0,
    .y = 489,
    .width = 960,
    .height = 51,
};

#define BIT_CLEAN _BV(0)
#define BIT_SHOW _BV(1)

inline void returnOK()
{
    server.send(200, "text/plain", "");
}


inline void returnFail(String msg)
{
    server.send(500, "text/plain", msg + "\r\n");
}


bool loadFromFILE_SYSTEM(String path)
{
    String dataType = "text/plain";
    if (path.endsWith("/")) {
        path += "index.htm";
    }

    if (path.endsWith(".src")) {
        path = path.substring(0, path.lastIndexOf("."));
    } else if (path.endsWith(".htm")) {
        dataType = "text/html";
    } else if (path.endsWith(".css")) {
        dataType = "text/css";
    } else if (path.endsWith(".js")) {
        dataType = "application/javascript";
    } else if (path.endsWith(".png")) {
        dataType = "image/png";
    } else if (path.endsWith(".gif")) {
        dataType = "image/gif";
    } else if (path.endsWith(".jpg")) {
        dataType = "image/jpeg";
    } else if (path.endsWith(".ico")) {
        dataType = "image/x-icon";
    } else if (path.endsWith(".xml")) {
        dataType = "text/xml";
    } else if (path.endsWith(".pdf")) {
        dataType = "application/pdf";
    } else if (path.endsWith(".zip")) {
        dataType = "application/zip";
    }

    File dataFile = FILE_SYSTEM.open(path.c_str(), "rb");
    if (dataFile.isDirectory()) {
        path += "/index.htm";
        dataType = "text/html";
        dataFile = FILE_SYSTEM.open(path.c_str());
        Serial.println("isDirectory");
    }

    if (!dataFile) {
        return false;
    }

    if (server.hasArg("download")) {
        dataType = "application/octet-stream";
    }

    if (server.streamFile(dataFile, dataType) != dataFile.size()) {
        DBG_OUTPUT_PORT.println("Sent less data than expected!");
    }

    dataFile.close();
    return true;
}


void handleFileUpload()
{
    if (!hasFILE_SYSTEM) {
        return;
    }
    if (server.uri() != "/edit") {
        return;
    }
    HTTPUpload &upload = server.upload();
    if (upload.status == UPLOAD_FILE_START) {
        if (FILE_SYSTEM.exists((char *)upload.filename.c_str())) {
            FILE_SYSTEM.remove((char *)upload.filename.c_str());
        }
        uploadFile = FILE_SYSTEM.open(upload.filename.c_str(), FILE_WRITE);
        DBG_OUTPUT_PORT.print("Upload: START, filename: ");
        DBG_OUTPUT_PORT.println(upload.filename);
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        if (uploadFile) {
            uploadFile.write(upload.buf, upload.currentSize);
        }
        DBG_OUTPUT_PORT.print("Upload: WRITE, Bytes: ");
        DBG_OUTPUT_PORT.println(upload.currentSize);
    } else if (upload.status == UPLOAD_FILE_END) {
        if (uploadFile) {
            uploadFile.close();
        }
        DBG_OUTPUT_PORT.print("Upload: END, Size: ");
        DBG_OUTPUT_PORT.println(upload.totalSize);
    }
}


void deleteRecursive(String path)
{
    File file = FILE_SYSTEM.open((char *)path.c_str());
    if (!file.isDirectory()) {
        file.close();
        FILE_SYSTEM.remove((char *)path.c_str());
        return;
    }

    file.rewindDirectory();
    while (true) {
        File entry = file.openNextFile();
        if (!entry) {
            break;
        }
        String entryPath = path + "/" + entry.name();
        if (entry.isDirectory()) {
            entry.close();
            deleteRecursive(entryPath);
        } else {
            entry.close();
            FILE_SYSTEM.remove((char *)entryPath.c_str());
        }
        yield();
    }

    FILE_SYSTEM.rmdir((char *)path.c_str());
    file.close();
}


void handleDelete()
{
    if (!hasFILE_SYSTEM) {
        return returnFail("FILE SYSTEM NOT INITIALIZED");
    }
    if (server.args() == 0) {
        return returnFail("BAD ARGS");
    }
    String path = server.arg(0);
    if (path == "/" || !FILE_SYSTEM.exists((char *)path.c_str())) {
        returnFail("BAD PATH");
        return;
    }
    deleteRecursive(path);
    returnOK();
}


void handleCreate()
{
    if (!hasFILE_SYSTEM) {
        return returnFail("FILE SYSTEM NOT INITIALIZED");
    }
    if (server.args() == 0) {
        return returnFail("BAD ARGS");
    }
    String path = server.arg(0);
    if (path == "/" || FILE_SYSTEM.exists((char *)path.c_str())) {
        returnFail("BAD PATH");
        return;
    }

    if (path.indexOf('.') > 0) {
        File file = FILE_SYSTEM.open((char *)path.c_str(), FILE_WRITE);
        if (file) {
            file.write(0);
            file.close();
        }
    } else {
        FILE_SYSTEM.mkdir((char *)path.c_str());
    }
    returnOK();
}


// 全局变量用于存储 POST body
static uint8_t *postBodyBuffer = nullptr;
static size_t postBodySize = 0;

void handleShowImageUpload()
{
    // 这个函数在上传数据时被调用
    HTTPUpload &upload = server.upload();
    
    if (upload.status == UPLOAD_FILE_START) {
        // 释放之前的缓冲区
        if (postBodyBuffer) {
            free(postBodyBuffer);
            postBodyBuffer = nullptr;
        }
        postBodySize = 0;
        Serial.println("POST body upload start");
        
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        // 动态扩展缓冲区
        uint8_t *newBuffer = (uint8_t *)realloc(postBodyBuffer, postBodySize + upload.currentSize);
        if (!newBuffer) {
            Serial.println("Failed to allocate memory for POST body");
            if (postBodyBuffer) {
                free(postBodyBuffer);
                postBodyBuffer = nullptr;
            }
            postBodySize = 0;
            return;
        }
        postBodyBuffer = newBuffer;
        memcpy(postBodyBuffer + postBodySize, upload.buf, upload.currentSize);
        postBodySize += upload.currentSize;
        Serial.printf("POST body chunk: %u bytes (total: %u)\n", upload.currentSize, postBodySize);
        
    } else if (upload.status == UPLOAD_FILE_END) {
        Serial.printf("POST body upload end: %u bytes\n", postBodySize);
    }
}

void handleShowImage()
{
    if (!hasFILE_SYSTEM && server.method() == HTTP_GET) {
        // GET 方法需要从文件系统读取
        return returnFail("FILE SYSTEM NOT INITIALIZED");
    }

    // 支持两种模式：
    // 1. GET + path参数：从文件系统读取（保留原有功能）
    // 2. POST + body：直接从 HTTP body 读取二进制数据（新功能）

    if (server.method() == HTTP_POST) {
        // 新模式：POST body 直接传图片数据
        
        // 检查是否有上传的数据
        if (!postBodyBuffer || postBodySize == 0) {
            // 释放缓冲区
            if (postBodyBuffer) {
                free(postBodyBuffer);
                postBodyBuffer = nullptr;
            }
            return returnFail("EMPTY BODY");
        }

        // 解析 URL 参数（可选的显示区域）
        int x = server.hasArg("x") ? server.arg("x").toInt() : 0;
        int y = server.hasArg("y") ? server.arg("y").toInt() : 0;
        int width = server.hasArg("width") ? server.arg("width").toInt() : EPD_WIDTH;
        int height = server.hasArg("height") ? server.arg("height").toInt() : EPD_HEIGHT;

        // 范围检查
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        if (x >= EPD_WIDTH) x = EPD_WIDTH - 1;
        if (y >= EPD_HEIGHT) y = EPD_HEIGHT - 1;
        if (width <= 0 || width > EPD_WIDTH) width = EPD_WIDTH;
        if (height <= 0 || height > EPD_HEIGHT) height = EPD_HEIGHT;
        if (x + width > EPD_WIDTH) width = EPD_WIDTH - x;
        if (y + height > EPD_HEIGHT) height = EPD_HEIGHT - y;

        Serial.printf("Show image from POST body: size=%u, area=(%d,%d,%d,%d)\n",
                      postBodySize, x, y, width, height);

        // 直接显示
        epd_poweron();
        Rect_t rect = {
            .x = x,
            .y = y,
            .width = width,
            .height = height,
        };
        show_jpg_from_buff(postBodyBuffer, postBodySize, rect);
        Serial.printf("Image decoded: actual w=%d, h=%d\n", rect.width, rect.height);
        epd_poweroff();

        // 释放缓冲区
        free(postBodyBuffer);
        postBodyBuffer = nullptr;
        postBodySize = 0;

        returnOK();
    } else {
        // 原有模式：GET + path 参数从文件系统读取
        if (server.args() == 0) {
            return returnFail("BAD ARGS");
        }
        pic_path = server.arg(0);
        Serial.print("Get pic path from FS: ");
        Serial.println(pic_path.c_str());
        xEventGroupSetBits(handleServer, BIT_SHOW);
        returnOK();
    }
}


void printDirectory()
{
    if (!hasFILE_SYSTEM) {
        return returnFail("FILE SYSTEM NOT INITIALIZED");
    }
    if (!server.hasArg("dir")) {
        return returnFail("BAD ARGS");
    }
    String path = server.arg("dir");
    if (path != "/" && !FILE_SYSTEM.exists((char *)path.c_str())) {
        return returnFail("BAD PATH");
    }
    File dir = FILE_SYSTEM.open((char *)path.c_str());
    path = String();
    if (!dir.isDirectory()) {
        dir.close();
        return returnFail("NOT DIR");
    }
    dir.rewindDirectory();
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "text/json", "");
    WiFiClient client = server.client();

    server.sendContent("[");
    for (int cnt = 0; true; ++cnt) {
        File entry = dir.openNextFile();
        if (!entry) {
            break;
        }

        String output;
        if (cnt > 0) {
            output = ',';
        }

        output += "{\"type\":\"";
        output += (entry.isDirectory()) ? "dir" : "file";
        output += "\",\"name\":\"";
        output += entry.path();
        output += "\"";
        output += "}";
        server.sendContent(output);
        entry.close();
    }
    server.sendContent("]");
    dir.close();
}


void handleNotFound()
{
    // 先检查文件系统是否已初始化
    if (!hasFILE_SYSTEM) {
        String message = "FILE SYSTEM Not Initialized\n\n";
        message += "SD card initialization failed.\n";
        message += "Please check:\n";
        message += "- SD card is inserted\n";
        message += "- Card is FAT32 formatted\n";
        message += "- Wiring is correct\n";
        server.send(503, "text/plain", message);
        DBG_OUTPUT_PORT.print(message);
        return;
    }

    // 尝试从文件系统加载
    if (loadFromFILE_SYSTEM(server.uri())) {
        return;
    }

    // 文件不存在
    String message = "File Not Found\n\n";
    message += "URI: ";
    message += server.uri();
    message += "\nMethod: ";
    message += (server.method() == HTTP_GET) ? "GET" : "POST";
    message += "\nArguments: ";
    message += server.args();
    message += "\n";
    for (uint8_t i = 0; i < server.args(); i++) {
        message += " NAME:" + server.argName(i) + "\n VALUE:" + server.arg(i) + "\n";
    }
    server.send(404, "text/plain", message);
    DBG_OUTPUT_PORT.print(message);
}


void setup()
{
    handleServer = xEventGroupCreate();
    DBG_OUTPUT_PORT.begin(115200);
    DBG_OUTPUT_PORT.setDebugOutput(true);
    DBG_OUTPUT_PORT.print("\n");

    /** Initialize the screen */
    epd_init();
    libjpeg_init();
    framebuffer = (uint8_t *)ps_calloc(sizeof(uint8_t), EPD_WIDTH * EPD_HEIGHT / 2);
    if (!framebuffer) {
        Serial.println("alloc memory failed !!!");
        while (1) ;
    }
    memset(framebuffer, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    epd_poweron();
    epd_clear();

    Rect_t area = {
        .x = 256,
        .y = 180,
        .width = logo_width,
        .height = logo_height,
    };

    // epd_draw_grayscale_image(area, (uint8_t *)logo_data);
    epd_draw_image(area, (uint8_t *)logo_data, BLACK_ON_WHITE);

    WiFi.disconnect();
    delay(100);
    WiFi.mode(WIFI_STA);
    WiFi.onEvent(WiFiEvent);
    WiFi.begin(ssid, password);
    sprintf(buf, "Connecting to %s", ssid);
    DBG_OUTPUT_PORT.println(buf);
    int32_t cursor_x = line1Area.x;
    int32_t cursor_y = line1Area.y + FiraSans.advance_y + FiraSans.descender;
    epd_clear_area(line1Area);
    writeln((GFXfont *)&FiraSans, buf, &cursor_x, &cursor_y, NULL);

    if (MDNS.begin(host)) {
        MDNS.addService("http", "tcp", 80);
        DBG_OUTPUT_PORT.println("MDNS responder started");
        DBG_OUTPUT_PORT.print("You can now connect to http://");
        DBG_OUTPUT_PORT.print(host);
        DBG_OUTPUT_PORT.println(".local");
    }

    server.on("/list", HTTP_GET, printDirectory);
    server.on("/edit", HTTP_DELETE, handleDelete);
    server.on("/edit", HTTP_PUT, handleCreate);
    server.on(
        "/edit",
        HTTP_POST,
    []() {
        returnOK();
    },
    handleFileUpload
    );
    server.on(
        "/clean",
        HTTP_POST,
    []() {
        Serial.println("Get clean msg");
        xEventGroupSetBits(handleServer, BIT_CLEAN);
        returnOK();
    }
    );
    server.on(
        "/show",
        HTTP_POST,
    []() {
        handleShowImage();  // 处理完成后的回调
    },
    handleShowImageUpload  // 上传过程中的回调
    );
    server.on("/show", HTTP_GET, handleShowImage);   // GET: 从文件系统读取
    server.onNotFound(handleNotFound);
    server.begin();
    DBG_OUTPUT_PORT.println("HTTP server started");

#if defined(USE_SD)
    // 初始化 SPI 总线（注意：SD_CS 不作为参数传给 SPI.begin）
    SPI.begin(SD_SCLK, SD_MISO, SD_MOSI);
    delay(100);  // 给 SD 卡一点启动时间
    
    // 尝试初始化 SD 卡
    bool rlst = FILE_SYSTEM.begin(SD_CS, SPI);
    if (!rlst) {
        // 备选：尝试不传 SPI 参数（使用默认总线）
        DBG_OUTPUT_PORT.println("SD.begin(CS, SPI) failed, trying default bus...");
        delay(200);
        rlst = FILE_SYSTEM.begin(SD_CS);
    }
#else
    bool rlst = FILE_SYSTEM.begin(true);
#endif

    if (rlst) {
        DBG_OUTPUT_PORT.println("FS initialized successfully.");
        hasFILE_SYSTEM = true;
        
        // 在屏幕上显示成功信息
        epd_clear_area(line3Area);
        cursor_x = line3Area.x;
        cursor_y = line3Area.y + FiraSans.advance_y + FiraSans.descender;
#if defined(USE_SD)
        writeln((GFXfont *)&FiraSans, "SD Card Ready", &cursor_x, &cursor_y, NULL);
#else
        writeln((GFXfont *)&FiraSans, "Flash FS Ready", &cursor_x, &cursor_y, NULL);
#endif
    } else {
        DBG_OUTPUT_PORT.println("FS initialization FAILED!");
        hasFILE_SYSTEM = false;
        
        // 在屏幕上显示错误信息
        epd_clear_area(line3Area);
        cursor_x = line3Area.x;
        cursor_y = line3Area.y + FiraSans.advance_y + FiraSans.descender;
#if defined(USE_SD)
        writeln((GFXfont *)&FiraSans, "SD Card Init Failed - Check card/wiring", &cursor_x, &cursor_y, NULL);
#else
        writeln((GFXfont *)&FiraSans, "Flash FS Init Failed", &cursor_x, &cursor_y, NULL);
#endif
    }
}


void loop()
{
    server.handleClient();
    delay(2); // allow the cpu to switch to other tasks
    EventBits_t bit = xEventGroupGetBits(handleServer);
    if (bit & BIT_CLEAN) {
        xEventGroupClearBits(handleServer, BIT_CLEAN);
        epd_poweron();
        epd_clear();
        epd_poweroff();
    } else if (bit & BIT_SHOW) {
        xEventGroupClearBits(handleServer, BIT_SHOW);
        epd_poweron();
        File jpg = FILE_SYSTEM.open(pic_path);
        String jpg_p;
        while (jpg.available()) {
            jpg_p += jpg.readString();
        }
        Rect_t rect = {
            .x = 0,
            .y = 0,
            .width = EPD_WIDTH,
            .height = EPD_HEIGHT,
        };
        show_jpg_from_buff((uint8_t *)jpg_p.c_str(), jpg_p.length(), rect);
        Serial.printf("jpg w:%d,h:%d\r\n", rect.width, rect.height);
        epd_poweroff();
    }
}


void WiFiEvent(WiFiEvent_t event)
{
    int32_t cursor_x = 0;
    int32_t cursor_y = 0;

    Serial.printf("[WiFi-event] event: %d\n", event);

    switch (event) {
    case ARDUINO_EVENT_WIFI_READY:
        Serial.println("WiFi interface ready");
        break;
    case ARDUINO_EVENT_WIFI_SCAN_DONE:
        Serial.println("Completed scan for access points");
        break;
    case ARDUINO_EVENT_WIFI_STA_START:
        Serial.println("WiFi client started");
        break;
    case ARDUINO_EVENT_WIFI_STA_STOP:
        Serial.println("WiFi clients stopped");
        break;
    case ARDUINO_EVENT_WIFI_STA_CONNECTED:
        Serial.println("Connected to access point");
        break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
        WiFi.begin(ssid, password);
        Serial.println("Disconnected from WiFi access point");
        epd_clear_area(line1Area);
        cursor_x = line1Area.x;
        cursor_y = line1Area.y + FiraSans.advance_y + FiraSans.descender;
        writeln((GFXfont *)&FiraSans, "WiFi Disconnected", &cursor_x, &cursor_y, NULL);
        break;
    case ARDUINO_EVENT_WIFI_STA_AUTHMODE_CHANGE:
        Serial.println("Authentication mode of access point has changed");
        break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
        Serial.print("Obtained IP address: ");
        Serial.println(WiFi.localIP());

        memset(buf, 0, sizeof(buf));
        sprintf(buf, "Connected to %s", ssid);
        epd_clear_area(line1Area);
        cursor_x = line1Area.x;
        cursor_y = line1Area.y + FiraSans.advance_y + FiraSans.descender;
        writeln((GFXfont *)&FiraSans, buf, &cursor_x, &cursor_y, NULL);

        epd_clear_area(line2Area);
        cursor_x = line2Area.x;
        cursor_y = line2Area.y + FiraSans.advance_y + FiraSans.descender;
        memset(buf, 0, sizeof(buf));
        sprintf(buf, "Please visit http://%s.local/edit", host);
        writeln((GFXfont *)&FiraSans, buf, &cursor_x, &cursor_y, NULL);
        break;
    case ARDUINO_EVENT_WIFI_STA_LOST_IP:
        Serial.println("Lost IP address and IP address is reset to 0");
        break;
    case ARDUINO_EVENT_WPS_ER_SUCCESS:
        Serial.println("WiFi Protected Setup (WPS): succeeded in enrollee mode");
        break;
    case ARDUINO_EVENT_WPS_ER_FAILED:
        Serial.println("WiFi Protected Setup (WPS): failed in enrollee mode");
        break;
    case ARDUINO_EVENT_WPS_ER_TIMEOUT:
        Serial.println("WiFi Protected Setup (WPS): timeout in enrollee mode");
        break;
    case ARDUINO_EVENT_WPS_ER_PIN:
        Serial.println("WiFi Protected Setup (WPS): pin code in enrollee mode");
        break;
    case ARDUINO_EVENT_WIFI_AP_START:
        Serial.println("WiFi access point started");
        break;
    case ARDUINO_EVENT_WIFI_AP_STOP:
        Serial.println("WiFi access point stopped");
        break;
    case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
        Serial.println("Client connected");
        break;
    case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
        Serial.println("Client disconnected");
        break;
    case ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED:
        Serial.println("Assigned IP address to client");
        break;
    case ARDUINO_EVENT_WIFI_AP_PROBEREQRECVED:
        Serial.println("Received probe request");
        break;
    case ARDUINO_EVENT_WIFI_AP_GOT_IP6:
        Serial.println("AP IPv6 is preferred");
        break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP6:
        Serial.println("STA IPv6 is preferred");
        break;
    case ARDUINO_EVENT_ETH_GOT_IP6:
        Serial.println("Ethernet IPv6 is preferred");
        break;
    case ARDUINO_EVENT_ETH_START:
        Serial.println("Ethernet started");
        break;
    case ARDUINO_EVENT_ETH_STOP:
        Serial.println("Ethernet stopped");
        break;
    case ARDUINO_EVENT_ETH_CONNECTED:
        Serial.println("Ethernet connected");
        break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
        Serial.println("Ethernet disconnected");
        break;
    case ARDUINO_EVENT_ETH_GOT_IP:
        Serial.println("Obtained IP address");
        break;
    default: break;
    }
}