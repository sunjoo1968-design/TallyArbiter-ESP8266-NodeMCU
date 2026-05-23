# TallyArbiter ESP8266 NodeMCU Listener

NodeMCU Lua WiFi V3 ESP8266 보드로 만든 Tally Arbiter용 무선 탈리 리스너입니다.

이 프로젝트는 Tally Arbiter 서버에 Socket.IO로 연결하여 Program / Preview / Idle 상태를 OLED와 WS2812 NeoPixel LED로 표시합니다.

## 주요 구성

- 보드: NodeMCU Lua WiFi V3 ESP8266
- 표시 장치: 0.96 inch SSD1306 I2C OLED, 128x64
- 출연자 LED: WS2812 8픽셀 링
- 오퍼레이터 LED: WS2812 8픽셀 바
- LED 연결: NodeMCU D5 -> 출연자 링 DIN -> 출연자 링 DOUT -> 오퍼레이터 바 DIN
- 설정 포털: `TALLY-SETUP`
- OLED 상단 표시: `SUN-Tally V1.0`

## 핀 연결

| 기능 | NodeMCU 핀 | ESP8266 GPIO | 연결 대상 |
| --- | --- | --- | --- |
| OLED SCL | D1 | GPIO5 | SSD1306 SCL |
| OLED SDA | D2 | GPIO4 | SSD1306 SDA |
| NeoPixel DATA | D5 | GPIO14 | 8 LED 링 DIN |
| 설정 버튼 | D3 | GPIO0 | FLASH 버튼, GND로 눌림 |
| 전원 | 3V3 | - | OLED VCC, LED VCC |
| 공통 GND | GND | - | OLED GND, LED GND |

실물 테스트에서는 OLED와 LED를 NodeMCU의 3V3/GND에 연결해 정상 동작했습니다. LED 밝기를 크게 올리거나 LED 수를 늘리는 경우에는 별도 5V 전원과 공통 GND 구성이 필요합니다.

## 버튼 동작

- FLASH 버튼 3초 이상 누른 뒤 떼기: 설정 포털 열기
- FLASH 버튼 10초 이상 누른 뒤 떼기: Wi-Fi 및 Tally 설정 초기화
- 버튼을 누르는 동안 OLED에 누른 시간과 동작 상태가 표시됩니다.

## Arduino IDE 라이브러리

Arduino IDE의 Library Manager에서 아래 라이브러리를 설치합니다.

- WiFiManager by tzapu
- WebSockets by Markus Sattler
- ArduinoJson by Benoit Blanchon
- Adafruit GFX Library
- Adafruit SSD1306
- Adafruit NeoPixel

ESP8266 보드 패키지도 설치해야 합니다.

Board Manager URL:

```text
https://arduino.esp8266.com/stable/package_esp8266com_index.json
```

권장 보드 설정:

- Board: NodeMCU 1.0 (ESP-12E Module)
- Upload Speed: 115200
- CPU Frequency: 80 MHz
- Flash Size: 4MB

## 설정 방법

1. 스케치를 업로드합니다.
2. 최초 부팅 시 `TALLY-SETUP` Wi-Fi AP에 접속합니다.
3. 휴대폰 브라우저에서 설정 화면을 열고 다음 값을 입력합니다.
4. Tally Server IP, Port, Device ID를 입력합니다.
5. 필요하면 Front / Rear / Idle LED 밝기와 Idle 색상을 설정합니다.

Idle 색상 입력값:

- `G`: Green
- `B`: Blue
- `R`: Red
- `Y`: Yellow
- `W`: White

기본 Idle 설정은 밝기 `1`, 색상 `B`입니다.

## 파일 구성

```text
ESP8266_Tally_NodeMCU/
  ESP8266_Tally_NodeMCU.ino
docs/
  TALLY-Sunjoo_V1.0_ESP8266_제작_설치_가이드.md
  TALLY-Sunjoo_V1.0_ESP8266_제작_설치_가이드.pdf
```

## 참고

이 저장소는 Tally Arbiter용 ESP8266 리스너 제작본을 정리한 개인 프로젝트입니다. 원본 Tally Arbiter 프로젝트와 별도로 관리됩니다.
