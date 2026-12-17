"""Compile the rule that turns a vendor's materials into the rows of the link
flow's material lists and check it: full names or prefix groups, counted
without case, never cut through a character (services/material_rows.cpp)."""
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).parents[1]
source = r"""
#include "services/material_rows.h"
#include <cassert>
#include <cstring>

int main() {
  MaterialRows r;
  // Full names: PET and PETG stay apart, case does not count.
  materialRowsBegin(&r, 20);
  const char* mats[] = { "PETG", "PLA", "petg", "PET", "PETG", "", nullptr };
  for (const char* m : mats) materialRowsAdd(&r, m, 0);
  assert(r.n == 3 && !r.overflow);
  assert(strcmp(r.name[0], "PETG") == 0 && r.count[0] == 3);
  assert(strcmp(r.name[1], "PLA") == 0 && r.count[1] == 1);
  assert(strcmp(r.name[2], "PET") == 0 && r.count[2] == 1);

  // Groups of three: PETG, PET-CF and PET share a row.
  materialRowsBegin(&r, 20);
  const char* grouped[] = { "PETG", "PET-CF", "PLA Matte", "PET", "PLA" };
  for (const char* m : grouped) materialRowsAdd(&r, m, 3);
  assert(r.n == 2);
  assert(strcmp(r.name[0], "PET") == 0 && r.count[0] == 3);
  assert(strcmp(r.name[1], "PLA") == 0 && r.count[1] == 2);

  // A cut never leaves half a character: "Ö" is two bytes.
  materialRowsBegin(&r, 20);
  materialRowsAdd(&r, "PÖL", 2);
  assert(strcmp(r.name[0], "P") == 0);

  // Full rows: the next new material is left out and said so, a known one
  // is still counted.
  materialRowsBegin(&r, 2);
  materialRowsAdd(&r, "PLA", 0);
  materialRowsAdd(&r, "ABS", 0);
  materialRowsAdd(&r, "ASA", 0);
  materialRowsAdd(&r, "PLA", 0);
  assert(r.n == 2 && r.overflow && r.count[0] == 2);

  // The room is never more than the array.
  materialRowsBegin(&r, 999);
  assert(r.cap == MATERIAL_ROWS_MAX);
  return 0;
}
"""

with tempfile.TemporaryDirectory() as tmp:
    cpp = Path(tmp) / "t.cpp"
    binary = Path(tmp) / "t"
    cpp.write_text(source)
    subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", str(root / "src"),
                    str(cpp), str(root / "src" / "services" / "material_rows.cpp"),
                    str(root / "src" / "services" / "text_util.cpp"), "-o", str(binary)],
                   check=True)
    subprocess.run([str(binary)], check=True)
print("material rows: ok")
