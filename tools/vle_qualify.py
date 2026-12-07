"""Record object-only e200z6 VLE probes using an explicitly selected toolchain."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
PORTABLE = ("firmware", "etpu", "pressure", "trigger", "engine_math", "torque")


def verify_object(elf, disassembly):
    for pattern in (r"Class:\s+ELF32\b", r"Data:.*big endian",
                    r"Type:\s+REL\b", r"Machine:\s+PowerPC\b"):
        if not re.search(pattern, elf):
            raise ValueError(f"unexpected ELF header, missing {pattern}")
    sections = {}
    section_row = re.compile(
        r"^\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+([0-9a-fA-F]+)\s+"
        r"[0-9a-fA-F]+\s+([0-9a-fA-F]+)\s+[0-9a-fA-F]+\s+([A-Za-z]+)\s+"
        r"\d+\s+\d+\s+\d+\s*$", re.MULTILINE
    )
    for name, address, size, flags in section_row.findall(elf):
        if "X" in flags and int(size, 16):
            if "v" not in flags:
                raise ValueError(f"missing VLE attribute on executable section {name}")
            if name in sections:
                raise ValueError(f"duplicate executable section {name}")
            sections[name] = (int(address, 16), int(size, 16))
    if not sections:
        raise ValueError("no nonempty executable ELF sections")

    seen = {}
    current = None
    vle_mnemonic = False
    instruction = re.compile(
        r"^\s*([0-9a-fA-F]+):[ \t]+([0-9a-fA-F ]+)\t+ *"
        r"([a-zA-Z_.][a-zA-Z0-9_.]*)(?:\s|$)"
    )
    for line in disassembly.splitlines():
        heading = re.fullmatch(r"Disassembly of section (.+):", line)
        if heading:
            current = heading[1]
            if current in seen:
                raise ValueError(f"duplicate disassembly for {current}")
            seen[current] = 0
            continue
        if current not in sections or not re.match(r"^\s*[0-9a-fA-F]+:", line):
            continue
        if re.match(r"^\s*[0-9a-fA-F]+:\s+R_PPC", line):
            continue
        decoded = instruction.match(line)
        if not decoded or decoded[3].startswith(".") or decoded[3].lower() in {"unknown", "invalid"}:
            raise ValueError(f"undecoded instruction in {current}: {line.strip()}")
        address, encoded, mnemonic = decoded.groups()
        hex_digits = len("".join(encoded.split()))
        width = hex_digits // 2
        base, size = sections[current]
        if hex_digits not in (4, 8) or int(address, 16) != base + seen[current]:
            raise ValueError(f"incomplete or invalid instruction coverage in {current}")
        seen[current] += width
        if seen[current] > size:
            raise ValueError(f"disassembly exceeds section size in {current}")
        vle_mnemonic |= mnemonic.startswith(("se_", "e_"))
    for name, (_, size) in sections.items():
        if seen.get(name) != size:
            raise ValueError(f"incomplete disassembly for {name}")
    if not vle_mnemonic:
        raise ValueError("no VLE mnemonics decoded")


def validate_abi(flags):
    allowed = {"-mabi=eabi", "-msoft-float", "-mhard-float", "-mspe", "-mno-spe",
               "-mfloat-gprs=single", "-mfloat-gprs=double", "-mfloat-gprs=no"}
    options = set(flags)
    if not options <= allowed or "-mabi=eabi" not in options or len(options) != len(flags):
        raise ValueError("specify embedded EABI and unique supported probe flags")
    soft = {"-msoft-float"} <= options <= {
        "-mabi=eabi", "-msoft-float", "-mno-spe", "-mfloat-gprs=no"
    }
    spe = (
        {"-mhard-float", "-mspe"} <= options and
        not options & {"-msoft-float", "-mno-spe", "-mfloat-gprs=no"} and
        len(options & {"-mfloat-gprs=single", "-mfloat-gprs=double"}) == 1
    )
    if not (soft or spe):
        raise ValueError("select coherent soft-float or explicit SPE hard-float flags")


def qualify(tool_dir, prefix, abi_flags, output):
    output.mkdir(parents=True, exist_ok=True)
    manifest = {"status": "incomplete", "commands": [], "sources": {}, "tools": {}, "objects": {}}
    manifest_path = output / "manifest.json"

    def run(executable, *args):
        command = [str(executable), *map(str, args)]
        result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, check=False)
        manifest["commands"].append(dict(argv=command, status=result.returncode,
                                         stdout=result.stdout, stderr=result.stderr))
        if result.returncode:
            raise ValueError(f"{executable.name} failed with exit {result.returncode}")
        return result.stdout

    try:
        validate_abi(abi_flags)
        executables = {}
        for name in ("gcc", "as", "ld", "readelf", "objdump"):
            binary = tool_dir / (prefix + name)
            if not binary.is_file() and binary.with_suffix(".exe").is_file():
                binary = binary.with_suffix(".exe")
            if not binary.is_file():
                raise ValueError(f"missing tool: {binary}")
            executables[name] = binary
            manifest["tools"][name] = {
                "path": str(binary.resolve()), "sha256": hashlib.sha256(binary.read_bytes()).hexdigest(),
                "version": run(binary, "--version"),
            }
        compiler = executables["gcc"]
        flags = ("-mcpu=e200z6", "-mvle", "-mbig-endian", "-ffreestanding",
                 "-fno-builtin", "-std=c11", "-O2", *abi_flags)
        manifest["multilib"] = run(compiler, *flags, "-print-multi-directory").strip()
        manifest["runtime"] = run(compiler, *flags, "-print-libgcc-file-name").strip()
        assembler = Path(run(compiler, *flags, "-print-prog-name=as").strip())
        if not assembler.is_absolute():
            assembler = ROOT / assembler
        if not assembler.is_file() or not assembler.samefile(executables["as"]):
            raise ValueError("compiler did not resolve the explicitly selected assembler")
        manifest["compiler_assembler"] = str(assembler.resolve())
        sources = [ROOT / "tools/vle/probe.c"]
        sources.extend(path for name in PORTABLE if (path := ROOT / f"src/{name}.c").is_file())
        for source in [*sources, *sorted((ROOT / "include/open8gmc").glob("*.h"))]:
            relative = str(source.relative_to(ROOT))
            manifest["sources"][relative] = hashlib.sha256(source.read_bytes()).hexdigest()
        for source in sources:
            obj = output / (source.stem + ".o")
            run(compiler, *flags, "-I", ROOT / "include", "-c", source, "-o", obj)
            elf = run(executables["readelf"], "-hSWrs", obj)
            manifest["objects"][obj.name] = hashlib.sha256(obj.read_bytes()).hexdigest()
            disassembly = run(executables["objdump"], "-drz", "-Mvle", obj)
            verify_object(elf, disassembly)
        manifest["status"] = "object checks passed; ABI and runtime review required"
    except (OSError, ValueError) as error:
        manifest["error"] = str(error)
        raise
    finally:
        manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tool-dir", type=Path, required=True)
    parser.add_argument("--prefix", default="powerpc-eabivle-")
    parser.add_argument("--abi-flag", action="append", required=True,
                        help="documented flag for the selected embedded ABI and float policy")
    parser.add_argument("--output", type=Path, default=ROOT / "build/vle-probes")
    args = parser.parse_args()
    try:
        qualify(args.tool_dir.resolve(), args.prefix, args.abi_flag, args.output.resolve())
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(f"Object checks passed. Inspect ABI and runtime evidence in {args.output / 'manifest.json'}.")


if __name__ == "__main__":
    main()
