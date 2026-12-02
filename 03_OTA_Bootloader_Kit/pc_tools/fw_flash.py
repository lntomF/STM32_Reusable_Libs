import argparse
import struct
import time
from pathlib import Path
import serial
from fw_proto import (
    CMD_ACK,
    CMD_BEGIN,
    CMD_DATA,
    CMD_END,
    CMD_HELLO,
    CMD_REBOOT,
    FW_HEADER_SIZE,
    encode_frame,
    read_frame,
)


def send_with_retry(ser, cmd: int, seq: int, payload: bytes, retries: int = 5, timeout_s: float = 3.0):
    frame = encode_frame(cmd, seq, payload)
    for attempt in range(1, retries + 1):
        ser.reset_input_buffer()
        ser.write(frame)
        try:
            rcmd, rseq, rpayload = read_frame(ser, timeout_s=timeout_s)
            if rseq != (seq & 0xFF):
                continue
            orig_cmd, err, detail = struct.unpack("<BBI", rpayload[:6])
            if rcmd == CMD_ACK and err == 0:
                return detail
            raise RuntimeError(f"MCU NACK cmd=0x{orig_cmd:02X} err={err} detail=0x{detail:08X}")
        except TimeoutError:
            print(f"\n[WARN] Retry {attempt}/{retries} for cmd=0x{cmd:02X} seq={seq}")
    raise TimeoutError(f"Failed cmd=0x{cmd:02X} after {retries} retries")


def main():
    p = argparse.ArgumentParser(description="Flash .pkg firmware to STM32 Bootloader via UART")
    p.add_argument("pkg", nargs="?", type=Path, help="Single .pkg file (optional when --pkg-a and --pkg-b are given)")
    p.add_argument("--pkg-a", type=Path, help="Slot A .pkg path for A/B auto-selection")
    p.add_argument("--pkg-b", type=Path, help="Slot B .pkg path for A/B auto-selection")
    p.add_argument("--port", required=True, help="e.g. COM3 or /dev/ttyUSB0")
    p.add_argument("--baud", type=int, default=115200)
    p.add_argument("--chunk", type=int, default=512)
    args = p.parse_args()

    if args.pkg is None and (args.pkg_a is None or args.pkg_b is None):
        p.error("Provide either positional <pkg>, or both --pkg-a and --pkg-b")

    seq = 0
    with serial.Serial(args.port, args.baud, timeout=0.1) as ser:
        # 1. 发送 BOOT 唤醒 / HELLO 握手（若板子正在跑 App，0xAA 0x55 会触发 App 软复位进 Boot）
        hello_detail = 0
        for _ in range(10):
            try:
                ser.write(b"BOOT\r\n")
                time.sleep(0.08)
                hello_detail = send_with_retry(ser, CMD_HELLO, seq, b"", retries=1, timeout_s=0.5)
                break
            except Exception:
                seq += 1
        else:
            raise RuntimeError("Handshake with Bootloader failed!")

        active_slot = hello_detail & 0xFF
        target_slot = (hello_detail >> 8) & 0xFF
        print(
            f"[1/4] Bootloader handshake OK! "
            f"(active=Slot {'B' if active_slot == 1 else 'A'}, "
            f"target=Slot {'B' if target_slot == 1 else 'A'})"
        )
        seq += 1

        pkg_path = (args.pkg_b if target_slot == 1 else args.pkg_a) if args.pkg is None else args.pkg
        print(f"      Selected package: {pkg_path}")
        raw = pkg_path.read_bytes()
        header_36 = raw[:36]
        image = raw[FW_HEADER_SIZE:]

        # 2. CMD_BEGIN 触发擦除目标槽（STM32F411CEU6 擦 128KB Sector 5/6 最坏约 2 秒，超时设为 5 秒）
        print("[2/4] Erasing target Flash slot...")
        send_with_retry(ser, CMD_BEGIN, seq, header_36, retries=3, timeout_s=5.0)
        seq += 1

        # 3. 分块发送 CMD_DATA
        offset = 0
        total = len(image)
        while offset < total:
            part = image[offset : offset + args.chunk]
            payload = struct.pack("<I", offset) + part
            send_with_retry(ser, CMD_DATA, seq, payload, retries=5, timeout_s=1.5)
            offset += len(part)
            seq += 1
            pct = offset * 100 // total
            print(f"\r[3/4] Uploading: {offset}/{total} B ({pct}%)", end="", flush=True)
        print()

        # 4. CMD_END 校验与提交 + 重启
        ver = send_with_retry(ser, CMD_END, seq, b"", retries=3, timeout_s=3.0)
        print(f"[4/4] Flash CRC32 verified & committed! Version=0x{ver:08X}")
        seq += 1
        send_with_retry(ser, CMD_REBOOT, seq, b"", retries=2, timeout_s=1.0)
        print("Device rebooted into new firmware!")


if __name__ == "__main__":
    main()
