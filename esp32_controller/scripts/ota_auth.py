from pathlib import Path
import os
import re

Import("env")

if env.subst("$PIOENV") == "ota":
    secret_path = Path(env.subst("$PROJECT_DIR")) / "include" / "local_secrets.h"
    source = secret_path.read_text(encoding="utf-8")
    match = re.search(
        r'^\s*#define\s+SUNLU_INITIAL_OTA_PASSWORD\s+"([^"]+)"',
        source,
        re.MULTILINE,
    )
    if not match:
        raise RuntimeError(
            "SUNLU_INITIAL_OTA_PASSWORD is missing from include/local_secrets.h"
        )

    flags = [flag for flag in env.get("UPLOADERFLAGS", []) if flag != "--debug"]
    flags.append(f"--auth={match.group(1)}")
    host_ip = os.environ.get("SUNLU_OTA_HOST_IP", "").strip()
    if host_ip:
        flags.append(f"--host_ip={host_ip}")
    env.Replace(UPLOADERFLAGS=flags)

    if host_ip:
        framework_dir = env.PioPlatform().get_package_dir(
            "framework-arduinoespressif32"
        )
        if not framework_dir:
            raise RuntimeError("Arduino-ESP32 framework package directory not found")
        original_uploader = Path(framework_dir) / "tools" / "espota.py"
        wrapper = Path(env.subst("$PROJECT_DIR")) / "scripts" / "espota_bound.py"
        env.Replace(
            UPLOADCMD=(
                f'"$PYTHONEXE" "{wrapper}" "{original_uploader}" '
                "$UPLOADERFLAGS -f $SOURCE"
            )
        )
        print(f"Loaded OTA authentication; binding upload traffic to {host_ip}.")
    else:
        print("Loaded private OTA authentication.")
