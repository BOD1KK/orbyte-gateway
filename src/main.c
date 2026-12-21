#include "stm32f1xx_hal.h"
#include <string.h>

#include "uip.h"
#include "uip_arp.h"
#include "enc28j60.h" 


#define ENABLE_DHCP 0
#if ENABLE_DHCP
#include "dhcpc.h"
#endif

#define UDPBUF ((struct uip_udpip_hdr *)&uip_buf[UIP_LLH_LEN])

// ================= НАСТРОЙКИ ПИНОВ =================
// RS-485 (USART2: TX=PA2, RX=PA3)
#define RS485_DE_RE_PIN   GPIO_PIN_1
#define RS485_DE_RE_PORT  GPIOA

// ENC28J60 Управление
#define ENC28J60_CS_PIN   GPIO_PIN_13 // PB13
#define ENC28J60_CS_PORT  GPIOB
#define ENC28J60_RST_PIN  GPIO_PIN_12 // PB12
#define ENC28J60_RST_PORT GPIOB
#define ENC28J60_INT_PIN  GPIO_PIN_9  // PA9
#define ENC28J60_INT_PORT GPIOA

// Программный SPI
#define SPI_SCK_PIN       GPIO_PIN_14 // PB14
#define SPI_SCK_PORT      GPIOB
#define SPI_MOSI_PIN      GPIO_PIN_15 // PB15
#define SPI_MOSI_PORT     GPIOB
#define SPI_MISO_PIN      GPIO_PIN_8  // PA8
#define SPI_MISO_PORT     GPIOA

#define BUZZER_PIN        GPIO_PIN_8  // PB8
#define BUZZER_PORT       GPIOB

// Пин аппаратного отключения звука (Джампер на GND = звук включен)
#define DEBUG_JUMPER_PIN  GPIO_PIN_10 // PB10
#define DEBUG_JUMPER_PORT GPIOB

// ================= СЕТЕВЫЕ КОНТРАКТЫ =================
const uint8_t API_KEY[4] = {0xAB, 0xCD, 0xEF, 0x12}; 

#define PKT_PING_REQ      0x01 
#define PKT_RS485_REQ     0x02 
#define PKT_STATS_REQ     0x03
#define PKT_PING_ACK      0x81 
#define PKT_RS485_ANS     0x82 
#define PKT_STATS_ANS     0x83 
#define PKT_ERR_TIMEOUT   0xE2 
#define PKT_ERR_BUSY      0xE3 

#pragma pack(push, 1)
struct FrameRS485 {
    uint8_t  start_byte;    
    uint8_t  device_id;     
    uint8_t  command;       
    uint16_t data_length;   
    uint8_t  event_hash[32];
    uint8_t  payload[64];   
    uint16_t crc16;         
};

struct UdpPacket {
    uint8_t  api_key[4];    
    uint8_t  type;          
    struct FrameRS485 frame;
};

// Структура для сбора статистик
struct GatewayStats {
    uint32_t tx_packets;
    uint32_t rx_success;
    uint32_t rx_timeouts;
    uint32_t rx_crc_err;
};
#pragma pack(pop)

// ================= ГЛОБАЛЬНЫЕ ПЕРЕМЕННЫЕ =================
UART_HandleTypeDef huart2;        
DMA_HandleTypeDef hdma_usart2_rx; 
TIM_HandleTypeDef htim4; // Аппаратный таймер для таймаутов
ENC28J60 enc28j60_dev; 

typedef enum { STATE_IDLE, STATE_WAIT_RS485 } GatewayState;
volatile GatewayState gw_state = STATE_IDLE;
volatile uint8_t rs485_timeout_flag = 0; // Флаг срабатывания аппаратного таймаута

// Кольцевой буфер (Очередь)
#define CMD_QUEUE_SIZE 4
struct QueuedCmd {
    struct UdpPacket pkt;
    uint16_t ip[2];
    uint16_t port;
};
struct QueuedCmd cmd_queue[CMD_QUEUE_SIZE];
volatile uint8_t q_head = 0;
volatile uint8_t q_tail = 0;

struct GatewayStats gw_stats = {0};
struct uip_eth_addr mac = {{0x02, 0x11, 0x22, 0x33, 0x44, 0x55}};

uint16_t current_server_ip[2] = {0, 0}; 
uint16_t current_server_port = 0;

struct FrameRS485 rx_frame;
struct UdpPacket tx_udp_buffer;
volatile uint8_t udp_tx_ready = 0; 

