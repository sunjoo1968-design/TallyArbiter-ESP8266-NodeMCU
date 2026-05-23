# TALLY-Sunjoo V1.0 ESP8266 제작 및 설치 가이드

PDF와 동일한 내용은 `TALLY-Sunjoo_V1.0_ESP8266_제작_설치_가이드.pdf`를 참고하세요.

핵심 핀맵:

| NodeMCU | 연결 |
|---|---|
| D1 | OLED SCL |
| D2 | OLED SDA |
| D5 | 330Ω → 링형 WS2812 DIN |
| 링형 DOUT | 바형 WS2812 DIN |
| 3V3 | OLED VCC, WS2812 VCC |
| GND | OLED GND, WS2812 GND |

버튼:

- FLASH/BOOT 3초 이상 누르고 떼기: 설정 포털
- FLASH/BOOT 10초 이상 누르고 떼기: 공장 초기화
