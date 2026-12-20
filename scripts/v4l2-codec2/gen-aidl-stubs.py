#!/usr/bin/env python3
"""Generate minimal modern-style C++ headers for stable AIDL types.

The aidl compiler shipped in the Android SDK build-tools still emits the
legacy namespace (android::hardware::...) and Parcelable classes, while the
platform headers in libui expect the current layout: namespace
aidl::android::hardware::... and plain aggregate structs/enums.

This generator parses the .aidl definitions and writes headers with the
platform namespaces. Only enums and parcelables made of primitives or other
generated types are emitted; everything else is skipped (the build does not
use it).

Usage: gen-aidl-stubs.py <aidl-package-root> <out-dir>
  <aidl-package-root> is the directory that contains the package path,
  e.g. aosp/interfaces/graphics/common/aidl (contains android/hardware/...).
"""
import os
import re
import sys

PRIM = {
    "boolean": "bool",
    "byte": "int8_t",
    "char": "char16_t",
    "int": "int32_t",
    "long": "int64_t",
    "float": "float",
    "double": "double",
    "String": "std::string",
    "void": "void",
}
BACKING = {"byte": "int8_t", "int": "int32_t", "long": "int64_t"}


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def parse(path):
    text = strip_comments(open(path, encoding="utf-8", errors="ignore").read())
    pkg = re.search(r"\bpackage\s+([\w.]+)\s*;", text)
    if not pkg:
        return None
    decl = {"package": pkg.group(1), "kind": None, "name": None,
            "backing": None, "fields": [], "values": []}
    m = re.search(r"\benum\s+(\w+)\s*\{([^}]*)\}", text, re.S)
    if m:
        decl["kind"], decl["name"], body = "enum", m.group(1), m.group(2)
        b = re.search(r"@Backing\(type=\"(\w+)\"\)", text)
        decl["backing"] = BACKING.get(b.group(1), "int32_t") if b else "int32_t"
        for entry in body.split(","):
            entry = entry.strip()
            if not entry:
                continue
            em = re.match(r"(\w+)\s*(?:=\s*(.+))?$", entry, re.S)
            if em:
                decl["values"].append((em.group(1), (em.group(2) or "").strip()))
        return decl
    m = re.search(r"\b(parcelable|union)\s+(\w+)\s*\{([^}]*)\}", text, re.S)
    if m and m.group(1) == "parcelable":
        decl["kind"], decl["name"] = "parcelable", m.group(2)
        for raw in m.group(3).split(";"):
            raw = raw.strip()
            if not raw:
                continue
            raw = re.sub(r"@\w+(\([^)]*\))?", "", raw).strip()
            raw = re.sub(r"=\s*[^;]+$", "", raw).strip()
            fm = re.match(r"([\w.]+(?:\[\])?)\s+(\w+)$", raw, re.S)
            if fm:
                decl["fields"].append((fm.group(1), fm.group(2)))
            else:
                decl["fields"].append((None, None))
        return decl
    return None


def map_type(t, known):
    is_array = t.endswith("[]")
    if is_array:
        t = t[:-2]
    if t in PRIM:
        c = PRIM[t]
    elif t in known:
        c = t
    else:
        return None
    return f"std::vector<{c}>" if is_array else c


def default_value(ctype):
    if ctype in ("int8_t", "int32_t", "int64_t"):
        return " = 0"
    if ctype == "float":
        return " = 0.0f"
    if ctype == "double":
        return " = 0.0"
    if ctype == "bool":
        return " = false"
    return " = {}"


def main():
    root, out = sys.argv[1], sys.argv[2]
    decls = {}
    for base, _, files in os.walk(root):
        for f in files:
            if not f.endswith(".aidl"):
                continue
            d = parse(os.path.join(base, f))
            if d and d["kind"]:
                decls[d["name"]] = d

    # Iteratively keep only types whose references are all satisfiable.
    changed = True
    while changed:
        changed = False
        for name, d in list(decls.items()):
            if d["kind"] != "parcelable":
                continue
            ok = all(ft and map_type(ft, decls) for ft, _ in d["fields"])
            if not ok:
                del decls[name]
                changed = True

    pkg = next(iter(decls.values()))["package"] if decls else ""
    ns_parts = pkg.split(".") if pkg else ["android"]
    written = 0
    for name, d in sorted(decls.items()):
        rel = os.path.join(*d["package"].split("."), name + ".h")
        path = os.path.join(out, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        deps = set()
        for ftype, _ in d["fields"]:
            if not ftype:
                continue
            dep = ftype[:-2] if ftype.endswith("[]") else ftype
            if dep in decls and dep != name:
                deps.add(dep)
        lines = ["#pragma once", "", "#include <cstdint>", "#include <string>",
                 "#include <vector>"]
        for dep in sorted(deps):
            lines.append(f"#include <aidl/{d['package'].replace('.', '/')}/{dep}.h>")
        lines.append("")
        lines.append("namespace aidl::" + "::".join(ns_parts) + " {")
        lines.append("")
        if d["kind"] == "enum":
            lines.append(f"enum class {name} : {d['backing']} {{")
            for vname, expr in d["values"]:
                lines.append(f"  {vname} = {expr}," if expr else f"  {vname},")
            lines.append("};")
        else:
            lines.append(f"struct {name} final {{")
            for ftype, fname in d["fields"]:
                ctype = map_type(ftype, decls)
                lines.append(f"  {ctype} {fname}{default_value(ctype)};")
            lines.append("};")
        lines.append("")
        lines.append("}  // namespace aidl::" + "::".join(ns_parts))
        with open(path, "w", encoding="utf-8", newline="\n") as fh:
            fh.write("\n".join(lines) + "\n")
        written += 1
    print(f"generated {written} AIDL stub headers in {out}")


if __name__ == "__main__":
    main()
