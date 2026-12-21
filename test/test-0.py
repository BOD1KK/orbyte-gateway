import socket
import struct
import time
import datetime

UDP_IP = "192.168.0.82"
UDP_PORT = 8888
API_KEY = bytes([0xAB, 0xCD, 0xEF, 0x12])

# Константы типов пакетов
PKT_PING_REQ  = 0x01
PKT_RS485_REQ = 0x02
PKT_STATS_REQ = 0x03


def calculate_crc16(data: bytes) -> int:
    crc = 0xFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            if crc & 0x0001:
                crc >>= 1
                crc ^= 0xA001
            else:
                crc >>= 1
    return crc

def build_packet(pkt_type, start_byte=0xAA, device_id=0x01, command=0x00, data_le=0x0000, ev_id=b'\x00'*32):
    # 1. Упаковываем тело фрейма ДО контрольной суммы (101 байт): B B B H 32s 64s
    frame_without_crc = struct.pack('<B B B H 32s 64s', 
                                    start_byte, device_id, command, data_le, 
                                    ev_id, bytes(64))
    
    # 2. Вычисляем CRC16 для собранных данных
    crc16 = calculate_crc16(frame_without_crc)
    
    # 3. Присоединяем рассчитанный CRC (2 байта, формат '<H' - Little Endian)
    frame = frame_without_crc + struct.pack('<H', crc16)
    
    # Оборачиваем в транспортный UDP-пакет
    return API_KEY + bytes([pkt_type]) + frame

def send_and_receive(sock, packet, desc):
    print(f"\n[{time.strftime('%X')}] Отправка: {desc}")
    sock.sendto(packet, (UDP_IP, UDP_PORT))
    
    try:
        data, addr = sock.recvfrom(200)
        if len(data) >= 5 and data[:4] == API_KEY:
            resp_type = data[4]
            resp_frame = data[5:]
            return resp_type, resp_frame
        else:
            print("❌ Ошибка: Неверный ключ или размер пакета.")
            return None, None
    except socket.timeout:
        print("❌ Таймаут: Нет ответа от шлюза.")
        return None, None

def run_diagnostics():
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.settimeout(2.0)
    
    print(f"=== Запуск диагностики шлюза {UDP_IP}:{UDP_PORT} ===")
    
    # 1. Тест PING
    pkt = build_packet(PKT_PING_REQ)
    print(datetime.datetime.now())
    r_type, r_frame = send_and_receive(sock, pkt, "PING (0x01) - Проверка доступности")
    if r_type == 0x81:
        print("✅ Успех: Получен PKT_PING_ACK (0x81)")
        
    #time.sleep(2)


    
    # 2. Тест STATS
    pkt = build_packet(PKT_PING_REQ)
    r_type, r_frame = send_and_receive(sock, pkt, "STATS (0x03) - Запрос  ping2 шлюза")
    if r_type == 0x83:
        print("✅ Успех: Получен PKT_STATS_ANS (0x83)")
        
        # Распаковка GatewayStats (tx, rx_ok, rx_timeout, rx_crc) из поля payload
        # Смещение payload в структуре FrameRS485: 1+1+1+2+32 = 37 байт
        stats_data = r_frame[37:37+16]
        tx_p, rx_s, rx_t, rx_c = struct.unpack('<I I I I', stats_data)
        print(f"   📊 Статистика MCU: TX={tx_p}, RX_OK={rx_s}, RX_TIMEOUTS={rx_t}, RX_CRC_ERR={rx_c}")
        
    #time.sleep(2)
    while True:
        # 3. Тест RS-485
            T0 = time.perf_counter()
            pkt = build_packet(PKT_RS485_REQ, start_byte=0xAA, device_id=0x01, command=0x02, data_le=0x00, ev_id=b'\x01'*32)
            r_type, r_frame = send_and_receive(sock, pkt, "RS485 (0x02) - Отправка команды в шину")
            print(r_type, r_frame)
            if r_type == 0x82:
                print("✅ Успех: PKT_RS485_ANS (0x82) - Получен ответ от турникета!")
            elif r_type == 0xE2:
                print("⚠️ Успех (Таймаут): PKT_ERR_TIMEOUT (0xE2) - Турникет не подключен. Таймер отработал корректно.")
            elif r_type == 0xE3:
                print("❌ Ошибка: PKT_ERR_BUSY (0xE3) - Очередь заблокирована.")
            else:
                print(f"❓ Неизвестный ответ: {hex(r_type) if r_type else 'None'}")
            #time.sleep(2.0)
            print((time.perf_counter() - T0) * 1000 )

if __name__ == "__main__":
    run_diagnostics()