import argparse
from pathlib import Path
from fw_proto import pack_header


def main():
    p = argparse.ArgumentParser(description="Pack STM32 .bin into .pkg with fw_header_t")
    p.add_argument("input_bin", type=Path, help="Raw .bin from Keil fromelf")
    p.add_argument("-o", "--output", type=Path, required=True, help="Output .pkg path")
    p.add_argument("--ver", default="1.0.0", help="Semantic version e.g. 2.0.0")
    p.add_argument("--link-addr", type=lambda x: int(x, 0), default=0x08020200, help="App VTOR link addr")
    p.add_argument("--slot", type=int, default=0, help="Target slot index (0=A, 1=B)")
    args = p.parse_args()

    bin_data = args.input_bin.read_bytes()
    header = pack_header(args.ver, args.link_addr, args.slot, bin_data)
    args.output.write_bytes(header + bin_data)
    print(
        f"Packed {args.input_bin.name} ({len(bin_data)} B) -> {args.output} "
        f"[ver={args.ver}, link=0x{args.link_addr:08X}, slot={args.slot}]"
    )


if __name__ == "__main__":
    main()
