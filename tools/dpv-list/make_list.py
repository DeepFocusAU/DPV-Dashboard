"""Writes lib/DpvApp/DpvList.h, the handset's DPV default list, from docs/DPV-Defaults-Master.xlsx.

PlatformIO runs it before each handset build. By hand: python tools/dpv-list/make_list.py
Needs nothing but Python. Stops the build if a row can't be used, and says which.
"""
import re
import sys
import zipfile
import xml.etree.ElementTree as ET
from pathlib import Path

SHEET, HEADER_ROW, FIRST_ROW = "DPV Defaults", 4, 6
MAIN = "{http://schemas.openxmlformats.org/spreadsheetml/2006/main}"
LINK = "{http://schemas.openxmlformats.org/officeDocument/2006/relationships}id"
# Column heading: (field, multiplier, limit). The limits are what the handset can edit.
NUMBERS = {
    "Battery capacity Wh": ("capacity", 1, 4000),
    "Motor max power W": ("max watts single", 1, 4000),
    "Max power doubles W": ("max watts doubles", 1, 4000),
    "Cruise power single W": ("cruise watts single", 1, 4000),
    "Cruise power doubles W": ("cruise watts doubles", 1, 4000),
    "Cruise Wh/100 m single": ("use single", 10, 1000),
    "Cruise Wh/100 m doubles": ("use doubles", 10, 1000),
    "Max Wh/100 m single": ("max use single", 10, 1000),
    "Max Wh/100 m doubles": ("max use doubles", 10, 1000),
}
BATTERIES = {"Lithium": ("BatteryLithium", range(6, 25)), "NiMH": ("BatteryNimh", (20, 22, 34)),
             "Lead acid": ("BatteryLeadAcid", (6, 12))}
LONGEST_NAME = 20


def read_sheet(path):
    """{row: {column letters: value}}, with the results Excel saved for formulas."""
    with zipfile.ZipFile(path) as z:
        strings = []
        if "xl/sharedStrings.xml" in z.namelist():
            for item in ET.fromstring(z.read("xl/sharedStrings.xml")).iter(MAIN + "si"):
                strings.append("".join(t.text or "" for t in item.iter(MAIN + "t")))
        links = {r.get("Id"): r.get("Target") for r in ET.fromstring(z.read("xl/_rels/workbook.xml.rels"))}
        sheets = {s.get("name"): links[s.get(LINK)] for s in ET.fromstring(z.read("xl/workbook.xml")).iter(MAIN + "sheet")}
        if SHEET not in sheets:
            raise ValueError(f'there is no "{SHEET}" sheet')
        target = sheets[SHEET]
        root = ET.fromstring(z.read(target.lstrip("/") if target.startswith("/") else "xl/" + target))
    rows = {}
    for cell in root.iter(MAIN + "c"):
        column, row = re.match(r"([A-Z]+)(\d+)", cell.get("r")).groups()
        value, kind = cell.find(MAIN + "v"), cell.get("t")
        if kind == "inlineStr":
            value = "".join(t.text or "" for t in cell.iter(MAIN + "t"))
        elif value is None:
            if cell.find(MAIN + "f") is not None:
                value = "no saved result: open the file in Excel and save it"
            else:
                continue
        elif kind == "s":
            value = strings[int(value.text)]
        elif kind in ("str", "e"):
            value = value.text or ""
        else:
            value = float(value.text)
        rows.setdefault(int(row), {})[column] = value
    return rows


