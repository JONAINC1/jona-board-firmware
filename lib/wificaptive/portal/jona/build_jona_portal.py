#!/usr/bin/env python3
"""Builds JONA's setup page from TRMNL's (lib/wificaptive/portal/index.html).

JONA's build (PlatformIO env JONA_X) serves this page instead of TRMNL's. It is TRMNL's page with
a fixed list of changes: JONA's logo and title, "your board" for "your TRMNL", JONA's server as the
default on the Advanced page, a greeting by the owner's first name, and the GPL source line.

Every change must find its text exactly once in TRMNL's page. When TRMNL changes its page, this
script stops with the change it could not make, instead of building a half-branded page.

    python3 build_jona_portal.py            writes ../../src/WifiCaptivePageJona.h
    python3 build_jona_portal.py --check    exits 1 if WifiCaptivePageJona.h is not built from the
                                            current index.html (run by jona-build on GitHub)
    python3 build_jona_portal.py --html F   also writes the page itself to F, to look at it
"""

import argparse
import base64
import gzip
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PORTAL = HERE.parent
REPO = PORTAL.parent.parent.parent
SOURCE = PORTAL / "index.html"
LOGO = HERE / "jona_logo_portal.png"
BUILD_HEADER = REPO / "include" / "jona_build.h"
OUTPUT = PORTAL.parent / "src" / "WifiCaptivePageJona.h"

SOURCE_URL = "github.com/JONAINC1/jona-board-firmware"
SERVER_URL = "https://jona-boards-cze6e.azurewebsites.net"


def build_number():
    text = BUILD_HEADER.read_text(encoding="utf-8")
    m = re.search(r'#define JONA_BUILD_NUMBER "([^"]+)"', text)
    if not m:
        sys.exit(f"{BUILD_HEADER}: JONA_BUILD_NUMBER not found")
    return m.group(1)


def once(text, old, new, what):
    count = text.count(old)
    if count != 1:
        sys.exit(f"TRMNL's page has changed: '{what}' found {count} times, expected once.\n  looked for: {old!r}")
    return text.replace(old, new)


def once_re(text, pattern, new, what):
    found = re.findall(pattern, text, flags=re.S)
    if len(found) != 1:
        sys.exit(f"TRMNL's page has changed: '{what}' found {len(found)} times, expected once.")
    return re.sub(pattern, lambda _m: new, text, flags=re.S)


