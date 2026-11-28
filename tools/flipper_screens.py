#!/usr/bin/env python3
"""
Снимает скриншоты с Flipper Zero по USB и складывает их в один zip.

Как пользоваться:
  1. Закрой qFlipper (и всё, что держит порт Flipper).
  2. Подключи Flipper кабелем к компьютеру.
  3. pip install pyserial
  4. python3 flipper_screens.py
  5. Ходи по меню на самом Flipper — каждый новый экран сохраняется сам.
     Хочешь заснять анимацию или переход по кадрам — запусти с --all.
  6. Нажми Ctrl+C — получится flipper_screens_<дата>.zip рядом со скриптом.

Скрипт ничего не меняет на Flipper: он только включает трансляцию экрана —
ту же, что использует qFlipper, — и сохраняет кадры. Картинки 128x64
увеличены в 4 раза и раскрашены в цвета экрана Flipper (оранжевый фон,
чёрные пиксели); исходные 128x64 тоже лежат в архиве, в папке raw/.

Параметры:
  --port PORT    порт вручную (COM5, /dev/ttyACM0, /dev/cu.usbmodemflip_xxx)
  --all          сохранять каждый кадр, а не только «устоявшиеся» экраны
  --scale N      увеличение (по умолчанию 4)
  --out DIR      куда положить zip (по умолчанию — текущая папка)

Нужен только pyserial; Pillow не обязателен (PNG пишется вручную).
"""

import argparse
import datetime
import io
import os
import struct
import sys
import time
import zipfile
import zlib

try:
    import serial
    import serial.tools.list_ports
except ImportError:
    sys.exit("Нужен pyserial: pip install pyserial")

WIDTH, HEIGHT = 128, 64
STABLE_SEC = 0.35          # экран не менялся столько — считаем его «устоявшимся»
FLIPPER_VID, FLIPPER_PID = 0x0483, 0x5740
BG = (0xFF, 0x8C, 0x29)    # оранжевая подсветка экрана Flipper
FG = (0x00, 0x00, 0x00)

# --- минимальный protobuf (только то, что нужно для трансляции экрана) -----
# Поля сообщения PB.Main (flipperzero-protobuf, flipper.proto):
#   1 command_id, 19 stop_session, 20 gui_start_screen_stream_request,
#   21 gui_stop_screen_stream_request, 22 gui_screen_frame
# PB_Gui.ScreenFrame: 1 data (1024 байта), 2 orientation.


def varint(n):
    out = bytearray()
    while True:
        b = n & 0x7F
        n >>= 7
        out.append(b | (0x80 if n else 0))
        if not n:
            return bytes(out)


def main_msg(command_id, field):
    """PB.Main с command_id и пустым вложенным сообщением в поле field."""
    body = b"\x08" + varint(command_id) + varint((field << 3) | 2) + b"\x00"
    return varint(len(body)) + body


def read_varint(buf, pos):
    shift = result = 0
    while True:
        if pos >= len(buf):
            raise IndexError
        b = buf[pos]
        pos += 1
        result |= (b & 0x7F) << shift
        if not b & 0x80:
            return result, pos
        shift += 7


def fields(buf):
    """Разобрать сообщение на (номер поля, тип, значение)."""
    pos = 0
    while pos < len(buf):
        key, pos = read_varint(buf, pos)
        num, wt = key >> 3, key & 7
        if wt == 0:
            val, pos = read_varint(buf, pos)
        elif wt == 2:
            ln, pos = read_varint(buf, pos)
            val = buf[pos:pos + ln]
            pos += ln
        elif wt == 5:
            val = buf[pos:pos + 4]
            pos += 4
        elif wt == 1:
            val = buf[pos:pos + 8]
            pos += 8
        else:
            return
        yield num, wt, val


# --- PNG без сторонних библиотек --------------------------------------------