def read_list(path):
    rows = read_sheet(path)
    columns = {str(v).strip(): c for c, v in rows.get(HEADER_ROW, {}).items()}
    for heading in ["ID", "Manufacturer", "Handset name", "Battery chemistry", "Cells in series", *NUMBERS]:
        if heading not in columns:
            raise ValueError(f'row {HEADER_ROW} has no "{heading}" column')
    dpvs, ids, names = [], set(), set()
    for number in sorted(n for n in rows if n >= FIRST_ROW):
        get = lambda heading: rows[number].get(columns[heading], "")
        name = str(get("Handset name")).strip()
        if not name:
            if get("ID") != "" or get("Battery capacity Wh") != "":
                raise ValueError(f"row {number} has no handset name")
            continue

        def need(ok, what):
            if not ok:
                raise ValueError(f"row {number} ({name}): {what}")

        dpv = {"name": name, "maker": str(get("Manufacturer")).strip()}
        for text in (dpv["name"], dpv["maker"]):
            need(0 < len(text) <= LONGEST_NAME and re.fullmatch(r'[ !#-\[\]-~]+', text),
                 f'"{text}" must be 1 to {LONGEST_NAME} plain characters')
        dpv["id"] = get("ID")
        need(isinstance(dpv["id"], float) and dpv["id"] in range(1, 256), "the ID must be a whole number from 1 to 255")
        dpv["id"] = int(dpv["id"])
        need(dpv["id"] not in ids, f"ID {dpv['id']} is used twice")
        need(name not in names, "the handset name is used twice")
        ids.add(dpv["id"])
        names.add(name)
        chemistry = str(get("Battery chemistry")).strip()
        need(chemistry in BATTERIES, "chemistry must be " + ", ".join(BATTERIES))
        dpv["battery"], allowed = BATTERIES[chemistry]
        dpv["cells"] = get("Cells in series")
        need(dpv["cells"] in allowed, f"the handset can't set {dpv['cells']} cells of {chemistry}")
        dpv["cells"] = int(dpv["cells"])
        for heading, (field, multiplier, limit) in NUMBERS.items():
            value = get(heading)
            need(isinstance(value, float), f"{heading} is {value!r}, not a number")
            dpv[field] = int(value * multiplier + 0.5)
            need(0 < dpv[field] < limit, f"{heading} is {value:g}, outside what the handset can hold")
        dpvs.append(dpv)
    if not dpvs:
        raise ValueError("the list is empty")
    return dpvs


def header(dpvs):
    lines = [
        "// Made from docs/DPV-Defaults-Master.xlsx by tools/dpv-list/make_list.py. Change that file, not this one.",
        "#ifndef DpvList_h", "#define DpvList_h", "", '#include "DpvDefaults.h"', "",
        "static const DpvDefault DPV_LIST[] = {",
        "    // id, maker, name, battery, cells, Wh, {single, doubles} of: cruise W, max W, and tenths of Wh/100 m at cruise and at max",
    ]
    for d in dpvs:
        pair = lambda field: f"{{{d[field + ' single']}, {d[field + ' doubles']}}}"
        lines.append(f'    {{{d["id"]}, "{d["maker"]}", "{d["name"]}", {d["battery"]}, {d["cells"]}, {d["capacity"]}, '
                     f'{pair("cruise watts")}, {pair("max watts")}, {pair("use")}, {pair("max use")}}},')
    lines += ["};", "static const int DPV_LIST_COUNT = sizeof(DPV_LIST) / sizeof(DPV_LIST[0]);", "", "#endif", ""]
    return "\n".join(lines)


def make(root):
    source, target = root / "docs/DPV-Defaults-Master.xlsx", root / "lib/DpvApp/DpvList.h"
    try:
        dpvs = read_list(source)
    except (OSError, KeyError, ValueError, zipfile.BadZipFile, ET.ParseError) as error:
        sys.exit(f"{source.name}: {error}")
    text = header(dpvs)
    if not target.exists() or target.read_text(encoding="ascii") != text:  # Unchanged, it need not be compiled again
        with open(target, "w", encoding="ascii", newline="\n") as f:
            f.write(text)
    print(f"DPV default list: {len(dpvs)} DPVs from {source.name}")


if __name__ == "__main__":
    make(Path(__file__).resolve().parents[2])
else:  # Run by PlatformIO
    Import("env")  # noqa: F821
    make(Path(env["PROJECT_DIR"]))  # noqa: F821
