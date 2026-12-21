#!/usr/bin/env python3
"""Assemble MSI installers, portable ZIP and SHA256SUMS from a Release build.

Expected MSBuild outputs (as produced by src/JPEGView.sln):
  src/JPEGView/bin/x64/Release/JPEGView.exe
  src/JPEGView/bin/x86/Release/JPEGView.exe
  src/JPEGView.Setup/bin/x64/Release/en-us/JPEGView.Setup.msi
  src/JPEGView.Setup/bin/x86/Release/en-us/JPEGView.Setup.msi
"""

import argparse
import hashlib
import re
import shutil
import sys
import tempfile
import zipfile
from pathlib import Path

JUNK_SUFFIXES = {
    ".pdb", ".lib", ".exp", ".ilk", ".obj", ".ipdb", ".iobj",
    ".log", ".tlog", ".lastbuildstate", ".idb", ".pch",
}


def detect_version(repo: Path) -> str:
    resource = (repo / "src" / "JPEGView" / "resource.h").read_text(
        encoding="utf-8", errors="replace"
    )
    match = re.search(r'#define\s+JPEGVIEW_VERSION\s+"([^"]+)"', resource)
    if not match:
        raise SystemExit("Could not find JPEGVIEW_VERSION in resource.h")
    numbers = re.findall(r"\d+", match.group(1))
    if len(numbers) >= 3:
        return ".".join(numbers[:3])
    return ".".join(numbers)


def require_file(path: Path) -> None:
    if not path.is_file():
        raise SystemExit("Missing expected build output: %s" % path)


def copy_portable(src: Path, dst: Path) -> None:
    require_file(src / "JPEGView.exe")

    def ignore(_directory, names):
        return [n for n in names if Path(n).suffix.lower() in JUNK_SUFFIXES]

    shutil.copytree(src, dst, ignore=ignore)


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def main() -> int:
    repo_default = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=repo_default, help="repository root")
    parser.add_argument("--out", type=Path, default=None, help="output directory (default: <root>/dist)")
    parser.add_argument("--version", default=None, help="override detected version")
    args = parser.parse_args()

    repo = args.root.resolve()
    out = (args.out if args.out is not None else repo / "dist").resolve()
    version = args.version or detect_version(repo)
    print("Packaging JPEGView %s" % version)

    jv_bin = repo / "src" / "JPEGView" / "bin"
    setup_bin = repo / "src" / "JPEGView.Setup" / "bin"
    arch_dirs = {
        "64": (jv_bin / "x64" / "Release", setup_bin / "x64" / "Release" / "en-us" / "JPEGView.Setup.msi"),
        "32": (jv_bin / "x86" / "Release", setup_bin / "x86" / "Release" / "en-us" / "JPEGView.Setup.msi"),
    }

    for label, (portable_dir, msi_path) in arch_dirs.items():
        require_file(portable_dir / "JPEGView.exe")
        require_file(msi_path)

    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)

    for label, (_portable_dir, msi_path) in arch_dirs.items():
        shutil.copy2(msi_path, out / ("JPEGView%s_en-us_%s.msi" % (label, version)))

    with tempfile.TemporaryDirectory(prefix="jpegview-stage-") as tmp:
        stage = Path(tmp)
        for doc in ("HowToInstall.txt", "HowToInstall_ru.txt", "CHANGELOG.txt"):
            src = repo / doc
            if src.is_file():
                shutil.copy2(src, stage / doc)
            else:
                print("warning: missing documentation file %s" % doc, file=sys.stderr)
        copy_portable(arch_dirs["64"][0], stage / "JPEGView64")
        copy_portable(arch_dirs["32"][0], stage / "JPEGView32")

        zip_path = out / ("JPEGView_%s.zip" % version)
        file_count = 0
        with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
            for path in sorted(stage.rglob("*")):
                if path.is_file():
                    arcname = path.relative_to(stage).as_posix()
                    archive.write(path, arcname)
                    file_count += 1
        print("Created %s (%d files)" % (zip_path.name, file_count))

    checksum_lines = []
    for path in sorted(out.iterdir()):
        if path.is_file() and path.suffix.lower() in (".msi", ".zip", ".7z"):
            checksum_lines.append("%s *%s" % (sha256_file(path), path.name))
    (out / "SHA256SUMS.txt").write_text("\n".join(checksum_lines) + "\n", encoding="utf-8", newline="\n")

    for line in checksum_lines:
        print(line)
    print("Output directory: %s" % out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
