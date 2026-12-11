#!/usr/bin/env python3

import os
import re
import sys

header = """\
/**************************************************************************/
/*  $filename                                                             */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/
"""

# This fork: files new to it say they're part of it, with its contributors' line above Godot's. Godot's own files keep
# Godot's header as it is. A file whose header names Godot Engine keeps it; any other file (one with the fork's header,
# or none yet) gets the fork's. The fork's name and website are version.py's, so a rename (tools/branding) carries
# through; tools/branding/update-headers.ps1 writes the same lines into files that have them already.
FORK_SINCE = 2026  # The year the fork began: its contributors' copyright runs from it.


def _fork_brand():
    version_py = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "version.py")
    values = {}
    with open(version_py, "r", encoding="utf-8") as file:
        for line in file:
            match = re.match(r'^(name|website) = "(.*)"$', line.strip())
            if match:
                values[match.group(1)] = match.group(2)
    return values["name"], values["website"]


def _centred(text):
    if len(text) > 72:
        raise ValueError(f"Too long for a header line: {text}")
    left = (72 - len(text)) // 2
    return "/*" + " " * left + text + " " * (72 - left - len(text)) + "*/\n"


def _padded(text):
    if len(text) > 71:
        raise ValueError(f"Too long for a header line: {text}")
    return "/* " + text.ljust(71) + "*/\n"


fork_name, fork_website = _fork_brand()
fork_lines = []
for line in header.splitlines(keepends=True):
    if "GODOT ENGINE" in line:
        line = _centred(fork_name.upper())
    elif "https://godotengine.org" in line:
        line = _centred(fork_website)
    elif "Godot Engine contributors" in line:
        fork_lines.append(_padded(f"Copyright (c) {FORK_SINCE}-present {fork_name} contributors."))
    fork_lines.append(line)
fork_header = "".join(fork_lines)
if fork_header.count("\n") != header.count("\n") + 1 or "GODOT ENGINE" in fork_header:
    raise ValueError("The fork's header couldn't be made from Godot's: has Godot's header changed?")

if len(sys.argv) < 2:
    print("Invalid usage of copyright_headers.py, it should be called with a path to one or multiple files.")
    sys.exit(1)

for f in sys.argv[1:]:
    fname = f

    # This fork: Godot's header for Godot's files, the fork's for its own.
    with open(fname.strip(), "r", encoding="utf-8") as fileread:
        top = "".join(fileread.readline() for _ in range(8))
    template = header if "GODOT ENGINE" in top else fork_header

    # Handle replacing $filename with actual filename and keep alignment
    fsingle = os.path.basename(fname.strip())
    rep_fl = "$filename"
    rep_fi = fsingle
    len_fl = len(rep_fl)
    len_fi = len(rep_fi)
    # Pad with spaces to keep alignment
    if len_fi < len_fl:
        for x in range(len_fl - len_fi):
            rep_fi += " "
    elif len_fl < len_fi:
        for x in range(len_fi - len_fl):
            rep_fl += " "
    if template.find(rep_fl) != -1:
        text = template.replace(rep_fl, rep_fi)
    else:
        text = template.replace("$filename", fsingle)
    text += "\n"

    # We now have the proper header, so we want to ignore the one in the original file
    # and potentially empty lines and badly formatted lines, while keeping comments that
    # come after the header, and then keep everything non-header unchanged.
    # To do so, we skip empty lines that may be at the top in a first pass.
    # In a second pass, we skip all consecutive comment lines starting with "/*",
    # then we can append the rest (step 2).

    with open(fname.strip(), "r", encoding="utf-8") as fileread:
        line = fileread.readline()
        header_done = False

        while line.strip() == "" and line != "":  # Skip empty lines at the top
            line = fileread.readline()

        if line.find("/**********") == -1:  # Godot header starts this way
            # Maybe starting with a non-Godot comment, abort header magic
            header_done = True

        while not header_done:  # Handle header now
            if line.find("/*") != 0:  # No more starting with a comment
                header_done = True
                if line.strip() != "":
                    text += line
            line = fileread.readline()

        while line != "":  # Dump everything until EOF
            text += line
            line = fileread.readline()

    # Write
    with open(fname.strip(), "w", encoding="utf-8", newline="\n") as filewrite:
        filewrite.write(text)
