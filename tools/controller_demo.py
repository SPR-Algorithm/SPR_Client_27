#!/usr/bin/env python3
"""Exercise the SPR client's local controller port without controller hardware."""

import argparse
from binascii import crc_hqx
import math
import select
import socket
import struct
import time

PREFIX = b"SPRA"
HEADER = struct.Struct("<4sBBBH")
CRC = struct.Struct("<H")
STATUS = struct.Struct("<BBHH")


def frame(kind, sequence, payload):
    body = HEADER.pack(PREFIX, 1, kind, len(payload), sequence) + payload
    return body + CRC.pack(crc_hqx(body, 0xFFFF))


def receive_status(buffer):
    """Consume complete version 1 messages and yield terminal status frames."""
    while len(buffer) >= HEADER.size:
        if not buffer.startswith(PREFIX):
            raise ValueError("终端回执的帧头不匹配")
        _, version, kind, payload_size, _ = HEADER.unpack_from(buffer)
        if version != 1 or payload_size > 49:
            raise ValueError("终端回执的版本或长度不匹配")
        frame_size = HEADER.size + payload_size + CRC.size
        if len(buffer) < frame_size:
            return
        packet = bytes(buffer[:frame_size])
        del buffer[:frame_size]
        checksum, = CRC.unpack_from(packet, frame_size - CRC.size)
        if crc_hqx(packet[:-CRC.size], 0xFFFF) != checksum:
            raise ValueError("终端回执的 CRC 不匹配")
        if kind == 2 and payload_size == STATUS.size:
            yield STATUS.unpack_from(packet, HEADER.size)


def run(port, duration):
    with socket.create_connection(("127.0.0.1", port), timeout=2) as connection:
        print(f"已连接本机联调端口 {port}")
        started = time.monotonic()
        sequence = 0
        buffer = bytearray()
        status_count = 0
        while time.monotonic() - started < duration:
            tick = time.monotonic()
            elapsed = tick - started
            held = 2 <= elapsed % 6 < 5
            joints = [round(5200 * math.sin(elapsed * 1.6 + index * 0.55))
                      for index in range(6)]
            gripper = round(5000 * (1 + math.sin(elapsed * 1.1)))
            connection.sendall(frame(1, sequence, struct.pack("<B6hH", held, *joints, gripper)))
            sequence = (sequence + 1) & 0xFFFF

            ready, _, _ = select.select([connection], [], [], max(0, tick + 0.02 - time.monotonic()))
            if ready:
                data = connection.recv(1024)
                if not data:
                    raise ConnectionError("客户端关闭了本机联调")
                buffer.extend(data)
                for flags, seat, accepted, fault in receive_status(buffer):
                    if flags & 8:
                        raise ValueError("本机联调意外启用了车端转发")
                    if flags & 1:
                        status_count += 1
                        if status_count == 1 or status_count % 10 == 0:
                            print(f"已收到终端回执，输入序号 {accepted}，车位 {seat}，故障码 {fault}")
            time.sleep(max(0, tick + 0.02 - time.monotonic()))
        if not status_count:
            raise ConnectionError("没有收到终端回执")
        print(f"收发通过，共收到 {status_count} 条输入回执")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", type=int, help="P 设置 → 自定义控制器 → 本机联调中显示的端口")
    parser.add_argument("--seconds", type=float, default=12, help="发送模拟输入的时长")
    args = parser.parse_args()
    if not 1 <= args.port <= 65535 or not math.isfinite(args.seconds) or args.seconds <= 0:
        parser.error("端口或时长超出范围")
    try:
        run(args.port, args.seconds)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
