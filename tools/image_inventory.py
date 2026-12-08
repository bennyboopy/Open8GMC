"""Inventory a local image without writing files or printing raw contents."""

import argparse
from collections import Counter
import hashlib
import json
import math
from pathlib import Path

PAGE_SIZE = 4096
CANONICAL_SIZE = 2 * 1024 * 1024
CANONICAL_SHA256 = "5539154b80049ac1b288bcb9f6d00299304cb7c2ca2650397fb864a2fafef0bb"
# MPC5565 RM table 15-4. Treat these addresses as candidate file offsets
# under the unverified assumption of a contiguous flash read starting at zero.
# RM Figure 4-3 numbers the halfword from the MSB. WTE bit 5 = 0x0400,
# VLE bit 7 = 0x0100, and the low byte is the boot identifier.
LAS_OFFSETS = (0x0, 0x4000, 0x10000, 0x1C000, 0x20000, 0x30000)


def page_summary(offset, page):
    counts = Counter(page)
    probabilities = (count / len(page) for count in counts.values())
    entropy = max(0.0, -sum(p * math.log2(p) for p in probabilities))
    return {
        "file_offset": offset,
        "size_bytes": len(page),
        "zero_bytes": counts[0],
        "ff_bytes": counts[255],
        "entropy_bits_per_byte": round(entropy, 6),
    }


def candidate_headers(prefix):
    for offset in LAS_OFFSETS:
        if len(prefix) < offset + 8 or prefix[offset + 1] != 0x5A:
            continue
        rchw = int.from_bytes(prefix[offset:offset + 2], "big")
        yield {
            "rchw_file_offset": offset,
            "reset_vector_file_offset": offset + 4,
            "encoded_reset_vector_address": int.from_bytes(
                prefix[offset + 4:offset + 8], "big"
            ),
            "vle_flag": bool(rchw & 0x0100),
            "watchdog_enable_flag": bool(rchw & 0x0400),
        }


def inventory(image, require_canonical=False):
    digest = hashlib.sha256()
    pages = []
    prefix = bytearray()
    size = 0
    prefix_size = LAS_OFFSETS[-1] + 8 if require_canonical else 0
    while page := image.read(PAGE_SIZE):
        digest.update(page)
        pages.append(page_summary(size, page))
        prefix.extend(page[:max(0, prefix_size - len(prefix))])
        size += len(page)

    checksum = digest.hexdigest()
    report = {"size_bytes": size, "sha256": checksum, "pages": pages}
    if require_canonical:
        if size != CANONICAL_SIZE or checksum != CANONICAL_SHA256:
            raise ValueError(f"canonical image mismatch (size {size}, SHA-256 {checksum})")
        report["candidate_headers"] = list(candidate_headers(prefix))
        report["address_mapping"] = "unverified; candidate offsets assume a zero-based flash read"
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path, help="path to a local regular file")
    parser.add_argument(
        "--canonical", action="store_true",
        help="require the recorded stock size and SHA-256 before reporting header candidates",
    )
    args = parser.parse_args()
    if not args.image.is_file():
        parser.error("image must be a local regular file")
    try:
        with args.image.open("rb") as image:
            report = inventory(image, args.canonical)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
