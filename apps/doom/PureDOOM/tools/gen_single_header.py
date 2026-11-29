# This scripts generates single header doom.


import argparse
import glob
import re
import os
from pathlib import Path

from gen_languages import generate_language_data


parser = argparse.ArgumentParser()
parser.add_argument("--languages", default="english")
parser.add_argument("--output", type=Path, default=Path("../PureDOOM.h"))
args = parser.parse_args()
source = Path("../src/DOOM")
language_data = generate_language_data(source, source / "control_text.h", args.languages)


files = []
code_files = []
done_files = []
final:str = ""


class File:
    def __init__(self, filename) -> None:
        if Path(filename).name == "doom_language_data.h":
            self.content = language_data
        else:
            with open(filename, "r", encoding="utf-8") as file:
                self.content = file.read()
        
        # Find headers
        self.headers = re.findall(r'#include \"(\w+\.h)\"', self.content)

        # Comment out includes
        # Special handling is needed for DOOM.c. It includes system headers, and
        # we can't comment those out. For DOOM.c, only comment out quoted
        # includes. Otherwise, comment all of them.
        if os.path.basename(filename) == "DOOM.c":
            self.content = re.sub(r'#include[ \t]+\"', '//#include "', self.content)
        else:
            self.content = re.sub(r'#include', '//#include', self.content)

        # Remove copyrighted block of text at the top (We include copyright at the top of the PureDOOM.h)
        # This is done by finding the first non-empty line that doesn't start with `//`
        # Note the use of `:=`: https://docs.python.org/3/whatsnew/3.8.html#assignment-expressions
        if (match := re.search(r'(^|\n)(?!//|\n)', self.content)) is not None:
            # Get rid of everything up to and including the first match
            # This works because the match is for the character preceeding where
            # we should start - either `^` or the preceeding newline.
            self.content = self.content[match.end():]

        # Clean up some "logs" at the end of the file
        self.content = re.sub(r'\/\/-----------------------------------------------------------------------------\n\/\/\n\/\/ \$Log\:\$\n\/\/\n\/\/-----------------------------------------------------------------------------', '', self.content)

        self.name = os.path.basename(filename)

    def __repr__(self) -> str:
        return self.name + " -> " + str(self.headers)


# Collect headers
headers = glob.glob(r'../src/DOOM/*.h')
headers.sort()
for header in headers:
    if Path(header).name in {"DOOM.h", "d_french.h"} or Path(header).name.startswith("l_"):
        continue
    files.append(File(header))

# Collect code files
codes = glob.glob(r'../src/DOOM/*.c')
codes.sort() # To make it predictable
for code in codes:
    code_files.append(File(code))

# Start with DOOM.h
with open("../src/DOOM/DOOM.h", "r", encoding="utf-8") as header:
    final += header.read()
print("Concat: DOOM.h")
done_files.append("DOOM.h")

# Concat files as long as there are to concat
while len(files) > 0:
    # Find the first file where it's dependencies have been done
    found = False
    for file in files:
        has_dependencies = False
        for header in file.headers:
            if header not in done_files:
                has_dependencies = True
                break
        if has_dependencies:
            continue # Pick a different file
        found = True
        print("Concat: " + file.name)
        final += file.content
        done_files.append(file.name)
        files.remove(file)
        break
    if not found:
        print("Cycling includes: " + str(files))
        exit(1)

final += "\n#if defined(DOOM_IMPLEMENTATION)\n"

# Append all code files after
for file in code_files:
    print("Concat: " + file.name)
    final += file.content

final += "\n#endif // DOOM_IMPLEMENTATION\n"

# Output single header
args.output.parent.mkdir(parents=True, exist_ok=True)
with args.output.open("w", encoding="utf-8") as file:
    file.write(final)
