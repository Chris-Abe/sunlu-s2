#!/usr/bin/env python3
"""Add or update the SUNLU S2 link without disturbing other Mainsail links."""

from __future__ import annotations

import json
import sys
from pathlib import Path

SUNLU_ICON_PATH = (
    "M12 2C6.5 2 2 6.5 2 12h3c0-3.9 3.1-7 7-7s7 3.1 7 7h3"
    "C22 6.5 17.5 2 12 2M2 13h3c0 3.9 3.1 7 7 7s7-3.1 7-7h3"
    "c0 5.5-4.5 10-10 10S2 18.5 2 13m7 0h6v3H9v-3Z"
)


def main() -> None:
    if len(sys.argv) != 4:
        raise SystemExit("usage: update_navi.py EXISTING OUTPUT WEBUI_URL")

    existing = Path(sys.argv[1])
    output = Path(sys.argv[2])
    webui_url = sys.argv[3].rstrip("/") + "/"

    entries = []
    if existing.is_file():
        entries = json.loads(existing.read_text(encoding="utf-8"))
        if not isinstance(entries, list):
            raise ValueError("Mainsail navi.json must contain a JSON array")

    entries = [
        item
        for item in entries
        if not isinstance(item, dict) or item.get("title") != "SUNLU S2"
    ]
    entries.append(
        {
            "title": "SUNLU S2",
            "icon": SUNLU_ICON_PATH,
            "href": webui_url,
            "target": "_blank",
            "position": 8,
        }
    )
    output.write_text(json.dumps(entries, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
