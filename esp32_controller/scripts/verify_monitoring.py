#!/usr/bin/env python3
"""Validate the importable Grafana dashboard against firmware metric names."""

from __future__ import annotations

import json
import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
DASHBOARD = ROOT.parent / "grafana.json"


dashboard = json.loads(DASHBOARD.read_text())
panels = dashboard["panels"]
assert panels and len({panel["id"] for panel in panels}) == len(panels)
assert dashboard["uid"] == "sunlu-s2-dryer"
assert any(item["name"] == "DS_PROMETHEUS" for item in dashboard["__inputs"])

queries = [
    target["expr"]
    for panel in panels
    for target in panel.get("targets", [])
    if target.get("expr")
]
referenced = {
    metric
    for query in queries
    for metric in re.findall(r"\b(sunlu_s2_[a-z0-9_]+)\b", query)
}
firmware = (ROOT / "src" / "main.cpp").read_text() + (ROOT / "src" / "black_box.cpp").read_text()
missing = sorted(metric for metric in referenced if metric not in firmware)
assert not missing, f"Grafana queries unknown firmware metrics: {missing}"

assert "/metrics" in firmware
assert "/api/black-box" in firmware
assert len(referenced) >= 20
print(f"Monitoring assets passed: {len(panels)} panels, {len(referenced)} firmware metrics")
