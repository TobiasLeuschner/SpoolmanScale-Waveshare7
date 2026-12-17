"""Compile the rule that ranks firmware tags and check the order the update
check relies on: betas, final releases and the fork's "-wN" builds
(services/version_compare.cpp). The release workflow ranks tags the same way;
the second half checks that both agree."""
import re
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).parents[1]
ORDER = [
    "v0.8.3",
    "v0.9.3-beta",
    "v0.9.3-beta.1",
    "v0.9.3-beta.2",
    "v0.9.3",
    "v0.9.3-w1",
    "v0.9.3-w2",
    "v0.9.3-w10",
    "v0.9.4-beta.1",
    "v0.9.4",
    "v0.9.4-w1",
    "v1.0.0",
]
EQUAL = [("v0.9.3", "0.9.3"), ("v0.9.3-w0", "v0.9.3"), ("v0.9.3-wx", "v0.9.3")]

source = "#include \"services/version_compare.h\"\n#include <cassert>\n\nint main() {\n"
for a, b in zip(ORDER, ORDER[1:]):
    source += f'  assert(parseVersion("{a}") < parseVersion("{b}"));\n'
for a, b in EQUAL:
    source += f'  assert(parseVersion("{a}") == parseVersion("{b}"));\n'
source += "  assert(parseVersion(nullptr) == 0);\n  return 0;\n}\n"

with tempfile.TemporaryDirectory() as tmp:
    cpp = Path(tmp) / "t.cpp"
    binary = Path(tmp) / "t"
    cpp.write_text(source)
    subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", str(root / "src"),
                    str(cpp), str(root / "src" / "services" / "version_compare.cpp"),
                    "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)

# The workflow's own copy of the ranking, taken from the YAML as it stands.
workflow = (root / ".github" / "workflows" / "build-all-boards.yml").read_text()
m = re.search(r"(          def rank\(v\):.*?\n)\n", workflow, re.S)
assert m, "rank() not found in build-all-boards.yml"
code = "\n".join(line[10:] for line in m.group(1).splitlines())
scope = {"re": re}
exec(code, scope)
rank = scope["rank"]
for a, b in zip(ORDER, ORDER[1:]):
    assert rank(a) < rank(b), f"workflow ranks {a} not below {b}"
print("version compare: ok")
