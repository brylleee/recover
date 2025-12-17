# ReCover - Disaster Reconnaissance Rover
---

> **ReCover** is a low-cost rover equipped with gas sensors, temperature and humidity sensor along with lights, buzzer as well as a camera designed to be with small form factor that allows deployment in areas with unknown characteristics that may be harmful to humans.

---

# Materials
| Part | Amount | Use |
| :--- | -----: | --- |
| GoouuTech ESP32-S3-CAM | 1 | Main board with camera slot |
| OV3660 | 1 | Camera module |
| MPU6050 | 1 | Sensor for acceleration and orientation |
| MQ135 | 1 | Gas sensor |
| MQ2 | 1 | Gas sensor |
| Passive Buzzer | 1 | Sound generator |
| White LEDs | 4 or 6 | Headlights |
| DHT22 | 1 | Temperature and humidity sensor |
| TB6612FNG | 1 | Motor driver module |
| DC Motor | 2 | For driving |
| MT3608 | 1 | Step down converter from battery 7.2V to 5V |
| SD Card | 1 | Storage files for web files and logging |

#### Power Management
It is **recommended** to power the project with 2 186500 batteries in series.

**NOTE**: This project is designed with tank tracks instead of wheels in mind.

# Pinouts
| Module | Pin Name | ESP32-S3 Pin / Power | Notes |
| :--- | :--- | :--- | :--- |
| **Power Supply** | | | |
| **MT3608** (Boost) | VIN+ | Battery (+) | Input from LiPo/Li-ion |
| | VIN- | Battery (-) | Common Ground |
| | VOUT+ | **5V Rail** | Creates the 5V line for Sensors/Motors |
| | VOUT- | **GND** | Common Ground |
| | | | |
| **TB6612FNG** (Driver) | VM | **5V Rail** | Motor Power (from MT3608) |
| | VCC | 3.3V | Logic Power |
| | GND | GND | Common Ground |
| | PWMA | GPIO 47 | Left Motor Speed |
| | AIN1 | GPIO 42 | Left Motor Direction A |
| | AIN2 | GPIO 41 | Left Motor Direction B |
| | PWMB | GPIO 21 | Right Motor Speed |
| | BIN1 | GPIO 45 | Right Motor Direction A |
| | BIN2 | GPIO 48 | Right Motor Direction B |
| | STBY | 3.3V | Tie High to Enable Driver |
| | | | |
| **Sensors** | | | |
| **MQ-2 / MQ-9** | VCC | **5V Rail** | |
| | GND | GND | |
| | AO | GPIO 20 | **Connect 1k resistor to GPIO20 and add 2k resistor on GPIO20 to GND** |
| | | | |
| **MQ-135** | VCC | **5V Rail** | Needs 5V for Heater |
| | GND | GND | |
| | AO | GPIO 19 | **Connect 1k resistor to GPIO20 and add 2k resistor on GPIO20 to GND** |
| | | | |
| **MPU6050** (IMU) | VCC | 3.3V | |
| | GND | GND | |
| | SCL | GPIO 1 | I2C Clock |
| | SDA | GPIO 2 | I2C Data |
| | | | |
| **DHT22** (Temp/Hum) | VCC | 3.3V | |
| | GND | GND | |
| | DATA | GPIO 3 | |
| | | | |
| **Peripherals** | | | |
| **Buzzer** | POS (+) | GPIO 14 | Active Buzzer |
| | NEG (-) | GND | |
| | | | |
| **LED Strip** | DATA | GPIO 0 | |
| | VCC | 3.3V / 5V | Depends on strip voltage |
| | GND | GND | |
| | | | |

---

# Development
### Cloning the repository
Clone the repository via: `git clone https://github.com/brylleee/recover` in your system.

### Setting up
In **Visual Studio Code**, make sure to install **PlatformIO**; then open the project using PlatformIO.

Simply BUILD and UPLOAD the code to your ESP32-S3-CAM. Make sure it is connected via your computer's USB port via the **TTL Type-C** port.

For other changes, modify the `platform.ini` file.

### Guide
The `main.cpp` starts by setting up pin configurations that can be found at `config.h`, it starts three web servers:

- Port 80: The main access panel and UI for end users; contains controls for the entire robot
- Port 81: Streams sensor data every 100ms
- Port 82: The gateway to send commands to the rover

These web servers can be found at `servers.cpp`.

The project uses semaphore mutexes to avoid data races on the sensor variables.

#### TODO:
- [ ] STDBY feature
- [ ] Emergency feature
- [ ] Dynamic colors for gas sensor values to indicate toxic/safe levels
- [ ] Settings feature for tweaking options
- [ ] Web firmware uploader interface
  
# Usage
The rover broadcasts an AP with SSID: `RECOVER_0` and password: `recover@`. The control panel is accessible by opening `http://192.168.4.1` in any landscape browser.
In the case of phones, or devices that are portrait, simply enable auto-rotate and change the view to landscape.

# For end users
Currently, this project is in development, complete instructions on how to build or purchasing units is not yet available.