// ================= ПРОТОТИПЫ =================
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_TIM4_Init(void);
uint16_t calculateCRC16(const uint8_t *data, size_t length);
void play_startup_beeps(void);
uint8_t SPI_TransferByte(uint8_t data);
void prepare_udp_response(uint8_t type, struct FrameRS485* frame);


// Звуковая индикация
void debug_beep(uint8_t count) {
    // Читаем состояние пина PB10. 
    // Если перемычка не установлена, подтяжка выдаст GPIO_PIN_SET (звук выключен).
    if (HAL_GPIO_ReadPin(DEBUG_JUMPER_PORT, DEBUG_JUMPER_PIN) == GPIO_PIN_SET) {
        return; 
    }

    for (uint8_t i = 0; i < count; i++) {
        HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, GPIO_PIN_SET);
        HAL_Delay(50);
        HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, GPIO_PIN_RESET);
        HAL_Delay(100);
    }
}

// ================= ИНТЕГРАЦИЯ С uIP =================
void orbyte_udp_appcall(void) {
#if ENABLE_DHCP
    if(uip_udp_conn->lport == HTONS(68)) {
        dhcpc_appcall();
        return;
    }
#endif

    // Отправка отложенных ответов по таймеру
    if (uip_poll() && udp_tx_ready) {
        uip_udp_conn->ripaddr[0] = current_server_ip[0];
        uip_udp_conn->ripaddr[1] = current_server_ip[1];
        uip_udp_conn->rport = current_server_port;
        uip_send(&tx_udp_buffer, sizeof(struct UdpPacket));
        udp_tx_ready = 0;
        return; 
    }

    // Обработка входящих команд
    if (uip_newdata()) {
        struct UdpPacket* req = (struct UdpPacket*)uip_appdata;

        // Валидация ключа
        if (memcmp(req->api_key, API_KEY, 4) != 0) return; 

       
        current_server_ip[0] = UDPBUF->srcipaddr[0];
        current_server_ip[1] = UDPBUF->srcipaddr[1];
        current_server_port = UDPBUF->srcport;

        if (req->type == PKT_PING_REQ) {
            prepare_udp_response(PKT_PING_ACK, NULL);
            uip_udp_conn->ripaddr[0] = current_server_ip[0];
            uip_udp_conn->ripaddr[1] = current_server_ip[1];
            uip_udp_conn->rport = current_server_port;
            uip_send(&tx_udp_buffer, sizeof(struct UdpPacket));
            udp_tx_ready = 0;
            
            debug_beep(2);
        } 
        else if (req->type == PKT_STATS_REQ) {
            struct FrameRS485 stat_frame;
            memset(&stat_frame, 0, sizeof(struct FrameRS485));
            memcpy(stat_frame.payload, (uint8_t*)&gw_stats, sizeof(struct GatewayStats));
            prepare_udp_response(PKT_STATS_ANS, &stat_frame);
            
            uip_udp_conn->ripaddr[0] = current_server_ip[0];
            uip_udp_conn->ripaddr[1] = current_server_ip[1];
            uip_udp_conn->rport = current_server_port;
            uip_send(&tx_udp_buffer, sizeof(struct UdpPacket));
            udp_tx_ready = 0;
        }
        else if (req->type == PKT_RS485_REQ) {
            uint8_t next_head = (q_head + 1) % CMD_QUEUE_SIZE;
            if (next_head != q_tail) {
                cmd_queue[q_head].pkt = *req;
                cmd_queue[q_head].ip[0] = current_server_ip[0];
                cmd_queue[q_head].ip[1] = current_server_ip[1];
                cmd_queue[q_head].port = current_server_port;
                q_head = next_head;
                debug_beep(1);
            } else {
                prepare_udp_response(PKT_ERR_BUSY, NULL); 
                uip_udp_conn->ripaddr[0] = current_server_ip[0];
                uip_udp_conn->ripaddr[1] = current_server_ip[1];
                uip_udp_conn->rport = current_server_port;
                uip_send(&tx_udp_buffer, sizeof(struct UdpPacket));
                udp_tx_ready = 0;
            }
        }
    }

    if (uip_poll() && !udp_tx_ready) {
        uip_udp_conn->ripaddr[0] = 0;
        uip_udp_conn->ripaddr[1] = 0;
        uip_udp_conn->rport = 0;
    }
}

