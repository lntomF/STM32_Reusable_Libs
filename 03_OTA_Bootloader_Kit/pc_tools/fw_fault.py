import argparse
import struct
import time
from pathlib import Path
import serial
from fw_proto import CMD_BEGIN, CMD_HELLO, encode_frame, read_frame


def main():
    p = argparse.ArgumentParser(description="Fault injection tool for Bootloader verification")
    p.add_argument("--pkg", type=Path, required=True)
    p.add_argument("--port", required=True)
    p.add_argument("--baud", type=int, default=115200)
    p.add_argument(
        "--fault",
        choices=["bad-frame-crc", "truncated", "bad-image-crc", "wrong-slot"],
        required=True,
    )
    args = p.parse_args()

    raw = bytearray(args.pkg.read_bytes())
    with serial.Serial(args.port, args.baud, timeout=0.1) as ser:
        for attempt in range(5):
            ser.reset_input_buffer()
            if attempt > 0:
                ser.write(b"BOOT\r\n")
                time.sleep(0.08)
            ser.write(encode_frame(CMD_HELLO, 0))
            try:
                print("HELLO reply:", read_frame(ser, 0.8))
                break
            except TimeoutError:
                if attempt == 4:
                    raise

        if args.fault == "bad-frame-crc":
            frm = bytearray(encode_frame(CMD_BEGIN, 1, raw[:36]))
            frm[-1] ^= 0xFF  # 故意篡改帧尾 CRC 最后 1 字节
            ser.write(frm)
            print("Bad-frame-CRC reply (expect NACK err=1):", read_frame(ser, 2.0))

        elif args.fault == "truncated":
            frm = encode_frame(CMD_BEGIN, 1, raw[:36])
            ser.write(frm[:15])  # 只发一半故意断流，等待 >200ms 让 Boot 状态机超时复位
            time.sleep(0.35)
            ser.write(encode_frame(CMD_HELLO, 2))
            print("Post-truncated HELLO reply (expect normal ACK):", read_frame(ser, 2.0))

        elif args.fault == "bad-image-crc":
            # 修改 header 中的 image_crc32 字段但不重算 header_crc32（触发 ERR_BAD_HEADER）
            bad_hdr = bytearray(raw[:36])
            bad_hdr[20] ^= 0x01
            ser.write(encode_frame(CMD_BEGIN, 1, bytes(bad_hdr)))
            print("Bad-image-crc reply (expect NACK):", read_frame(ser, 2.0))

        elif args.fault == "wrong-slot":
            # 发送与当前目标槽位不匹配的 .pkg 包头，期望 Boot 在擦除前直接拦截并返回 ERR_WRONG_SLOT (8)
            ser.write(encode_frame(CMD_BEGIN, 1, bytes(raw[:36])))
            rcmd, rseq, rpayload = read_frame(ser, 2.0)
            orig, err, detail = struct.unpack("<BBI", rpayload[:6])
            print(
                f"Wrong-slot reply: cmd=0x{rcmd:02X}, orig=0x{orig:02X}, "
                f"err={err} (expect 8=ERR_WRONG_SLOT), expect_link=0x{detail:08X}"
            )


if __name__ == "__main__":
    main()
