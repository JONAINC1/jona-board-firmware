#!/usr/bin/env python3
"""Prints the public signing key built into JONA's firmware (include/jona_signing_key.h) as a PEM file,
or nothing when it is still empty. jona-build uses it to check each signature it makes (D703)."""
import re
import sys
from pathlib import Path

HEADER = Path(__file__).resolve().parents[2] / "include" / "jona_signing_key.h"

text = HEADER.read_text(encoding="utf-8")
m = re.search(r"#define\s+JONA_SIGNING_PUBLIC_KEY_PEM((?:[^\n]*\\\n)*[^\n]*)", text)
if not m:
    sys.exit("JONA_SIGNING_PUBLIC_KEY_PEM not found")
pem = "".join(re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(1))).replace("\\n", "\n")
if pem.strip():
    if "BEGIN PUBLIC KEY" not in pem:
        sys.exit("JONA_SIGNING_PUBLIC_KEY_PEM is not a PEM public key")
    sys.stdout.write(pem if pem.endswith("\n") else pem + "\n")