def transform(html):
    jona = build_number()
    logo = base64.b64encode(LOGO.read_bytes()).decode("ascii")

    t = html
    t = once(t, "<title>TRMNL Wi-Fi Configuration</title>", "<title>JONA Board Wi-Fi Setup</title>", "title")

    # TRMNL's logo (an inline SVG) becomes JONA's (a small PNG, inverted in dark mode).
    t = once_re(
        t,
        r'<svg class="logo" viewBox="0 0 216 45"[^>]*aria-label="TRMNL">.*?</svg>',
        f'<img class="logo jona-logo" alt="JONA Inc" src="data:image/png;base64,{logo}">',
        "TRMNL logo",
    )

    # Advanced > Server: JONA's server is the default. The field stays, for recovery.
    t = once(t, "placeholder: 'https://trmnl.app',", f"placeholder: '{SERVER_URL}',", "server placeholder")
    t = once(
        t,
        "hint: 'Point your TRMNL at your own server (BYOS). Changing it pairs the device again.',",
        "hint: 'JONA\\'s board server. Change it only if JONA asks you to: a different server "
        "disconnects this board from JONA and pairs it again.',",
        "server hint",
    )
    t = once(t, "fallback: 'trmnl.app',", "fallback: 'JONA',", "server fallback")

    # Advanced > Hostname
    t = once(t, "placeholder: 'trmnl-living-room',", "placeholder: 'jona-board-office',", "hostname placeholder")
    t = once(t, "the default (trmnl-xxxx).'", "the default (JONA-Board- and the board ID).'", "hostname hint")

    # "your TRMNL" and "this TRMNL" in the page's messages become "your board" and "this board".
    for old, new in (("your TRMNL", "your board"), ("Your TRMNL", "Your board")):
        t = t.replace(old, new)
    t = once(t, "'Soft reset this TRMNL?'", "'Soft reset this board?'", "soft reset question")
    t = once(t, "'Soft reset this TRMNL'", "'Soft reset this board'", "soft reset button text")
    t = once_re(t, r"Soft reset this\s+TRMNL</button>", "Soft reset this board</button>", "soft reset button")

    # The greeting, by the owner's first name when JONA's server has sent it to the board.
    # It sits in the header, under the logo, so it shows on every view, the first network list included.
    t = once(
        t,
        "    </div>\n  </header>\n",
        "    </div>\n"
        '    <p class="jona-greet" id="jonaGreet">Let’s get your JONA board on Wi-Fi.</p>\n'
        "  </header>\n",
        "header end",
    )
    t = once(
        t,
        "    function loadSettings() {\n",
        "    // JONA: greet the owner by first name (GET /device-settings, kept on the board from JONA's server)\n"
        "    function jonaGreet(name) {\n"
        "      name = (name || '').trim();\n"
        "      $('jonaGreet').textContent = name\n"
        "        ? 'Hi ' + name + '. Let\\u2019s get your JONA board on Wi-Fi.'\n"
        "        : 'Let\\u2019s get your JONA board on Wi-Fi.';\n"
        "    }\n\n"
        "    function loadSettings() {\n",
        "loadSettings",
    )
    t = once(
        t,
        "        deviceSettings = settings || {};\n",
        "        deviceSettings = settings || {};\n        jonaGreet(deviceSettings.jona_name);\n",
        "device settings",
    )

    # The GPL source line, under the MAC addresses on the home view.
    m = re.search(r'<footer class="mac-footer" id="info-message" hidden>.*?</footer>\n', t, flags=re.S)
    if not m or t.count('<footer class="mac-footer" id="info-message" hidden>') != 1:
        sys.exit("TRMNL's page has changed: 'MAC footer' not found once.")
    credit = (
        f'      <p class="jona-credit">JONA board firmware {jona}, based on TRMNL firmware (GPL-3.0). '
        f"Source: {SOURCE_URL}</p>\n"
    )
    t = t[: m.end()] + credit + t[m.end() :]

    t = once(
        t,
        "  </style>",
        "    /* JONA's build */\n"
        "    .logo.jona-logo {\n      height: 32px;\n    }\n\n"
        "    @media (prefers-color-scheme: dark) {\n      .logo.jona-logo {\n        filter: invert(1);\n      }\n    }\n\n"
        "    .jona-greet {\n      font-size: 14.5px;\n      font-weight: 600;\n      text-align: center;\n      margin: 0;\n    }\n\n"
        "    .jona-credit {\n      font-size: 11.5px;\n      color: var(--ink-3);\n      margin: 18px 0 0;\n    }\n"
        "  </style>",
        "style end",
    )

    # Nothing of TRMNL's name may be left except the GPL line, which must credit it.
    rest = t.replace(credit, "")
    left = re.findall(r"(?i).{0,40}(?:trmnl|byos).{0,40}", rest)
    if left:
        sys.exit("TRMNL's name is still on JONA's page:\n  " + "\n  ".join(left))
    return t


def header(html):
    data = gzip.compress(html.encode("utf-8"), compresslevel=9, mtime=0)
    rows = []
    for i in range(0, len(data), 19):
        rows.append("    " + ", ".join(f"0x{b:02x}" for b in data[i : i + 19]) + ",")
    return (
        "// Generated by lib/wificaptive/portal/jona/build_jona_portal.py from TRMNL's portal/index.html.\n"
        "// Do not edit: change the script and run it again.\n"
        "#ifndef WifiCaptivePageJona_h\n#define WifiCaptivePageJona_h\n\n#include <pgmspace.h>\n\n"
        "const uint8_t JONA_INDEX_HTML[] PROGMEM = {\n" + "\n".join(rows) + "\n};\n"
        "const int JONA_INDEX_HTML_LEN = sizeof(JONA_INDEX_HTML);\n\n#endif\n"
    )


def committed_html():
    text = OUTPUT.read_text(encoding="utf-8")
    body = text.split("JONA_INDEX_HTML[] PROGMEM = {", 1)[1].split("};", 1)[0]
    data = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", body))
    return gzip.decompress(data).decode("utf-8")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--html")
    args = ap.parse_args()

    html = transform(SOURCE.read_text(encoding="utf-8"))
    if args.html:
        Path(args.html).write_text(html, encoding="utf-8")
    if args.check:
        if not OUTPUT.exists() or committed_html() != html:
            sys.exit(f"{OUTPUT.name} is out of date: run lib/wificaptive/portal/jona/build_jona_portal.py")
        print(f"{OUTPUT.name} is up to date ({len(html)} characters).")
        return
    OUTPUT.write_text(header(html), encoding="utf-8")
    print(f"Wrote {OUTPUT} ({len(html)} characters of HTML).")


if __name__ == "__main__":
    main()
