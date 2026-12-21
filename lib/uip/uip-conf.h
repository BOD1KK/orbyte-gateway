#ifndef UIP_CONF_H
#define UIP_CONF_H

#include <stdint.h>

// Включаем поддержку UDP
#define UIP_CONF_UDP             1
#define UIP_CONF_UDP_CONNS       4
#define UIP_CONF_BUFFER_SIZE     1500 // x2 buffer
#define UIP_CONF_BROADCAST       1 // enable 
#define UIP_CONF_UDP_CHECKSUMS   1

// Обработчики вызовов

// Обработчики вызовов
#define UIP_UDP_APPCALL          orbyte_udp_appcall
#define UIP_APPCALL              orbyte_udp_appcall


// Обязательные типы для uIP
typedef uint8_t u8_t;
typedef uint16_t u16_t;
typedef unsigned short uip_stats_t;

// Состояния приложений (нужны uIP для компиляции)
#include "dhcpc.h"
typedef struct dhcpc_state uip_udp_appstate_t;
typedef void* uip_tcp_appstate_t;

#endif /* UIP_CONF_H */