#if ENABLE_DHCP
void dhcpc_configured(const struct dhcpc_state *s) {
    uip_sethostaddr(s->ipaddr);
    uip_setnetmask(s->netmask);
    uip_setdraddr(s->default_router);
}
#endif

// ================= MAIN =================
int main(void) {
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_DMA_Init();
    MX_USART2_UART_Init();
    MX_TIM4_Init(); // Инициализация аппаратного таймера

    play_startup_beeps();

    HAL_GPIO_WritePin(RS485_DE_RE_PORT, RS485_DE_RE_PIN, GPIO_PIN_RESET);

    enc28j60_dev.csPort = ENC28J60_CS_PORT;
    enc28j60_dev.csPin = ENC28J60_CS_PIN;
    enc28j60_dev.resetPort = ENC28J60_RST_PORT;
    enc28j60_dev.resetPin = ENC28J60_RST_PIN;
    memcpy(enc28j60_dev.macAddress, mac.addr, 6);

    ENC28J60_setup(&enc28j60_dev);

    uip_init();
    uip_setethaddr(mac);

#if ENABLE_DHCP
    dhcpc_init(&mac, 6);
    dhcpc_request();
#else
    uip_ipaddr_t ipaddr, netmask, gwaddr;
    uip_ipaddr(ipaddr, 192, 168, 0, 82);
    uip_sethostaddr(ipaddr);
    uip_ipaddr(gwaddr, 192, 168, 0, 1);
    uip_setdraddr(gwaddr);
    uip_ipaddr(netmask, 255, 255, 255, 0);
    uip_setnetmask(netmask);
#endif

    struct uip_udp_conn *udp_conn = uip_udp_new(NULL, 0);
    if(udp_conn != NULL) uip_udp_bind(udp_conn, HTONS(8888));

    uint32_t last_arp_timer = HAL_GetTick();

    while (1) {
    // извлечение и отправка команды в RS-485
    if (gw_state == STATE_IDLE && q_head != q_tail) {
        struct QueuedCmd* cmd = &cmd_queue[q_tail];
        
        current_server_ip[0] = cmd->ip[0];
        current_server_ip[1] = cmd->ip[1];
        current_server_port = cmd->port;
        
        cmd->pkt.frame.crc16 = calculateCRC16((uint8_t*)&cmd->pkt.frame, sizeof(struct FrameRS485) - 2);
        
        HAL_GPIO_WritePin(RS485_DE_RE_PORT, RS485_DE_RE_PIN, GPIO_PIN_SET);
        HAL_UART_Transmit(&huart2, (uint8_t*)&cmd->pkt.frame, sizeof(struct FrameRS485), 100);
        HAL_GPIO_WritePin(RS485_DE_RE_PORT, RS485_DE_RE_PIN, GPIO_PIN_RESET);
        
        memset(&rx_frame, 0, sizeof(struct FrameRS485));
        HAL_UART_Receive_DMA(&huart2, (uint8_t*)&rx_frame, sizeof(struct FrameRS485));
        
        gw_stats.tx_packets++;
        gw_state = STATE_WAIT_RS485; // Блокируем очередь до получения ответа или таймаута
        
        __HAL_TIM_SET_COUNTER(&htim4, 0);
        HAL_TIM_Base_Start_IT(&htim4);
    }

    // 2. Обработка аппаратного таймаута
    if (rs485_timeout_flag) {
        rs485_timeout_flag = 0;
        HAL_UART_AbortReceive(&huart2); 
        gw_stats.rx_timeouts++;
        
        // Подготавливаем ответ клиенту
        prepare_udp_response(PKT_ERR_TIMEOUT, NULL);
        
        // Сдвигаем хвост очереди
        q_tail = (q_tail + 1) % CMD_QUEUE_SIZE; 
        gw_state = STATE_IDLE; // Разблокируем очередь
    }


        // Сетевой цикл uIP
        uip_len = ENC28J60_receive(&enc28j60_dev, uip_buf, UIP_BUFSIZE);
        if (uip_len > 0) {
            struct uip_eth_hdr *eth_hdr = (struct uip_eth_hdr *)uip_buf;
            if (eth_hdr->type == HTONS(UIP_ETHTYPE_IP)) {
                uip_arp_ipin();
                uip_input(); 
                if (uip_len > 0) {
                    uip_arp_out();
                    ENC28J60_send(&enc28j60_dev, uip_buf, uip_len);
                }
            } else if (eth_hdr->type == HTONS(UIP_ETHTYPE_ARP)) {
                uip_arp_arpin();
                if (uip_len > 0) ENC28J60_send(&enc28j60_dev, uip_buf, uip_len);
            }
        }

        if (HAL_GetTick() - last_arp_timer > 500) {
            last_arp_timer = HAL_GetTick();
            for (int i = 0; i < UIP_UDP_CONNS; i++) {
                uip_udp_periodic(i);
                if (uip_len > 0) {
                    uip_arp_out();
                    ENC28J60_send(&enc28j60_dev, uip_buf, uip_len); 
                }
            }
        }
    }
}

