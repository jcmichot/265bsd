"""Generate literal K&R snippets for the native postprocessor."""

import json
from pathlib import Path

with open("widecode.h", "w") as f:
    for n in ("wideout", "widefmt", "widein"):
        f.write(
            "static const char "
            + n
            + "[]=\n"
            + "\n".join(map(json.dumps, Path(n + ".c").read_text().splitlines(True)))
            + ";\n"
        )
