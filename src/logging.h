#include <WiFiUdp.h>

WiFiUDP udp;
const char* target_ip = "192.168.4.255"; // Broadcast
const int target_port = 4444;

void udp_log(const char* message) {
    udp.beginPacket(target_ip, target_port);
    udp.print(message);
    udp.endPacket();
}