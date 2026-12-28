#!/usr/bin/env python3
"""Package Windows layouts and collect validated release artifacts, offline."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import sys
import tarfile
import tempfile
import zipfile


def require(condition, message):
    if not condition:
        raise ValueError(message)


def spec(repo):
    data = json.loads((repo / "buildspec.json").read_text(encoding="utf-8"))
    name, version = data["name"], data["version"]
    require(re.fullmatch(r"[A-Za-z0-9_-]+", name), "Invalid project name")
    require(re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version), "Invalid buildspec version")
    return name, version


def check_tag(repo, tag):
    _, version = spec(repo)
    match = re.fullmatch(r"v?([0-9]+\.[0-9]+\.[0-9]+)(?:-(beta|rc)[0-9]*)?", tag)
    require(match, f"Invalid release tag: {tag}")
    require(match[1] == version, f"Tag {tag} does not match buildspec version {version}")
    return bool(match[2])


def files_at(directory):
    require(directory.is_dir(), f"Missing directory: {directory}")
    return {
        path.relative_to(directory).as_posix(): path
        for path in directory.rglob("*")
        if path.is_file()
    }


def same_checkout_text(actual, expected):
    # The same source checkout may have CRLF on Windows and LF on Linux.
    return actual.replace(b"\r\n", b"\n") == expected.replace(b"\r\n", b"\n")


def windows_names(name, layout):
    prefix = f"{name}/bin/64bit/" if layout == "legacy" else f"{name}/"
    return {prefix + f"{name}.{ext}" for ext in ("dll", "pdb")} | {prefix + f"{name}-test.exe"}


def windows_entries(repo, stage, layout):
    name, _ = spec(repo)
    root = stage / name
    license_file = repo / "LICENSE"
    require(license_file.is_file(), "Missing LICENSE")
    binary_names = (f"{name}.dll", f"{name}-test.exe", f"{name}.pdb")
    for binary in binary_names:
        require(not (root / binary).exists(), f"Mixed Windows layouts: {binary}")
    stage_resources = files_at(root / "data")
    source_resources = files_at(repo / "data")
    require(stage_resources.keys() == source_resources.keys(), "Staged resource list does not match source")
    for resource, path in stage_resources.items():
        require(path.read_bytes() == source_resources[resource].read_bytes(), f"Resource differs: {resource}")
    entries = {"LICENSE": license_file}
    entries.update({f"{name}/data/{key}": value for key, value in stage_resources.items()})
    for archive_name in windows_names(name, layout):
        filename = archive_name.rsplit("/", 1)[1]
        source = root / "bin/64bit" / filename
        require(source.is_file() and source.stat().st_size > 0, f"Missing or empty Windows binary: {source}")
        entries[archive_name] = source
    return entries


def validate_windows_zip(repo, archive, layout):
    name, _ = spec(repo)
    data = files_at(repo / "data")
    expected = windows_names(name, layout) | {"LICENSE"} | {f"{name}/data/{key}" for key in data}
    with zipfile.ZipFile(archive) as package:
        names = [info.filename for info in package.infolist() if not info.is_dir()]
        require(len(names) == len(set(names)) and set(names) == expected, f"Invalid {layout} ZIP layout: {archive}")
        require(package.testzip() is None, f"Corrupt Windows ZIP: {archive}")
        binaries = {}
        for entry in windows_names(name, layout):
            require(package.getinfo(entry).file_size > 0, f"Empty Windows binary: {entry}")
            binaries[entry.rsplit("/", 1)[1]] = hashlib.sha256(package.read(entry)).hexdigest()
        require(same_checkout_text(package.read("LICENSE"), (repo / "LICENSE").read_bytes()), "Windows ZIP license mismatch")
        for key, source in data.items():
            actual = package.read(f"{name}/data/{key}")
            expected = source.read_bytes()
            matches = same_checkout_text(actual, expected) if key.endswith(".ini") else actual == expected
            require(matches, f"ZIP resource differs: {key}")
        return binaries


def package_windows(repo, stage, output):
    name, version = spec(repo)
    output.mkdir(parents=True, exist_ok=True)
    names = [f"{name}-{version}-windows-x64-{layout}.zip" for layout in ("legacy", "modern")]
    for filename in names:
        require(not (output / filename).exists(), f"Output already exists: {output / filename}")
    # Both layouts are derived from the SAME CI-verified x64 legacy staging tree.
    with tempfile.TemporaryDirectory(dir=output) as temporary:
        for layout, filename in zip(("legacy", "modern"), names):
            entries = windows_entries(repo, stage, layout)
            path = Path(temporary) / filename
            with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED) as package:
                for key, source in sorted(entries.items()):
                    package.write(source, key)
            validate_windows_zip(repo, path, layout)
        for filename in names:
            (Path(temporary) / filename).rename(output / filename)
            print(f"PASS: packaged {filename}")


def validate_portable(repo, archive):
    name, _ = spec(repo)
    expected = {f"{name}/bin/64bit/{name}.so", f"{name}/bin/64bit/{name}-test",
                f"{name}/LICENSE"}
    resources = files_at(repo / "data")
    expected.update(f"{name}/data/{key}" for key in resources)
    with tarfile.open(archive, "r:xz") as package:
        entries = [member for member in package.getmembers() if not member.isdir()]
        names = [member.name for member in entries]
        require(len(names) == len(set(names)) and set(names) == expected, "Invalid portable archive contents")
        require(all(member.isfile() for member in entries), "Unexpected portable archive member")
        plugin = package.getmember(f"{name}/bin/64bit/{name}.so")
        tester = package.getmember(f"{name}/bin/64bit/{name}-test")
        require(plugin.size > 0 and tester.size > 0 and tester.mode & 0o111, "Missing executable portable tester or plugin")
        require(package.extractfile(f"{name}/LICENSE").read() == (repo / "LICENSE").read_bytes(), "Portable license mismatch")
        for key, source in resources.items():
            require(package.extractfile(f"{name}/data/{key}").read() == source.read_bytes(), f"Portable resource differs: {key}")


def sha256(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def collect(repo, artifacts, output, tag, commit):
    check_tag(repo, tag)
    require(re.fullmatch(r"[0-9a-f]{40}", commit), "Expected full commit SHA")
    name, version = spec(repo)
    prefix = f"{name}-{version}"
    short = commit[:9]
    windows = artifacts / f"{prefix}-windows-x64-{short}"
    ubuntu = artifacts / f"{prefix}-ubuntu-24.04-x86_64-{short}"
    portable = artifacts / f"{prefix}-ubuntu-24.04-x86_64-portable-{short}" / f"{name}-portable.tar.xz"
    source = artifacts / f"{prefix}-ubuntu-24.04-sources-{short}" / f"{prefix}-source.tar.xz"
    assets = {}
    legacy_binaries = None
    for layout in ("legacy", "modern"):
        path = windows / f"{prefix}-windows-x64-{layout}.zip"
        require(path.is_file(), f"Missing Windows {layout} ZIP: {path}")
        binaries = validate_windows_zip(repo, path, layout)
        if layout == "legacy":
            legacy_binaries = binaries
        else:
            require(binaries == legacy_binaries, "Windows layout binaries do not match")
        assets[path.name] = path
    require(portable.is_file(), f"Missing Linux portable archive: {portable}")
    validate_portable(repo, portable)
    assets[f"{prefix}-ubuntu-24.04-x86_64-portable.tar.xz"] = portable
    require(source.is_file(), f"Missing source archive: {source}")
    # CPack source archive name is pinned; verify its buildspec and license.
    with tarfile.open(source, "r:xz") as package:
        for filename in ("buildspec.json", "LICENSE"):
            candidates = [m for m in package.getmembers()
                          if m.isfile() and m.name in (filename, f"{prefix}-source/{filename}")]
            require(len(candidates) == 1, f"Missing/ambiguous {filename} in source archive")
            require(package.extractfile(candidates[0]).read() == (repo / filename).read_bytes(),
                    f"Source archive {filename} mismatch")
    assets[source.name] = source
    debs = sorted(ubuntu.glob(f"{prefix}-x86_64*.deb"))
    require(len(debs) == 1 and debs[0].is_file(), "Expected exactly one Ubuntu DEB")
    assets[debs[0].name] = debs[0]
    # Debug packages are optional. Both upload steps may contain identical copies.
    debug = artifacts / f"{prefix}-ubuntu-24.04-x86_64-{short}-dbgsym"
    for directory in (ubuntu, debug):
        for path in sorted(directory.glob(f"{prefix}-x86_64*-dbgsym.ddeb")):
            if path.name in assets:
                require(sha256(path) == sha256(assets[path.name]), f"Conflicting duplicate asset: {path.name}")
            else:
                assets[path.name] = path
    assets["LICENSE.txt"] = repo / "LICENSE"
    for filename, path in assets.items():
        require(path.is_file() and path.stat().st_size > 0, f"Missing or empty asset: {filename}")
    require(not output.exists(), f"Release output already exists: {output}")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as temporary:
        assembled = Path(temporary) / "assets"
        assembled.mkdir()
        for filename, path in sorted(assets.items()):
            shutil.copyfile(path, assembled / filename)
        with (assembled / "SHA256SUMS.txt").open("w", encoding="utf-8", newline="\n") as sums:
            for path in sorted(assembled.iterdir()):
                if path.name != "SHA256SUMS.txt":
                    sums.write(f"{sha256(path)}  {path.name}\n")
        assembled.rename(output)
    print(f"PASS: collected {len(assets)} assets and SHA256SUMS.txt")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, default=Path(__file__).resolve().parents[2])
    commands = parser.add_subparsers(dest="command", required=True)
    tag = commands.add_parser("check-tag")
    tag.add_argument("tag")
    windows = commands.add_parser("package-windows")
    windows.add_argument("stage", type=Path)
    windows.add_argument("output", type=Path)
    release = commands.add_parser("collect")
    release.add_argument("artifacts", type=Path)
    release.add_argument("output", type=Path)
    release.add_argument("tag")
    release.add_argument("commit")
    args = parser.parse_args()
    try:
        if args.command == "check-tag":
            prerelease = check_tag(args.repo, args.tag)
            print(f"version={args.tag}\nprerelease={str(prerelease).lower()}")
        elif args.command == "package-windows":
            package_windows(args.repo, args.stage, args.output)
        else:
            collect(args.repo, args.artifacts, args.output, args.tag, args.commit)
    except (OSError, ValueError, KeyError, tarfile.TarError, zipfile.BadZipFile) as error:
        parser.exit(1, f"Release validation failed: {error}\n")


if __name__ == "__main__":
    main()
