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
    if not re.search(r"\s\.text(?:\.\S+)?\s+PROGBITS[^\n]*\b[A-Z]*AX[A-Z]*v[A-Za-z]*\b", elf):
        raise ValueError("missing VLE attribute on an executable ELF section")
    if not re.search(r"\b(?:se_|e_)[a-z][a-z0-9.]*\b", disassembly):
        raise ValueError("no VLE mnemonics decoded")


def qualify(tool_dir, prefix, abi_flags, output):
    output.mkdir(parents=True, exist_ok=True)
    manifest = {"status": "incomplete", "commands": [], "sources": {}, "tools": {}}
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
        executables = {}
        for name in ("gcc", "as", "ld", "readelf", "objdump"):
            binary = tool_dir / (prefix + name)
            if not binary.is_file() and binary.with_suffix(".exe").is_file():
                binary = binary.with_suffix(".exe")
            if not binary.is_file():
                raise ValueError(f"missing tool: {binary}")
            executables[name] = binary
            manifest["tools"][name] = run(binary, "--version")
        compiler = executables["gcc"]
        flags = ("-mcpu=e200z6", "-mvle", "-mbig-endian", "-ffreestanding",
                 "-fno-builtin", "-std=c11", "-O2", *abi_flags)
        manifest["multilib"] = run(compiler, *flags, "-print-multi-directory").strip()
        manifest["runtime"] = run(compiler, *flags, "-print-libgcc-file-name").strip()
        manifest["compiler_assembler"] = run(compiler, "-print-prog-name=as").strip()
        sources = [ROOT / "tools/vle/probe.c"]
        sources.extend(path for name in PORTABLE if (path := ROOT / f"src/{name}.c").is_file())
        for source in [*sources, *sorted((ROOT / "include/open8gmc").glob("*.h"))]:
            relative = str(source.relative_to(ROOT))
            manifest["sources"][relative] = hashlib.sha256(source.read_bytes()).hexdigest()
        for source in sources:
            obj = output / (source.stem + ".o")
            run(compiler, *flags, "-I", ROOT / "include", "-c", source, "-o", obj)
            elf = run(executables["readelf"], "-hSWrs", obj)
            disassembly = run(executables["objdump"], "-dr", "-Mvle", obj)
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
    if any(flag not in ("-mabi=eabi", "-msoft-float", "-mhard-float", "-mspe",
                        "-mno-spe", "-mfloat-gprs=single", "-mfloat-gprs=double",
                        "-mfloat-gprs=no") for flag in args.abi_flag):
        parser.error("unsupported probe ABI flag")
    float_modes = set(args.abi_flag) & {"-msoft-float", "-mhard-float",
                                       "-mfloat-gprs=single", "-mfloat-gprs=double"}
    if len(float_modes) != 1:
        parser.error("select exactly one float ABI mode")
    try:
        qualify(args.tool_dir.resolve(), args.prefix, args.abi_flag, args.output.resolve())
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(f"Object checks passed. Inspect ABI and runtime evidence in {args.output / 'manifest.json'}.")


if __name__ == "__main__":
    main()
