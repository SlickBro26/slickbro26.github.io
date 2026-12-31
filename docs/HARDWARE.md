# Hardware reference

| Item | Current configuration |
| --- | --- |
| Board | Waveshare ESP32-S3-Touch-AMOLED-1.75-B |
| Display / touch | 466×466 round AMOLED, CO5300 SPI/QSPI panel via BSP, CST9217 touch |
| SDK | ESP-IDF v6.1; Waveshare BSP 3.0.2 pinned on V6.3; LVGL 9 dependency currently ^9.2.2 |
| CAN controller | ESP32 TWAI, 500 kbit/s, normal mode |
| CAN TX | GPIO17 → transceiver TXD |
| CAN RX | GPIO18 ← transceiver RXD |
| Transceiver | SN65HVD230 module, 3.3 V logic/supply per module specification |
| Other expansion signals | GPIO43/44 are UART pins; GPIO16 has been identified as a potential spare, verify board schematic and actual use before allocation |
| ECU | MicroSquirt MS2/Extra 3.4.4; separate Raspberry Pi/TunerStudio on serial RS232 |
| Flash | 16 MB, ota_0 0x20000 and ota_1 0x620000, each 0x600000 bytes; NVS and otadata retained |

Wire CANH to CANH, CANL to CANL, and provide an appropriate common reference ground. With power removed, measure termination across CANH/CANL: two 120-ohm end terminations in parallel are nominally 60 ohms. Keep the module's termination only if it is an end node and the ECU end is appropriately terminated. Verify actual ECU/module termination rather than assuming it. Do not connect 12 V vehicle signals to GPIO pins; use an automotive-rated regulated supply, protected inputs, output drivers and suitable fault protection.

V7 target: evaluate display-hosted 8 DI, 8 DO, 4 analog channels using protected external expansion; do not assign pins yet. Confirm board pin availability, ADC range, I/O expander timing, load/flyback protection, startup states and wiring constraints. If the display cannot reliably host the expansion, use a dedicated CAN node. Optional headlight input is future work. The four current AUX buttons are only local simulation.
