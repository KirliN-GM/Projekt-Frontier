"""Compile a standalone C++17 check against the actual Khepri escort implementation.

Run 'python Tools/CheckKhepriEscort.py' from FrontierUE. Requires c++ on PATH
or an MSVC Developer Command Prompt. No game/editor launch or file mutation.
With --ground, verify the rolling circles against the Khepri FCO5 hulls.
The FCR5 reader only consumes the map-2 centre samples.
"""
import argparse
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile


def capture(text, pattern):
    hits = re.findall(pattern, text, flags=re.MULTILINE)
    if len(hits) != 1:
        raise ValueError(f"Expected exactly one source fragment matching {pattern!r}, found {len(hits)}")
    return hits[0].strip()


def definition(text, signature):
    # Braces at the function's own indentation delimit its full definition.
    pattern = r"^([ ]*)" + re.escape(signature) + r"[^\n]*\n\1\{[\s\S]*?^\1\}"
    hits = list(re.finditer(pattern, text, flags=re.MULTILINE))
    if len(hits) != 1:
        raise ValueError(f"Expected one definition for {signature!r}, found {len(hits)}")
    return hits[0].group(0)


def route_points(project):
    raw = (project / "Content/FrontierData/ColonyRoutes.bin").read_bytes()
    magic, level, sectors, count = struct.unpack_from("<4siii", raw)
    if not (magic == b"FCR5" and level == 2 and sectors == 5 and 500 <= count <= 1300):
        raise ValueError("Missing or incompatible Khepri route")
    points = list(struct.iter_unpack("<hh", raw[16:16+count*4]))
    if len(points) != count or any(abs(y) > 1200 or not 0 <= z <= 800 for y, z in points):
        raise ValueError("Invalid centre samples")
    return ",\n".join(f"    {{{y}, {z}}}" for y, z in points)


def compile_check(project, fixture, compiler, tmp, ground=False):
    source = project / "Source/Frontier"
    def read(name):
        return (source / name).read_text(encoding="utf-8-sig")
    field, header = read("FrontierField.cpp"), read("FrontierField.h")
    colony, objects = read("FrontierColony.cpp"), read("FrontierObjects.cpp")
    def write(name, *lines):
        (tmp / name).write_text("\n".join(lines)+"\n", encoding="utf-8")
    write("Stations.inl", route_points(project))
    write("ColonyRoute.inl", capture(read("FrontierColony.h"), r"^\s*static FVector Route\([^;]+;"))
    write("EscortMembers.inl",
          capture(header, r"^\s*int32 Weight=\d+,Progress=\d+;"),
          capture(header, r"^\s*int32 Leader=INDEX_NONE, Ambush=INDEX_NONE;"),
          capture(header, r"^\s*float Depth=[^;]+,ConvoySpeed=[^;]+;"),
          capture(header, r"^\s*bool Waiting=[^;]+;"),
          capture(header, r"^\s*bool SideDone\(\) const [^\n]+"))
    write("EscortFunctions.inl",
          definition(colony, "FVector FFrontierColony::Route("),
          "namespace FrontierArena {", definition(field, "static FVector Road("), "}",
          definition(field, "void FFrontierField::Escort("),
          definition(field, "void FFrontierField::RefreshEscortTarget("))
    write("EscortStart.inl", capture(field, r"^\s*Optional\.Init\(FrontierArena::Road\([^;]+;"))
    write("EscortDt.inl", capture(field, r"^\s*const float Dt=FMath::Min\([^;]+,Seconds\);"))
    write("EscortLimits.inl", capture(objects, r"^\s*constexpr float Min\[\]=\{[^;]*\},Max\[\]=\{[^;]*\};"))
    exe = tmp / ("Khepri.exe" if os.name == "nt" else "Khepri")
    if Path(compiler).stem.lower() in ("cl", "clang-cl"):
        cmd = [compiler, "/nologo", "/std:c++17", "/EHsc", "/utf-8", "/W4", "/I"+str(tmp),
               str(fixture), "/Fe"+str(exe)]
    else:
        cmd = [compiler, "-std=c++17", "-Wall", "-Wextra", "-pedantic", "-I", str(tmp),
               str(fixture), "-o", str(exe)]
    subprocess.run(cmd, check=True, cwd=tmp)
    subprocess.run([str(exe)] + (["--ground"] if ground else []), check=True, cwd=tmp)
    if ground:
        import sys
        subprocess.run([sys.executable, str(fixture.with_name("CheckFreighterGround.py")),
                        str(tmp / "contact.csv"), "--map", str(project / "Content/FrontierData/Colony02.bin")],
                       check=True, cwd=tmp)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--cxx", default=os.environ.get("CXX") or shutil.which("cl") or "c++")
    parser.add_argument("--ground", action="store_true", help="Also compare every wheel with Colony02.bin")
    args = parser.parse_args()
    fixture = args.project.resolve() / "Tools/KhepriEscort.fixture.cpp"
    with tempfile.TemporaryDirectory(prefix="FrontierEscort-") as tmp:
        compile_check(args.project.resolve(), fixture, args.cxx, Path(tmp), args.ground)


if __name__ == "__main__":
    main()
