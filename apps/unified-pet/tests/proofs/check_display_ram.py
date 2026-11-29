"""Compare Lean's admission decisions with the compiled preflight condition."""
import re
import subprocess
import sys
from pathlib import Path

table, work = map(Path, sys.argv[1:])
source = Path("main/tailnet_spike.c").read_text()
guard, = re.findall(r"if\(([^{};]+)\)\{ram_passed=true;break;\}", source)
program = work / "ram.c"
program.write_text("""
#include <stdio.h>
int main(void) {
    unsigned current_internal, current_largest_internal, current_psram;
    while (scanf("%u %u %u", &current_internal, &current_largest_internal, &current_psram) == 3)
        printf("%u %u %u %d\\n", current_internal, current_largest_internal, current_psram,
""" + guard + """);
    return 0;
}
""")
exe = work / "ram"
subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", str(program), "-o", str(exe)], check=True)
rows = table.read_text().splitlines()
inputs = "".join(row.rsplit(" ", 1)[0] + "\n" for row in rows)
actual = subprocess.check_output([str(exe)], input=inputs, text=True).splitlines()
if len(rows) != 36 or actual != rows:
    sys.exit("Display RAM model disagrees with the production preflight")
print("Display scratch budget proved; 36 RAM admission decisions agree with production C.")
