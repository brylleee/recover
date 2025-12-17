#include <Arduino.h>
#include "SD_MMC.h"

const uint8_t data[0];

void writefile(const char* path, const uint8_t* data, size_t size) {
    Serial.println("Writing index.html...");
    File file = SD_MMC.open(path, FILE_WRITE);
    if(file){
        size_t totalLen = sizeof(data) - 1;
        size_t chunkSize = 1024;
        size_t offset = 0;
        
        while(offset < size) {
            size_t remaining = size - offset;
            size_t toWrite = (remaining < chunkSize) ? remaining : chunkSize;
            file.write((const uint8_t*)(data + offset), toWrite);
            offset += toWrite;
        }
        file.close();
        Serial.println("Write Complete.");
    }
    }

void write() {
    Serial.begin(115200);

    SD_MMC.setPins(39, 38, 40);

    if(!SD_MMC.begin("/sdcard", true)) {
        Serial.println("error fuck!");
        return;
    }

    File root = SD_MMC.open("/");
    File file = root.openNextFile();
    while(file) {
        Serial.println(file.name());
        file = root.openNextFile();
    }

    // writefile("/index.html", data, sizeof(data));
}