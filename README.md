<div align="center">

<p align="right">
  <strong>English</strong> | <a href="README.ru.md">Русский</a>
</p>

# ORBYTE GATEWAY — ACU Lite v1 (rev 1.0)

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg?style=for-the-badge)](LICENSE)
[![MCU: STM32F103C8T6](https://img.shields.io/badge/MCU-STM32F103C8T6-03234B?style=for-the-badge&logo=stmicroelectronics&logoColor=white)](https://www.st.com/en/microcontrollers-microprocessors/stm32f103c8.html)
[![Ethernet: ENC28J60](https://img.shields.io/badge/Ethernet-ENC28J60-0284C7?style=for-the-badge)](https://www.microchip.com/en-us/product/enc28j60)
[![Bus: RS-485](https://img.shields.io/badge/Bus-RS--485_(ADM485)-475569?style=for-the-badge)](https://en.wikipedia.org/wiki/RS-485)
[![PlatformIO](https://img.shields.io/badge/IDE-PlatformIO-FF7F00?style=for-the-badge&logo=platformio&logoColor=white)](https://platformio.org/)
[![STM32Cube HAL](https://img.shields.io/badge/Framework-STM32Cube_HAL-991B1B?style=for-the-badge)](https://www.st.com/en/embedded-software/stm32cube-mcu-mpu-packages.html)

[Board Overview](#board-overview-pcb) •
[Hardware](#hardware) •
[Pinout](#mcu-pinout-and-peripherals) •
[Architecture & Protocol](#firmware-architecture-and-protocol) •
[Plain-English Walkthrough](#how-it-works-in-plain-english) •
[Build & Flash](#building-and-flashing) •
[Project Components](#project-components) •
[License](#license)

</div>

---

> **Orbyte Gateway (ACU Lite v1)** is a `Binary UDP/IP ↔ Binary RS-485` hardware/software gateway within the **Orbyte System** PACS. It operates as a protocol-aware bridge with fixed-size frames (`103` bytes RS-485 / `108` bytes UDP): it verifies the authentication key, validates and recalculates `CRC-16/Modbus`, buffers commands in a ring queue, tracks response timeouts via a hardware timer, and exposes line telemetry counters.

---

## Board Overview (PCB)

<p align="center">
  <img src="docs/board-top.jpg" width="46%" alt="ACU Lite v1 (rev 1.0) — top view" />
  <img src="docs/board-bottom.jpg" width="46%" alt="ACU Lite v1 (rev 1.0) — bottom view" />
</p>
<p align="center">
  <em>ACU Lite v1 (rev 1.0) gateway PCB. Images and reference files are located in the <code>docs/</code> directory.</em>
</p>

---

## Hardware

The board is designed as a standalone bare-metal network bridge focused on predictable behavior and readily available components.

### Key Specifications

| Parameter | Value |
| :--- | :--- |
| **Microcontroller** | `STM32F103C8T6` (ARM Cortex-M3, 64 KB Flash, 20 KB SRAM) |
| **Clocking** | External crystal `HSE 12 MHz` (`G1`) → `PLL ×6` → `SYSCLK 72 MHz` (`APB1 = 36 MHz`, `APB2 = 72 MHz`) |
| **Ethernet Controller** | `ENC28J60` (IEEE 802.3 10BASE-T, `25 MHz` crystal, 8 KB built-in SRAM buffer; duplex auto-negotiation is not supported — typically links as half-duplex on standard switches) |
| **RS-485 Transceiver** | `ADM485AR` (half-duplex, hardware `USART2 + DMA1 Channel 6 RX`, `230400 baud 8N1`) |
| **Power Subsystem** | `5V` input (`X3`), `FU1` PPTC fuse (`MF-R110`, `1.1 A`), TVS diode `VD2` (`SMBJ5.0CA`) → `3.3 V` linear regulator (`PW1`, `SPX1117R` / `AMS1117-3.3` equivalent — verify marking on board) |
| **Connector `X7 (ECH381V-06P)`** | `GND`, `BT_ON (BOOT0)`, `3.3V`, `PB10`, `PB9` *(not usable for UART1 flashing — rev 1.0 hardware quirk)* |
| **Indicators** | Power LED `HL2` (`L-934SGC`), link/activity LEDs on `RJ-45` (`RJLD-043TC1`), buzzer `BQ2` (`HCM1205X`, driven from `PB8` via transistor `VT2`) |

### PCB Layers and References

<p align="center">
  <img src="docs/rev1-0-top-names-all.png" width="46%" alt="ACU Lite v1 (rev 1.0) — silkscreen and reference designators" />
  <img src="docs/bottom.jpg" width="46%" alt="ACU Lite v1 (rev 1.0) — bottom side of the board" />
  <img src="docs/rev1-0-top-bottom.png" width="46%" alt="ACU Lite v1 (rev 1.0) — combined layer view" />
</p>

### Bill of Materials (BOM)

| Description | Designator | Qty | Notes |
| :--- | :--- | :---: | :--- |
| Capacitor GRM1885C1H220JA01 22 pF 0603 50 V 5% NP0 | C4, C5, C31, C32 | 4 | Crystal load capacitors |
| Capacitor GRM31CR61A106K 10.0 µF 1206 10 V X5R | C1, C33 | 2 | — |
| Capacitor CHIP0805 100 pF 5% NP0 | C2 | 1 | — |
| Capacitor GRM21BR71H104K 0.1 µF 0805 50 V X7R | C46, C47, C48, C49, C50, C51, C52, C53 | 8 | |
| Capacitor GRM31CR72A104K 0.1 µF 1206 100 V X7R | C34, C41, C42 | 3 | — |
| Capacitor GRM2195C1H103JA01D 0.01 µF 0805 50 V 5% C0G | C37, C38 | 2 | — |
| Capacitor ECR 470 µF × 16 V | C35 | 1 | Electrolytic |
| Capacitor CHIP1206 0.22 µF 10% X7R 50 V | C7 | 1 | — |
| Resistor CHIP0805 10 kΩ 1% | R1, R4 | 2 | — |
| Resistor CHIP1206 130 Ω 5% | R2 | 1 | — |
| Resistor CHIP1206 2.2 kΩ 5% | R14 | 1 | — |
| Resistor CHIP1206 180 Ω 5% | R17, R18 | 2 | — |
| Resistor CHIP0805 49.9 Ω 1% | R21, R22, R23, R24 | 4 | Ethernet differential pair termination |
| Resistor CHIP1206 560 Ω 5% | R5, R6 | 2 | — |
| Resistor CHIP0805 316 Ω 1% | R7, R9 | 2 | — |
| Resistor CHIP1206 1.0 kΩ 1% | R3, R8 | 2 | — |
| IC ADM485AR | DA3 | 1 | RS-485 transceiver |
| IC STM32F103C8T6 | U1 | 1 | ARM Cortex-M3 MCU |
| IC SPX1117R | PW1 | 1 | Linear voltage regulator (*AMS1117-3.3 equivalent*) |
| IC ENC28J60T-I/SO | U2 | 1 | 10BASE-T Ethernet controller |
| Transistor BC817-40/T1 | VT2 | 1 | Buzzer driver switch |
| Diode SMBJ5.0CA | VD2 | 1 | Bidirectional TVS protection diode (`5.0 V`) |
| Diode LL4148 / DL4148 | VD1 | 1 | Switching diode |
| LED L-934SGC | HL2 | 1 | Green power indicator LED (*THT package*) |
| Crystal resonator KX-13T 25.0 MHz | G4 | 1 | ENC28J60 clock source |
| Crystal resonator Q12.0-SMU4-30-30/50-T1 12.0 MHz | G1 | 1 | STM32 clock source (HSE) |
| Connector DJK-02A | X3 | 1 | `5 V` power jack |
| Connector RJLD-043TC1 | RJ45 | 1 | RJ-45 jack with integrated magnetics and LEDs |
| Connector ECH381V-06P | X7 | 1 | 6-pin service header |
| Connector ECH381R-02P | X1 | 1 | 2-pin RS-485 terminal block |
| Pushbutton TS-A4PS-130 | S1 | 1 | Tactile button (`RESET`) |
| Fuse MF-R110 1.1 A | FU1 | 1 | Resettable fuse (PPTC) |
| Ferrite bead BLM21PG221SN1 | L1 | 2 | SMD power filter (*add reference designator for 2nd unit*) |
| Buzzer HCM1205X | BQ2 | 1 | Audible indicator |

### Known Hardware Notes and Routing Issues (rev 1.0)

* **Flashing header `X7` routing error (`PB9` / `PB10` instead of `PA9` / `PA10`):** in rev 1.0, the `TX-0` and `RX-0` lines of the 6-pin `X7 (ECH381V-06P)` header were mistakenly routed to **`PB9`** and **`PB10`** instead of hardware **`USART1` (`PA9` / `PA10`)**, which the STM32 ROM UART bootloader requires. Flashing via `TX-0`/`RX-0` on `X7` is **not possible**. The `GND`, `3.3V`, and `BT_ON (BOOT0)` pins work normally, and `PB10` is repurposed in the current firmware as the debug-beep jumper input.
* **Software SPI (Bit-Bang) for `ENC28J60`:** the Ethernet controller pins do not match the hardware `SPI2` pinout (`MISO` on `PA8`, `SCK` on `PB14`, `MOSI` on `PB15`), so SPI communication is implemented in software via direct `BSRR`/`BRR`/`IDR` register manipulation with `SCK Idle Low` polarity.
* **`PA9` shared with `ENC28J60_INT`:** the `ENC28J60` `INT` line is wired to `PA9` (`USART1_TX`). The current firmware does not enable `EXTI9_5` (reception uses polling), but this connection must be kept in mind when flashing over `USART1` (see [Building and Flashing](#building-and-flashing)).

---

## MCU Pinout and Peripherals

| Subsystem | Signal | STM32 Pin | Mode / Notes |
| :--- | :--- | :--- | :--- |
| **RS-485 (`ADM485`)** | `TX` / `RX` | `PA2` / `PA3` | Hardware `USART2` (`230400 8N1`, RX via `DMA1 Channel 6`) |
| **RS-485 (`ADM485`)** | `DE / RE` | `PA1` | `GPIO_Output` Push-Pull (`HIGH` — TX, `LOW` — RX) |
| **Ethernet (`ENC28J60`)** | `SCK` / `MOSI` | `PB14` / `PB15` | Software SPI (`GPIO_Output` Push-Pull, High Speed) |
| **Ethernet (`ENC28J60`)** | `MISO` | `PA8` | Software SPI (`GPIO_Input`, Pull-Up) |
| **Ethernet (`ENC28J60`)** | `CS` / `RST` | `PB13` / `PB12` | Chip select and hardware reset |
| **Ethernet (`ENC28J60`)** | `INT` | `PA9` | Configured as `IT_FALLING` + Pull-Up, **not enabled in NVIC/ISR** (reception uses polling) |
| **Indicators** | `BUZZER` | `PB8` | Drives buzzer `BQ2` via `VT2` |
| **Debug** | `DEBUG_JUMPER` | `PB10` | `GPIO_Input` + Pull-Up; pulling to `GND` enables runtime `debug_beep` signals |
| **Connector `X7`** | `TX-0` | `PB9` | Routed in error instead of `PA9`; unused in firmware |
| **Connector `X7`** | `RX-0` | `PB10` | Routed in error instead of `PA10`; used for `DEBUG_JUMPER` |
| **STM32 ROM Bootloader** | `USART1_TX` / `RX` / `BOOT0` | `PA9` / `PA10` / `BOOT0` | `PA9`/`PA10` are **not broken out** on `X7` (accessible only at the MCU pins) |

### Connector `X7 (ECH381V-06P)` Pinout

| `X7` Pin | Schematic Label | Actual Net (rev 1.0) | Function |
| :---: | :--- | :--- | :--- |
| `1` | `GND` | `GND` | Ground |
| `2` | `BT_ON` | `BOOT0` | Enters ROM bootloader when shorted to `3.3V` |
| `3` | `3.3V` | `+3.3V` | Logic supply / `BOOT0` pull-up source |
| `4` | `RX-0` | `PB10` | Routing error (instead of `PA10`); used as debug buzzer jumper input (to `GND`) |
| `5` | `TX-0` | `PB9` | Routing error (instead of `PA9`); unused |
| `6` | *check schematic* | *check schematic* | Verify against rev 1.0 schematic |

---

## Firmware Architecture and Protocol

The firmware is written in C on **STM32Cube HAL** without an RTOS (`src/main.c`). Execution runs in the `while(1)` main loop alongside `DMA1_Channel6`, `USART2`, and `TIM4` interrupts.

* **Network stack and addressing:** lightweight **uIP** stack over the `ENC28J60` driver (ARP + IPv4 + UDP, port `8888`). By default (`ENABLE_DHCP = 0`), it uses static IP `192.168.0.82/24`, gateway `192.168.0.1`, and MAC `02:11:22:33:44:55`. DHCP support sits behind the `ENABLE_DHCP = 1` macro (requires adding `dhcpc.c`/`dhcpc.h` from `uIP`, local port `68`).
* **Command queue (Ring Buffer):** `cmd_queue` array with **`4` slots** (`CMD_QUEUE_SIZE = 4`). One slot is reserved to distinguish empty from full, giving an effective capacity of **up to `3` commands** (`1` active awaiting an RS-485 reply until `q_tail` advances, plus up to `2` queued). When full, the gateway immediately responds with `PKT_ERR_BUSY (0xE3)`.
* **Hardware timeout (`TIM4`):** intended to be `500 ms`, **but in the current `main.c` revision the actual timeout is `~44.9 ms`**: `Prescaler = 72000 - 1` (`71999`) overflows the 16-bit `PSC` register (max `65535`) and truncates to `6463`. At a `72 MHz` timer clock and `Period = 500 - 1`: `(6464 × 500) / 72,000,000 ≈ 44.9 ms`. For an accurate `500 ms` timeout, use `Prescaler = 7200 - 1` and `Period = 5000 - 1` (or `36000 - 1` and `1000 - 1`).
* **Blocking sections in the current code:** RS-485 transmission (`HAL_UART_Transmit`) is blocking (`~4.5 ms` for `103` bytes at `230400 baud`, call timeout up to `100 ms`). With the `PB10` jumper installed, `debug_beep()` uses `HAL_Delay()` and blocks network handling for `150 ms` (on `RS485_REQ`) or `300 ms` (on `PING_REQ`). The 3 startup beeps in `play_startup_beeps()` take `600 ms` during initialization regardless of `PB10`.
* **Response dispatch and buffering constraints:**
  * `0x81` (`PING_ACK`), `0x83` (`STATS_ANS`), and `0xE3` (`ERR_BUSY`) are sent immediately while processing the request.
  * `0x82` (`RS485_ANS`) and `0xE2` (`ERR_TIMEOUT`) set `udp_tx_ready = 1` and are physically transmitted on the next `uip_udp_periodic()` tick (`> 500 ms`), adding `0–500 ms` of latency.
  * A single shared `tx_udp_buffer` and shared `current_server_ip`/`current_server_port` are used, so a new incoming `PING`/`STATS` arriving before the periodic tick can overwrite a pending `0x82`/`0xE2` response.
  * On short replies (`0x81`, `0xE2`, `0xE3`), `prepare_udp_response(type, NULL)` does not clear the `frame` field, leaving bytes from the previous frame in the tail of the `108`-byte UDP packet.
* **Integrity and error handling:** on TX, the gateway recalculates `CRC-16/Modbus` (polynomial `0xA001`, initial value `0xFFFF`), without checking or rewriting `start_byte` and `device_id`. On RX, it validates `start_byte == 0xAA` and `CRC-16`; on failure, `rx_crc_err` is incremented and DMA restarts for a fixed `103` bytes without resyncing to the next `0xAA` (a byte misalignment clears only on timeout). If `HAL_DMA_Init()` fails, the firmware enters an infinite `debug_beep(5)` loop (silent if the `PB10` jumper is removed).

### Firmware Logic

```mermaid
flowchart TD
    %% ================= 1. INITIALIZATION =================
    subgraph INIT ["1. Initialization (main)"]
        START(["MCU Start"]) --> HAL["HAL_Init / HSE 12 MHz -> PLL 72 MHz<br/>GPIO, DMA1_Ch6, USART2 (230400), TIM4"]
        HAL --> BEEP["play_startup_beeps (3 beeps on PB8)<br/>RS-485 DE/RE = LOW (RX)"]
        BEEP --> NET["ENC28J60_setup (Soft SPI)<br/>uip_init, MAC, IP 192.168.0.82/24<br/>Bind UDP :8888"]
    end

    NET --> LOOP_Q

    %% ================= 2. MAIN LOOP =================
    subgraph MAIN_LOOP ["2. Main Loop while(1)"]
        LOOP_Q{"gw_state == IDLE<br/>and queue not empty<br/>(q_head != q_tail)?"}

        LOOP_Q -- "Yes" --> TX_RS["Read cmd_queue[q_tail] (no q_tail advance)<br/>Compute CRC-16/Modbus<br/>DE/RE = HIGH -> UART TX (block) -> DE/RE = LOW"]
        TX_RS --> RX_ARM["Clear rx_frame<br/>Start DMA RX (103 bytes)<br/>tx_packets++, gw_state = WAIT_RS485<br/>Reset and start TIM4"]
        RX_ARM --> LOOP_TO
        LOOP_Q -- "No" --> LOOP_TO

        LOOP_TO{"rs485_timeout_flag == 1?"}
        LOOP_TO -- "Yes" --> DO_TO["Clear flag, Abort DMA RX<br/>rx_timeouts++<br/>prepare_udp_response(0xE2 TIMEOUT)<br/>q_tail++, gw_state = IDLE"]
        DO_TO --> NET_RX
        LOOP_TO -- "No" --> NET_RX

        NET_RX["ENC28J60_receive (polling) -> uip_len"] --> HAS_PKT{"uip_len > 0?"}
        HAS_PKT -- "IPv4" --> IP_IN["uip_arp_ipin -> uip_input()<br/>(calls orbyte_udp_appcall)"]
        IP_IN --> IP_OUT{"uip_len > 0?"}
        IP_OUT -- "Yes" --> SEND_IP["uip_arp_out -> ENC28J60_send"] --> POLL_CHK
        IP_OUT -- "No" --> POLL_CHK

        HAS_PKT -- "ARP" --> ARP_IN["uip_arp_arpin<br/>If uip_len > 0 -> ENC28J60_send"] --> POLL_CHK
        HAS_PKT -- "No" --> POLL_CHK

        POLL_CHK{"Elapsed > 500 ms<br/>(last_arp_timer)?"}
        POLL_CHK -- "Yes" --> UIP_PER["uip_udp_periodic()<br/>(calls orbyte_udp_appcall with uip_poll)<br/>If uip_len > 0 -> uip_arp_out + send"] --> LOOP_Q
        POLL_CHK -- "No" --> LOOP_Q
    end

    %% ================= 3. UDP HANDLER (uIP) =================
    subgraph UDP_APP ["3. UDP Handler (orbyte_udp_appcall)"]
        APP_IN(["Called from uIP"]) --> POLL_TX{"uip_poll() and<br/>udp_tx_ready == 1?"}
        POLL_TX -- "Yes" --> SEND_DEF["Send tx_udp_buffer (108 bytes)<br/>(RS-485 reply 0x82 or 0xE2)<br/>udp_tx_ready = 0"] --> APP_END(["Return"])

        POLL_TX -- "No" --> NEW_DATA{"uip_newdata()?"}
        NEW_DATA -- "No" --> CLR_CONN["If uip_poll() and !udp_tx_ready:<br/>clear ripaddr / rport"] --> APP_END

        NEW_DATA -- "Yes" --> KEY_OK{"API_KEY (4 bytes)<br/>matches?"}
        KEY_OK -- "No" --> APP_END
        KEY_OK -- "Yes" --> SAVE_IP["Save src IP and src Port<br/>from UDPBUF"] --> PKT_TYPE{"req->type?"}

        PKT_TYPE -- "0x01 PING" --> DO_PING["Send 0x81 PING_ACK immediately<br/>debug_beep(2) (300 ms if PB10=GND)"] --> APP_END
        PKT_TYPE -- "0x03 STATS" --> DO_STATS["Pack gw_stats (16 bytes) into payload<br/>Send 0x83 STATS_ANS immediately"] --> APP_END
        PKT_TYPE -- "0x02 RS485" --> Q_FREE{"Space in cmd_queue<br/>(up to 3 commands)?"}

        Q_FREE -- "Yes" --> Q_PUSH["Write packet and IP/Port to q_head<br/>q_head++, debug_beep(1) (150 ms if PB10=GND)"] --> APP_END
        Q_FREE -- "No" --> Q_FULL["Send 0xE3 ERR_BUSY immediately"] --> APP_END
    end

    %% ================= 4. HARDWARE INTERRUPTS =================
    subgraph ISRS ["4. Hardware Interrupts (ISR / Callbacks)"]
        DMA_ISR(["DMA1_Channel6_IRQHandler<br/>HAL_UART_RxCpltCallback"]) --> DMA_ST{"USART2 and<br/>gw_state == WAIT_RS485?"}
        DMA_ST -- "Yes" --> CRC_OK{"start_byte == 0xAA<br/>and CRC-16 valid?"}
        CRC_OK -- "Yes" --> RX_GOOD["Stop TIM4, rx_success++<br/>prepare_udp_response(0x82, rx_frame)<br/>udp_tx_ready = 1<br/>q_tail++, gw_state = IDLE"]
        CRC_OK -- "No" --> RX_BAD["rx_crc_err++<br/>Restart DMA RX (103 bytes)"]

        TIM_ISR(["TIM4_IRQHandler<br/>HAL_TIM_PeriodElapsedCallback"]) --> TIM_ST{"TIM4 and<br/>gw_state == WAIT_RS485?"}
        TIM_ST -- "Yes" --> SET_TO["Stop TIM4<br/>rs485_timeout_flag = 1"]
    end

    IP_IN -.-> APP_IN
    UIP_PER -.-> APP_IN
    Q_PUSH -.->|"Enqueues command"| LOOP_Q
    RX_GOOD -.->|"Sets udp_tx_ready = 1"| POLL_TX
    SET_TO -.->|"Sets timeout flag"| LOOP_TO
```

### Binary Packet Format (UDP ↔ RS-485)

Byte order is **Little-Endian** (ARM Cortex-M3 / STM32 architecture). Structures are packed without padding via `#pragma pack(push, 1)`. Total `FrameRS485` size is **`103` bytes**; total `UdpPacket` size is **`108` bytes** (every UDP response is always sent as `108` bytes).

| Layer | Field | Size | Description |
| :--- | :--- | :---: | :--- |
| **UDP Header** | `api_key` | 4 bytes | Gateway authentication key (default `0xAB 0xCD 0xEF 0x12`) |
| **UDP Header** | `type` | 1 byte | Packet type (request command or response status) |
| **FrameRS485** | `start_byte` | 1 byte | Start-of-frame marker (`0xAA`, validated on RX) |
| **FrameRS485** | `device_id` | 1 byte | Device address on the RS-485 bus |
| **FrameRS485** | `command` | 1 byte | Turnstile command/event code |
| **FrameRS485** | `data_length` | 2 bytes | Payload length (`uint16_t`) |
| **FrameRS485** | `event_hash` | 32 bytes | Event hash/identifier |
| **FrameRS485** | `payload` | 64 bytes | Payload data (in `0x83`, bytes `[0..15]` contain `GatewayStats`: 4 × `uint32_t`) |
| **FrameRS485** | `crc16` | 2 bytes | `CRC-16/Modbus` checksum (polynomial `0xA001`) over the first `101` bytes of `FrameRS485` |

### UDP Packet Type Codes (`type`)

| Code | Constant | Direction | Description |
| :---: | :--- | :--- | :--- |
| `0x01` | `PKT_PING_REQ` | Server → GW | Gateway heartbeat check without touching RS-485 |
| `0x02` | `PKT_RS485_REQ` | Server → GW | Enqueue a `FrameRS485` packet for transmission on the bus |
| `0x03` | `PKT_STATS_REQ` | Server → GW | Request internal telemetry (`tx_packets`, `rx_success`, `rx_timeouts`, `rx_crc_err`) |
| `0x81` | `PKT_PING_ACK` | GW → Server | Immediate heartbeat reply (gateway online; `frame` field is not cleared) |
| `0x82` | `PKT_RS485_ANS` | GW → Server | Valid reply from peripheral device (deferred send, `0–500 ms`) |
| `0x83` | `PKT_STATS_ANS` | GW → Server | Immediate reply containing `GatewayStats` in `payload[0..15]` |
| `0xE2` | `PKT_ERR_TIMEOUT` | GW → Server | Bus response timeout (`~44.9 ms` in current `main.c`, `500 ms` intended; deferred send, `0–500 ms`) |
| `0xE3` | `PKT_ERR_BUSY` | GW → Server | Command queue full (`3` commands already occupying available slots; immediate reply) |

---

## How It Works (in Plain English)

Picture the whole system as an office: the **server** is the brain (it stores the database, recognizes faces, and decides who gets in), the **turnstile** is the actuator (reads cards, detects a person, and unlocks the latch), the **security workstation** is the guard's monitor, and the **ACU Lite v1 gateway** is the **translator and courier** between standard local Ethernet (UDP) and the industrial cable (RS-485).

The gateway itself knows nothing about users, faces, or QR codes, and makes no access decisions. Its sole job is to deliver a binary message from the server to the turnstile, carry back the reply, and report whether the line is alive.

### The Gateway's Role in the Overall Flow

1. The **server** polls the gateway in a loop: "any new events at the turnstile?"
2. The **gateway** forwards that question onto the RS-485 wire to the **turnstile**.
3. The **turnstile** replies (for example: "a card was tapped" or "someone stepped in front of the camera").
4. The **gateway** relays that reply back to the **server**.
5. The **server** checks permissions against the database or queries the CV service for face recognition, then sends an "unlock" command back through the **gateway**.
6. In parallel, the server pushes the passage result and link telemetry (online/offline, latency, error counts) to the **desktop security workstation**.

### What Happens Inside the Firmware

* **Startup and packet "bouncer".** At power-on, the board beeps three times (regardless of jumper state) and listens on UDP port `8888` at `192.168.0.82`. Every incoming packet starts with a 4-byte key (`API_KEY`) — stray traffic without that key is silently dropped.
* **Three types of server requests:**
  * *Connection check (`PING`):* the gateway answers immediately without touching the turnstile.
  * *Telemetry request (`STATS`):* the gateway immediately returns counters for sent packets, valid replies, timeouts, and checksum errors.
  * *Turnstile command (`RS-485`):* placed in a small queue (up to **3 commands**: 1 in flight, up to 2 waiting). If no slots are left, the gateway immediately responds `BUSY`.
* **Walkie-talkie rule.** RS-485 cannot talk in both directions at the same time. The gateway takes commands strictly one by one: recalculates the checksum, switches to transmit, sends `103` bytes, and immediately flips back to receive.
* **Waiting without freezing.** After sending, a background controller (`DMA`) catches incoming bytes from the wire into memory while a hardware stopwatch (`TIM4`) ticks alongside it *(in the current code, a prescaler overflow causes it to fire at roughly `45 ms` instead of the intended `500 ms`)*. While waiting on the wire, the CPU stays free to answer `PING` and `STATS` requests.
* **Two ways the wait ends:**
  * *The turnstile answers in time:* the gateway checks the start marker (`0xAA`) and checksum. If noise corrupted the frame, the error counter goes up and listening continues until the timer expires. If intact, the reply goes into the outbox, the timer stops, and the queue advances.
  * *The turnstile stays silent:* the stopwatch expires, reception aborts, the timeout counter goes up, and an `0xE2` ("no reply") notice goes into the outbox. The queue does not get stuck.
* **Sending replies to the server.** Utility replies (`PING`, `STATS`, `BUSY`) go out immediately. Turnstile replies (`0x82`) and timeout notices (`0xE2`) leave on the next periodic network cycle — adding up to `500 ms` of delay in the current implementation.
* **Debug sound jumper (`PB10`).** The 3 power-on beeps play unconditionally, while runtime beeps (incoming `PING` or queued command) activate only when `PB10` is shorted to `GND`. Convenient on the bench: because the beep pauses briefly slow down network handling (`~0.15–0.3 s`), remove the jumper for normal operation.

---

## Repository Structure

```text
orbyte-gateway/
├── docs/              # Board photos, layer references, and documentation
├── include/           # Header files (.h) and uIP / HAL configuration
├── lib/               # Local libraries (ENC28J60, uIP)
├── src/               # Firmware source code (.c / main.c)
├── test/              # Tests and diagnostic scripts
└── platformio.ini     # PlatformIO build configuration
```

### Libraries Used

* **[stm32-enc28j60](https://github.com/joeferner/stm32-enc28j60)** — ENC28J60 Ethernet controller driver for STM32.
* **[uIP](https://github.com/adamdunkels/uip)** — minimal TCP/IP stack for embedded systems (enabling `ENABLE_DHCP = 1` also requires `dhcpc.c` / `dhcpc.h` from this stack).

---

## Building and Flashing

### 1. Requirements

* **[VS Code](https://code.visualstudio.com/)** + **PlatformIO IDE** extension for development and building (or any other preferred IDE).
* **[STM32CubeProgrammer](https://www.st.com/content/st_com/en/stm32cubeprogrammer.html)** (recommended flashing tool).
* **`3.3V`-logic** USB-UART adapter (for the STM32 ROM bootloader) or an `ST-Link V2` debugger (wired directly to the MCU's `SWD` pins).

### 2. Configuration (`platformio.ini`)

The project targets `STM32F103C8` with an external `12 MHz` crystal and size optimization (`-Os`):

```ini
[env:genericSTM32F103C8]
platform = ststm32
board = genericSTM32F103C8
framework = stm32cube
upload_protocol = serial
upload_port = /dev/ttyUSB0
monitor_speed = 230400

build_flags =
    -D HSE_VALUE=12000000
    -D STM32F103xB
    -Os
```

> **Note:** `monitor_speed = 230400` is set in the config, but the current `main.c` produces no text log output on a Serial Monitor (`USART2` is dedicated to RS-485, and `USART1` is uninitialized).

### 3. Compilation

```bash
# Clone the repository
git clone [https://github.com/BOD1KK/orbyte-gateway.git](https://github.com/BOD1KK/orbyte-gateway.git)
cd orbyte-gateway

# Build firmware (.pio/build/genericSTM32F103C8/firmware.bin)
pio run
```

### 4. Flashing via `STM32CubeProgrammer` (UART Bootloader, rev 1.0)

> **Important (rev 1.0):** due to a PCB routing error, header `X7` breaks out `PB9`/`PB10` instead of `PA9`/`PA10`. **Do not connect your adapter's TX/RX lines to `X7`** — the STM32 ROM bootloader only listens on `USART1` (`PA9` / `PA10`).

1. Supply regulated `5V` power to connector `X3`.
2. On header `X7`, connect the adapter's **`GND`** to pin `1 (GND)` and short pin `2 (BOOT0)` to pin `3 (3.3V)` to put the MCU into ROM bootloader mode.
3. Wire the `3.3V` USB-UART adapter directly to the MCU pins: **`PA9` (`USART1_TX`) → adapter `RX`**, **`PA10` (`USART1_RX`) → adapter `TX`**. *(If `ENC28J60_INT` sharing `PA9` interferes with communication, temporarily hold the `ENC28J60` reset line at `GND`.)*
4. Press `S1` (`RESET`), connect over UART in **STM32CubeProgrammer**, and flash `.pio/build/genericSTM32F103C8/firmware.bin` at address `0x08000000`.
5. Release `BOOT0` (return to normal run mode — pulled down to `GND`), remove the temporary jumper on `RST_ETH` (if used), and power-cycle the board. On a successful boot, the buzzer emits **3 short beeps**.

---

## Wiring and Power Guidelines

* **Power:** use a regulated **`5V` (strictly no higher)** power supply rated for **at least `350 mA`**. The upper bound is limited by the input TVS diode `VD2 (SMBJ5.0CA, 5.0 V working voltage)`, and the lower bound by the dropout voltage of linear regulator `PW1` (with `ENC28J60` peaking around `180 mA`). Do not power the board from a weak `3.3V` USB-UART adapter rail.
* **RS-485 line:** use **twisted pair** for `A` and `B`, and provide a **solid common ground (`GND`)** via a short, suitably thick conductor between the gateway and turnstiles (especially important during solenoid lock current spikes on the turnstile side). On long runs, install a `120 Ω` termination resistor at each end of the bus.

---

## Project Components

| Component | Stack | Role | Repository |
| :--- | :--- | :--- | :--- |
| **Orbyte System** | — | Main umbrella repository and overall documentation | [`orbyte-project`](https://github.com/BOD1KK/orbyte-project) |
| **Orbyte Server** | Python, FastAPI, Flask, SQLite, ONNX, OpenCV | Central server, CV service, API, web portal, analytics, and device orchestration | [`orbyte-server`](https://github.com/BOD1KK/orbyte-server) |
| **Orbyte Gateway** *(current)* | Bare-metal STM32, C/C++, UDP/IP, RS-485 | Transparent `RAW UDP/IP ↔ RAW RS-485` gateway with telemetry | [`orbyte-gateway`](https://github.com/BOD1KK/orbyte-gateway) |
| **Orbyte Turnstile** | RTOS ESP32-C6, C/C++, RS-485 | Turnstile demo stand firmware (with built-in RFID reader) | [`orbyte-turnstile`](https://github.com/BOD1KK/orbyte-turnslite) |
| **Orbyte Client** | Python, PyQt6, REST, WebSocket | Cross-platform security post workstation | [`orbyte-client`](https://github.com/BOD1KK/orbyte-client) |

---

## License

The firmware source code and hardware documentation of **Orbyte Gateway** are distributed under the **[MIT License](LICENSE)**. You are free to use, study, and modify the project.