def png_bytes(rows):
    """rows — список строк, каждая bytes RGB."""
    raw = b"".join(b"\x00" + r for r in rows)
    h, w = len(rows), len(rows[0]) // 3

    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def frame_pixels(data, orientation):
    """Кадр Flipper: 8 строк пикселей в байте (как у SSD1306), 128 столбцов."""
    px = [[(data[(y // 8) * WIDTH + x] >> (y % 8)) & 1 for x in range(WIDTH)]
          for y in range(HEIGHT)]
    if orientation == 1:  # HORIZONTAL_FLIP — экран перевёрнут
        px = [row[::-1] for row in px[::-1]]
    return px


def render(px, scale, fg=FG, bg=BG):
    rows = []
    for row in px:
        line = b"".join(bytes(fg if p else bg) * scale for p in row)
        rows.extend([line] * scale)
    return png_bytes(rows)


# --- связь с Flipper ---------------------------------------------------------


def find_port():
    for p in serial.tools.list_ports.comports():
        if p.vid == FLIPPER_VID and p.pid == FLIPPER_PID:
            return p.device
    for p in serial.tools.list_ports.comports():
        if "flip" in (p.description or "").lower() or "flip" in p.device.lower():
            return p.device
    return None


def open_rpc(port):
    s = serial.Serial(port, 230400, timeout=0.2)
    # Дождаться приглашения CLI и переключить его в режим RPC.
    s.write(b"\r")
    time.sleep(0.3)
    s.reset_input_buffer()
    s.write(b"start_rpc_session\r")
    echo = b""
    deadline = time.time() + 3
    while b"start_rpc_session\r\n" not in echo and time.time() < deadline:
        echo += s.read(64)
    if b"start_rpc_session\r\n" not in echo:
        sys.exit("Flipper не перешёл в режим RPC. Закрыт ли qFlipper? Порт: " + port)
    # Всё, что пришло после эха, — уже начало потока RPC.
    return s, echo.split(b"start_rpc_session\r\n", 1)[1]


def main():
    ap = argparse.ArgumentParser(description="Скриншоты Flipper Zero в zip")
    ap.add_argument("--port")
    ap.add_argument("--all", action="store_true", help="сохранять каждый кадр")
    ap.add_argument("--scale", type=int, default=4)
    ap.add_argument("--out", default=".")
    args = ap.parse_args()

    port = args.port or find_port()
    if not port:
        sys.exit("Flipper не найден. Подключи кабель или укажи --port.")
    print("Flipper:", port)
    s, buf = open_rpc(port)
    s.write(main_msg(1, 20))  # StartScreenStreamRequest
    print("Трансляция идёт. Ходи по меню Flipper; Ctrl+C — закончить и собрать zip.")

    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    zip_path = os.path.join(args.out, "flipper_screens_%s.zip" % stamp)
    zf = zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED)
    saved = set()
    count = 0
    pending = None          # (кадр, ориентация, время) ждёт, пока устоится
    last_frame = None

    def save(data, orient):
        nonlocal count
        key = bytes(data) + bytes([orient])
        if key in saved:
            return
        saved.add(key)
        count += 1
        px = frame_pixels(data, orient)
        name = "%03d" % count
        zf.writestr("screens/%s.png" % name, render(px, args.scale))
        zf.writestr("raw/%s.png" % name, render(px, 1))
        print("  сохранён экран", name)

    try:
        while True:
            buf += s.read(4096)
            # Разбираем все целые сообщения из буфера.
            while True:
                try:
                    ln, pos = read_varint(buf, 0)
                except IndexError:
                    break
                if len(buf) < pos + ln:
                    break
                msg, buf = buf[pos:pos + ln], buf[pos + ln:]
                for num, wt, val in fields(msg):
                    if num != 22 or wt != 2:
                        continue
                    data, orient = b"", 0
                    for fnum, fwt, fval in fields(val):
                        if fnum == 1 and fwt == 2:
                            data = fval
                        elif fnum == 2 and fwt == 0:
                            orient = fval
                    if len(data) != WIDTH * HEIGHT // 8:
                        continue
                    if args.all:
                        save(data, orient)
                    elif data != last_frame:
                        pending = (data, orient, time.time())
                    last_frame = data
            # Экран не менялся STABLE_SEC — сохраняем (так не ловим полупереходы).
            if pending and time.time() - pending[2] >= STABLE_SEC:
                save(pending[0], pending[1])
                pending = None
    except KeyboardInterrupt:
        pass
    finally:
        try:
            s.write(main_msg(2, 21))  # StopScreenStreamRequest
            s.write(main_msg(3, 19))  # StopSession — Flipper возвращается в CLI
            time.sleep(0.2)
            s.close()
        except Exception:
            pass
        zf.close()
    print("\nГотово: %d экранов -> %s" % (count, zip_path))


if __name__ == "__main__":
    main()