// ================= CALLBACKS =================
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART2 && gw_state == STATE_WAIT_RS485) {
        uint16_t expectedCRC = calculateCRC16((uint8_t*)&rx_frame, sizeof(struct FrameRS485) - 2);
        
        if (rx_frame.start_byte == 0xAA && rx_frame.crc16 == expectedCRC) {
            HAL_TIM_Base_Stop_IT(&htim4); 
            gw_stats.rx_success++;
            prepare_udp_response(PKT_RS485_ANS, &rx_frame);
            
            // Сдвигаем хвост очереди при успехе
            q_tail = (q_tail + 1) % CMD_QUEUE_SIZE; 
            gw_state = STATE_IDLE; 
        } else {
            gw_stats.rx_crc_err++; 
            HAL_UART_Receive_DMA(&huart2, (uint8_t*)&rx_frame, sizeof(struct FrameRS485));
        }
    }
}

// Прерывание аппаратного таймера TIM4
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) {
    if (htim->Instance == TIM4) {
        if (gw_state == STATE_WAIT_RS485) {
            HAL_TIM_Base_Stop_IT(&htim4);
            rs485_timeout_flag = 1; // Сигнал главному циклу об ошибке
        }
    }
}

// ================= ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ =================
void prepare_udp_response(uint8_t type, struct FrameRS485* frame) {
    memcpy(tx_udp_buffer.api_key, API_KEY, 4);
    tx_udp_buffer.type = type;
    if (frame != NULL) memcpy(&tx_udp_buffer.frame, frame, sizeof(struct FrameRS485));
    udp_tx_ready = 1; 
}

uint8_t SPI_TransferByte(uint8_t data) {
    uint8_t rx_data = 0;
    for (uint8_t i = 0; i < 8; i++) {
        if (data & 0x80) SPI_MOSI_PORT->BSRR = SPI_MOSI_PIN; else SPI_MOSI_PORT->BRR = SPI_MOSI_PIN;
        data <<= 1;
        SPI_SCK_PORT->BSRR = SPI_SCK_PIN; __NOP(); __NOP(); 
        rx_data <<= 1;
        if (SPI_MISO_PORT->IDR & SPI_MISO_PIN) rx_data |= 0x01;
        SPI_SCK_PORT->BRR = SPI_SCK_PIN; __NOP(); __NOP(); 
    }
    return rx_data;
}

void play_startup_beeps(void) {
    for (int i = 0; i < 3; i++) {
        HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, GPIO_PIN_SET); 
        HAL_Delay(100); 
        HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, GPIO_PIN_RESET); 
        HAL_Delay(100); 
    }
}

uint16_t calculateCRC16(const uint8_t *data, size_t length) {
    uint16_t crc = 0xFFFF;
    for (size_t pos = 0; pos < length; pos++) {
        crc ^= (uint16_t)data[pos];
        for (int i = 8; i != 0; i--) {
            if ((crc & 0x0001) != 0) { crc >>= 1; crc ^= 0xA001; } else crc >>= 1;
        }
    }
    return crc;
}

void SystemClock_Config(void) {
    RCC_OscInitTypeDef RCC_OscInitStruct = {0}; RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL6; 
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) while(1);
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2; 
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK) while(1);
}

