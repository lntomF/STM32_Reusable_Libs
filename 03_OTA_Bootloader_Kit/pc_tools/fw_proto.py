import struct
import zlib

SOF = b"\xAA\x55"
FW_HEADER_MAGIC = 0x46574844  # "FWHD"
FW_HEADER_VER = 1
FW_HEADER_SIZE = 512

CMD_HELLO = 0x01
CMD_BEGIN = 0x02
CMD_DATA = 0x03
CMD_END = 0x04
CMD_REBOOT = 0x05
CMD_STATUS = 0x06
CMD_ACK = 0x81
CMD_NACK = 0x82


def crc32(data: bytes) -> int:
    return zlib.crc32(data) & 0xFFFFFFFF


def pack_header(version_str: str, link_addr: int, target_slot: int, bin_data: bytes) -> bytes:
    parts = [int(x) for x in version_str.lstrip("v").split(".")]
    while len(parts) < 3:
        parts.append(0)
    ver_u32 = ((parts[0] & 0xFF) << 16) | ((parts[1] & 0xFF) << 8) | (parts[2] & 0xFF)
    img_crc = crc32(bin_data)
    prefix = struct.pack(
        "<7I",
        FW_HEADER_MAGIC,
        FW_HEADER_VER,
        ver_u32,
        link_addr,
        len(bin_data),
        img_crc,
        target_slot,
    )
    hdr_crc = crc32(prefix)
    # commit_flag=0xFFFFFFFF，其余补 0xFF 至 512B
    return prefix + struct.pack("<2I", hdr_crc, 0xFFFFFFFF) + b"\xFF" * (FW_HEADER_SIZE - 36)


def encode_frame(cmd: int, seq: int, payload: bytes = b"") -> bytes:
    body = struct.pack("<BBH", cmd, seq & 0xFF, len(payload)) + payload
    return SOF + body + struct.pack("<I", crc32(body))


def read_frame(ser, timeout_s: float = 2.0):
    import time

    deadline = time.monotonic() + timeout_s
    buf = bytearray()
    while time.monotonic() < deadline:
        chunk = ser.read(ser.in_waiting or 1)
        if not chunk:
            continue
        buf.extend(chunk)
        idx = buf.find(SOF)
        if idx < 0:
            if len(buf) > 1:
                del buf[:-1]
            continue
        if idx > 0:
            del buf[:idx]
        if len(buf) < 6:
            continue
        cmd, seq, length = struct.unpack_from("<BBH", buf, 2)
        total_len = 6 + length + 4
        if len(buf) < total_len:
            continue
        body = bytes(buf[2 : 6 + length])
        rx_crc = struct.unpack_from("<I", buf, 6 + length)[0]
        if rx_crc == crc32(body):
            return cmd, seq, bytes(buf[6 : 6 + length])
        del buf[:2]
    raise TimeoutError("Timed out waiting for MCU reply frame")
