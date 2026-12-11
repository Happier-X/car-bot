"""从正式 SolidCraft 工程同步命令流、STEP 和校验清单。"""

from hashlib import file_digest
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory


folder = Path(__file__).resolve().parent
design = folder / "car-bot-整机结构.sc"
command_stream = design.with_suffix(".json")
step = design.with_suffix(".step")
manifest = folder / "SHA256SUMS"

with TemporaryDirectory(prefix=".solidcraft-export-", dir=folder) as staging:
    staged_commands = Path(staging) / command_stream.name
    staged_step = Path(staging) / step.name
    run(["solidcraft-cli", "script", design, "--out", staged_commands], check=True)
    run(["solidcraft-cli", "run", "--in", design, "--out", staged_step, "--quiet"], check=True)
    staged_commands.replace(command_stream)
    staged_step.replace(step)

hashes = {}
for path in (design, command_stream, step, Path(__file__), folder / "README.md"):
    with path.open("rb") as source:
        hashes[path.name] = file_digest(source, "sha256").hexdigest()

lines = manifest.read_text(encoding="utf-8").splitlines()
for index, line in enumerate(lines):
    _, _, name = line.partition(" *")
    if name in hashes:
        lines[index] = f"{hashes.pop(name)} *{name}"

lines.extend(f"{digest} *{name}" for name, digest in hashes.items())
manifest.write_text("\n".join(lines) + "\n", encoding="utf-8")
