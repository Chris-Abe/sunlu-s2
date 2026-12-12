"""Keep local checkout and toolchain paths out of __FILE__ in release builds."""
from pathlib import Path

Import("env")

for path, label in ((env.subst("$PROJECT_DIR"), "controller"),
                    (str(Path.home()), "home")):
    env.Append(CCFLAGS=["-fmacro-prefix-map=" + path + "=" + label])
