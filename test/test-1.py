import socket
import struct
import time

# === НАСТРОЙКИ СЕТИ ===
UDP_IP = "192.168.0.82"
UDP_PORT = 8888
API_KEY = bytes([0xAB, 0xCD, 0xEF, 0x12])

# === КОНТРАКТЫ ШЛЮЗА (UDP type) ===
PKT_RS485_REQ = 0x02
PKT_RS485_ANS = 0x82

# === КОМАНДЫ ТУРНИКЕТА (FrameRS485 command) ===
CMD_POLL      = 0x00
CMD_FACE_TRIG = 0x01
CMD_OPEN_GATE = 0x02

def build_packet(command, event_hash=bytes(32), payload=bytes(64)):
    # Упаковка структуры FrameRS485 (ровно 103 байта)
    # Формат <B B B H 32s 64s H расшифровывается так:
    # <   : Little-Endian (стандарт для STM32/ESP32)
    # B   : uint8_t (1 байт) - start_byte
    # B   : uint8_t (1 байт) - device_id
    # B   : uint8_t (1 байт) - command
    # H   : uint16_t (2 байта) - data_length
    # 32s : uint8_t[32] - event_hash
    # 64s : uint8_t[64] - payload
    # H   : uint16_t (2 байта) - crc16
    
    frame = struct.pack('<B B B H 32s 64s H', 
                        0xAA,           # start_byte
                        0x01,           # device_id турникета
                        command,        # команда
                        0,              # data_length
                        event_hash,
                        payload,
                        0)              # crc16 (шлюз рассчитает сам)
    
    # Сборка финального UDP-пакета для шлюза
    return API_KEY + bytes([PKT_RS485_REQ]) + frame

def send_and_wait(sock, packet, desc=""):
    print(f"[{time.strftime('%X')}] Отправка: {desc}")
    sock.sendto(packet, (UDP_IP, UDP_PORT))
    
    try:
        data, addr = sock.recvfrom(200)
        if len(data) >= 5 and data[:4] == API_KEY:
            resp_type = data[4]
            
            if resp_type == PKT_RS485_ANS:
                # Извлекаем FrameRS485 турникета (с 5-го байта и до конца)
                resp_frame = data[5:]
                # Распаковываем тем же форматом
                unpacked = struct.unpack('<B B B H 32s 64s H', resp_frame)
                return unpacked # Возвращает кортеж: (start, dev_id, cmd, len, hash, payload, crc)
            
            elif resp_type == 0xE2:
                print("⚠️ Таймаут: Турникет не ответил.")
            elif resp_type == 0xE3:
                print("⚠️ Шлюз занят.")
                
    except socket.timeout:
        print("❌ Сетевой таймаут (шлюз недоступен).")
        
    return None

def main():
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.settimeout(2.0)
    
    # 1. Спрашиваем турникет: "Есть события?"
    pkt_poll = build_packet(CMD_POLL)
    response = send_and_wait(sock, pkt_poll, "Запрос CMD_POLL (0x00)")
    
    if response:
        # Распаковываем кортеж (нам интересны command и event_hash)
        _, dev_id, cmd, d_len, e_hash, payload, crc = response
        print(f"➔ Получен ответ от устройства {dev_id}, Команда: {hex(cmd)}")
        
        if cmd == CMD_FACE_TRIG:
            print("👤 Обнаружено лицо (0x01)! Формирую команду на открытие...")
            
            # Передаем оригинальный event_hash обратно турникету, чтобы он знал, 
            # какое именно событие мы подтверждаем
            pkt_open = build_packet(CMD_OPEN_GATE, event_hash=e_hash)
            
            # 3. Отправляем команду открытия
            open_resp = send_and_wait(sock, pkt_open, "Команда CMD_OPEN_GATE (0x02)")
            
            if open_resp:
                _, _, open_cmd, _, _, _, _ = open_resp
                if open_cmd == CMD_OPEN_GATE:
                    print("✅ Турникет успешно открыт!")
                    main()
                else:
                    print(f"❓ Турникет вернул неожиданный статус: {hex(open_cmd)}")
        else:
            print("ℹ️ Событий для открытия нет.")

    sock.close()

if __name__ == "__main__":
    main()