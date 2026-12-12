from __future__ import annotations

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


class NavigationTests(unittest.TestCase):
    def test_upsert_preserves_links_and_adds_shared_icon(self) -> None:
        script = Path(__file__).parents[1] / "scripts" / "update_navi.py"
        with tempfile.TemporaryDirectory() as temp_dir:
            existing = Path(temp_dir) / "existing.json"
            output = Path(temp_dir) / "output.json"
            existing.write_text(
                '[{"title":"Docs","href":"https://example.test/"}]\n',
                encoding="utf-8",
            )
            subprocess.run(
                [sys.executable, str(script), str(existing), str(output), "http://dryer.test"],
                check=True,
            )
            entries = json.loads(output.read_text(encoding="utf-8"))

        self.assertEqual(entries[0]["title"], "Docs")
        dryer = entries[1]
        self.assertEqual(dryer["href"], "http://dryer.test/")
        self.assertEqual(dryer["target"], "_blank")
        self.assertIn("M12 2C6.5", dryer["icon"])


if __name__ == "__main__":
    unittest.main()
