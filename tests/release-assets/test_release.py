"""Offline tests of the production release packaging and collection code."""
import importlib.util
import io
import json
from pathlib import Path
import shutil
import tarfile
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[2]
MODULE = importlib.util.spec_from_file_location("release_assets", ROOT / ".github/scripts/release_assets.py")
release = importlib.util.module_from_spec(MODULE)
MODULE.loader.exec_module(release)
SHA = "c8838c9db9d8de19d2a2b1ff15800ea3ff4949cd"
SHORT = SHA[:9]


class ReleaseTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix="release tests ")
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.repo = self.root / "repo"
        self.repo.mkdir()
        (self.repo / "buildspec.json").write_text(json.dumps({"name": "nvenckepler", "version": "0.4.0"}))
        (self.repo / "LICENSE").write_bytes(b"license fixture\n")
        self.locale = self.repo / "data/locale/en-US.ini"
        self.locale.parent.mkdir(parents=True)
        self.locale.write_bytes(b"fixture locale\n")
        self.stage = self.root / "stage"
        self.plugin = self.stage / "nvenckepler"
        self.bin = self.plugin / "bin/64bit"
        self.bin.mkdir(parents=True)
        for name in ("nvenckepler.dll", "nvenckepler-test.exe", "nvenckepler.pdb"):
            (self.bin / name).write_bytes(name.encode())
        shutil.copytree(self.repo / "data", self.plugin / "data")
        self.artifacts = self.root / "artifacts"
        self.prefix = "nvenckepler-0.4.0"
        self.windows = self.artifacts / f"{self.prefix}-windows-x64-{SHORT}"
        self.ubuntu = self.artifacts / f"{self.prefix}-ubuntu-24.04-x86_64-{SHORT}"
        self.portable = self.artifacts / f"{self.prefix}-ubuntu-24.04-x86_64-portable-{SHORT}"
        self.sources = self.artifacts / f"{self.prefix}-ubuntu-24.04-sources-{SHORT}"
        self.debug = self.artifacts / f"{self.prefix}-ubuntu-24.04-x86_64-{SHORT}-dbgsym"
        self.out = self.root / "output"

    def make_artifacts(self):
        release.package_windows(self.repo, self.stage, self.windows)
        for directory in (self.ubuntu, self.portable, self.sources, self.debug):
            directory.mkdir(parents=True)
        (self.ubuntu / f"{self.prefix}-x86_64-linux-gnu.deb").write_bytes(b"deb fixture")
        debug_name = f"{self.prefix}-x86_64-linux-gnu-dbgsym.ddeb"
        (self.ubuntu / debug_name).write_bytes(b"debug fixture")
        (self.debug / debug_name).write_bytes(b"debug fixture")
        self.make_portable()
        self.make_source()

    def make_portable(self, mode=0o755):
        with tarfile.open(self.portable / "nvenckepler-portable.tar.xz", "w:xz") as archive:
            for path, data, permission in (
                ("bin/64bit/nvenckepler.so", b"plugin", 0o755),
                ("bin/64bit/nvenckepler-test", b"tester", mode),
                ("LICENSE", (self.repo / "LICENSE").read_bytes(), 0o644),
                ("data/locale/en-US.ini", self.locale.read_bytes(), 0o644),
            ):
                info = tarfile.TarInfo(f"nvenckepler/{path}")
                info.size, info.mode = len(data), permission
                archive.addfile(info, io.BytesIO(data))

    def make_source(self, version=None):
        with tarfile.open(self.sources / f"{self.prefix}-source.tar.xz", "w:xz") as archive:
            for name in ("LICENSE", "buildspec.json"):
                data = (self.repo / name).read_bytes()
                if name == "buildspec.json" and version:
                    data = json.dumps({"name": "nvenckepler", "version": version}).encode()
                info = tarfile.TarInfo(f"{self.prefix}-source/{name}")
                info.size = len(data)
                archive.addfile(info, io.BytesIO(data))

    def collect(self):
        release.collect(self.repo, self.artifacts, self.out, "v0.4.0", SHA)

    def reject(self, message):
        with self.assertRaisesRegex(ValueError, message):
            self.collect()
        self.assertFalse(self.out.exists())

    def test_valid_tags_and_prereleases(self):
        for tag in ("v0.4.0", "0.4.0"):
            self.assertFalse(release.check_tag(self.repo, tag))
        for tag in ("v0.4.0-rc1", "0.4.0-beta"):
            self.assertTrue(release.check_tag(self.repo, tag))

    def test_invalid_tags(self):
        for tag in ("v0.4.0.1", "v0.4.0-rcx", "main", "v0x4x0"):
            with self.assertRaisesRegex(ValueError, "Invalid release tag"):
                release.check_tag(self.repo, tag)

    def test_tag_version_mismatch(self):
        with self.assertRaisesRegex(ValueError, "does not match"):
            release.check_tag(self.repo, "v0.4.1")

    def test_windows_both_layouts_same_binaries(self):
        release.package_windows(self.repo, self.stage, self.windows)
        hashes = {}
        for layout in ("legacy", "modern"):
            archive = self.windows / f"{self.prefix}-windows-x64-{layout}.zip"
            hashes[layout] = release.validate_windows_zip(self.repo, archive, layout)
        self.assertEqual(hashes["legacy"], hashes["modern"])
        self.assertEqual(len(hashes["legacy"]), 3)
        self.assertTrue((self.bin / "nvenckepler.dll").is_file())

    def test_windows_checkout_line_endings(self):
        self.make_artifacts()
        for layout in ("legacy", "modern"):
            path = self.windows / f"{self.prefix}-windows-x64-{layout}.zip"
            with zipfile.ZipFile(path) as package:
                contents = {name: package.read(name) for name in package.namelist()}
            contents["LICENSE"] = contents["LICENSE"].replace(b"\n", b"\r\n")
            contents["nvenckepler/data/locale/en-US.ini"] = contents["nvenckepler/data/locale/en-US.ini"].replace(b"\n", b"\r\n")
            with zipfile.ZipFile(path, "w") as package:
                for name, content in contents.items():
                    package.writestr(name, content)
        self.collect()

    def test_missing_pdb_rejected(self):
        (self.bin / "nvenckepler.pdb").unlink()
        with self.assertRaisesRegex(ValueError, "Missing or empty Windows binary"):
            release.package_windows(self.repo, self.stage, self.windows)
        self.assertEqual(list(self.windows.glob("*.zip")), [])

    def test_mixed_windows_layout_rejected(self):
        (self.plugin / "nvenckepler.dll").write_bytes(b"stale")
        with self.assertRaisesRegex(ValueError, "Mixed Windows layouts"):
            release.package_windows(self.repo, self.stage, self.windows)

    def test_staged_locale_mismatch(self):
        (self.plugin / "data/locale/en-US.ini").write_bytes(b"different")
        with self.assertRaisesRegex(ValueError, "Resource differs"):
            release.package_windows(self.repo, self.stage, self.windows)

    def test_output_exists_not_overwritten(self):
        release.package_windows(self.repo, self.stage, self.windows)
        with self.assertRaisesRegex(ValueError, "Output already exists"):
            release.package_windows(self.repo, self.stage, self.windows)

    def test_complete_release_and_checksums(self):
        self.make_artifacts()
        self.collect()
        expected = {
            f"{self.prefix}-windows-x64-legacy.zip", f"{self.prefix}-windows-x64-modern.zip",
            f"{self.prefix}-ubuntu-24.04-x86_64-portable.tar.xz",
            f"{self.prefix}-source.tar.xz", f"{self.prefix}-x86_64-linux-gnu.deb",
            f"{self.prefix}-x86_64-linux-gnu-dbgsym.ddeb", "LICENSE.txt"
        }
        self.assertEqual({p.name for p in self.out.iterdir()}, expected | {"SHA256SUMS.txt"})
        lines = (self.out / "SHA256SUMS.txt").read_text().splitlines()
        self.assertEqual(set(lines), {f"{release.sha256(self.out / name)}  {name}" for name in expected})

    def test_missing_portable_rejected(self):
        self.make_artifacts()
        (self.portable / "nvenckepler-portable.tar.xz").unlink()
        self.reject("Missing Linux portable")

    def test_missing_modern_zip_rejected(self):
        self.make_artifacts()
        (self.windows / f"{self.prefix}-windows-x64-modern.zip").unlink()
        self.reject("Missing Windows modern")

    def test_missing_deb_rejected(self):
        self.make_artifacts()
        (self.ubuntu / f"{self.prefix}-x86_64-linux-gnu.deb").unlink()
        self.reject("exactly one Ubuntu DEB")

    def test_stale_commit_rejected(self):
        self.make_artifacts()
        self.windows.rename(self.windows.with_name(self.windows.name.replace(SHORT, "000000000")))
        self.reject("Missing Windows legacy")

    def test_portable_mode_rejected(self):
        self.make_artifacts()
        self.make_portable(mode=0o644)
        self.reject("Missing executable portable tester")

    def test_source_version_mismatch(self):
        self.make_artifacts()
        self.make_source(version="0.4.1")
        self.reject("Source archive buildspec.json mismatch")

    def test_conflicting_duplicate_debug_package_rejected(self):
        self.make_artifacts()
        (self.debug / f"{self.prefix}-x86_64-linux-gnu-dbgsym.ddeb").write_bytes(b"conflict")
        self.reject("Conflicting duplicate")

    def test_different_layout_binaries_rejected(self):
        self.make_artifacts()
        archive = self.windows / f"{self.prefix}-windows-x64-modern.zip"
        with zipfile.ZipFile(archive) as package:
            files = {name: package.read(name) for name in package.namelist()}
        files["nvenckepler/nvenckepler.dll"] = b"other build"
        with zipfile.ZipFile(archive, "w") as package:
            for name, content in files.items():
                package.writestr(name, content)
        self.reject("Windows layout binaries do not match")

    def test_no_debug_package_is_allowed(self):
        self.make_artifacts()
        for directory in (self.ubuntu, self.debug):
            (directory / f"{self.prefix}-x86_64-linux-gnu-dbgsym.ddeb").unlink()
        self.collect()
        self.assertEqual(len(list(self.out.glob("*.ddeb"))), 0)


if __name__ == "__main__":
    unittest.main()