static void MX_GPIO_Init(void) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE(); __HAL_RCC_GPIOB_CLK_ENABLE();

    GPIO_InitStruct.Pin = RS485_DE_RE_PIN; GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP; GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH; HAL_GPIO_Init(RS485_DE_RE_PORT, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = BUZZER_PIN; HAL_GPIO_Init(BUZZER_PORT, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = ENC28J60_CS_PIN | ENC28J60_RST_PIN; HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = SPI_MOSI_PIN | SPI_SCK_PIN; HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = SPI_MISO_PIN; GPIO_InitStruct.Mode = GPIO_MODE_INPUT; GPIO_InitStruct.Pull = GPIO_PULLUP; HAL_GPIO_Init(SPI_MISO_PORT, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = ENC28J60_INT_PIN; GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING; GPIO_InitStruct.Pull = GPIO_PULLUP; HAL_GPIO_Init(ENC28J60_INT_PORT, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = DEBUG_JUMPER_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP; // Включаем внутренний резистор к 3.3V
    HAL_GPIO_Init(DEBUG_JUMPER_PORT, &GPIO_InitStruct);

    HAL_GPIO_WritePin(ENC28J60_CS_PORT, ENC28J60_CS_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(ENC28J60_RST_PORT, ENC28J60_RST_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(RS485_DE_RE_PORT, RS485_DE_RE_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(SPI_SCK_PORT, SPI_SCK_PIN, GPIO_PIN_RESET);
}

static void MX_DMA_Init(void) {
    __HAL_RCC_DMA1_CLK_ENABLE();
    HAL_NVIC_SetPriority(DMA1_Channel6_IRQn, 1, 0); 
    HAL_NVIC_EnableIRQ(DMA1_Channel6_IRQn);
}

static void MX_USART2_UART_Init(void) {
    huart2.Instance = USART2; 
    huart2.Init.BaudRate = 230400; 
    huart2.Init.WordLength = UART_WORDLENGTH_8B; 
    huart2.Init.StopBits = UART_STOPBITS_1; 
    huart2.Init.Parity = UART_PARITY_NONE; 
    huart2.Init.Mode = UART_MODE_TX_RX; 
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE; 
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart2) != HAL_OK) while(1);
}

// Инициализация аппаратного таймера TIM4 для 500мс таймаутов
static void MX_TIM4_Init(void) {
    __HAL_RCC_TIM4_CLK_ENABLE();
    
    htim4.Instance = TIM4;
    htim4.Init.Prescaler = 72000 - 1; 
    htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim4.Init.Period = 500 - 1; 
    htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&htim4) != HAL_OK) while(1);

    HAL_NVIC_SetPriority(TIM4_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(TIM4_IRQn);
}

// Системный обработчик прерывания для TIM4
void TIM4_IRQHandler(void) {
    HAL_TIM_IRQHandler(&htim4);
}

// ================= СИСТЕМНЫЕ ПРЕРЫВАНИЯ =================

// системный таймер
void SysTick_Handler(void) {
    HAL_IncTick();
}

// Обработчик DMA для RX линии RS-485
void DMA1_Channel6_IRQHandler(void) {
    HAL_DMA_IRQHandler(&hdma_usart2_rx);
}

// Обработчик аппаратных ошибок USART2
void USART2_IRQHandler(void) {
    HAL_UART_IRQHandler(&huart2);
}

void HAL_UART_MspInit(UART_HandleTypeDef* huart) {
    if(huart->Instance == USART2) {
        __HAL_RCC_USART2_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();
        
        GPIO_InitTypeDef GPIO_InitStruct = {0};
        GPIO_InitStruct.Pin = GPIO_PIN_2;
        GPIO_InitStruct.Mode = GPIO_MODE_AF_PP; // Альтернативная функция TX
        GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
        HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

        GPIO_InitStruct.Pin = GPIO_PIN_3;
        GPIO_InitStruct.Mode = GPIO_MODE_INPUT; // Вход RX
        GPIO_InitStruct.Pull = GPIO_NOPULL;
        HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

        hdma_usart2_rx.Instance = DMA1_Channel6;
        hdma_usart2_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
        hdma_usart2_rx.Init.PeriphInc = DMA_PINC_DISABLE;
        hdma_usart2_rx.Init.MemInc = DMA_MINC_ENABLE;
        hdma_usart2_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
        hdma_usart2_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
        hdma_usart2_rx.Init.Mode = DMA_NORMAL;
        hdma_usart2_rx.Init.Priority = DMA_PRIORITY_LOW;
        if (HAL_DMA_Init(&hdma_usart2_rx) != HAL_OK) {
            while(1) { debug_beep(5); HAL_Delay(1000); }
        }
        
        // Связываем DMA с UART
        __HAL_LINKDMA(huart, hdmarx, hdma_usart2_rx);
        
        // Включаем прерывания UART
        HAL_NVIC_SetPriority(USART2_IRQn, 1, 0);
        HAL_NVIC_EnableIRQ(USART2_IRQn);
    }
}